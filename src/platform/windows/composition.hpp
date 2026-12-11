#pragma once

#include <memory>
#include <windows.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#include "vulkan/device.hpp"
#include "vulkan/presentation.hpp"

struct GLFWwindow;

namespace vk_window_lib
{
// Presents a Vulkan canvas through a premultiplied DirectComposition visual on the same graphics adapter.
class Win32Composition final : public WindowPresenter
{
  public:
    static std::unique_ptr<Win32Composition> TryCreate(DeviceResources& device, GLFWwindow* window, bool vsync);

  private:
    bool PrepareTarget(DeviceResources& device, VkRenderPass render_pass, PixelSize size, bool rebuild) override;
    bool BeginRecording(const DeviceResources& device, FrameScheduler& frames) override;
    FrameResult Present(const DeviceResources& device, FrameScheduler& frames) override;

    struct Buffers
    {
        VkExtent2D extent{};
        Microsoft::WRL::ComPtr<IDXGISwapChain1> chain;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> back_buffer;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> transfer;
        Microsoft::WRL::ComPtr<IDXGIKeyedMutex> mutex;
        MemoryOwner memory;
        ImageOwner image;
    };
    Buffers CreateBuffers(VkExtent2D extent) const;

    Microsoft::WRL::ComPtr<IDXGIFactory2> factory_;
    Microsoft::WRL::ComPtr<ID3D11Device> d3d_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> desktop_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> target_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> visual_;
    Buffers buffers_;
    bool vsync_ = true;
    bool bind_visual_ = true;
};
}
