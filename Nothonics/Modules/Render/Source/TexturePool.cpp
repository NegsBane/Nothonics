#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Half.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/TexturePool.h>

namespace nt::render {

using namespace rhi;

namespace {

constexpr u32 kRowAlignment = 256; // buffer to texture copies (WebGPU)
constexpr u64 kMaxSpareBytes = 64 << 20; // per array: room for textures to come

u64 alignUp(u64 value, u64 alignment) { return (value + alignment - 1) / alignment * alignment; }

u32 blockRows(Format format, u32 height) {
    const u32 block = formatInfo(format).blockHeight;
    return (height + block - 1) / block;
}

u64 textureBytes(Format format, u32 width, u32 height, u32 mips) {
    u64 bytes = 0;
    for (u32 mip = 0; mip < mips; ++mip) bytes += formatRegionBytes(format, mipExtent(width, mip), mipExtent(height, mip));
    return bytes;
}

void append(Array<u8>& out, Span<const u8> bytes) {
    const u32 at = out.size();
    out.resize(at + static_cast<u32>(bytes.size()));
    if (!bytes.empty()) __builtin_memcpy(out.data() + at, bytes.data(), bytes.size());
}

} // namespace

bool TexturePool::initialize(Device* device, const Desc& desc) {
    m_device = device;
    m_desc = desc;
    m_bindless = deviceFeatures(device).bindless;
    return true;
}

void TexturePool::shutdown() {
    if (!m_device) return;
    for (Entry& entry : m_textures) {
        if (entry.texture) destroyTexture(m_device, entry.texture);
        if (entry.target) destroyTexture(m_device, entry.target);
    }
    for (auto& arrays : m_arrays) {
        for (TextureArray& array : arrays) {
            if (array.texture) destroyTexture(m_device, array.texture);
            array = TextureArray{};
        }
    }
    for (Resize& resize : m_resizes) destroyTexture(m_device, resize.old);
    for (Stream& s : m_streams) {
        if (s.arriving) destroyTexture(m_device, s.arriving);
    }
    m_resizes.clear();
    m_streams.clear();
    m_streamedBytes = 0;
    m_assets = nullptr;
    m_textures.clear();
    m_free.clear();
    m_pending.clear();
    m_targets.clear();
    m_newTargets.clear();
    m_count = 0;
    m_gpuBytes = 0;
    m_device = nullptr;
}

Format gpuFormat(asset::TextureFormat format, bool srgb) {
    using asset::TextureFormat;
    switch (format) {
    case TextureFormat::R8: return Format::R8Unorm;
    case TextureFormat::RG8: return Format::RG8Unorm;
    case TextureFormat::RGBA8: return srgb ? Format::RGBA8Srgb : Format::RGBA8Unorm;
    case TextureFormat::RGBA16F: return Format::RGBA16Float;
    case TextureFormat::BC1: return srgb ? Format::BC1Srgb : Format::BC1Unorm;
    case TextureFormat::BC3: return srgb ? Format::BC3Srgb : Format::BC3Unorm;
    case TextureFormat::BC4: return Format::BC4Unorm;
    case TextureFormat::BC5: return Format::BC5Unorm;
    case TextureFormat::BC6H: return Format::BC6HUfloat;
    case TextureFormat::BC7: return srgb ? Format::BC7Srgb : Format::BC7Unorm;
    case TextureFormat::ETC2: return srgb ? Format::ETC2RGB8Srgb : Format::ETC2RGB8Unorm;
    case TextureFormat::ETC2A: return srgb ? Format::ETC2RGBA8Srgb : Format::ETC2RGBA8Unorm;
    case TextureFormat::EACR: return Format::EACR11Unorm;
    case TextureFormat::EACRG: return Format::EACRG11Unorm;
    case TextureFormat::ASTC4x4: return srgb ? Format::ASTC4x4Srgb : Format::ASTC4x4Unorm;
    }
    return Format::Undefined;
}

bool gpuReads(Device* device, Format format) {
    const Features& features = deviceFeatures(device);
    if (format >= Format::BC1Unorm && format <= Format::BC7Srgb) return features.textureCompressionBC;
    if (format >= Format::ETC2RGB8Unorm && format <= Format::EACRG11Unorm) return features.textureCompressionETC2;
    if (format == Format::ASTC4x4Unorm || format == Format::ASTC4x4Srgb) return features.textureCompressionASTC;
    return true;
}

bool TexturePool::supports(Format format) const {
    if (!m_bindless) return format == Format::RGBA8Unorm || format == Format::RGBA8Srgb;
    if (isDepthFormat(format) || isIntegerFormat(format) || formatInfo(format).bytesPerBlock == 0) return false;
    return gpuReads(m_device, format);
}

TextureId TexturePool::add(const asset::Texture& texture, const char* name, u32 layer) {
    TextureData data;
    data.width = texture.width;
    data.height = texture.height;
    data.mipLevels = texture.mips;
    const bool srgb = texture.srgb;
    data.format = gpuFormat(texture.format, srgb);

    if (supports(data.format)) {
        // The layer's mips follow each other.
        const Span<const u8> first = texture.level(layer, 0), last = texture.level(layer, texture.mips - 1);
        if (first.empty() || last.empty()) return kNoTexture;
        data.data = {first.data(), static_cast<usize>(last.data() + last.size() - first.data())};
        const bool streamed = m_bindless && texture.streamedMips > 0 && !texture.levelPath.empty();
        m_addingStream = streamed;
        const TextureId id = add(data, name);
        m_addingStream = false;
        if (id != kNoTexture && streamed) addStream(id, texture, data.format);
        return id;
    }
    Image image;
    if (!asset::textureImage(texture, layer, 0, image)) {
        NT_LOG_ERROR("Render", "Texture %s: %s is not supported here", name ? name : "", formatInfo(data.format).name);
        return kNoTexture;
    }
    return add(image, srgb, name);
}

TextureId TexturePool::allocate(bool srgb) {
    TextureId id;
    if (!m_free.empty()) {
        id = m_free.back();
        m_free.pop();
    } else {
        if (m_textures.size() >= m_desc.maxTextures) {
            NT_LOG_ERROR("Render", "Texture pool full (%u textures)", m_desc.maxTextures);
            return kNoTexture;
        }
        id = m_textures.size();
        m_textures.push(Entry{});
    }
    m_textures[id] = Entry{};
    m_textures[id].srgb = srgb;
    m_textures[id].used = true;
    ++m_count;
    return id;
}

TextureId TexturePool::add(const Image& image, bool srgb, const char* name) {
    if (image.width == 0 || image.height == 0) return kNoTexture;
    const bool isFloat = image.type == asset::SampleType::F32;
    const Image* source = &image;
    Image converted;
    if (image.channels != 4 || (image.type != asset::SampleType::U8 && !(isFloat && m_bindless))) {
        converted = image;
        asset::convertImage(converted, 4, isFloat && m_bindless ? asset::SampleType::F32 : asset::SampleType::U8);
        source = &converted;
    }
    if (!m_bindless) return addLayer(*source, srgb);
    TextureData data;
    data.width = image.width;
    data.height = image.height;
    data.format = srgb ? Format::RGBA8Srgb : Format::RGBA8Unorm;
    data.data = source->pixels.span();
    Array<u8> halves;
    if (isFloat) {
        data.format = Format::RGBA16Float;
        halves.resize(image.width * image.height * 8);
        for (u32 i = 0; i < image.width * image.height * 4; ++i) {
            f32 value;
            __builtin_memcpy(&value, source->pixels.data() + i * 4, 4);
            const u16 half = floatToHalf(value);
            __builtin_memcpy(halves.data() + i * 2, &half, 2);
        }
        data.data = halves.span();
    }
    return add(data, name);
}

TextureId TexturePool::add(const TextureData& texture, const char* name) {
    if (!supports(texture.format) || texture.width == 0 || texture.height == 0) {
        NT_LOG_ERROR("Render", "Texture %s: %s is not supported here", name ? name : "", formatInfo(texture.format).name);
        return kNoTexture;
    }
    const u32 fullMips = fullMipCount(texture.width, texture.height);
    const u32 mips = clamp(texture.mipLevels, 1u, fullMips);
    const u64 bytes = textureBytes(texture.format, texture.width, texture.height, mips);
    if (texture.data.size() < bytes) {
        NT_LOG_ERROR("Render", "Texture %s: not enough data", name ? name : "");
        return kNoTexture;
    }
    if (!m_bindless) {
        Image image;
        image.width = texture.width;
        image.height = texture.height;
        append(image.pixels, {texture.data.data(), static_cast<usize>(texture.width) * texture.height * 4});
        return addLayer(image, isSrgbFormat(texture.format));
    }
    const u32 limit = deviceInfo(m_device).limits.maxTextureSize2D;
    if (texture.width > limit || texture.height > limit) {
        NT_LOG_ERROR("Render", "Texture %s: %u x %u is larger than the GPU supports (%u)", name ? name : "", texture.width, texture.height, limit);
        return kNoTexture;
    }
    const TextureId id = allocate(isSrgbFormat(texture.format));
    if (id == kNoTexture) return id;
    const bool generate = !m_addingStream && mips == 1 && fullMips > 1 && !formatInfo(texture.format).compressed;
    TextureDesc desc;
    desc.format = texture.format;
    desc.width = texture.width;
    desc.height = texture.height;
    desc.mipLevels = generate ? fullMips : mips;
    desc.usage = TextureUsage::Sampled | TextureUsage::CopyDest | (generate || m_addingStream ? TextureUsage::CopySource : TextureUsage::None) |
                 (m_addingTarget ? TextureUsage::ColorAttachment : TextureUsage::None);
    desc.debugName = name ? name : "Material texture";
    Entry& entry = m_textures[id];
    entry.texture = createTexture(m_device, desc);
    entry.gpuIndex = entry.texture ? bindlessTextureIndex(textureView(entry.texture)) : kInvalidBindlessIndex;
    if (entry.gpuIndex == kInvalidBindlessIndex) {
        remove(id);
        return kNoTexture;
    }
    entry.bytes = textureBytes(desc.format, desc.width, desc.height, desc.mipLevels);
    m_gpuBytes += entry.bytes;
    Pending pending;
    pending.id = id;
    pending.format = texture.format;
    pending.width = texture.width;
    pending.height = texture.height;
    pending.mipLevels = mips;
    append(pending.data, {texture.data.data(), static_cast<usize>(bytes)});
    m_pending.push(static_cast<Pending&&>(pending));
    return id;
}

TextureId TexturePool::addTarget(u32 width, u32 height, const char* name) {
    TextureDesc desc;
    desc.format = Format::RGBA8Srgb;
    desc.width = width;
    desc.height = height;
    desc.usage = TextureUsage::ColorAttachment | TextureUsage::Sampled | TextureUsage::CopySource;
    desc.debugName = name ? name : "Texture target";
    Image black;
    black.width = width;
    black.height = height;
    black.pixels.resize(width * height * 4);
    for (u32 i = 0; i < width * height * 4; ++i) black.pixels[i] = i % 4 == 3 ? 255 : 0;
    m_addingTarget = true;
    const TextureId id = add(black, true, name);
    m_addingTarget = false;
    if (id == kNoTexture) return id;
    rhi::Texture* target = createTexture(m_device, desc);
    if (!target) {
        remove(id);
        return kNoTexture;
    }
    m_textures[id].target = target;
    m_targets.push(id);
    m_newTargets.push(target);
    return id;
}

TextureId TexturePool::findTarget(const rhi::Texture* target) const {
    for (TextureId id : m_targets) {
        if (m_textures[id].target == target) return id;
    }
    return kNoTexture;
}

rhi::Texture* TexturePool::gpuTexture(TextureId id, u32& layer) const {
    const Entry& entry = m_textures[id];
    layer = m_bindless ? 0 : entry.gpuIndex & 0xFFFF;
    return m_bindless ? entry.texture : m_arrays[entry.srgb ? 0 : 1][entry.gpuIndex >> 16].texture;
}

TextureId TexturePool::addLayer(const Image& image, bool srgb) {
    u32 size = 0;
    while (size + 1 < kSizes && (kSmallestSize << size) < max(image.width, image.height)) ++size;
    TextureArray& array = m_arrays[srgb ? 0 : 1][size];
    if (array.freeLayers.empty() && array.used >= min(deviceInfo(m_device).limits.maxTextureLayers, 0xFFFFu)) {
        NT_LOG_ERROR("Render", "No room for more textures of %u pixels", kSmallestSize << size);
        return kNoTexture;
    }
    const TextureId id = allocate(srgb);
    if (id == kNoTexture) return id;
    u32 layer;
    if (!array.freeLayers.empty()) {
        layer = array.freeLayers.back();
        array.freeLayers.pop();
    } else {
        layer = array.used++;
    }
    m_textures[id].gpuIndex = (size << 16) | layer;
    Pending pending;
    pending.id = id;
    pending.width = pending.height = kSmallestSize << size;
    pending.format = srgb ? Format::RGBA8Srgb : Format::RGBA8Unorm;
    pending.mipLevels = fullMipCount(pending.width, pending.height);
    Image level;
    asset::resizeImage(image, pending.width, pending.height, srgb, level);
    pending.data.reserve(static_cast<u32>(textureBytes(pending.format, pending.width, pending.height, pending.mipLevels)));
    append(pending.data, level.pixels.span());
    for (u32 mip = 1; mip < pending.mipLevels; ++mip) {
        Image next;
        asset::halveImage(level, srgb, next);
        append(pending.data, next.pixels.span());
        level = static_cast<Image&&>(next);
    }
    m_pending.push(static_cast<Pending&&>(pending));
    return id;
}

void TexturePool::remove(TextureId id) {
    if (!alive(id)) return;
    for (u32 i = 0; i < m_pending.size(); ++i) {
        if (m_pending[i].id == id) {
            m_pending.removeAt(i);
            break;
        }
    }
    removeStream(id);
    Entry& entry = m_textures[id];
    if (entry.target) {
        for (u32 i = 0; i < m_targets.size(); ++i) {
            if (m_targets[i] == id) {
                m_targets.removeAt(i);
                break;
            }
        }
        for (u32 i = 0; i < m_newTargets.size(); ++i) {
            if (m_newTargets[i] == entry.target) {
                m_newTargets.removeAt(i);
                break;
            }
        }
        destroyTexture(m_device, entry.target);
    }
    if (m_bindless) {
        if (entry.texture) destroyTexture(m_device, entry.texture);
        m_gpuBytes -= entry.bytes;
    } else {
        // Reusable at once: the copy that refills the layer waits for earlier frames on the GPU.
        m_arrays[entry.srgb ? 0 : 1][entry.gpuIndex >> 16].freeLayers.push(entry.gpuIndex & 0xFFFF);
    }
    entry = Entry{};
    m_free.push(id);
    --m_count;
}

// Makes room for every layer handed out, keeping the contents.
void TexturePool::grow(CommandList* commands, bool srgb, u32 size) {
    TextureArray& array = m_arrays[srgb ? 0 : 1][size];
    if (array.texture && array.used <= array.capacity) return;
    const u32 pixels = array.used > 0 ? kSmallestSize << size : 1; // unused sizes still need something to bind
    const u32 limit = deviceInfo(m_device).limits.maxTextureLayers;
    const u64 layerBytes = textureBytes(Format::RGBA8Unorm, pixels, pixels, fullMipCount(pixels, pixels));
    // The first array fits exactly; later ones have spare layers, so that streaming does not copy every time.
    const u32 spare = array.capacity > 0 ? min(max(array.capacity / 2, 1u), static_cast<u32>(kMaxSpareBytes / layerBytes)) : 0;
    const u32 capacity = array.used > 0 ? min(array.used + spare, limit) : 1;
    TextureDesc desc;
    desc.type = TextureType::Texture2DArray;
    desc.format = srgb ? Format::RGBA8Srgb : Format::RGBA8Unorm;
    desc.width = desc.height = pixels;
    desc.layers = capacity;
    desc.mipLevels = fullMipCount(pixels, pixels);
    desc.usage = TextureUsage::Sampled | TextureUsage::CopyDest | TextureUsage::CopySource;
    if (srgb) desc.usage = desc.usage | TextureUsage::ColorAttachment; // for targets
    desc.debugName = srgb ? "Material colors" : "Material data";
    Texture* texture = createTexture(m_device, desc);
    NT_ASSERT(texture, "Out of GPU memory for material textures");
    cmdBarrier(commands, TextureBarrier{texture, ResourceState::Undefined, ResourceState::CopyDest});
    if (array.capacity > 0) {
        cmdBarrier(commands, TextureBarrier{array.texture, ResourceState::ShaderRead, ResourceState::CopySource});
        for (u32 mip = 0; mip < desc.mipLevels; ++mip) {
            TextureRegion region;
            region.mip = mip;
            region.layerCount = array.capacity;
            cmdCopyTexture(commands, array.texture, region, texture, region);
        }
    }
    cmdBarrier(commands, TextureBarrier{texture, ResourceState::CopyDest, ResourceState::ShaderRead});
    if (array.texture) {
        m_gpuBytes -= textureBytes(desc.format, textureDesc(array.texture).width, textureDesc(array.texture).height, textureDesc(array.texture).mipLevels) *
                      textureDesc(array.texture).layers;
        destroyTexture(m_device, array.texture);
    }
    array.texture = texture;
    array.capacity = array.used > 0 ? capacity : 0;
    m_gpuBytes += layerBytes * capacity;
}

// The new levels are there already; the others move over.
void TexturePool::uploadResizes(CommandList* commands) {
    for (const Resize& resize : m_resizes) {
        Texture* const texture = m_textures[resize.id].texture;
        const u32 mips = textureDesc(texture).mipLevels, added = resize.oldFirst > resize.first ? resize.oldFirst - resize.first : 0;
        cmdBarrier(commands, TextureBarrier{texture, ResourceState::Undefined, ResourceState::CopyDest, added, mips - added});
        cmdBarrier(commands, TextureBarrier{resize.old, ResourceState::ShaderRead, ResourceState::CopySource});
        for (u32 i = added; i < mips; ++i) {
            TextureRegion from, to;
            from.mip = resize.first + i - resize.oldFirst;
            to.mip = i;
            cmdCopyTexture(commands, resize.old, from, texture, to);
        }
        cmdBarrier(commands, TextureBarrier{texture, ResourceState::CopyDest, ResourceState::ShaderRead, added, mips - added});
        destroyTexture(m_device, resize.old); // once the GPU is done with it
    }
    m_resizes.clear();
}

void TexturePool::upload(CommandList* commands) {
    for (rhi::Texture* target : m_newTargets) cmdBarrier(commands, TextureBarrier{target, ResourceState::Undefined, ResourceState::ShaderRead});
    m_newTargets.clear();
    if (!m_bindless) {
        for (u32 kind = 0; kind < 2; ++kind) {
            for (u32 size = 0; size < kSizes; ++size) grow(commands, kind == 0, size);
        }
    }
    uploadResizes(commands);
    if (m_pending.empty()) return;
    // One staging buffer for everything new.
    u64 total = 0;
    for (const Pending& p : m_pending) {
        for (u32 mip = 0; mip < p.mipLevels; ++mip) {
            total += alignUp(formatRowBytes(p.format, mipExtent(p.width, mip)), kRowAlignment) * blockRows(p.format, mipExtent(p.height, mip));
        }
    }
    BufferDesc stagingDesc;
    stagingDesc.size = total;
    stagingDesc.usage = BufferUsage::CopySource;
    stagingDesc.memory = MemoryType::Upload;
    stagingDesc.debugName = "Texture upload";
    Buffer* staging = createBuffer(m_device, stagingDesc);
    if (!staging) {
        NT_LOG_ERROR("Render", "Out of memory for uploading textures");
        return; // tried again next frame
    }
    u8* mapped = static_cast<u8*>(bufferMappedData(staging));
    u64 offset = 0;
    for (const Pending& p : m_pending) {
        const u8* source = p.data.data();
        for (u32 mip = 0; mip < p.mipLevels; ++mip) {
            const u32 rowBytes = formatRowBytes(p.format, mipExtent(p.width, mip)), rows = blockRows(p.format, mipExtent(p.height, mip));
            for (u32 row = 0; row < rows; ++row) {
                __builtin_memcpy(mapped + offset, source, rowBytes);
                source += rowBytes;
                offset += alignUp(rowBytes, kRowAlignment);
            }
        }
    }
    flushBuffer(m_device, staging);
    offset = 0;
    for (const Pending& p : m_pending) {
        Entry& entry = m_textures[p.id];
        entry.uploaded = true;
        Texture* texture = entry.texture;
        u32 layer = 0;
        if (!m_bindless) {
            texture = m_arrays[entry.srgb ? 0 : 1][entry.gpuIndex >> 16].texture;
            layer = entry.gpuIndex & 0xFFFF;
        }
        const ResourceState before = m_bindless ? ResourceState::Undefined : ResourceState::ShaderRead;
        cmdBarrier(commands, TextureBarrier{texture, before, ResourceState::CopyDest, 0, kAllMips, layer, 1});
        for (u32 mip = 0; mip < p.mipLevels; ++mip) {
            const u32 pitch = static_cast<u32>(alignUp(formatRowBytes(p.format, mipExtent(p.width, mip)), kRowAlignment));
            TextureRegion region;
            region.mip = mip;
            region.baseLayer = layer;
            cmdCopyBufferToTexture(commands, staging, offset, pitch, texture, region);
            offset += static_cast<u64>(pitch) * blockRows(p.format, mipExtent(p.height, mip));
        }
        if (p.mipLevels < textureDesc(texture).mipLevels) {
            cmdGenerateMips(commands, texture, ResourceState::CopyDest);
        } else {
            cmdBarrier(commands, TextureBarrier{texture, ResourceState::CopyDest, ResourceState::ShaderRead, 0, kAllMips, layer, 1});
        }
    }
    destroyBuffer(m_device, staging); // deferred until the GPU is done with it
    m_pending.clear();
}

} // namespace nt::render
