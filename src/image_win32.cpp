#include <filesystem>
#include <limits>
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <vk_window_lib/errors.hpp>

#include "texture.hpp"

namespace vk_window_lib
{
namespace
{
struct ComApartment
{
    HRESULT status = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~ComApartment()
    {
        if (SUCCEEDED(status)) CoUninitialize();
    }
};

int ReadOrientation(IWICBitmapFrameDecode* frame)
{
    Microsoft::WRL::ComPtr<IWICMetadataQueryReader> reader;

    if (FAILED(frame->GetMetadataQueryReader(&reader))) return 1;

    for (const wchar_t* key : {L"/app1/ifd/{ushort=274}", L"/ifd/{ushort=274}", L"/eXIf/{ushort=274}", L"System.Photo.Orientation"})
    {
        PROPVARIANT value{};
        const HRESULT hr = reader->GetMetadataByName(key, &value);
        int orientation = 0;

        if (SUCCEEDED(hr) && value.vt == VT_UI2) orientation = value.uiVal;

        if (SUCCEEDED(hr) && value.vt == VT_UI4 && value.ulVal <= 8) orientation = static_cast<int>(value.ulVal);

        PropVariantClear(&value);

        if (orientation >= 1 && orientation <= 8) return orientation;
    }
    return 1;
}

void CheckDecode(HRESULT result)
{
    if (FAILED(result)) throw ImageDecodeError("Windows Imaging Component could not decode or convert the image");
}
}

DecodedImage LoadImageFile(std::string_view path)
{
    if (path.empty() || path.find('\0') != path.npos) throw ArgumentError("Image path must not be empty or contain NUL");

    ComApartment apartment;

    if (FAILED(apartment.status) && apartment.status != RPC_E_CHANGED_MODE) throw ImageDecodeError("Cannot initialize COM for image decoding");

    Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
    CheckDecode(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
    Microsoft::WRL::ComPtr<IWICStream> stream;
    CheckDecode(factory->CreateStream(&stream));
    std::filesystem::path filename;
    try
    {
        filename = std::filesystem::path(std::u8string(path.begin(), path.end()));
    }
    catch (const std::filesystem::filesystem_error&)
    {
        throw ImageOpenError("Invalid UTF-8 image path");
    }
    if (FAILED(stream->InitializeFromFilename(filename.c_str(), GENERIC_READ))) throw ImageOpenError("Cannot open image: " + std::string(path));

    Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
    CheckDecode(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder));
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    CheckDecode(decoder->GetFrame(0, &frame));
    UINT width = 0, height = 0;
    CheckDecode(frame->GetSize(&width, &height));

    if (!width || !height || width > static_cast<UINT>(INT_MAX) / 4 / height) throw ImageFormatError("Image dimensions are not supported");

    Microsoft::WRL::ComPtr<IWICBitmapSource> source;
    UINT count = 0;
    if (SUCCEEDED(frame->GetColorContexts(0, nullptr, &count)) && count)
    {
        std::vector<Microsoft::WRL::ComPtr<IWICColorContext>> contexts(count);
        std::vector<IWICColorContext*> pointers;
        for (auto& context : contexts)
        {
            CheckDecode(factory->CreateColorContext(&context));
            pointers.push_back(context.Get());
        }
        CheckDecode(frame->GetColorContexts(count, pointers.data(), &count));
        IWICColorContext* profile = nullptr;
        for (auto& context : contexts)
        {
            WICColorContextType type{};
            CheckDecode(context->GetType(&type));
            if (type == WICColorContextProfile)
            {
                profile = context.Get();
                break;
            }
            if (type == WICColorContextExifColorSpace)
            {
                UINT space = 0;
                CheckDecode(context->GetExifColorSpace(&space));

                if (space == 2) profile = context.Get();
            }
        }
        if (profile)
        {
            Microsoft::WRL::ComPtr<IWICColorContext> srgb;
            Microsoft::WRL::ComPtr<IWICColorTransform> transform;
            CheckDecode(factory->CreateColorContext(&srgb));
            CheckDecode(srgb->InitializeFromExifColorSpace(1));
            CheckDecode(factory->CreateColorTransformer(&transform));
            CheckDecode(transform->Initialize(frame.Get(), profile, srgb.Get(), GUID_WICPixelFormat32bppRGBA));
            source = transform;
        }
    }
    if (!source) CheckDecode(WICConvertBitmapSource(GUID_WICPixelFormat32bppRGBA, frame.Get(), &source));

    std::vector<std::uint8_t> pixels(std::size_t(width) * height * 4);
    CheckDecode(source->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data()));
    std::size_t oriented_width = width, oriented_height = height;
    ApplyImageOrientation(pixels, oriented_width, oriented_height, ReadOrientation(frame.Get()));
    return {{static_cast<int>(oriented_width), static_cast<int>(oriented_height)}, std::move(pixels)};
}
}
