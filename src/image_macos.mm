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

// Decodes an image file with the system ImageIO.
// Throws Error if the file cannot be read or decoded.
DecodedImage LoadImageFile(std::string_view path)
{
    if (path.empty() || path.find('\0') != std::string_view::npos) throw ArgumentError("Image path must not be empty or contain NUL");

    @autoreleasepool
    {
        CFURLRef url = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(path.data()),
                                                               static_cast<CFIndex>(path.size()), false);

        if (!url) throw ImageOpenError("Cannot create an image URL");

        CGImageSourceRef source = CGImageSourceCreateWithURL(url, nullptr);
        CFRelease(url);

        if (!source) throw ImageOpenError("Cannot open the image file: " + std::string(path));

        std::unique_ptr<CGImage, decltype(&CGImageRelease)> image(CGImageSourceCreateImageAtIndex(source, 0, nullptr), CGImageRelease);
        int orientation = 1;
        CFDictionaryRef properties = CGImageSourceCopyPropertiesAtIndex(source, 0, nullptr);

        if (properties)
        {
            CFNumberRef number = static_cast<CFNumberRef>(CFDictionaryGetValue(properties, kCGImagePropertyOrientation));

            if (number) CFNumberGetValue(number, kCFNumberIntType, &orientation);

            CFRelease(properties);
        }
        CFRelease(source);

        if (!image) throw ImageDecodeError("Cannot decode the image file: " + std::string(path));

        std::size_t width = CGImageGetWidth(image.get());
        std::size_t height = CGImageGetHeight(image.get());

        if (width == 0 || height == 0 || width > static_cast<std::size_t>(INT_MAX) || height > static_cast<std::size_t>(INT_MAX) ||
            width > static_cast<std::size_t>(INT_MAX) / 4 / height)
        {
            throw ImageFormatError("Image dimensions are not supported");
        }

        std::vector<std::uint8_t> pixels(width * height * 4);
        CGColorSpaceRef color_space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        const CGBitmapInfo bitmap_info = static_cast<CGBitmapInfo>(static_cast<std::uint32_t>(kCGImageAlphaPremultipliedLast) |
                                                                   static_cast<std::uint32_t>(kCGBitmapByteOrder32Big));
        CGContextRef context = CGBitmapContextCreate(pixels.data(), width, height, 8, width * 4, color_space, bitmap_info);
        CGColorSpaceRelease(color_space);

        if (!context) throw ImageDecodeError("Cannot allocate the image bitmap");

        CGContextSetBlendMode(context, kCGBlendModeCopy);
        CGContextDrawImage(context, CGRectMake(0, 0, static_cast<CGFloat>(width), static_cast<CGFloat>(height)), image.get());
        CGContextRelease(context);
        image.reset();
        Unpremultiply(pixels.data(), pixels.size());
        ApplyImageOrientation(pixels, width, height, orientation);

        return {PixelSize{static_cast<int>(width), static_cast<int>(height)}, std::move(pixels)};
    }
}

}
