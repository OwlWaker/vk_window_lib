#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/types.hpp>

#include "texture.hpp"

namespace vk_window_lib
{
static void Unpremultiply(std::uint8_t* pixels, std::size_t count)
{
    for (std::size_t i = 0; i < count; i += 4)
    {
        const std::uint32_t alpha = pixels[i + 3];

        if (alpha == 0)
        {
            pixels[i] = 0;
            pixels[i + 1] = 0;
            pixels[i + 2] = 0;
            continue;
        }
        if (alpha == 255) continue;

        for (std::size_t channel = 0; channel < 3; ++channel)
        {
            const std::uint32_t premultiplied = pixels[i + channel];
            std::uint32_t straight = (premultiplied * 255 + alpha / 2) / alpha;

            if (straight > 255) straight = 255;

            pixels[i + channel] = static_cast<std::uint8_t>(straight);
        }
    }
}

// Avoid a lossy premultiply/unpremultiply cycle for native straight RGBA8 PNG rows.
static bool CopyStraightPng(CGImageSourceRef source, CGImageRef image, std::vector<std::uint8_t>& pixels)
{
    const auto type = CGImageSourceGetType(source);
    const auto space = CGImageGetColorSpace(image);
    CFStringRef name = nullptr;

    if (space) name = CGColorSpaceGetName(space);

    const auto order = CGImageGetBitmapInfo(image) & kCGBitmapByteOrderMask;
    if (!type || !CFEqual(type, CFSTR("public.png")) || !name || !CFEqual(name, kCGColorSpaceSRGB) || CGImageGetDecode(image) ||
        CGImageGetBitsPerComponent(image) != 8 || CGImageGetBitsPerPixel(image) != 32 || CGImageGetAlphaInfo(image) != kCGImageAlphaLast ||
        (order != kCGBitmapByteOrderDefault && order != kCGBitmapByteOrder32Big))
    {
        return false;
    }

    const auto row_size = CGImageGetWidth(image) * 4;
    const auto stride = CGImageGetBytesPerRow(image);
    const auto height = CGImageGetHeight(image);
    const auto provider = CGImageGetDataProvider(image);

    if (!provider || stride < row_size) return false;

    std::unique_ptr<const __CFData, decltype(&CFRelease)> data(CGDataProviderCopyData(provider), CFRelease);

    if (!data || static_cast<std::size_t>(CFDataGetLength(data.get())) / stride < height) return false;

    const auto* bytes = CFDataGetBytePtr(data.get());
    for (std::size_t row = 0; row < height; ++row)
    {
        std::copy_n(bytes + row * stride, row_size, pixels.data() + row * row_size);
    }
    return true;
}

static Image DecodeSource(CGImageSourceRef source)
{
    std::unique_ptr<CGImage, decltype(&CGImageRelease)> image(CGImageSourceCreateImageAtIndex(source, 0, nullptr), CGImageRelease);
    int orientation = 1;
    CFDictionaryRef properties = CGImageSourceCopyPropertiesAtIndex(source, 0, nullptr);

    if (properties)
    {
        CFNumberRef number = static_cast<CFNumberRef>(CFDictionaryGetValue(properties, kCGImagePropertyOrientation));

        if (number) CFNumberGetValue(number, kCFNumberIntType, &orientation);

        CFRelease(properties);
    }

    if (!image) throw ImageDecodeError("Cannot decode the image");

    std::size_t width = CGImageGetWidth(image.get());
    std::size_t height = CGImageGetHeight(image.get());

    if (width == 0 || height == 0 || width > static_cast<std::size_t>(INT_MAX) || height > static_cast<std::size_t>(INT_MAX) ||
        width > static_cast<std::size_t>(INT_MAX) / 4 / height)
    {
        throw ImageFormatError("Image dimensions are not supported");
    }

    std::vector<std::uint8_t> pixels(width * height * 4);
    if (!CopyStraightPng(source, image.get(), pixels))
    {
        CGColorSpaceRef color_space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);

        if (!color_space) throw ImageDecodeError("Cannot create the image color space");

        const CGBitmapInfo bitmap_info = static_cast<CGBitmapInfo>(static_cast<std::uint32_t>(kCGImageAlphaPremultipliedLast) |
                                                                   static_cast<std::uint32_t>(kCGBitmapByteOrder32Big));
        CGContextRef context = CGBitmapContextCreate(pixels.data(), width, height, 8, width * 4, color_space, bitmap_info);
        CGColorSpaceRelease(color_space);

        if (!context) throw ImageDecodeError("Cannot allocate the image bitmap");

        CGContextSetBlendMode(context, kCGBlendModeCopy);
        CGContextDrawImage(context, CGRectMake(0, 0, static_cast<CGFloat>(width), static_cast<CGFloat>(height)), image.get());
        CGContextRelease(context);
        Unpremultiply(pixels.data(), pixels.size());
    }
    ApplyImageOrientation(pixels, width, height, orientation);

    return {PixelSize{static_cast<int>(width), static_cast<int>(height)}, std::move(pixels)};
}

Image Image::Load(std::string_view path)
{
    @autoreleasepool
    {
        if (path.empty() || path.find('\0') != path.npos) throw ArgumentError("Image path must not be empty or contain NUL");

        std::unique_ptr<const __CFURL, decltype(&CFRelease)> url(CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault,
                                                                                                         reinterpret_cast<const UInt8*>(path.data()),
                                                                                                         static_cast<CFIndex>(path.size()), false),
                                                                 CFRelease);

        if (!url) throw ImageOpenError("Cannot create an image URL");

        std::unique_ptr<CGImageSource, decltype(&CFRelease)> source(CGImageSourceCreateWithURL(url.get(), nullptr), CFRelease);

        if (!source) throw ImageOpenError("Cannot open image: " + std::string(path));

        return DecodeSource(source.get());
    }
}

Image Image::Decode(std::span<const std::uint8_t> encoded)
{
    @autoreleasepool
    {
        if (encoded.empty() || encoded.size() > LONG_MAX) throw ArgumentError("Invalid encoded image size");

        std::unique_ptr<const __CFData, decltype(&CFRelease)> data(
            CFDataCreateWithBytesNoCopy(nullptr, encoded.data(), static_cast<CFIndex>(encoded.size()), kCFAllocatorNull), CFRelease);

        if (!data) throw ImageDecodeError("Cannot allocate image data");

        std::unique_ptr<CGImageSource, decltype(&CFRelease)> source(CGImageSourceCreateWithData(data.get(), nullptr), CFRelease);

        if (!source) throw ImageDecodeError("Cannot open encoded image data");

        return DecodeSource(source.get());
    }
}

std::vector<std::uint8_t> EncodeImagePng(const Image& image)
{
    @autoreleasepool
    {
        std::unique_ptr<CGDataProvider, decltype(&CGDataProviderRelease)> provider(
            CGDataProviderCreateWithData(nullptr, image.rgba8.data(), image.rgba8.size(), nullptr), CGDataProviderRelease);
        std::unique_ptr<CGColorSpace, decltype(&CGColorSpaceRelease)> color_space(CGColorSpaceCreateWithName(kCGColorSpaceSRGB), CGColorSpaceRelease);

        if (!provider || !color_space) throw ImageError("Cannot allocate the PNG source");

        std::unique_ptr<CGImage, decltype(&CGImageRelease)> bitmap(
            CGImageCreate(image.size.width, image.size.height, 8, 32, static_cast<std::size_t>(image.size.width) * 4, color_space.get(),
                          kCGImageAlphaLast, provider.get(), nullptr, false, kCGRenderingIntentDefault),
            CGImageRelease);
        std::unique_ptr<__CFData, decltype(&CFRelease)> data(CFDataCreateMutable(nullptr, 0), CFRelease);

        if (!bitmap || !data) throw ImageError("Cannot create the PNG bitmap");

        std::unique_ptr<CGImageDestination, decltype(&CFRelease)> destination(
            CGImageDestinationCreateWithData(data.get(), CFSTR("public.png"), 1, nullptr), CFRelease);

        if (!destination) throw ImageError("Cannot create the PNG encoder");

        CGImageDestinationAddImage(destination.get(), bitmap.get(), nullptr);

        if (!CGImageDestinationFinalize(destination.get())) throw ImageError("Cannot encode the PNG");

        const auto* bytes = CFDataGetBytePtr(data.get());
        return {bytes, bytes + CFDataGetLength(data.get())};
    }
}
}
