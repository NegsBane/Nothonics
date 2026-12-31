#include "VulkanInternal.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Vulkan.h>

namespace nt::rhi {

using namespace vk;

namespace {

constexpr const char* kValidationLayer = "VK_LAYER_KHRONOS_validation";

VKAPI_ATTR VkBool32 VKAPI_CALL debugMessengerCallback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                                      VkDebugUtilsMessageTypeFlagsEXT type,
                                                      const VkDebugUtilsMessengerCallbackDataEXT* data, void* user) {
    LogLevel level = LogLevel::Debug;
    if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
        level = LogLevel::Error;
    } else if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
        level = LogLevel::Warning;
    }
    // Messages from third-party layers (overlays, recorders) are not ours to fix.
    const bool fromValidation = (type & VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT) != 0;
    if (user && fromValidation && level != LogLevel::Debug) {
        static_cast<Device*>(user)->validationMessages.fetchAdd(1);
    }
    log(level, "Vulkan", "%s", data->pMessage);
    return VK_FALSE;
}

VkDebugUtilsMessengerCreateInfoEXT messengerCreateInfo(Device* device) {
    VkDebugUtilsMessengerCreateInfoEXT info{};
    info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    info.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    info.pfnUserCallback = &debugMessengerCallback;
    info.pUserData = device;
    return info;
}

template <typename T, typename Enumerate>
Array<T> enumerate(Enumerate&& fn) {
    u32 count = 0;
    fn(&count, static_cast<T*>(nullptr));
    Array<T> items;
    items.resize(count);
    fn(&count, items.data());
    items.resize(count);
    return items;
}

bool hasLayer(const char* name) {
    for (const VkLayerProperties& layer :
         enumerate<VkLayerProperties>([](u32* c, VkLayerProperties* p) { vkEnumerateInstanceLayerProperties(c, p); })) {
        if (stringEqual(layer.layerName, name)) return true;
    }
    return false;
}

bool hasInstanceExtension(const char* name) {
    for (const VkExtensionProperties& e : enumerate<VkExtensionProperties>(
             [](u32* c, VkExtensionProperties* p) { vkEnumerateInstanceExtensionProperties(nullptr, c, p); })) {
        if (stringEqual(e.extensionName, name)) return true;
    }
    return false;
}

struct ExtensionList {
    Array<VkExtensionProperties> available;
    bool has(const char* name) const {
        for (const VkExtensionProperties& e : available) {
            if (stringEqual(e.extensionName, name)) return true;
        }
        return false;
    }
};

ExtensionList deviceExtensions(VkPhysicalDevice physicalDevice) {
    ExtensionList list;
    list.available = enumerate<VkExtensionProperties>(
        [&](u32* c, VkExtensionProperties* p) { vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, c, p); });
    return list;
}

Result<void> createInstance(Device& d, const DeviceDesc& desc) {
    u32 loaderVersion = VK_API_VERSION_1_0;
    vkEnumerateInstanceVersion(&loaderVersion);
    if (loaderVersion < VK_API_VERSION_1_3) {
        NT_LOG_ERROR(kLog, "Vulkan loader version %u.%u is below the required 1.3", VK_API_VERSION_MAJOR(loaderVersion),
                     VK_API_VERSION_MINOR(loaderVersion));
        return makeError("Vulkan 1.3 loader required");
    }

    Array<const char*> extensions;
    if (desc.window) {
        for (const char* extension : platform::vulkanInstanceExtensions()) extensions.push(extension);
        if (desc.hdr && hasInstanceExtension(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME)) {
            extensions.push(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);
        }
    }

    Array<const char*> layers;
    bool debugUtils = false;
    bool layerSettings = false;
    if (desc.enableValidation) {
        if (hasLayer(kValidationLayer)) {
            layers.push(kValidationLayer);
            for (const VkExtensionProperties& e : enumerate<VkExtensionProperties>(
                     [](u32* c, VkExtensionProperties* p) { vkEnumerateInstanceExtensionProperties(kValidationLayer, c, p); })) {
                layerSettings = layerSettings || stringEqual(e.extensionName, VK_EXT_LAYER_SETTINGS_EXTENSION_NAME);
            }
            if (layerSettings) extensions.push(VK_EXT_LAYER_SETTINGS_EXTENSION_NAME);
        } else {
            NT_LOG_WARNING(kLog, "Validation requested but %s is not installed", kValidationLayer);
        }
    }
    // Debug utils also name objects and mark regions for GPU captures, so use it whenever present.
    if (hasInstanceExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME)) {
        extensions.push(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        debugUtils = true;
    }

    VkApplicationInfo application{};
    application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    application.pApplicationName = desc.applicationName;
    application.pEngineName = "Nothonics";
    application.engineVersion = VK_MAKE_API_VERSION(0, 0, 1, 0);
    application.apiVersion = VK_API_VERSION_1_3;

    VkDebugUtilsMessengerCreateInfoEXT messengerInfo = messengerCreateInfo(&d);
    const bool messenger = debugUtils && !layers.empty();

    // Synchronization validation (missing barriers) is off by default in the layer.
    const VkBool32 on = VK_TRUE;
    const VkLayerSettingEXT setting{kValidationLayer, "validate_sync", VK_LAYER_SETTING_TYPE_BOOL32_EXT, 1, &on};
    VkLayerSettingsCreateInfoEXT settings{};
    settings.sType = VK_STRUCTURE_TYPE_LAYER_SETTINGS_CREATE_INFO_EXT;
    settings.settingCount = 1;
    settings.pSettings = &setting;
    settings.pNext = messenger ? &messengerInfo : nullptr; // also reports instance creation problems

    VkInstanceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    info.pNext = layerSettings ? static_cast<const void*>(&settings) : settings.pNext;
    info.pApplicationInfo = &application;
    info.enabledLayerCount = layers.size();
    info.ppEnabledLayerNames = layers.data();
    info.enabledExtensionCount = extensions.size();
    info.ppEnabledExtensionNames = extensions.data();

    if (!vkCheck(vkCreateInstance(&info, nullptr, &d.instance), "vkCreateInstance")) {
        return makeError("Failed to create the Vulkan instance");
    }
    if (!loadInstanceFunctions(d.instance)) {
        return makeError("Failed to load Vulkan instance functions");
    }
    if (messenger && vkCreateDebugUtilsMessengerEXT) {
        vkCheck(vkCreateDebugUtilsMessengerEXT(d.instance, &messengerInfo, nullptr, &d.messenger), "vkCreateDebugUtilsMessengerEXT");
    }
    if (!debugUtils) {
        vkSetDebugUtilsObjectNameEXT = nullptr;
        vkCmdBeginDebugUtilsLabelEXT = nullptr;
        vkCmdEndDebugUtilsLabelEXT = nullptr;
        vkCmdInsertDebugUtilsLabelEXT = nullptr;
    }
    NT_LOG_INFO(kLog, "Vulkan instance created (validation %s)", layers.empty() ? "off" : "on");
    return {};
}

// Every feature structure the engine might enable, chained together.
struct FeatureChain {
    VkPhysicalDeviceFeatures2 core{};
    VkPhysicalDeviceVulkan11Features v11{};
    VkPhysicalDeviceVulkan12Features v12{};
    VkPhysicalDeviceVulkan13Features v13{};
    VkPhysicalDeviceMeshShaderFeaturesEXT mesh{};
    VkPhysicalDeviceAccelerationStructureFeaturesKHR accel{};
    VkPhysicalDeviceRayTracingPipelineFeaturesKHR rtPipeline{};
    VkPhysicalDeviceRayQueryFeaturesKHR rayQuery{};
    VkPhysicalDeviceDynamicRenderingLocalReadFeaturesKHR localRead{};
    VkPhysicalDeviceFaultFeaturesEXT fault{};

    void link(const ExtensionList& extensions) {
        core.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        v11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
        v12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        v13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        mesh.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT;
        accel.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
        rtPipeline.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR;
        rayQuery.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR;
        localRead.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_LOCAL_READ_FEATURES_KHR;
        fault.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FAULT_FEATURES_EXT;
        core.pNext = &v11;
        v11.pNext = &v12;
        v12.pNext = &v13;
        void** tail = &v13.pNext;
        auto append = [&](void* next, void** nextField, bool present) {
            if (!present) return;
            *tail = next;
            tail = nextField;
        };
        append(&mesh, &mesh.pNext, extensions.has(VK_EXT_MESH_SHADER_EXTENSION_NAME));
        const bool rt = extensions.has(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME) &&
                        extensions.has(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
        append(&accel, &accel.pNext, rt);
        append(&rtPipeline, &rtPipeline.pNext, rt && extensions.has(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME));
        append(&rayQuery, &rayQuery.pNext, rt && extensions.has(VK_KHR_RAY_QUERY_EXTENSION_NAME));
        append(&localRead, &localRead.pNext, extensions.has(VK_KHR_DYNAMIC_RENDERING_LOCAL_READ_EXTENSION_NAME));
        append(&fault, &fault.pNext, extensions.has(VK_EXT_DEVICE_FAULT_EXTENSION_NAME));
        *tail = nullptr;
    }
};

bool supportsBindless(const FeatureChain& f) {
    return f.v12.runtimeDescriptorArray && f.v12.descriptorBindingPartiallyBound &&
           f.v12.descriptorBindingSampledImageUpdateAfterBind && f.v12.descriptorBindingStorageImageUpdateAfterBind &&
           f.v12.descriptorBindingStorageBufferUpdateAfterBind && f.v12.descriptorBindingUpdateUnusedWhilePending &&
           f.v12.shaderSampledImageArrayNonUniformIndexing && f.v12.shaderStorageBufferArrayNonUniformIndexing &&
           f.v12.shaderStorageImageArrayNonUniformIndexing && f.core.features.shaderStorageImageWriteWithoutFormat &&
           f.core.features.shaderStorageImageReadWithoutFormat;
}

struct QueueFamilies {
    i32 graphics = -1;
    i32 compute = -1;  // a family without graphics, if any
    i32 transfer = -1; // a family with only transfer, if any
};

QueueFamilies findQueueFamilies(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface) {
    const Array<VkQueueFamilyProperties> families = enumerate<VkQueueFamilyProperties>(
        [&](u32* c, VkQueueFamilyProperties* p) { vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, c, p); });
    QueueFamilies result;
    for (u32 i = 0; i < families.size(); ++i) {
        const VkQueueFlags flags = families[i].queueFlags;
        if ((flags & VK_QUEUE_GRAPHICS_BIT) && (flags & VK_QUEUE_COMPUTE_BIT) && result.graphics < 0) {
            VkBool32 present = VK_TRUE;
            if (surface) vkGetPhysicalDeviceSurfaceSupportKHR(physicalDevice, i, surface, &present);
            if (present) result.graphics = static_cast<i32>(i);
        }
        if ((flags & VK_QUEUE_COMPUTE_BIT) && !(flags & VK_QUEUE_GRAPHICS_BIT) && result.compute < 0) {
            result.compute = static_cast<i32>(i);
        }
        if ((flags & VK_QUEUE_TRANSFER_BIT) && !(flags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) &&
            !(flags & (VK_QUEUE_VIDEO_DECODE_BIT_KHR | VK_QUEUE_VIDEO_ENCODE_BIT_KHR | VK_QUEUE_OPTICAL_FLOW_BIT_NV)) &&
            result.transfer < 0) {
            result.transfer = static_cast<i32>(i);
        }
    }
    return result;
}

Result<void> selectPhysicalDevice(Device& d, const DeviceDesc& desc) {
    const Array<VkPhysicalDevice> candidates =
        enumerate<VkPhysicalDevice>([&](u32* c, VkPhysicalDevice* p) { vkEnumeratePhysicalDevices(d.instance, c, p); });

    i32 bestScore = -1;
    for (VkPhysicalDevice candidate : candidates) {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(candidate, &properties);
        if (properties.apiVersion < VK_API_VERSION_1_3) {
            NT_LOG_INFO(kLog, "Skipping GPU %s: Vulkan %u.%u (1.3 required)", properties.deviceName,
                        VK_API_VERSION_MAJOR(properties.apiVersion), VK_API_VERSION_MINOR(properties.apiVersion));
            continue;
        }
        const ExtensionList extensions = deviceExtensions(candidate);
        if (d.surface && !extensions.has(VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
            NT_LOG_INFO(kLog, "Skipping GPU %s: no swapchain support", properties.deviceName);
            continue;
        }
        FeatureChain features;
        features.link(extensions);
        vkGetPhysicalDeviceFeatures2(candidate, &features.core);
        if (!features.v13.dynamicRendering || !features.v13.synchronization2 || !features.v11.shaderDrawParameters ||
            !features.v12.timelineSemaphore) {
            NT_LOG_INFO(kLog, "Skipping GPU %s: missing dynamic rendering, synchronization2, timeline semaphores or draw parameters",
                        properties.deviceName);
            continue;
        }
        if (findQueueFamilies(candidate, d.surface).graphics < 0) {
            NT_LOG_INFO(kLog, "Skipping GPU %s: no queue can render%s", properties.deviceName, d.surface ? " and present" : "");
            continue;
        }

        i32 score = 1;
        if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            score += desc.preferIntegratedGpu ? 100 : 1000;
        } else if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
            score += desc.preferIntegratedGpu ? 1000 : 100;
        }
        if (supportsBindless(features)) score += 50;
        if (score > bestScore) {
            bestScore = score;
            d.physicalDevice = candidate;
            d.properties = properties;
        }
    }
    if (!d.physicalDevice) {
        return makeError("No GPU supports Vulkan 1.3 with the required features");
    }
    vkGetPhysicalDeviceMemoryProperties(d.physicalDevice, &d.memoryProperties);
    NT_LOG_INFO(kLog, "Using GPU: %s (Vulkan %u.%u.%u)", d.properties.deviceName, VK_API_VERSION_MAJOR(d.properties.apiVersion),
                VK_API_VERSION_MINOR(d.properties.apiVersion), VK_API_VERSION_PATCH(d.properties.apiVersion));
    return {};
}

Result<void> createLogicalDevice(Device& d, const DeviceDesc& desc) {
    const ExtensionList available = deviceExtensions(d.physicalDevice);
    FeatureChain supported;
    supported.link(available);
    vkGetPhysicalDeviceFeatures2(d.physicalDevice, &supported.core);

    Features& f = d.info.features;
    const bool bindless = supportsBindless(supported) && supported.v12.bufferDeviceAddress;
    d.info.tier = bindless ? Tier::Desktop : Tier::Mobile;
    if (static_cast<u32>(desc.maxTier) < static_cast<u32>(d.info.tier)) d.info.tier = desc.maxTier;
    if (d.info.tier == Tier::Web) d.info.tier = Tier::Mobile; // Vulkan's lowest tier
    const bool desktop = d.info.tier == Tier::Desktop;

    // --- Extensions
    Array<const char*> extensions;
    if (d.surface) extensions.push(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    const bool mesh = desktop && available.has(VK_EXT_MESH_SHADER_EXTENSION_NAME) && supported.mesh.meshShader && supported.mesh.taskShader;
    const bool accel = desktop && supported.accel.accelerationStructure && available.has(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME) &&
                       available.has(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
    const bool rtPipeline = accel && supported.rtPipeline.rayTracingPipeline;
    const bool rayQuery = accel && supported.rayQuery.rayQuery;
    const bool localRead = available.has(VK_KHR_DYNAMIC_RENDERING_LOCAL_READ_EXTENSION_NAME) && supported.localRead.dynamicRenderingLocalRead;
    const bool fault = available.has(VK_EXT_DEVICE_FAULT_EXTENSION_NAME) && supported.fault.deviceFault;
    d.memoryBudget = available.has(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    d.checkpoints = available.has(VK_NV_DEVICE_DIAGNOSTIC_CHECKPOINTS_EXTENSION_NAME);
    const bool hdrMetadata = d.surface && desc.hdr && available.has(VK_EXT_HDR_METADATA_EXTENSION_NAME);
    if (mesh) extensions.push(VK_EXT_MESH_SHADER_EXTENSION_NAME);
    if (accel) {
        extensions.push(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
        extensions.push(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
    }
    if (rtPipeline) extensions.push(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);
    if (rayQuery) extensions.push(VK_KHR_RAY_QUERY_EXTENSION_NAME);
    if (localRead) extensions.push(VK_KHR_DYNAMIC_RENDERING_LOCAL_READ_EXTENSION_NAME);
    if (fault) extensions.push(VK_EXT_DEVICE_FAULT_EXTENSION_NAME);
    if (d.memoryBudget) extensions.push(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    if (d.checkpoints) extensions.push(VK_NV_DEVICE_DIAGNOSTIC_CHECKPOINTS_EXTENSION_NAME);
    if (hdrMetadata) extensions.push(VK_EXT_HDR_METADATA_EXTENSION_NAME);

    // --- Features to enable
    FeatureChain enable;
    ExtensionList enabledList;
    for (const char* e : extensions) {
        VkExtensionProperties p{};
        for (u32 i = 0; e[i] && i < VK_MAX_EXTENSION_NAME_SIZE - 1; ++i) p.extensionName[i] = e[i];
        enabledList.available.push(p);
    }
    enable.link(enabledList);
    const VkPhysicalDeviceFeatures& sc = supported.core.features;
    VkPhysicalDeviceFeatures& ec = enable.core.features;
    ec.independentBlend = sc.independentBlend;
    ec.imageCubeArray = sc.imageCubeArray;
    ec.multiDrawIndirect = sc.multiDrawIndirect;
    ec.drawIndirectFirstInstance = sc.drawIndirectFirstInstance;
    ec.depthClamp = sc.depthClamp;
    ec.depthBiasClamp = sc.depthBiasClamp;
    ec.fillModeNonSolid = sc.fillModeNonSolid;
    ec.samplerAnisotropy = sc.samplerAnisotropy;
    ec.textureCompressionBC = sc.textureCompressionBC;
    ec.textureCompressionETC2 = sc.textureCompressionETC2;
    ec.textureCompressionASTC_LDR = sc.textureCompressionASTC_LDR;
    ec.pipelineStatisticsQuery = sc.pipelineStatisticsQuery;
    ec.fragmentStoresAndAtomics = sc.fragmentStoresAndAtomics;
    ec.vertexPipelineStoresAndAtomics = sc.vertexPipelineStoresAndAtomics;
    ec.shaderStorageImageReadWithoutFormat = sc.shaderStorageImageReadWithoutFormat;
    ec.shaderStorageImageWriteWithoutFormat = sc.shaderStorageImageWriteWithoutFormat;
    ec.shaderInt64 = sc.shaderInt64;
    ec.shaderInt16 = sc.shaderInt16;
    ec.shaderImageGatherExtended = sc.shaderImageGatherExtended;
    ec.sampleRateShading = sc.sampleRateShading;
    ec.shaderClipDistance = sc.shaderClipDistance;
    enable.v11.shaderDrawParameters = VK_TRUE;
    enable.v11.storageBuffer16BitAccess = supported.v11.storageBuffer16BitAccess;
    enable.v11.multiview = supported.v11.multiview;
    enable.v12.timelineSemaphore = VK_TRUE;
    enable.v12.drawIndirectCount = supported.v12.drawIndirectCount;
    enable.v12.shaderFloat16 = supported.v12.shaderFloat16;
    enable.v12.shaderInt8 = supported.v12.shaderInt8;
    enable.v12.storageBuffer8BitAccess = supported.v12.storageBuffer8BitAccess;
    enable.v12.scalarBlockLayout = supported.v12.scalarBlockLayout;
    enable.v12.hostQueryReset = supported.v12.hostQueryReset;
    enable.v12.samplerFilterMinmax = supported.v12.samplerFilterMinmax;
    enable.v12.shaderOutputLayer = supported.v12.shaderOutputLayer;
    enable.v12.shaderOutputViewportIndex = supported.v12.shaderOutputViewportIndex;
    enable.v12.vulkanMemoryModel = supported.v12.vulkanMemoryModel;
    enable.v12.vulkanMemoryModelDeviceScope = supported.v12.vulkanMemoryModelDeviceScope;
    enable.v12.uniformBufferStandardLayout = supported.v12.uniformBufferStandardLayout;
    enable.v12.shaderSubgroupExtendedTypes = supported.v12.shaderSubgroupExtendedTypes;
    enable.v12.descriptorIndexing = supported.v12.descriptorIndexing;
    if (desktop) {
        enable.v12.bufferDeviceAddress = VK_TRUE;
        enable.v12.runtimeDescriptorArray = VK_TRUE;
        enable.v12.descriptorBindingPartiallyBound = VK_TRUE;
        enable.v12.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
        enable.v12.descriptorBindingStorageImageUpdateAfterBind = VK_TRUE;
        enable.v12.descriptorBindingStorageBufferUpdateAfterBind = VK_TRUE;
        enable.v12.descriptorBindingUniformBufferUpdateAfterBind = supported.v12.descriptorBindingUniformBufferUpdateAfterBind;
        enable.v12.descriptorBindingUpdateUnusedWhilePending = VK_TRUE;
        enable.v12.descriptorBindingVariableDescriptorCount = supported.v12.descriptorBindingVariableDescriptorCount;
        enable.v12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
        enable.v12.shaderStorageBufferArrayNonUniformIndexing = VK_TRUE;
        enable.v12.shaderStorageImageArrayNonUniformIndexing = VK_TRUE;
        enable.v12.shaderUniformBufferArrayNonUniformIndexing = supported.v12.shaderUniformBufferArrayNonUniformIndexing;
    }
    enable.v13.dynamicRendering = VK_TRUE;
    enable.v13.synchronization2 = VK_TRUE;
    enable.v13.maintenance4 = supported.v13.maintenance4;
    enable.v13.shaderDemoteToHelperInvocation = supported.v13.shaderDemoteToHelperInvocation;
    enable.v13.subgroupSizeControl = supported.v13.subgroupSizeControl;
    enable.v13.computeFullSubgroups = supported.v13.computeFullSubgroups;
    enable.v13.shaderIntegerDotProduct = supported.v13.shaderIntegerDotProduct;
    if (mesh) {
        enable.mesh.meshShader = VK_TRUE;
        enable.mesh.taskShader = VK_TRUE;
    }
    if (accel) enable.accel.accelerationStructure = VK_TRUE;
    if (rtPipeline) enable.rtPipeline.rayTracingPipeline = VK_TRUE;
    if (rayQuery) enable.rayQuery.rayQuery = VK_TRUE;
    if (localRead) enable.localRead.dynamicRenderingLocalRead = VK_TRUE;
    if (fault) enable.fault.deviceFault = VK_TRUE;

    // --- Queues
    const QueueFamilies families = findQueueFamilies(d.physicalDevice, d.surface);
    const u32 familyFor[kQueueCount] = {
        static_cast<u32>(families.graphics),
        static_cast<u32>(families.compute >= 0 ? families.compute : families.graphics),
        static_cast<u32>(families.transfer >= 0 ? families.transfer : families.graphics),
    };
    const f32 priorities[1] = {1.0f};
    VkDeviceQueueCreateInfo queueInfos[kQueueCount]{};
    u32 queueInfoCount = 0;
    for (u32 q = 0; q < kQueueCount; ++q) {
        bool seen = false;
        for (u32 i = 0; i < queueInfoCount; ++i) seen = seen || queueInfos[i].queueFamilyIndex == familyFor[q];
        if (seen) continue;
        VkDeviceQueueCreateInfo& info = queueInfos[queueInfoCount++];
        info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        info.queueFamilyIndex = familyFor[q];
        info.queueCount = 1;
        info.pQueuePriorities = priorities;
        d.uniqueFamilies[d.uniqueFamilyCount++] = familyFor[q];
    }

    VkDeviceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    info.pNext = &enable.core;
    info.queueCreateInfoCount = queueInfoCount;
    info.pQueueCreateInfos = queueInfos;
    info.enabledExtensionCount = extensions.size();
    info.ppEnabledExtensionNames = extensions.data();
    if (!vkCheck(vkCreateDevice(d.physicalDevice, &info, nullptr, &d.device), "vkCreateDevice")) {
        return makeError("Failed to create the Vulkan device");
    }
    if (!loadDeviceFunctions(d.device)) {
        return makeError("Failed to load Vulkan device functions");
    }

    for (u32 q = 0; q < kQueueCount; ++q) {
        Queue& queue = d.queues[q];
        queue.family = familyFor[q];
        vkGetDeviceQueue(d.device, queue.family, 0, &queue.queue);
        // Queues on the same family share one VkQueue, one timeline and one lock.
        u32 owner = q;
        for (u32 p = 0; p < q; ++p) {
            if (d.queues[p].family == queue.family) {
                owner = p;
                break;
            }
        }
        queue.dedicated = owner == q && q != 0;
        if (owner != q) {
            queue.timeline = d.queues[owner].timeline;
            queue.mutex = d.queues[owner].mutex;
            continue;
        }
        VkSemaphoreTypeCreateInfo typeInfo{};
        typeInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
        typeInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
        VkSemaphoreCreateInfo semaphoreInfo{};
        semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        semaphoreInfo.pNext = &typeInfo;
        if (!vkCheck(vkCreateSemaphore(d.device, &semaphoreInfo, nullptr, &queue.timeline), "vkCreateSemaphore")) {
            return makeError("Failed to create a timeline semaphore");
        }
        queue.mutex = &d.queueMutexes[q];
        static const char* const kQueueNames[] = {"Graphics queue timeline", "Compute queue timeline", "Transfer queue timeline"};
        setDebugName(&d, VK_OBJECT_TYPE_SEMAPHORE, reinterpret_cast<u64>(queue.timeline), kQueueNames[q]);
    }

    // --- Capabilities
    VkPhysicalDeviceRayTracingPipelinePropertiesKHR rtProperties{};
    rtProperties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR;
    VkPhysicalDeviceAccelerationStructurePropertiesKHR accelProperties{};
    accelProperties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;
    VkPhysicalDeviceVulkan11Properties v11Properties{};
    v11Properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES;
    VkPhysicalDeviceVulkan12Properties v12Properties{};
    v12Properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES;
    v11Properties.pNext = &v12Properties;
    if (accel) {
        v12Properties.pNext = &accelProperties;
        accelProperties.pNext = rtPipeline ? &rtProperties : nullptr;
    }
    VkPhysicalDeviceProperties2 properties2{};
    properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    properties2.pNext = &v11Properties;
    vkGetPhysicalDeviceProperties2(d.physicalDevice, &properties2);
    if (rtPipeline) {
        d.shaderGroupHandleSize = rtProperties.shaderGroupHandleSize;
        d.shaderGroupHandleAlignment = rtProperties.shaderGroupHandleAlignment;
        d.shaderGroupBaseAlignment = rtProperties.shaderGroupBaseAlignment;
    }
    if (accel) d.scratchAlignment = accelProperties.minAccelerationStructureScratchOffsetAlignment;
    d.nonCoherentAtomSize = d.properties.limits.nonCoherentAtomSize;
    for (u32 i = 0; i < d.memoryProperties.memoryTypeCount; ++i) {
        if (d.memoryProperties.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT) d.lazyMemory = true;
    }

    const VkPhysicalDeviceLimits& limits = d.properties.limits;
    f.bindless = desktop;
    f.bufferDeviceAddress = desktop;
    f.asyncCompute = d.queues[1].dedicated;
    f.transferQueue = d.queues[2].dedicated;
    f.meshShaders = mesh;
    f.rayTracingPipeline = rtPipeline;
    f.rayQuery = rayQuery;
    f.drawIndirectCount = enable.v12.drawIndirectCount;
    f.multiDrawIndirect = ec.multiDrawIndirect;
    f.timestampQueries = limits.timestampComputeAndGraphics;
    f.timestampInsidePasses = limits.timestampComputeAndGraphics;
    f.pipelineStatistics = ec.pipelineStatisticsQuery;
    f.occlusionQueries = true;
    f.localRead = localRead;
    f.transientAttachments = true;
    f.textureCompressionBC = ec.textureCompressionBC;
    f.textureCompressionETC2 = ec.textureCompressionETC2;
    f.textureCompressionASTC = ec.textureCompressionASTC_LDR;
    f.shaderFloat16 = enable.v12.shaderFloat16;
    f.depthClamp = ec.depthClamp;
    f.wireframe = ec.fillModeNonSolid;
    f.anisotropicFiltering = ec.samplerAnisotropy;
    f.deviceFaultReports = fault || d.checkpoints;
    f.pipelineCache = true;

    Limits& l = d.info.limits;
    l.maxTextureSize2D = limits.maxImageDimension2D;
    l.maxTextureSize3D = limits.maxImageDimension3D;
    l.maxTextureLayers = limits.maxImageArrayLayers;
    l.maxPushConstantSize = min(limits.maxPushConstantsSize, 256u);
    l.maxStorageBufferSize = limits.maxStorageBufferRange;
    for (u32 i = 0; i < 3; ++i) l.maxComputeWorkgroupSize[i] = limits.maxComputeWorkGroupSize[i];
    l.maxComputeWorkgroupInvocations = limits.maxComputeWorkGroupInvocations;
    if (desktop) {
        l.maxBindlessTextures = min(v12Properties.maxDescriptorSetUpdateAfterBindSampledImages, 65536u);
        l.maxBindlessSamplers = min(v12Properties.maxDescriptorSetUpdateAfterBindSamplers, 2048u);
        l.maxBindlessBuffers = min(v12Properties.maxDescriptorSetUpdateAfterBindStorageBuffers, 65536u);
    }
    l.minUniformBufferAlignment = static_cast<u32>(limits.minUniformBufferOffsetAlignment);
    l.minStorageBufferAlignment = static_cast<u32>(limits.minStorageBufferOffsetAlignment);
    const VkSampleCountFlags samples = limits.framebufferColorSampleCounts & limits.framebufferDepthSampleCounts;
    l.maxSamples = (samples & VK_SAMPLE_COUNT_8_BIT) ? 8 : (samples & VK_SAMPLE_COUNT_4_BIT) ? 4 : (samples & VK_SAMPLE_COUNT_2_BIT) ? 2 : 1;
    l.subgroupSize = v11Properties.subgroupSize;
    l.maxAnisotropy = limits.maxSamplerAnisotropy;
    l.timestampPeriodNs = limits.timestampPeriod;

    d.info.adapterName = d.properties.deviceName;
    d.info.backend = "Vulkan";
    d.info.vendorId = d.properties.vendorID;
    d.info.deviceId = d.properties.deviceID;
    d.info.apiVersionMajor = VK_API_VERSION_MAJOR(d.properties.apiVersion);
    d.info.apiVersionMinor = VK_API_VERSION_MINOR(d.properties.apiVersion);
    d.info.discreteGpu = d.properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
    static const char* const kTierNames[] = {"web", "mobile", "desktop"};
    NT_LOG_INFO(kLog, "Tier %s: bindless %d, mesh %d, ray tracing %d/%d, async compute %d, transfer queue %d, local read %d",
                kTierNames[static_cast<u32>(d.info.tier)], f.bindless, f.meshShaders, f.rayTracingPipeline, f.rayQuery,
                f.asyncCompute, f.transferQueue, f.localRead);
    return {};
}

// The cache header Vulkan defines; checked before handing old data to the driver.
bool pipelineCacheMatches(const Device& d, const Array<u8>& data) {
    if (data.size() < sizeof(VkPipelineCacheHeaderVersionOne)) return false;
    VkPipelineCacheHeaderVersionOne header;
    __builtin_memcpy(&header, data.data(), sizeof(header));
    if (header.headerVersion != VK_PIPELINE_CACHE_HEADER_VERSION_ONE || header.vendorID != d.properties.vendorID ||
        header.deviceID != d.properties.deviceID) {
        return false;
    }
    return __builtin_memcmp(header.pipelineCacheUUID, d.properties.pipelineCacheUUID, VK_UUID_SIZE) == 0;
}

void createPipelineCache(Device& d) {
    Array<u8> data;
    bool valid = false;
    if (!d.pipelineCachePath.empty() && platform::readFile(d.pipelineCachePath.cStr(), data) == platform::FileError::None) {
        valid = pipelineCacheMatches(d, data);
        if (!valid) NT_LOG_INFO(kLog, "Ignoring pipeline cache %s (other GPU or driver)", d.pipelineCachePath.cStr());
    }
    VkPipelineCacheCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
    info.initialDataSize = valid ? data.size() : 0;
    info.pInitialData = valid ? data.data() : nullptr;
    vkCheck(vkCreatePipelineCache(d.device, &info, nullptr, &d.pipelineCache), "vkCreatePipelineCache");
    if (valid) NT_LOG_INFO(kLog, "Loaded pipeline cache (%u bytes)", data.size());
}

Result<void> createFrames(Device& d) {
    for (FrameData& frame : d.frames) {
        VkSemaphoreCreateInfo semaphoreInfo{};
        semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        if (d.surface && !vkCheck(vkCreateSemaphore(d.device, &semaphoreInfo, nullptr, &frame.imageAcquired), "vkCreateSemaphore")) {
            return makeError("Failed to create frame synchronization objects");
        }
    }
    return {};
}

void collectFaultInfo(Device* d, bool real) {
    DeviceFaultInfo& fault = d->fault;
    if (real && vkGetDeviceFaultInfoEXT) {
        VkDeviceFaultCountsEXT counts{};
        counts.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_COUNTS_EXT;
        if (vkGetDeviceFaultInfoEXT(d->device, &counts, nullptr) == VK_SUCCESS) {
            Array<VkDeviceFaultAddressInfoEXT> addresses;
            Array<VkDeviceFaultVendorInfoEXT> vendor;
            addresses.resize(counts.addressInfoCount);
            vendor.resize(counts.vendorInfoCount);
            VkDeviceFaultInfoEXT info{};
            info.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_INFO_EXT;
            info.pAddressInfos = addresses.data();
            info.pVendorInfos = vendor.data();
            counts.vendorBinarySize = 0;
            if (vkGetDeviceFaultInfoEXT(d->device, &counts, &info) == VK_SUCCESS) {
                fault.description = info.description;
                for (const VkDeviceFaultAddressInfoEXT& a : addresses) {
                    if (!fault.faultAddress) fault.faultAddress = a.reportedAddress;
                    fault.description.appendFormat("\n  address 0x%llx (type %u)", static_cast<unsigned long long>(a.reportedAddress),
                                                   static_cast<u32>(a.addressType));
                }
                for (const VkDeviceFaultVendorInfoEXT& v : vendor) {
                    fault.description.appendFormat("\n  %s (code 0x%llx)", v.description,
                                                   static_cast<unsigned long long>(v.vendorFaultCode));
                }
            }
        }
    }
    if (real && d->checkpoints && vkGetQueueCheckpointData2NV) {
        for (u32 q = 0; q < kQueueCount; ++q) {
            if (q > 0 && !d->queues[q].dedicated) continue;
            u32 count = 0;
            vkGetQueueCheckpointData2NV(d->queues[q].queue, &count, nullptr);
            Array<VkCheckpointData2NV> data;
            data.resize(count);
            for (VkCheckpointData2NV& c : data) {
                c = VkCheckpointData2NV{};
                c.sType = VK_STRUCTURE_TYPE_CHECKPOINT_DATA_2_NV;
            }
            vkGetQueueCheckpointData2NV(d->queues[q].queue, &count, data.data());
            for (const VkCheckpointData2NV& c : data) {
                if (c.pCheckpointMarker) {
                    fault.lastMarkers.appendFormat("%sGPU checkpoint: %s", fault.lastMarkers.empty() ? "" : "\n",
                                                   static_cast<const char*>(c.pCheckpointMarker));
                }
            }
        }
    }
    MutexGuard guard(d->inFlightMutex);
    for (const String& marker : d->inFlightMarkers) {
        fault.lastMarkers.appendFormat("%srecent marker: %s", fault.lastMarkers.empty() ? "" : "\n", marker.cStr());
    }
}

} // namespace

// --- Shared helpers ----------------------------------------------------------------------------

bool vkCheck(Device* device, VkResult result, const char* what) {
    if (result == VK_SUCCESS) return true;
    if (result == VK_ERROR_DEVICE_LOST && device) {
        markDeviceLost(device, what);
        return false;
    }
    NT_LOG_ERROR(kLog, "%s failed: %s", what, resultString(result));
    return false;
}

void markDeviceLost(Device* device, const char* where) {
    if (device->lost) return;
    device->lost = true;
    collectFaultInfo(device, !stringEqual(where, "simulated"));
    NT_LOG_ERROR(kLog, "GPU device lost (%s)%s%s%s%s", where, device->fault.description.empty() ? "" : "\n",
                 device->fault.description.cStr(), device->fault.lastMarkers.empty() ? "" : "\n",
                 device->fault.lastMarkers.cStr());
    if (device->lostCallback) device->lostCallback(device->lostUser, device->fault);
}

void setDebugName(Device* device, VkObjectType type, u64 handle, const char* name) {
    if (!name || !vkSetDebugUtilsObjectNameEXT || !handle) return;
    VkDebugUtilsObjectNameInfoEXT info{};
    info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
    info.objectType = type;
    info.objectHandle = handle;
    info.pObjectName = name;
    vkSetDebugUtilsObjectNameEXT(device->device, &info);
}

void imageBarrier(VkCommandBuffer commandBuffer, VkImage image, VkImageAspectFlags aspect, VkImageLayout oldLayout,
                  VkImageLayout newLayout, VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess, VkPipelineStageFlags2 dstStage,
                  VkAccessFlags2 dstAccess, u32 baseMip, u32 mipCount, u32 baseLayer, u32 layerCount) {
    VkImageMemoryBarrier2 barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    barrier.srcStageMask = srcStage;
    barrier.srcAccessMask = srcAccess;
    barrier.dstStageMask = dstStage;
    barrier.dstAccessMask = dstAccess;
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {aspect, baseMip, mipCount, baseLayer, layerCount};
    VkDependencyInfo dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.imageMemoryBarrierCount = 1;
    dependency.pImageMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(commandBuffer, &dependency);
}

// --- Swapchain ---------------------------------------------------------------------------------

void chooseSurfaceFormat(Device& d) {
    const Array<VkSurfaceFormatKHR> formats = enumerate<VkSurfaceFormatKHR>(
        [&](u32* c, VkSurfaceFormatKHR* p) { vkGetPhysicalDeviceSurfaceFormatsKHR(d.physicalDevice, d.surface, c, p); });
    d.surfaceFormat = formats.empty() ? VkSurfaceFormatKHR{VK_FORMAT_B8G8R8A8_SRGB, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR} : formats[0];
    d.info.features.hdrOutput = false;
    struct Candidate {
        VkFormat format;
        VkColorSpaceKHR space;
        ColorSpace colorSpace;
    };
    const Candidate hdr[] = {
        {VK_FORMAT_A2B10G10R10_UNORM_PACK32, VK_COLOR_SPACE_HDR10_ST2084_EXT, ColorSpace::Hdr10St2084},
        {VK_FORMAT_A2R10G10B10_UNORM_PACK32, VK_COLOR_SPACE_HDR10_ST2084_EXT, ColorSpace::Hdr10St2084},
        {VK_FORMAT_R16G16B16A16_SFLOAT, VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT, ColorSpace::ExtendedSrgbLinear},
    };
    const Candidate sdr[] = {
        {VK_FORMAT_B8G8R8A8_SRGB, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR, ColorSpace::SrgbNonLinear},
        {VK_FORMAT_R8G8B8A8_SRGB, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR, ColorSpace::SrgbNonLinear},
    };
    for (const Candidate& c : hdr) {
        for (const VkSurfaceFormatKHR& f : formats) {
            if (f.format == c.format && f.colorSpace == c.space) d.info.features.hdrOutput = true;
        }
    }
    auto pick = [&](Span<const Candidate> list) {
        for (const Candidate& c : list) {
            for (const VkSurfaceFormatKHR& f : formats) {
                if (f.format == c.format && f.colorSpace == c.space) {
                    d.surfaceFormat = f;
                    d.colorSpace = c.colorSpace;
                    return true;
                }
            }
        }
        return false;
    };
    if (!(d.wantHdr && pick(hdr))) {
        d.colorSpace = ColorSpace::SrgbNonLinear;
        pick(sdr);
    }
    d.swapFormat = fromVkFormat(d.surfaceFormat.format);
}

void choosePresentMode(Device& d) {
    d.presentMode = VK_PRESENT_MODE_FIFO_KHR; // always available; vsync
    if (d.vsync) return;
    const Array<VkPresentModeKHR> modes = enumerate<VkPresentModeKHR>(
        [&](u32* c, VkPresentModeKHR* p) { vkGetPhysicalDeviceSurfacePresentModesKHR(d.physicalDevice, d.surface, c, p); });
    const VkPresentModeKHR preferredModes[] = {VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR};
    for (const VkPresentModeKHR preferred : preferredModes) {
        for (const VkPresentModeKHR mode : modes) {
            if (mode == preferred) {
                d.presentMode = mode;
                return;
            }
        }
    }
}

void destroySwapchainImages(Device& d) {
    for (u32 i = 0; i < d.imageCount; ++i) {
        vkDestroyImageView(d.device, d.swapViews[i].view, nullptr);
        vkDestroySemaphore(d.device, d.renderFinished[i], nullptr);
        d.swapViews[i].view = VK_NULL_HANDLE;
        d.renderFinished[i] = VK_NULL_HANDLE;
    }
    d.imageCount = 0;
}

void destroySwapchain(Device& d) {
    destroySwapchainImages(d);
    if (d.swapchain) {
        vkDestroySwapchainKHR(d.device, d.swapchain, nullptr);
        d.swapchain = VK_NULL_HANDLE;
    }
}

// (Re)creates the swapchain for the current window size. Leaves extent at zero when the window has no area.
bool createSwapchain(Device& d) {
    const platform::Extent2D windowSize = platform::windowFramebufferSize(d.window);
    d.windowSizeAtCreation = windowSize;
    VkSurfaceCapabilitiesKHR capabilities;
    if (!vkCheck(&d, vkGetPhysicalDeviceSurfaceCapabilitiesKHR(d.physicalDevice, d.surface, &capabilities),
                 "vkGetPhysicalDeviceSurfaceCapabilitiesKHR")) {
        return false;
    }
    VkExtent2D extent = capabilities.currentExtent;
    if (extent.width == kMaxU32) {
        extent.width = clamp(windowSize.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        extent.height = clamp(windowSize.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }
    destroySwapchainImages(d);
    if (extent.width == 0 || extent.height == 0) {
        if (d.swapchain) {
            vkDestroySwapchainKHR(d.device, d.swapchain, nullptr);
            d.swapchain = VK_NULL_HANDLE;
        }
        d.extent = extent;
        d.swapchainDirty = false;
        return true;
    }

    u32 imageCount = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0 && imageCount > capabilities.maxImageCount) imageCount = capabilities.maxImageCount;
    imageCount = min(imageCount, kMaxSwapchainImages);

    VkCompositeAlphaFlagBitsKHR compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if (!(capabilities.supportedCompositeAlpha & compositeAlpha)) {
        compositeAlpha = static_cast<VkCompositeAlphaFlagBitsKHR>(
            capabilities.supportedCompositeAlpha & static_cast<u32>(-static_cast<i32>(capabilities.supportedCompositeAlpha)));
    }
    VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    usage |= capabilities.supportedUsageFlags & (VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);

    VkSwapchainKHR oldSwapchain = d.swapchain;
    VkSwapchainCreateInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    info.surface = d.surface;
    info.minImageCount = imageCount;
    info.imageFormat = d.surfaceFormat.format;
    info.imageColorSpace = d.surfaceFormat.colorSpace;
    info.imageExtent = extent;
    info.imageArrayLayers = 1;
    info.imageUsage = usage;
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.preTransform = capabilities.currentTransform;
    info.compositeAlpha = compositeAlpha;
    info.presentMode = d.presentMode;
    info.clipped = VK_TRUE;
    info.oldSwapchain = oldSwapchain;
    const bool created = vkCheck(&d, vkCreateSwapchainKHR(d.device, &info, nullptr, &d.swapchain), "vkCreateSwapchainKHR");
    if (oldSwapchain) vkDestroySwapchainKHR(d.device, oldSwapchain, nullptr);
    if (!created) {
        d.swapchain = VK_NULL_HANDLE;
        return false;
    }

    u32 count = 0;
    vkGetSwapchainImagesKHR(d.device, d.swapchain, &count, nullptr);
    if (count > kMaxSwapchainImages) {
        NT_LOG_ERROR(kLog, "Swapchain has %u images; at most %u are supported", count, kMaxSwapchainImages);
        return false;
    }
    VkImage images[kMaxSwapchainImages];
    vkGetSwapchainImagesKHR(d.device, d.swapchain, &count, images);
    d.imageCount = count;
    for (u32 i = 0; i < count; ++i) {
        Texture& texture = d.swapTextures[i];
        texture = Texture{};
        texture.image = images[i];
        texture.swapchain = true;
        texture.desc.format = d.swapFormat;
        texture.desc.width = extent.width;
        texture.desc.height = extent.height;
        texture.desc.usage = TextureUsage::ColorAttachment | TextureUsage::CopyDest | TextureUsage::CopySource;
        texture.desc.debugName = "Swapchain";
        TextureView& view = d.swapViews[i];
        view = TextureView{};
        view.texture = &texture;
        view.desc.format = d.swapFormat;
        view.desc.mipCount = 1;
        view.desc.layerCount = 1;
        texture.view = &view;

        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = images[i];
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = d.surfaceFormat.format;
        viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VkSemaphoreCreateInfo semaphoreInfo{};
        semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        if (!vkCheck(&d, vkCreateImageView(d.device, &viewInfo, nullptr, &view.view), "vkCreateImageView") ||
            !vkCheck(&d, vkCreateSemaphore(d.device, &semaphoreInfo, nullptr, &d.renderFinished[i]), "vkCreateSemaphore")) {
            return false;
        }
    }

    if (d.colorSpace != ColorSpace::SrgbNonLinear && vkSetHdrMetadataEXT) {
        // Rec.2020 primaries, D65 white, a typical 1000-nit mastering display.
        VkHdrMetadataEXT metadata{};
        metadata.sType = VK_STRUCTURE_TYPE_HDR_METADATA_EXT;
        metadata.displayPrimaryRed = {0.708f, 0.292f};
        metadata.displayPrimaryGreen = {0.170f, 0.797f};
        metadata.displayPrimaryBlue = {0.131f, 0.046f};
        metadata.whitePoint = {0.3127f, 0.3290f};
        metadata.maxLuminance = 1000.0f;
        metadata.minLuminance = 0.001f;
        metadata.maxContentLightLevel = 1000.0f;
        metadata.maxFrameAverageLightLevel = 400.0f;
        vkSetHdrMetadataEXT(d.device, 1, &d.swapchain, &metadata);
    }

    d.extent = extent;
    d.swapchainDirty = false;
    NT_LOG_DEBUG(kLog, "Swapchain %ux%u, %u images", extent.width, extent.height, count);
    return true;
}

// --- Device ------------------------------------------------------------------------------------

Result<Device*> createDevice(const DeviceDesc& desc) {
    Device* device = newObject<Device>(heapAllocator());
    device->window = desc.window;
    device->vsync = desc.vsync;
    device->wantHdr = desc.hdr;
    if (desc.pipelineCachePath) device->pipelineCachePath = desc.pipelineCachePath;

    auto fail = [device](Error error) -> Result<Device*> {
        destroyDevice(device);
        return error;
    };

    if (!platform::openLibrary(device->loader, platform::vulkanLoaderLibraryName())) {
        NT_LOG_ERROR(kLog, "Could not open %s; is a Vulkan driver installed?", platform::vulkanLoaderLibraryName());
        return fail(makeError("Vulkan loader not found"));
    }
    if (!loadGlobalFunctions(platform::librarySymbol(device->loader, "vkGetInstanceProcAddr"))) {
        return fail(makeError("Vulkan loader is missing required functions"));
    }
    if (Result<void> r = createInstance(*device, desc); !r) return fail(r.error());
    if (desc.window) {
        void* getInstanceProcAddr = reinterpret_cast<void*>(reinterpret_cast<uptr>(vkGetInstanceProcAddr));
        if (!platform::createVulkanSurface(desc.window, device->instance, getInstanceProcAddr, &device->surface)) {
            return fail(makeError("Failed to create the window surface"));
        }
    }
    if (Result<void> r = selectPhysicalDevice(*device, desc); !r) return fail(r.error());
    if (Result<void> r = createLogicalDevice(*device, desc); !r) return fail(r.error());
    if (!device->allocator.initialize(device)) return fail(makeError("Failed to initialize the GPU memory allocator"));
    device->uploadQueue = device->info.features.transferQueue ? QueueType::Transfer : QueueType::Graphics;
    createPipelineCache(*device);
    if (Result<void> r = createFrames(*device); !r) return fail(r.error());
    if (device->info.features.bindless && !createBindlessHeap(device)) return fail(makeError("Failed to create the bindless heap"));

    if (device->surface) {
        chooseSurfaceFormat(*device);
        choosePresentMode(*device);
        if (!createSwapchain(*device)) return fail(makeError("Failed to create the swapchain"));
    }
    return device;
}

void destroyDevice(Device* device) {
    if (!device) return;
    if (device->device) {
        vkDeviceWaitIdle(device->device);
        device->uploads.list = device->updates.list = device->background.batch.list = nullptr; // their pools go with the frames
        for (FrameData& frame : device->frames) {
            destroyFrameResources(device, frame);
            if (frame.imageAcquired) vkDestroySemaphore(device->device, frame.imageAcquired, nullptr);
        }
        processDeletions(device, true);
        destroyShaderSources(device);
        destroyBindlessHeap(device);
        for (VkDescriptorPool pool : device->descriptorPools) vkDestroyDescriptorPool(device->device, pool, nullptr);
        destroySwapchain(*device);
        if (device->pipelineCache) vkDestroyPipelineCache(device->device, device->pipelineCache, nullptr);
        device->allocator.shutdown();
        for (u32 q = 0; q < kQueueCount; ++q) {
            Queue& queue = device->queues[q];
            if (queue.timeline && (q == 0 || queue.dedicated)) vkDestroySemaphore(device->device, queue.timeline, nullptr);
        }
        vkDestroyDevice(device->device, nullptr);
    }
    if (device->instance) {
        if (device->surface) vkDestroySurfaceKHR(device->instance, device->surface, nullptr);
        if (device->messenger && vkDestroyDebugUtilsMessengerEXT) {
            vkDestroyDebugUtilsMessengerEXT(device->instance, device->messenger, nullptr);
        }
        vkDestroyInstance(device->instance, nullptr);
    }
    platform::closeLibrary(device->loader);
    deleteObject(heapAllocator(), device);
}

const DeviceInfo& deviceInfo(const Device* device) { return device->info; }

void waitIdle(Device* device) {
    if (!device->frameActive) flushUploads(device);
    if (!device->lost) {
        vkCheck(device, vkDeviceWaitIdle(device->device), "vkDeviceWaitIdle");
    }
    // Everything finished: frame resources can be recycled (unless a frame is being recorded).
    if (!device->frameActive) {
        for (FrameData& frame : device->frames) resetFrameResources(device, frame);
    }
    bool open = device->frameActive;
    for (const auto& lists : device->openLists) open = open || lists.load() > 0;
    processDeletions(device, device->lost || !open);
}

u32 frameIndex(const Device* device) { return device->frameIndex; }
u64 frameNumber(const Device* device) { return device->frameNumber; }

Texture* swapchainTexture(Device* device) {
    return device->imageAcquired ? &device->swapTextures[device->imageIndex] : nullptr;
}
TextureView* swapchainView(Device* device) { return device->imageAcquired ? &device->swapViews[device->imageIndex] : nullptr; }
Format swapchainFormat(const Device* device) { return device->swapFormat; }
ColorSpace swapchainColorSpace(const Device* device) { return device->colorSpace; }
platform::Extent2D swapchainExtent(const Device* device) { return {device->extent.width, device->extent.height}; }

bool vsync(const Device* device) { return device->vsync; }
void setVsync(Device* device, bool vsync) {
    if (device->vsync == vsync || !device->surface) return;
    device->vsync = vsync;
    choosePresentMode(*device);
    device->swapchainDirty = true;
}

CommandList* beginFrame(Device* device) {
    NT_ASSERT(!device->frameActive, "beginFrame called twice without endFrame");
    if (device->lost) return nullptr;

    if (device->surface) {
        const platform::Extent2D windowSize = platform::windowFramebufferSize(device->window);
        if (windowSize.width == 0 || windowSize.height == 0) {
            device->extent = {};
            device->swapchainDirty = true; // for the size it comes back with
            return nullptr;
        }
        if (device->swapchainDirty || device->swapchain == VK_NULL_HANDLE || windowSize.width != device->windowSizeAtCreation.width ||
            windowSize.height != device->windowSizeAtCreation.height) {
            vkDeviceWaitIdle(device->device);
            if (!createSwapchain(*device) || device->swapchain == VK_NULL_HANDLE) return nullptr;
        }
    }

    // Uploads recorded since the last frame go first (they use this slot's staging memory).
    flushUploads(device);
    FrameData& frame = device->frames[device->frameIndex];
    // Wait for the work this frame slot submitted last time.
    for (u32 q = 0; q < kQueueCount; ++q) {
        if (frame.retireValues[q]) waitForValue(device, static_cast<QueueType>(q), frame.retireValues[q]);
    }
    if (device->lost) return nullptr;
    resetFrameResources(device, frame);
    processDeletions(device, false);

    device->imageAcquired = false;
    if (device->surface) {
        const VkResult acquired = vkAcquireNextImageKHR(device->device, device->swapchain, kMaxU64, frame.imageAcquired,
                                                        VK_NULL_HANDLE, &device->imageIndex);
        if (acquired == VK_ERROR_OUT_OF_DATE_KHR) {
            device->swapchainDirty = true;
            return nullptr;
        }
        if (acquired == VK_SUBOPTIMAL_KHR) {
            device->swapchainDirty = true; // still presentable; recreate next frame
        } else if (!vkCheck(device, acquired, "vkAcquireNextImageKHR")) {
            return nullptr;
        }
        device->imageAcquired = true;
    }

    CommandList* list = acquireCommandList(device, QueueType::Graphics, "Frame");
    frame.frameList = list;
    if (device->imageAcquired) {
        imageBarrier(list->commandBuffer, device->swapTextures[device->imageIndex].image, VK_IMAGE_ASPECT_COLOR_BIT,
                     VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 0,
                     VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                     VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT);
    }
    device->frameActive = true;
    ++device->frameNumber;
    return list;
}

void endFrame(Device* device) {
    NT_ASSERT(device->frameActive, "endFrame without a successful beginFrame");
    FrameData& frame = device->frames[device->frameIndex];
    CommandList* list = frame.frameList;
    if (device->imageAcquired) {
        imageBarrier(list->commandBuffer, device->swapTextures[device->imageIndex].image, VK_IMAGE_ASPECT_COLOR_BIT,
                     VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                     VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_NONE, 0);
    }
    u64 signaled = 0;
    submitLists(device, QueueType::Graphics, Span<CommandList* const>(&list, 1), Span<const QueueWait>(device->frameWaits, device->frameWaitCount),
                device->imageAcquired ? frame.imageAcquired : VK_NULL_HANDLE,
                device->imageAcquired ? device->renderFinished[device->imageIndex] : VK_NULL_HANDLE, signaled);
    device->frameWaitCount = 0;
    frame.frameList = nullptr;

    if (device->imageAcquired && !device->lost) {
        VkPresentInfoKHR present{};
        present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &device->renderFinished[device->imageIndex];
        present.swapchainCount = 1;
        present.pSwapchains = &device->swapchain;
        present.pImageIndices = &device->imageIndex;
        VkResult presented;
        {
            MutexGuard guard(*device->queue(QueueType::Graphics).mutex);
            presented = vkQueuePresentKHR(device->queue(QueueType::Graphics).queue, &present);
        }
        if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR) {
            device->swapchainDirty = true;
        } else {
            vkCheck(device, presented, "vkQueuePresentKHR");
        }
    }
    device->imageAcquired = false;
    device->frameActive = false;
    device->frameIndex = (device->frameIndex + 1) % kMaxFramesInFlight;
}

void addFrameWait(Device* device, const QueueWait& wait) {
    NT_ASSERT(device->frameWaitCount < NT_ARRAY_COUNT(device->frameWaits), "Too many frame waits");
    device->frameWaits[device->frameWaitCount++] = wait;
}

u64 lastSubmittedValue(const Device* device, QueueType queue) { return device->queues[static_cast<u32>(queue)].submitted; }

u64 completedValue(Device* device, QueueType queue) {
    if (device->lost) return kMaxU64;
    u64 value = 0;
    vkCheck(device, vkGetSemaphoreCounterValue(device->device, device->queue(queue).timeline, &value), "vkGetSemaphoreCounterValue");
    return device->lost ? kMaxU64 : value;
}

void waitForValue(Device* device, QueueType queue, u64 value) {
    if (device->lost || value == 0) return;
    VkSemaphoreWaitInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
    info.semaphoreCount = 1;
    info.pSemaphores = &device->queue(queue).timeline;
    info.pValues = &value;
    // A GPU hang shows up as a wait that never ends; give up after 10 seconds.
    const VkResult result = vkWaitSemaphores(device->device, &info, 10'000'000'000ull);
    if (result == VK_TIMEOUT) {
        markDeviceLost(device, "timeline wait timed out (GPU hang)");
        return;
    }
    vkCheck(device, result, "vkWaitSemaphores");
}

MemoryStats memoryStats(Device* device) {
    MemoryStats stats;
    device->allocator.stats(stats);
    if (device->memoryBudget) {
        VkPhysicalDeviceMemoryBudgetPropertiesEXT budget{};
        budget.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT;
        VkPhysicalDeviceMemoryProperties2 properties{};
        properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2;
        properties.pNext = &budget;
        vkGetPhysicalDeviceMemoryProperties2(device->physicalDevice, &properties);
        for (u32 h = 0; h < properties.memoryProperties.memoryHeapCount; ++h) {
            if (properties.memoryProperties.memoryHeaps[h].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) {
                stats.deviceLocalBudget += budget.heapBudget[h];
                stats.deviceLocalUsage += budget.heapUsage[h];
            }
        }
    }
    return stats;
}

bool savePipelineCache(Device* device) {
    if (device->pipelineCachePath.empty() || !device->pipelineCache) return false;
    usize size = 0;
    if (!vkCheck(device, vkGetPipelineCacheData(device->device, device->pipelineCache, &size, nullptr), "vkGetPipelineCacheData")) {
        return false;
    }
    Array<u8> data;
    data.resize(static_cast<u32>(size));
    if (!vkCheck(device, vkGetPipelineCacheData(device->device, device->pipelineCache, &size, data.data()), "vkGetPipelineCacheData")) {
        return false;
    }
    const bool ok = platform::writeFileAtomic(device->pipelineCachePath.cStr(), data.data(), size) == platform::FileError::None;
    if (ok) NT_LOG_INFO(kLog, "Saved pipeline cache (%llu bytes)", static_cast<unsigned long long>(size));
    return ok;
}

bool isDeviceLost(const Device* device) { return device->lost; }
const DeviceFaultInfo& deviceFaultInfo(const Device* device) { return device->fault; }
void setDeviceLostCallback(Device* device, DeviceLostCallback callback, void* user) {
    device->lostCallback = callback;
    device->lostUser = user;
}
void debugSimulateDeviceLost(Device* device) { markDeviceLost(device, "simulated"); }
u32 debugValidationMessageCount(const Device* device) { return device->validationMessages.load(); }

} // namespace nt::rhi
