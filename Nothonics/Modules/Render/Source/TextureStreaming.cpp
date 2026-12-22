#include <Nothonics/Asset/Loaders.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/TexturePool.h>

namespace nt::render {

using namespace rhi;

namespace {

constexpr u32 kMaxLoads = 16;                     // levels being read at the same time
constexpr u64 kMaxBytesPerFrame = 32ull << 20; // sent to the GPU
constexpr f32 kNobody = 1e9f;

} // namespace

u64 TexturePool::levelBytes(const Stream& s, u32 firstMip) const {
    u64 bytes = 0;
    for (u32 mip = firstMip; mip < s.mips; ++mip) bytes += formatRegionBytes(s.format, mipExtent(s.width, mip), mipExtent(s.height, mip));
    return bytes;
}

void TexturePool::addStream(TextureId id, const asset::Texture& texture, Format format) {
    Stream s;
    s.id = id;
    s.path = texture.levelPath;
    s.format = format;
    s.width = texture.fullWidth;
    s.height = texture.fullHeight;
    s.tail = s.resident = s.target = texture.streamedMips;
    s.mips = texture.mips + texture.streamedMips;
    s.wanted = s.next = kNobody;
    s.levels.resize(s.tail);
    m_textures[id].stream = m_streams.size();
    m_streamedBytes += levelBytes(s, s.resident);
    m_streams.push(static_cast<Stream&&>(s));
}

void TexturePool::removeStream(TextureId id) {
    const u32 index = m_textures[id].stream;
    if (index == kNoStream) return;
    m_streamedBytes -= levelBytes(m_streams[index], m_streams[index].resident);
    if (m_streams[index].arriving) destroyTexture(m_device, m_streams[index].arriving);
    m_streams.removeAtSwap(index);
    if (index < m_streams.size()) m_textures[m_streams[index].id].stream = index;
    for (u32 i = 0; i < m_resizes.size();) {
        if (m_resizes[i].id == id) {
            destroyTexture(m_device, m_resizes[i].old);
            m_resizes.removeAt(i);
        } else {
            ++i;
        }
    }
}

void TexturePool::want(TextureId id, f32 mip) {
    if (!alive(id) || m_textures[id].stream == kNoStream) return;
    Stream& s = m_streams[m_textures[id].stream];
    s.next = min(s.next, mip);
}

u32 TexturePool::residentMip(TextureId id) const {
    return alive(id) && m_textures[id].stream != kNoStream ? m_streams[m_textures[id].stream].resident : 0;
}

u32 TexturePool::streamingLoads() const {
    u32 loads = 0;
    for (const Stream& s : m_streams) {
        for (const asset::AssetHandle<asset::Blob>& level : s.levels) loads += level ? 1 : 0;
        loads += s.arriving ? 1 : 0;
    }
    return loads;
}

// Decides which levels to have, after every use of the textures was looked at.
void TexturePool::chooseLevels() {
    const auto levelFor = [](const Stream& s, u32 bias) { return s.wanted >= kNobody ? s.tail : min(static_cast<u32>(max(s.wanted, 0.0f)) + bias, s.tail); };
    for (Stream& s : m_streams) {
        s.wanted = s.next;
        s.next = kNobody;
    }
    // Too much for the budget: everything gets as many levels less as it takes.
    u32 bias = 0;
    for (; bias < 16; ++bias) {
        u64 total = 0;
        for (const Stream& s : m_streams) total += levelBytes(s, levelFor(s, bias));
        if (total <= m_budget) break;
    }
    m_bias = bias;
    // Finer levels than needed stay while there is room: the camera may come back.
    u64 kept = 0;
    for (Stream& s : m_streams) {
        s.target = levelFor(s, bias);
        kept += levelBytes(s, min(s.target, s.resident));
    }
    if (kept <= m_budget) {
        for (Stream& s : m_streams) s.target = min(s.target, s.resident);
    }
}

// Null when out of memory: tried again.
Texture* TexturePool::createResized(const Stream& s, u32 first) {
    TextureDesc desc = textureDesc(m_textures[s.id].texture);
    desc.width = mipExtent(s.width, first);
    desc.height = mipExtent(s.height, first);
    desc.mipLevels = s.mips - first;
    return createTexture(m_device, desc);
}

// Puts a texture with the levels from `first` on in the place of the old one, whose levels follow in upload().
bool TexturePool::replaceStreamed(Stream& s, Texture* texture, u32 first) {
    const u32 index = texture ? bindlessTextureIndex(textureView(texture)) : kInvalidBindlessIndex;
    if (index == kInvalidBindlessIndex) {
        if (texture) destroyTexture(m_device, texture);
        return false;
    }
    Entry& entry = m_textures[s.id];
    m_resizes.push(Resize{s.id, entry.texture, s.resident, first});
    const u64 before = levelBytes(s, s.resident), after = levelBytes(s, first);
    m_streamedBytes = m_streamedBytes - before + after;
    m_gpuBytes = m_gpuBytes - before + after;
    entry.bytes = entry.bytes - before + after;
    entry.texture = texture;
    entry.gpuIndex = index;
    s.resident = first;
    return true;
}

bool TexturePool::stream(bool everyUseSeen) {
    if (m_streams.empty()) return false;
    if (everyUseSeen) chooseLevels();
    bool changed = false;
    u32 loads = streamingLoads();
    u64 bytes = 0;
    // First what has arrived, and what gets smaller to make room.
    for (Stream& s : m_streams) {
        if (s.arriving && isUploadComplete(m_device, s.ticket)) {
            changed = replaceStreamed(s, s.arriving, s.arrivingFirst) || changed;
            s.arriving = nullptr;
        } else if (!s.arriving && s.target > s.resident && m_textures[s.id].uploaded) {
            changed = replaceStreamed(s, createResized(s, s.target), s.target) || changed;
        }
    }
    for (Stream& s : m_streams) {
        // Levels nobody waits for any more.
        for (u32 mip = 0; mip < s.levels.size(); ++mip) {
            if ((mip < s.target || mip >= s.resident) && s.levels[mip]) s.levels[mip].reset();
        }
        if (s.arriving || s.target >= s.resident || s.failed || !m_textures[s.id].uploaded || !m_assets) continue;
        // The coarser first: each is an improvement.
        for (u32 mip = s.resident; mip-- > s.target && loads < kMaxLoads;) {
            if (s.levels[mip]) continue;
            s.levels[mip] = m_assets->load<asset::Blob>(String::format("%s.mip%u", s.path.cStr(), mip).view(), asset::LoadPriority::Low);
            ++loads;
        }
        u32 first = s.resident;
        while (first > s.target && s.levels[first - 1].ready()) {
            const u64 size = formatRegionBytes(s.format, mipExtent(s.width, first - 1), mipExtent(s.height, first - 1));
            if (s.levels[first - 1].get()->data.size() != size) {
                NT_LOG_ERROR("Render", "'%s.mip%u' does not belong to its texture", s.path.cStr(), first - 1);
                s.failed = true;
                break;
            }
            if (bytes > 0 && bytes + size > kMaxBytesPerFrame) break;
            bytes += size;
            --first;
        }
        if (first > s.target && s.levels[first - 1].state() == asset::AssetState::Failed) s.failed = true; // logged by the asset manager
        if (first == s.resident) continue;
        s.arriving = createResized(s, first);
        if (!s.arriving) continue;
        s.arrivingFirst = first;
        for (u32 mip = first; mip < s.resident; ++mip) {
            s.ticket = uploadTextureInBackground(m_device, s.arriving, mip - first, 0, 1, s.levels[mip].get()->data.data());
            s.levels[mip].reset();
        }
    }
    return changed;
}

} // namespace nt::render
