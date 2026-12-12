#include <algorithm>
#include <cstdint>
#include <cstring>
#include <format>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <windows.h>

#include <vulkan/vulkan_core.h>
#include <vulkan/vulkan_win32.h>

#include "platform/window.hpp"
#include "platform/windows/composition.hpp"
#include "vulkan/frame_scheduler.hpp"

namespace vk_window_lib
{
namespace
{
// DXGI interprets floating-point swapchains as linear scRGB. Keep the canvas premultiplied through desktop composition.
constexpr DXGI_FORMAT kCompositionFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
constexpr VkFormat kTransferFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
constexpr VkExternalMemoryHandleTypeFlagBits kTextureHandle = VK_EXTERNAL_MEMORY_HANDLE_TYPE_D3D11_TEXTURE_BIT;
constexpr std::uint64_t kVulkanKey = 0;
constexpr std::uint64_t kDirect3DKey = 1;

void CheckComposition(HRESULT result, const char* operation)
{
    if (result == S_OK) return;
    const std::string message = std::format("{} (0x{:08X})", operation, static_cast<std::uint32_t>(result));
    if (result == DXGI_ERROR_DEVICE_REMOVED || result == DXGI_ERROR_DEVICE_RESET || result == DXGI_ERROR_DEVICE_HUNG)
        throw CompositionDeviceLostError(message, result);
    throw SurfaceError(message);
}

struct CloseSharedHandle
{
    void operator()(HANDLE handle) const noexcept
    {
        CloseHandle(handle);
    }
};

bool HasCompositionExtensions(VkPhysicalDevice physical, std::span<const VkExtensionProperties> available)
{
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physical, &properties);
    return properties.apiVersion >= VK_API_VERSION_1_1 && HasVulkanExtension(available, VK_KHR_EXTERNAL_MEMORY_WIN32_EXTENSION_NAME) &&
           HasVulkanExtension(available, VK_KHR_WIN32_KEYED_MUTEX_EXTENSION_NAME);
}

bool SupportsCompositionInterop(VkPhysicalDevice physical)
{
    const std::vector<VkExtensionProperties> available = GetDeviceExtensions(physical);
    return HasVulkanExtension(available, VK_KHR_SWAPCHAIN_EXTENSION_NAME) && HasCompositionExtensions(physical, available);
}

bool CanImportTransferImage(VkPhysicalDevice physical)
{
    VkFormatProperties format{};
    vkGetPhysicalDeviceFormatProperties(physical, kTransferFormat, &format);

    if (!(format.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT)) return false;

    VkPhysicalDeviceExternalImageFormatInfo handle{};
    handle.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO;
    handle.handleType = kTextureHandle;
    VkPhysicalDeviceImageFormatInfo2 query{};
    query.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2;
    query.pNext = &handle;
    query.format = kTransferFormat;
    query.type = VK_IMAGE_TYPE_2D;
    query.tiling = VK_IMAGE_TILING_OPTIMAL;
    query.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    VkExternalImageFormatProperties external{};
    external.sType = VK_STRUCTURE_TYPE_EXTERNAL_IMAGE_FORMAT_PROPERTIES;
    VkImageFormatProperties2 properties{};
    properties.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2;
    properties.pNext = &external;
    const VkResult result = vkGetPhysicalDeviceImageFormatProperties2(physical, &query, &properties);

    if (result == VK_ERROR_FORMAT_NOT_SUPPORTED) return false;

    Check(result, "Cannot query Direct3D texture import support");
    return (external.externalMemoryProperties.externalMemoryFeatures & VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT) != 0;
}

Microsoft::WRL::ComPtr<IDXGIAdapter1> FindAdapter(IDXGIFactory2& factory, VkPhysicalDevice physical)
{
    VkPhysicalDeviceIDProperties id{};
    id.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES;
    VkPhysicalDeviceProperties2 properties{};
    properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    properties.pNext = &id;
    vkGetPhysicalDeviceProperties2(physical, &properties);

    if (!id.deviceLUIDValid) return {};

    static_assert(sizeof(LUID) == VK_LUID_SIZE);
    for (UINT index = 0;; ++index)
    {
        Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
        const HRESULT result = factory.EnumAdapters1(index, adapter.GetAddressOf());

        if (result == DXGI_ERROR_NOT_FOUND) return {};

        CheckComposition(result, "Cannot enumerate DXGI adapters");
        DXGI_ADAPTER_DESC1 description{};
        CheckComposition(adapter->GetDesc1(&description), "Cannot identify the DXGI adapter");

        if (std::memcmp(id.deviceLUID, &description.AdapterLuid, sizeof(LUID)) == 0) return adapter;
    }
}

std::optional<std::uint32_t> GraphicsQueueFamily(VkPhysicalDevice physical)
{
    std::uint32_t count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, families.data());
    std::optional<std::uint32_t> graphics;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        if (!(families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;

        // Prefer a family that later opaque windows can also use for native Vulkan presentation.
        if (vkGetPhysicalDeviceWin32PresentationSupportKHR(physical, i)) return i;

        if (!graphics) graphics = i;
    }
    return graphics;
}

void ImportTransferImage(VkPhysicalDevice physical, VkDevice logical, ID3D11Texture2D& texture, VkExtent2D extent, MemoryOwner& memory,
                         ImageOwner& image)
{
    Microsoft::WRL::ComPtr<IDXGIResource1> resource;
    CheckComposition(texture.QueryInterface(IID_PPV_ARGS(resource.GetAddressOf())), "Cannot share the composition texture");
    HANDLE raw_handle = nullptr;
    CheckComposition(resource->CreateSharedHandle(nullptr, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE, nullptr, &raw_handle),
                     "Cannot create the composition texture handle");
    std::unique_ptr<void, CloseSharedHandle> handle(raw_handle);

    VkExternalMemoryImageCreateInfo external{};
    external.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO;
    external.handleTypes = kTextureHandle;
    VkImageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.pNext = &external;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = kTransferFormat;
    info.extent = {extent.width, extent.height, 1};
    info.mipLevels = 1;
    info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    image.SetDeleter({logical});
    Check(vkCreateImage(logical, &info, nullptr, image.Put()), "Cannot create the Vulkan composition image");

    PFN_vkGetMemoryWin32HandlePropertiesKHR get_properties =
        reinterpret_cast<PFN_vkGetMemoryWin32HandlePropertiesKHR>(vkGetDeviceProcAddr(logical, "vkGetMemoryWin32HandlePropertiesKHR"));

    if (!get_properties) throw SurfaceError("The Vulkan device cannot import Win32 texture handles");

    VkMemoryWin32HandlePropertiesKHR properties{};
    properties.sType = VK_STRUCTURE_TYPE_MEMORY_WIN32_HANDLE_PROPERTIES_KHR;
    Check(get_properties(logical, kTextureHandle, handle.get(), &properties), "Cannot query composition texture memory types");
    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(logical, image, &requirements);
    const uint32_t type = FindMemoryType(physical, properties.memoryTypeBits & requirements.memoryTypeBits, 0);

    if (type == kNoMemoryType) throw SurfaceError("The Vulkan and Direct3D composition image memory types are incompatible");

    VkImportMemoryWin32HandleInfoKHR import{};
    import.sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_WIN32_HANDLE_INFO_KHR;
    import.handleType = kTextureHandle;
    import.handle = handle.get();
    VkMemoryDedicatedAllocateInfo dedicated{};
    dedicated.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO;
    dedicated.pNext = &import;
    dedicated.image = image;
    VkMemoryAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocation.pNext = &dedicated;
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = type;
    memory.SetDeleter({logical});
    Check(vkAllocateMemory(logical, &allocation, nullptr, memory.Put()), "Cannot import the Direct3D composition texture");
    Check(vkBindImageMemory(logical, image, memory, 0), "Cannot bind the Direct3D composition texture");
}
}

void AppendNativeDeviceExtensions(VkPhysicalDevice physical, std::span<const VkExtensionProperties> available, std::vector<const char*>& enabled)
{
    // A later transparent window can share the device created for an opaque window.
    if (HasCompositionExtensions(physical, available))
    {
        enabled.push_back(VK_KHR_EXTERNAL_MEMORY_WIN32_EXTENSION_NAME);
        enabled.push_back(VK_KHR_WIN32_KEYED_MUTEX_EXTENSION_NAME);
    }
}

std::unique_ptr<Win32Composition> Win32Composition::TryCreate(DeviceResources& device, GLFWwindow* window, bool vsync)
{
    const HWND hwnd = static_cast<HWND>(GetNativeWindowHandle(window));

    if (!(GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_NOREDIRECTIONBITMAP)) return {};

    Microsoft::WRL::ComPtr<IDXGIFactory2> factory;

    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf())))) return {};

    std::vector<VkPhysicalDevice> candidates;

    if (device.GetPhysicalDevice()) candidates.push_back(device.GetPhysicalDevice());

    else
    {
        std::uint32_t count = 0;
        Check(vkEnumeratePhysicalDevices(device.GetInstance(), &count, nullptr), "Cannot enumerate Vulkan devices for desktop composition");
        candidates.resize(count);
        if (count)
        {
            Check(vkEnumeratePhysicalDevices(device.GetInstance(), &count, candidates.data()), "Cannot get desktop composition devices");
            candidates.resize(count);
        }
    }

    RECT client{};

    if (!GetClientRect(hwnd, &client)) throw SurfaceError("Cannot get the composition window dimensions");

    const VkExtent2D extent{static_cast<std::uint32_t>(std::max(1L, client.right - client.left)),
                            static_cast<std::uint32_t>(std::max(1L, client.bottom - client.top))};
    for (VkPhysicalDevice physical : candidates)
    {
        if (!SupportsCompositionInterop(physical) || !CanImportTransferImage(physical)) continue;

        std::optional<std::uint32_t> family = device.GetSharedQueueFamily();

        if (!device.GetDevice()) family = GraphicsQueueFamily(physical);

        if (!family) continue;

        Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter = FindAdapter(*factory.Get(), physical);

        if (!adapter) continue;

        // A candidate device outlives its imported image and becomes the shared device only after a successful import.
        DeviceOwner candidate;
        std::unique_ptr<Win32Composition> presenter = std::make_unique<Win32Composition>();
        presenter->factory_ = factory;
        presenter->vsync_ = vsync;
        if (FAILED(D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
                                     presenter->d3d_.GetAddressOf(), nullptr, presenter->context_.GetAddressOf())))
        {
            continue;
        }
        Microsoft::WRL::ComPtr<IDXGIDevice> dxgi_device;
        if (FAILED(presenter->d3d_.As(&dxgi_device)) ||
            FAILED(DCompositionCreateDevice(dxgi_device.Get(), IID_PPV_ARGS(presenter->desktop_.GetAddressOf()))))
        {
            continue;
        }
        if (FAILED(presenter->desktop_->CreateTargetForHwnd(hwnd, TRUE, presenter->target_.GetAddressOf())) ||
            FAILED(presenter->desktop_->CreateVisual(presenter->visual_.GetAddressOf())) ||
            FAILED(presenter->target_->SetRoot(presenter->visual_.Get())))
        {
            continue;
        }
        try
        {
            presenter->buffers_ = presenter->CreateBuffers(extent);
            VkDevice logical = device.GetDevice();
            if (!logical)
            {
                candidate = CreateLogicalDevice(physical, *family);
                logical = candidate;
            }
            Buffers& buffers = presenter->buffers_;
            ImportTransferImage(physical, logical, *buffers.transfer.Get(), extent, buffers.memory, buffers.image);
        }
        catch (const SurfaceError&)
        {
            continue;
        }
        catch (const VulkanError& error)
        {
            const VkResult result = static_cast<VkResult>(error.GetResult());

            if (result == VK_ERROR_INVALID_EXTERNAL_HANDLE || result == VK_ERROR_FORMAT_NOT_SUPPORTED || result == VK_ERROR_FEATURE_NOT_PRESENT ||
                result == VK_ERROR_EXTENSION_NOT_PRESENT || result == VK_ERROR_INCOMPATIBLE_DRIVER)
            {
                continue;
            }

            throw;
        }

        if (candidate) device.InitializeDevice(physical, *family, std::move(candidate));

        return presenter;
    }
    return {};
}

Win32Composition::Buffers Win32Composition::CreateBuffers(VkExtent2D extent) const
{
    Buffers next;
    next.extent = extent;
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = extent.width;
    desc.Height = extent.height;
    desc.Format = kCompositionFormat;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    CheckComposition(factory_->CreateSwapChainForComposition(d3d_.Get(), &desc, nullptr, next.chain.GetAddressOf()),
                     "Cannot create the premultiplied DXGI composition swapchain");
    CheckComposition(next.chain->GetBuffer(0, IID_PPV_ARGS(next.back_buffer.GetAddressOf())), "Cannot get the composition back buffer");

    D3D11_TEXTURE2D_DESC transfer{};
    transfer.Width = extent.width;
    transfer.Height = extent.height;
    transfer.MipLevels = 1;
    transfer.ArraySize = 1;
    transfer.Format = kCompositionFormat;
    transfer.SampleDesc.Count = 1;
    transfer.Usage = D3D11_USAGE_DEFAULT;
    transfer.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    transfer.MiscFlags = D3D11_RESOURCE_MISC_SHARED_NTHANDLE | D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX;
    CheckComposition(d3d_->CreateTexture2D(&transfer, nullptr, next.transfer.GetAddressOf()), "Cannot create the shared composition texture");
    CheckComposition(next.transfer.As(&next.mutex), "Cannot get the composition texture mutex");
    return next;
}

bool Win32Composition::PrepareTarget(DeviceResources& device, VkRenderPass render_pass, PixelSize size, bool rebuild)
{
    if (!rebuild) return true;

    Check(vkQueueWaitIdle(device.GetSharedQueue()), "Cannot retire the previous composition images");
    const VkExtent2D extent{static_cast<uint32_t>(size.width), static_cast<uint32_t>(size.height)};
    if (buffers_.extent.width != extent.width || buffers_.extent.height != extent.height)
    {
        Buffers next = CreateBuffers(extent);
        ImportTransferImage(device.GetPhysicalDevice(), device.GetDevice(), *next.transfer.Get(), extent, next.memory, next.image);
        std::swap(buffers_, next);
        bind_visual_ = true;
    }
    ResizeCanvas(device, extent, render_pass);
    return true;
}

bool Win32Composition::BeginRecording(const DeviceResources&, FrameScheduler& frames)
{
    frames.BeginRecording();
    return true;
}

FrameResult Win32Composition::Present(const DeviceResources& device, FrameScheduler& frames)
try
{
    const VkCommandBuffer cmd = frames.GetCommandBuffer(frames.GetCurrentSlot());
    // The complete image is replaced on every handoff, so its previous contents can be discarded.
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_EXTERNAL;
    barrier.dstQueueFamilyIndex = device.GetSharedQueueFamily();
    barrier.image = buffers_.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    BlitCanvas(cmd, GetCanvas().image, buffers_.image, GetExtent());
    std::swap(barrier.srcQueueFamilyIndex, barrier.dstQueueFamilyIndex);
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = 0;
    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    Check(frames.EndRecording(), "Cannot end the composition command buffer");

    const VkDeviceMemory memory = buffers_.memory.Get();
    const std::uint32_t timeout = INFINITE;
    VkWin32KeyedMutexAcquireReleaseInfoKHR keys{};
    keys.sType = VK_STRUCTURE_TYPE_WIN32_KEYED_MUTEX_ACQUIRE_RELEASE_INFO_KHR;
    keys.acquireCount = 1;
    keys.pAcquireSyncs = &memory;
    keys.pAcquireKeys = &kVulkanKey;
    keys.pAcquireTimeouts = &timeout;
    keys.releaseCount = 1;
    keys.pReleaseSyncs = &memory;
    keys.pReleaseKeys = &kDirect3DKey;
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.pNext = &keys;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cmd;
    frames.Submit(device.GetDevice(), device.GetSharedQueue(), submit);

    // A long Vulkan frame may still be running. Wait for that work or device loss before retrying the handoff.
    constexpr DWORD wait_ms = 1000;
    HRESULT acquired = buffers_.mutex->AcquireSync(kDirect3DKey, wait_ms);
    if (acquired == WAIT_TIMEOUT)
    {
        Check(vkQueueWaitIdle(device.GetSharedQueue()), "Cannot wait for the Vulkan composition frame");
        acquired = buffers_.mutex->AcquireSync(kDirect3DKey, wait_ms);
    }
    CheckComposition(acquired, "Cannot acquire the completed Vulkan composition image");
    context_->CopyResource(buffers_.back_buffer.Get(), buffers_.transfer.Get());
    CheckComposition(buffers_.mutex->ReleaseSync(kVulkanKey), "Cannot return the composition texture to Vulkan");
    context_->Flush();
    UINT interval = 0;

    if (vsync_) interval = 1;

    const HRESULT result = buffers_.chain->Present(interval, 0);

    if (result == DXGI_STATUS_OCCLUDED) return FrameResult::Retry;

    CheckComposition(result, "Cannot present the transparent window");
    if (bind_visual_)
    {
        // Keep the previous visual content until a complete frame of the replacement chain is ready.
        CheckComposition(visual_->SetContent(buffers_.chain.Get()), "Cannot set the composition visual content");
        CheckComposition(desktop_->Commit(), "Cannot commit the transparent window visual");
        bind_visual_ = false;
    }
    return FrameResult::Submitted;
}
catch (...)
{
    // A failed handoff can leave the keyed mutex at either key. Recreate its buffer after the queue retires.
    buffers_.extent = {};
    throw;
}
}
