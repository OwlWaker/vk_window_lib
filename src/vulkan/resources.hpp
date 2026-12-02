#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include <vk_window_lib/drawing.hpp>
#include <vk_window_lib/graphics_device.hpp>

#include "vulkan/device.hpp"
#include "vulkan/pipelines.hpp"
#include "vulkan/upload.hpp"

namespace vk_window_lib
{
struct GlyphUpload;

/** @brief Vulkan instance, logical device, descriptors, upload slots, and draw pipelines shared by all windows on the main thread. */
struct VulkanSharedResources
{
    /** @brief Owns the instance, logical device, and sampling descriptor resources. */
    const std::shared_ptr<DeviceResources> device_resources = std::make_shared<DeviceResources>();
    /** @brief Render pass and all graphics pipelines that depend on the device and canvas format. */
    PipelineResources pipelines;
    /** @brief Shared command pool, released after its upload command buffers. */
    CommandPoolOwner upload_pool;
    /** @brief Upload slot shared by all windows and textures. */
    UploadContext uploads;
    /** @brief Identity incremented on each device creation, used to diagnose exposed device handles. */
    uint64_t generation = 0;

    VulkanSharedResources();
    /** @brief Waits for the device to stop, then destroys shared resources in reverse member order. */
    ~VulkanSharedResources();

    /** @brief Reports whether the device and the shared resources can accept work. */
    GraphicsDevice::Status GetStatus() const noexcept;
    /** @brief Creates the shared upload command pool and initializes the upload context. */
    void InitializeUploads();
    /** @brief Creates an RGBA8 sRGB texture on the shared device and submits its upload. */
    std::shared_ptr<VulkanTexture> CreateTexture(PixelSize size, std::span<const unsigned char> rgba8, bool generate_mipmaps = false);
    /** @brief Waits for the device to idle, replaces the texture region, and rebuilds the available mip chain. */
    void UpdateTexture(const std::shared_ptr<VulkanTexture>& texture, PixelRegion region, std::span<const unsigned char> rgba8);
    /** @brief Creates one single-channel atlas page on the shared device. */
    std::shared_ptr<VulkanTexture> CreateAtlas(PixelSize size);
    /** @brief Uploads prepared glyph coverage as one batch. */
    void SubmitUploads(std::span<const GlyphUpload> uploads);
};
}
