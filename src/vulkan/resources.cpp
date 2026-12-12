#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/graphics_device.hpp>

#include "geometry.hpp"
#include "text.hpp"
#include "vulkan/device.hpp"
#include "vulkan/image.hpp"
#include "vulkan/resources.hpp"

namespace vk_window_lib
{
BufferAllocation::BufferAllocation(VkDevice device, VkDeviceSize capacity) : memory({device}), buffer({device}), device(device), capacity(capacity) {}

BufferAllocation::BufferAllocation(BufferAllocation&& other) noexcept
    : memory(std::move(other.memory)), buffer(std::move(other.buffer)), mapped(std::exchange(other.mapped, nullptr)), device(other.device),
      capacity(std::exchange(other.capacity, 0))
{
}

BufferAllocation& BufferAllocation::operator=(BufferAllocation&& other) noexcept
{
    if (this != &other)
    {
        ReleaseMapping();
        buffer.Reset();
        memory.Reset();
        memory = std::move(other.memory);
        buffer = std::move(other.buffer);
        mapped = std::exchange(other.mapped, nullptr);
        device = other.device;
        capacity = std::exchange(other.capacity, 0);
    }
    return *this;
}

BufferAllocation::~BufferAllocation()
{
    ReleaseMapping();
}

void BufferAllocation::ReleaseMapping() noexcept
{
    if (mapped)
    {
        vkUnmapMemory(device, memory);
        mapped = nullptr;
    }
}

uint32_t FindMemoryType(VkPhysicalDevice physical, uint32_t type_bits, VkMemoryPropertyFlags props)
{
    VkPhysicalDeviceMemoryProperties mp{};
    vkGetPhysicalDeviceMemoryProperties(physical, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
    {
        if ((type_bits & (1u << i)) != 0 && (mp.memoryTypes[i].propertyFlags & props) == props) return i;
    }
    return kNoMemoryType;
}

BufferAllocation CreateBuffer(VkPhysicalDevice physical, VkDevice device, VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags props)
{
    BufferAllocation allocation(device, size);
    VkBufferCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    ci.size = size;
    ci.usage = usage;
    ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    Check(vkCreateBuffer(device, &ci, nullptr, allocation.buffer.Put()), "Cannot create the buffer");

    VkMemoryRequirements req{};
    vkGetBufferMemoryRequirements(device, allocation.buffer, &req);

    const uint32_t memory_type = FindMemoryType(physical, req.memoryTypeBits, props);
    if (memory_type == kNoMemoryType)
    {
        char msg[160];
        snprintf(msg, sizeof(msg), "No memory type for the buffer (type bits 0x%x, flags 0x%x)", req.memoryTypeBits, (unsigned)props);
        throw GraphicsMemoryError(msg);
    }

    VkMemoryAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = memory_type;
    Check(vkAllocateMemory(device, &ai, nullptr, allocation.memory.Put()), "Cannot allocate the buffer memory");
    Check(vkBindBufferMemory(device, allocation.buffer, allocation.memory, 0), "Cannot bind the buffer memory");

    if ((props & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0)
    {
        Check(vkMapMemory(device, allocation.memory, 0, VK_WHOLE_SIZE, 0, &allocation.mapped), "Cannot map the buffer memory");
    }
    return allocation;
}

VulkanTexture::VulkanTexture(PixelSize size, int bytes_per_pixel, std::shared_ptr<DeviceResources> owner, std::shared_ptr<DescriptorPoolOwner> pool)
    : size(size), bytes_per_pixel(bytes_per_pixel), device_owner(std::move(owner)), pool_owner(std::move(pool)),
      set(VulkanDescriptorSetDeleter{device_owner->GetDevice(), pool_owner->Get()})
{
}

void TransitionImage(VkCommandBuffer cmd, VkImage image, VkImageLayout from, VkImageLayout to, VkAccessFlags src_access,
                     VkPipelineStageFlags src_stage, VkAccessFlags dst_access, VkPipelineStageFlags dst_stage, std::uint32_t base_mip_level,
                     std::uint32_t level_count)
{
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = from;
    barrier.newLayout = to;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, base_mip_level, level_count, 0, 1};
    barrier.srcAccessMask = src_access;
    barrier.dstAccessMask = dst_access;
    vkCmdPipelineBarrier(cmd, src_stage, dst_stage, 0, 0, nullptr, 0, nullptr, 1, &barrier);
}

static ImageAttachment CreateImage(const DeviceResources& device, VkExtent2D extent, VkFormat format, VkImageUsageFlags usage,
                                   VkFormatFeatureFlags features, std::uint32_t mip_levels = 1)
{
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device.GetPhysicalDevice(), &properties);

    if (extent.width > properties.limits.maxImageDimension2D || extent.height > properties.limits.maxImageDimension2D)
    {
        throw TextureUsageError("Texture size exceeds the device limit");
    }

    VkFormatProperties format_properties{};
    vkGetPhysicalDeviceFormatProperties(device.GetPhysicalDevice(), format, &format_properties);
    if ((format_properties.optimalTilingFeatures & features) != features)
    {
        throw DeviceUnavailableError("Texture format lacks the required atlas or attachment capabilities");
    }

    const VkDevice logical = device.GetDevice();
    ImageAttachment result;
    result.memory.SetDeleter({logical});
    result.image.SetDeleter({logical});
    result.view.SetDeleter({logical});

    VkImageCreateInfo image_ci{};
    image_ci.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    image_ci.imageType = VK_IMAGE_TYPE_2D;
    image_ci.format = format;
    image_ci.extent = {extent.width, extent.height, 1};
    image_ci.mipLevels = mip_levels;
    image_ci.arrayLayers = 1;
    image_ci.samples = VK_SAMPLE_COUNT_1_BIT;
    image_ci.tiling = VK_IMAGE_TILING_OPTIMAL;
    image_ci.usage = usage;
    image_ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    image_ci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    Check(vkCreateImage(logical, &image_ci, nullptr, result.image.Put()), "Cannot create the texture image");

    VkMemoryRequirements req{};
    vkGetImageMemoryRequirements(logical, result.image, &req);
    const uint32_t memory_type = FindMemoryType(device.GetPhysicalDevice(), req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    if (memory_type == kNoMemoryType) throw GraphicsMemoryError("No device local memory type for the texture");

    VkMemoryAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = memory_type;
    Check(vkAllocateMemory(logical, &ai, nullptr, result.memory.Put()), "Cannot allocate the texture memory");
    Check(vkBindImageMemory(logical, result.image, result.memory, 0), "Cannot bind the texture memory");

    VkImageViewCreateInfo view_ci{};
    view_ci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view_ci.image = result.image;
    view_ci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view_ci.format = format;
    view_ci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, mip_levels, 0, 1};
    Check(vkCreateImageView(logical, &view_ci, nullptr, result.view.Put()), "Cannot create the texture image view");
    return result;
}

static void AttachFramebuffer(ImageAttachment& attachment, const DeviceResources& device, VkExtent2D extent, VkRenderPass pass)
{
    const VkImageView view = attachment.view.Get();
    VkFramebufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    info.renderPass = pass;
    info.attachmentCount = 1;
    info.pAttachments = &view;
    info.width = extent.width;
    info.height = extent.height;
    info.layers = 1;
    attachment.framebuffer.SetDeleter({device.GetDevice()});
    Check(vkCreateFramebuffer(device.GetDevice(), &info, nullptr, attachment.framebuffer.Put()), "Cannot create the color framebuffer");
}

ImageAttachment CreateColorAttachment(const DeviceResources& device, VkExtent2D extent, VkRenderPass pass)
{
    constexpr VkImageUsageFlags kUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    constexpr VkFormatFeatureFlags kFeatures = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT |
                                               VK_FORMAT_FEATURE_TRANSFER_SRC_BIT | VK_FORMAT_FEATURE_BLIT_SRC_BIT;
    ImageAttachment result = CreateImage(device, extent, kCanvasFormat, kUsage, kFeatures);
    AttachFramebuffer(result, device, extent, pass);
    return result;
}

void BlitCanvas(VkCommandBuffer cmd, VkImage source, VkImage target, VkExtent2D extent)
{
    VkImageBlit blit{};
    blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    blit.dstSubresource = blit.srcSubresource;
    blit.srcOffsets[1] = {static_cast<int32_t>(extent.width), static_cast<int32_t>(extent.height), 1};
    blit.dstOffsets[1] = blit.srcOffsets[1];
    vkCmdBlitImage(cmd, source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_NEAREST);
}

static std::shared_ptr<VulkanTexture> CreateTextureImage(const std::shared_ptr<DeviceResources>& device, PixelSize size, VkFormat format,
                                                         int bytes_per_pixel, std::uint32_t mip_levels = 1, bool gpu_readback = false)
{
    if (size.width <= 0 || size.height <= 0) throw TextureUsageError("Texture size must be positive");

    std::shared_ptr<VulkanTexture> texture = std::make_shared<VulkanTexture>(size, bytes_per_pixel, device, device->RetainDescriptorPool());
    texture->mip_levels = mip_levels;
    const VkExtent2D extent{static_cast<uint32_t>(size.width), static_cast<uint32_t>(size.height)};
    VkImageUsageFlags usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    VkFormatFeatureFlags features =
        VK_FORMAT_FEATURE_TRANSFER_DST_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;

    if (gpu_readback || mip_levels > 1)
    {
        usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        features |= VK_FORMAT_FEATURE_TRANSFER_SRC_BIT;
    }
    if (mip_levels > 1) features |= VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT;
    texture->attachment = CreateImage(*device, extent, format, usage, features, mip_levels);
    return texture;
}

static DescriptorSetOwner AllocateSampledImageDescriptor(DeviceResources& resources, VkImageView view,
                                                         std::shared_ptr<DescriptorPoolOwner>& pool_owner)
{
    const VkDevice device = resources.GetDevice();
    pool_owner = resources.RetainDescriptorPool();
    VkDescriptorSetAllocateInfo set_ai{};
    set_ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    set_ai.descriptorPool = pool_owner->Get();
    set_ai.descriptorSetCount = 1;
    const VkDescriptorSetLayout font_set_layout = resources.GetFontSetLayout();
    set_ai.pSetLayouts = &font_set_layout;
    DescriptorSetOwner set;
    VkResult set_result = vkAllocateDescriptorSets(device, &set_ai, set.Put());
    if (set_result == VK_ERROR_OUT_OF_POOL_MEMORY || set_result == VK_ERROR_FRAGMENTED_POOL)
    {
        resources.GrowDescriptorPool();
        pool_owner = resources.RetainDescriptorPool();
        set_ai.descriptorPool = pool_owner->Get();
        set_result = vkAllocateDescriptorSets(device, &set_ai, set.Put());
    }
    Check(set_result, "Cannot allocate the texture descriptor set");
    // The descriptor set must be returned to the pool that actually allocated it, even when growth has replaced the current pool.
    set.SetDeleter({device, set_ai.descriptorPool});

    VkDescriptorImageInfo image_infos[2]{};
    image_infos[0].sampler = resources.GetLinearSampler();
    image_infos[0].imageView = view;
    image_infos[0].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    image_infos[1].sampler = resources.GetNearestSampler();
    image_infos[1].imageView = view;
    image_infos[1].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkWriteDescriptorSet writes[2]{};
    for (uint32_t index = 0; index < 2; ++index)
    {
        writes[index].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[index].dstSet = set;
        writes[index].dstBinding = index;
        writes[index].descriptorCount = 1;
        writes[index].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[index].pImageInfo = &image_infos[index];
    }
    vkUpdateDescriptorSets(device, 2, writes, 0, nullptr);
    return set;
}

VulkanSharedResources::VulkanSharedResources(uint64_t device_generation) : generation(device_generation) {}

VulkanSharedResources::~VulkanSharedResources()
{
    if (device_resources->GetDevice() != VK_NULL_HANDLE) vkDeviceWaitIdle(device_resources->GetDevice());
}

void VulkanSharedResources::InitializeUploads()
{
    if (upload_pool) throw StateError("Upload resources are already initialized");

    const VkDevice device = device_resources->GetDevice();

    if (device == VK_NULL_HANDLE) throw StateError("Upload initialization requires a device");

    upload_pool.SetDeleter({device});
    VkCommandPoolCreateInfo pool_ci{};
    pool_ci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool_ci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool_ci.queueFamilyIndex = device_resources->GetSharedQueueFamily();
    Check(vkCreateCommandPool(device, &pool_ci, nullptr, upload_pool.Put()), "Cannot create the upload command pool");
    uploads.Initialize(device, upload_pool);
}

GraphicsDevice::Status VulkanSharedResources::GetStatus() const noexcept
{
    if (device_resources->GetDevice() == VK_NULL_HANDLE) return GraphicsDevice::Status::Unavailable;

    if (device_resources->IsLost()) return GraphicsDevice::Status::Lost;

    if (!pipelines.IsReady() || !upload_pool || uploads.IsInvalid()) return GraphicsDevice::Status::Unavailable;

    return GraphicsDevice::Status::Ready;
}

template <class Record> static void SubmitUploadBatch(DeviceResources& device, UploadContext& uploads, Record record)
{
    try
    {
        uploads.Begin(device);
        record();
        uploads.End(device);
    }
    catch (...)
    {
        device.ObserveException(std::current_exception());
        uploads.Abort(device);
        uploads.GetCleanup().Rethrow("Upload");
    }
}

static void UploadPixels(DeviceResources& device, UploadContext& uploads, const std::shared_ptr<VulkanTexture>& texture, PixelRegion region,
                         std::span<const unsigned char> pixels)
{
    SubmitUploadBatch(device, uploads, [&] {
        uploads.QueueTextureRegion(device, texture, region, pixels);
        if (texture->mip_levels > 1) uploads.QueueMipmaps(device, texture);
    });
}

std::shared_ptr<VulkanTexture> VulkanSharedResources::GetWhiteTexture()
{
    if (!white_texture)
    {
        constexpr std::array<unsigned char, 4> white{255, 255, 255, 255};
        white_texture = CreateTexture({1, 1}, white, false, GraphicsDevice::TextureReadback::Gpu);
    }
    return white_texture;
}

std::shared_ptr<VulkanTexture> VulkanSharedResources::CreateAtlas(PixelSize size)
try
{
    device_resources->RequireMainThread("CreateAtlas");
    uploads.RequireUsable();
    std::shared_ptr<VulkanTexture> texture = CreateTextureImage(device_resources, size, VK_FORMAT_R8_UNORM, 1);
    texture->set = AllocateSampledImageDescriptor(*device_resources, texture->attachment.view, texture->pool_owner);
    return texture;
}
catch (const VulkanError& error)
{
    device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
    throw;
}

std::shared_ptr<VulkanTexture> VulkanSharedResources::CreateTexture(PixelSize size, std::span<const unsigned char> rgba8, bool generate_mipmaps,
                                                                    GraphicsDevice::TextureReadback readback)
try
{
    device_resources->RequireMainThread("CreateTexture");
    uploads.RequireUsable();
    if (size.width <= 0 || size.height <= 0) throw TextureUsageError("Texture size must be positive");

    const std::size_t expected_size = static_cast<std::size_t>(size.width) * static_cast<std::size_t>(size.height) * 4;
    if (rgba8.size() != expected_size) throw TextureUsageError("Texture pixel data has the wrong size");

    std::uint32_t mip_levels = 1;

    if (generate_mipmaps)
    {
        const std::uint32_t max_dimension = static_cast<std::uint32_t>(std::max(size.width, size.height));
        mip_levels = std::bit_width(max_dimension);
    }

    const bool gpu_readback = readback == GraphicsDevice::TextureReadback::Gpu;
    std::shared_ptr<VulkanTexture> texture = CreateTextureImage(device_resources, size, kCanvasFormat, 8, mip_levels, gpu_readback);
    if (!gpu_readback) texture->source = {size, {rgba8.begin(), rgba8.end()}};
    texture->set = AllocateSampledImageDescriptor(*device_resources, texture->attachment.view, texture->pool_owner);

    UploadPixels(*device_resources, uploads, texture, {0, 0, size.width, size.height}, rgba8);
    return texture;
}
catch (const VulkanError& error)
{
    device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
    throw;
}

std::shared_ptr<VulkanTexture> VulkanSharedResources::CreateRenderTexture(PixelSize size)
try
{
    if (size.width <= 0 || size.height <= 0) throw TextureUsageError("Render texture size must be positive");

    const VkExtent2D extent{static_cast<uint32_t>(size.width), static_cast<uint32_t>(size.height)};
    constexpr VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    constexpr VkFormatFeatureFlags features = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT |
                                              VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT |
                                              VK_FORMAT_FEATURE_TRANSFER_SRC_BIT;
    std::shared_ptr<VulkanTexture> texture = std::make_shared<VulkanTexture>(size, 8, device_resources, device_resources->RetainDescriptorPool());
    texture->attachment = CreateImage(*device_resources, extent, kCanvasFormat, usage, features);
    AttachFramebuffer(texture->attachment, *device_resources, extent, pipelines.GetRenderPass());
    texture->set = AllocateSampledImageDescriptor(*device_resources, texture->attachment.view, texture->pool_owner);
    return texture;
}
catch (const VulkanError& error)
{
    device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
    throw;
}

void VulkanSharedResources::UpdateTexture(const std::shared_ptr<VulkanTexture>& texture, PixelRegion region, std::span<const unsigned char> rgba8)
{
    device_resources->RequireMainThread("UpdateTexture");
    uploads.RequireUsable();

    if (!texture) throw StateError("Texture update requires a valid texture");

    if (texture->pending_reads != 0) throw StateError("Submit or cancel all frames sampling this texture before updating it");

    if (texture->attachment.framebuffer) throw StateError("Use Canvas::Render to update a render texture");

    if (texture->device_owner != device_resources) throw DeviceMismatchError("Texture belongs to a different Vulkan device");

    if (!PixelRegionFits(region, texture->size)) throw TextureUsageError("Texture update rectangle exceeds the texture");

    const std::size_t expected_size = static_cast<std::size_t>(region.width) * static_cast<std::size_t>(region.height) * 4;

    if (rgba8.size() != expected_size) throw TextureUsageError("Texture update data has the wrong size");

    UploadPixels(*device_resources, uploads, texture, region, rgba8);

    if (texture->source.rgba8.empty()) return;

    // Publish the CPU copy only after the queue accepted the complete update.
    const std::size_t row_bytes = std::size_t(region.width) * 4;
    for (int row = 0; row < region.height; ++row)
    {
        const std::size_t offset = (std::size_t(row + region.y) * texture->size.width + region.x) * 4;
        std::copy_n(rgba8.data() + std::size_t(row) * row_bytes, row_bytes, texture->source.rgba8.data() + offset);
    }
}

void VulkanSharedResources::SubmitUploads(std::span<const GlyphUpload> glyphs)
{
    DeviceResources& device = *device_resources;
    device.RequireMainThread("SubmitUploads");
    SubmitUploadBatch(device, uploads, [&] {
        for (const GlyphUpload& glyph : glyphs)
        {
            uploads.QueueTextureRegion(device, glyph.texture, glyph.region, glyph.pixels);
        }
    });
}
}
