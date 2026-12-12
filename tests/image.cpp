#include <cstdint>
#include <filesystem>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/image.hpp>

using namespace vk_window_lib;

namespace
{
void Check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

template <typename ErrorType, typename Operation> void ExpectError(Operation operation)
{
    try
    {
        operation();
    }
    catch (const ErrorType&)
    {
        return;
    }
    throw std::runtime_error("Expected image operation to throw");
}

void CheckOrientation()
{
    // Two grayscale pixels, black then white, in an uncompressed little-endian TIFF.
    // EXIF orientation 6 rotates the row clockwise into a column.
    constexpr std::uint8_t tiff[] = {'I', 'I', 42, 0, 8, 0,  0, 0, 10,  0, 0, 1, 3, 0, 1, 0, 0, 0, 2, 0, 0, 0, // width
                                     1,   1,   3,  0, 1, 0,  0, 0, 1,   0, 0, 0,                               // height
                                     2,   1,   3,  0, 1, 0,  0, 0, 8,   0, 0, 0,                               // bits per sample
                                     3,   1,   3,  0, 1, 0,  0, 0, 1,   0, 0, 0,                               // no compression
                                     6,   1,   3,  0, 1, 0,  0, 0, 1,   0, 0, 0,                               // black is zero
                                     17,  1,   4,  0, 1, 0,  0, 0, 134, 0, 0, 0,                               // strip offset
                                     18,  1,   3,  0, 1, 0,  0, 0, 6,   0, 0, 0,                               // orientation
                                     21,  1,   3,  0, 1, 0,  0, 0, 1,   0, 0, 0,                               // samples per pixel
                                     22,  1,   4,  0, 1, 0,  0, 0, 1,   0, 0, 0,                               // rows per strip
                                     23,  1,   4,  0, 1, 0,  0, 0, 2,   0, 0, 0,                               // strip byte count
                                     0,   0,   0,  0, 0, 255};
    const Image image = Image::Decode(tiff);
    Check(image.size.width == 1 && image.size.height == 2 && image.rgba8.size() == 8 && image.rgba8[0] == 0 && image.rgba8[4] == 255,
          "EXIF orientation");
}

void CheckFiles()
{
    namespace fs = std::filesystem;
    const std::string dir = "vk-window-test-" + std::to_string(std::random_device{}());
    const std::string path = dir + "/图像 文件.png";
    const fs::path native(std::u8string(path.begin(), path.end()));
    Check(fs::create_directory(dir), "test output directory");
    try
    {
        ExpectError<ImageOpenError>([&] { Image::Load(path); });
        const Image image{{2, 1}, {32, 64, 128, 255, 9, 8, 7, 255}};
        image.SavePng(path);
        Check(Image::Load(path).rgba8 == image.rgba8, "UTF-8 PNG path");
        const Image replacement = image.Crop({1, 0, 1, 1});
        replacement.SavePng(path);
        Check(Image::LoadAsync(path).Wait().rgba8 == replacement.rgba8, "PNG replacement and async load");
    }
    catch (...)
    {
        std::error_code ignored;
        fs::remove(native, ignored);
        fs::remove(dir, ignored);
        throw;
    }
    Check(fs::remove(native) && fs::remove(dir), "file handles or temporary files left behind");
}
}

int main()
try
{
    ExpectError<ArgumentError>([] { Image::Load({}); });
    ExpectError<ArgumentError>([] { Image::Load(std::string_view("a\0b", 3)); });
    ExpectError<ArgumentError>([] { Image::Decode({}); });
    ExpectError<ImageFormatError>([] { Image{{-1, 1}, {}}.EncodePng(); });
    ExpectError<ImageFormatError>([] { Image{{1, 2}, {0, 0, 0, 0}}.EncodePng(); });
    CheckOrientation();
    CheckFiles();
}
catch (const std::exception& e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
