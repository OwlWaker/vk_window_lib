#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/shader.hpp>

#include "shader_compiler.hpp"
#include "texture.hpp"
#include "vulkan/resources.hpp"

namespace vk_window_lib
{
GraphicsDevice Shader::GetDevice() const noexcept
{
    if (!resource_) return {};

    return resource_->device;
}

Shader::Format Shader::GetFormat() const noexcept
{
    return resource_ ? resource_->format : Format::Auto;
}

static std::string ReadShaderSource(std::string_view path)
{
    if (path.empty() || path.find('\0') != path.npos) throw ArgumentError("Invalid shader file path");

    std::filesystem::path filename;
    try
    {
        filename = std::filesystem::path(std::u8string(path.begin(), path.end()));
    }
    catch (const std::filesystem::filesystem_error&)
    {
        throw ArgumentError("Invalid shader file path");
    }
    std::ifstream file(filename, std::ios::binary | std::ios::ate);
    const std::streampos size = file.tellg();
    if (size < 0) throw ShaderError("Cannot open shader file: " + std::string(path));
    std::string source(static_cast<std::size_t>(size), '\0');
    file.seekg(0);
    if (!file.read(source.data(), size)) throw ShaderError("Cannot read shader file: " + std::string(path));
    return source;
}

Shader GraphicsDevice::LoadShader(std::string_view path, Shader::Format format) const
{
    if (!shared_) throw StateError("LoadShader requires a valid graphics device");
    RequireMainThread();
    if (!IsUsable()) throw DeviceUnavailableError("LoadShader requires a usable graphics device");

    const std::string source = ReadShaderSource(path);
    try
    {
        return CreateShader(source, format);
    }
    catch (const ShaderError& error)
    {
        throw ShaderError(std::string(path) + ": " + error.what());
    }
}

Shader GraphicsDevice::CreateShader(std::string_view fragment, std::string_view vertex) const
{
    return CreateShader(fragment, Shader::Format::Auto, vertex);
}

Shader GraphicsDevice::CreateShader(std::string_view fragment, Shader::Format format, std::string_view vertex) const
{
    const std::shared_ptr<VulkanSharedResources> shared = detail::DeviceAccess::Get(*this);

    if (!shared) throw StateError("CreateShader requires a valid graphics device");

    RequireMainThread();

    if (!IsUsable()) throw DeviceUnavailableError("CreateShader requires a usable graphics device");

    const detail::CompiledShader compiled = detail::CompileShader(fragment, format, vertex);
    try
    {
        std::shared_ptr<VulkanShader> resource = std::make_shared<VulkanShader>();
        resource->device = *this;
        resource->format = compiled.format;
        resource->pipeline = shared->pipelines.CreateShaderPipeline(shared->device_resources->GetDevice(), compiled.fragment, compiled.vertex);
        shared->GetWhiteTexture();
        Shader shader;
        shader.resource_ = std::move(resource);
        return shader;
    }
    catch (const VulkanError& error)
    {
        shared->device_resources->ObserveResult(static_cast<VkResult>(error.GetResult()));
        throw;
    }
}
}
