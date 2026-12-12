#include <cmath>
#include <exception>
#include <filesystem>
#include <limits>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <windows.h>
#include <dwrite_3.h>
#include <wrl/client.h>

#include <vk_window_lib/errors.hpp>

#include "platform/font.hpp"

namespace vk_window_lib
{
namespace
{
constexpr float kLayoutEm = 128.0f;

void CheckFont(HRESULT result)
{
    if (FAILED(result)) throw FontLoadError("Cannot load the DirectWrite font");
}

// The public layout splits on LF before shaping. Other hard separators occupy no ink inside a logical line.
bool IsLineControl(unsigned int cp)
{
    return (cp >= 0x0a && cp <= 0x0d) || cp == 0x85 || cp == 0x2028 || cp == 0x2029;
}

void AppendScalar(std::wstring& text, unsigned int cp)
{
    if (IsLineControl(cp)) cp = 0x200b;

    if (cp <= 0xffff) text.push_back(static_cast<wchar_t>(cp));

    else
    {
        cp -= 0x10000;
        text.push_back(static_cast<wchar_t>(0xd800 + (cp >> 10)));
        text.push_back(static_cast<wchar_t>(0xdc00 + (cp & 0x3ff)));
    }
}
}

struct FontSource::Impl
{
    struct Face
    {
        Microsoft::WRL::ComPtr<IDWriteFontFace5> font;
        float relative_size;
    };
    Microsoft::WRL::ComPtr<IDWriteFactory5> factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> format;
    DWRITE_FONT_METRICS metrics{};
    std::vector<Face> faces;
    std::unordered_map<unsigned int, GlyphKey> fallback;

    explicit Impl(std::string_view path)
    {
        CheckFont(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5), reinterpret_cast<IUnknown**>(factory.GetAddressOf())));
        Microsoft::WRL::ComPtr<IDWriteFontCollection> collection;
        Microsoft::WRL::ComPtr<IDWriteFontFamily> family;
        Microsoft::WRL::ComPtr<IDWriteFont> font;
        if (path.empty())
        {
            CheckFont(static_cast<IDWriteFactory*>(factory.Get())->GetSystemFontCollection(&collection));
            NONCLIENTMETRICSW ui{};
            ui.cbSize = sizeof(ui);

            if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ui), &ui, 0)) throw FontLoadError("Cannot query the Windows UI font");

            UINT32 index = 0;
            BOOL found = FALSE;
            CheckFont(collection->FindFamilyName(ui.lfMessageFont.lfFaceName, &index, &found));

            if (!found) CheckFont(collection->FindFamilyName(L"Segoe UI", &index, &found));

            if (!found) throw FontLoadError("Cannot find the Windows UI font");

            CheckFont(collection->GetFontFamily(index, &family));
            CheckFont(family->GetFirstMatchingFont(static_cast<DWRITE_FONT_WEIGHT>(ui.lfMessageFont.lfWeight), DWRITE_FONT_STRETCH_NORMAL,
                                                   DWRITE_FONT_STYLE_NORMAL, &font));
        }
        else
        {
            std::filesystem::path filename;
            try
            {
                filename = std::filesystem::absolute(std::filesystem::path(std::u8string(path.begin(), path.end())));
            }
            catch (const std::filesystem::filesystem_error&)
            {
                throw FontLoadError("Invalid UTF-8 font path");
            }
            Microsoft::WRL::ComPtr<IDWriteFontFile> file;
            Microsoft::WRL::ComPtr<IDWriteFontSetBuilder1> builder;
            Microsoft::WRL::ComPtr<IDWriteFontSet> set;
            Microsoft::WRL::ComPtr<IDWriteFontCollection1> local;
            CheckFont(factory->CreateFontFileReference(filename.c_str(), nullptr, &file));
            CheckFont(factory->CreateFontSetBuilder(&builder));
            CheckFont(builder->AddFontFile(file.Get()));
            CheckFont(builder->CreateFontSet(&set));
            CheckFont(factory->CreateFontCollectionFromFontSet(set.Get(), &local));
            collection = local;
            CheckFont(collection->GetFontFamily(0, &family));
            CheckFont(family->GetFont(0, &font));
        }

        Microsoft::WRL::ComPtr<IDWriteFontFace> primary;
        CheckFont(font->CreateFontFace(&primary));
        Register(primary.Get(), 1.0f);
        primary->GetMetrics(&metrics);

        if (!metrics.designUnitsPerEm || !(metrics.ascent + metrics.descent)) throw FontLoadError("Invalid font metrics");

        Microsoft::WRL::ComPtr<IDWriteLocalizedStrings> names;
        CheckFont(family->GetFamilyNames(&names));
        UINT32 length = 0;
        CheckFont(names->GetStringLength(0, &length));
        std::wstring name(length + 1, L'\0');
        CheckFont(names->GetString(0, name.data(), length + 1));
        wchar_t locale[LOCALE_NAME_MAX_LENGTH]{};

        if (!GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH)) throw FontLoadError("Cannot query the Windows text locale");

        CheckFont(factory->CreateTextFormat(name.c_str(), collection.Get(), font->GetWeight(), font->GetStyle(), font->GetStretch(), kLayoutEm,
                                            locale, &format));
        CheckFont(format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
    }

    uint8_t Register(IDWriteFontFace* face, float relative_size)
    {
        for (std::size_t i = 0; i < faces.size(); ++i)
        {
            if (faces[i].relative_size == relative_size && faces[i].font->Equals(face)) return static_cast<uint8_t>(i);
        }
        if (faces.size() >= 256) throw FontCapacityError("Too many fallback fonts in one font source");

        Microsoft::WRL::ComPtr<IDWriteFontFace5> entry;
        CheckFont(face->QueryInterface(IID_PPV_ARGS(&entry)));
        faces.push_back({std::move(entry), relative_size});
        return static_cast<uint8_t>(faces.size() - 1);
    }

    float EmSize(int size) const
    {
        return static_cast<float>(size) * metrics.designUnitsPerEm / (metrics.ascent + metrics.descent);
    }

    // Draw invokes this renderer synchronously to report positioned font runs. It never draws into a window.
    struct Collector final : IDWriteTextRenderer
    {
        Impl& source;
        TextLayout result;
        float scale;
        std::exception_ptr failure;
        Collector(Impl& owner, float layout_scale) : source(owner), scale(layout_scale) {}
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override
        {
            if (!out) return E_POINTER;

            *out = nullptr;

            if (id != __uuidof(IUnknown) && id != __uuidof(IDWritePixelSnapping) && id != __uuidof(IDWriteTextRenderer)) return E_NOINTERFACE;

            *out = static_cast<IDWriteTextRenderer*>(this);
            AddRef();
            return S_OK;
        }
        ULONG STDMETHODCALLTYPE AddRef() override
        {
            return 1;
        }
        ULONG STDMETHODCALLTYPE Release() override
        {
            return 1;
        }
        HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* value) noexcept override
        {
            *value = TRUE;
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* value) noexcept override
        {
            *value = {1, 0, 0, 1, 0, 0};
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, float* value) noexcept override
        {
            *value = 1;
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE DrawUnderline(void*, float, float, const DWRITE_UNDERLINE*, IUnknown*) noexcept override
        {
            return E_NOTIMPL;
        }
        HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, float, float, const DWRITE_STRIKETHROUGH*, IUnknown*) noexcept override
        {
            return E_NOTIMPL;
        }
        HRESULT STDMETHODCALLTYPE DrawInlineObject(void*, float, float, IDWriteInlineObject*, BOOL, BOOL, IUnknown*) noexcept override
        {
            return E_NOTIMPL;
        }
        HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, float x, float y, DWRITE_MEASURING_MODE, const DWRITE_GLYPH_RUN* run,
                                               const DWRITE_GLYPH_RUN_DESCRIPTION* description, IUnknown*) noexcept override
        {
            try
            {
                const uint8_t face = source.Register(run->fontFace, run->fontEmSize / kLayoutEm);
                // Reuse scalar entries for primary-font glyphs whose cluster starts with the same nominal glyph.
                std::vector<unsigned int> scalars;
                if (face == 0 && description && description->clusterMap)
                {
                    scalars.resize(run->glyphCount);
                    for (UINT32 c = 0; c < description->stringLength; ++c)
                    {
                        const UINT16 cluster = description->clusterMap[c];
                        unsigned int cp = description->string[c];
                        if (cp >= 0xd800 && cp <= 0xdbff && c + 1 < description->stringLength)
                        {
                            const unsigned int low = description->string[c + 1];
                            if (low >= 0xdc00 && low <= 0xdfff)
                            {
                                cp = 0x10000 + ((cp - 0xd800) << 10) + (low - 0xdc00);
                                ++c;
                            }
                        }
                        if (cluster < scalars.size() && !scalars[cluster]) scalars[cluster] = cp;
                    }
                }
                const bool rtl = (run->bidiLevel & 1) != 0;
                for (UINT32 i = 0; i < run->glyphCount; ++i)
                {
                    if (rtl) x -= run->glyphAdvances[i];

                    float dx = 0, dy = 0;
                    if (run->glyphOffsets)
                    {
                        dx = run->glyphOffsets[i].advanceOffset;
                        dy = run->glyphOffsets[i].ascenderOffset;
                    }
                    if (rtl) dx = -dx;

                    GlyphKey key = GlyphKey::FromShapedGlyph(face, run->glyphIndices[i]);
                    if (!scalars.empty() && scalars[i] && !IsVariationSelector(scalars[i]) && run->glyphIndices[i])
                    {
                        UINT16 nominal = 0;
                        CheckFont(run->fontFace->GetGlyphIndices(&scalars[i], 1, &nominal));

                        if (nominal == run->glyphIndices[i]) key = GlyphKey::FromCodepoint(scalars[i]);
                    }
                    result.glyphs.push_back({key, (x + dx) * scale, (y - dy) * scale});

                    if (!rtl) x += run->glyphAdvances[i];
                }
                return S_OK;
            }
            catch (...)
            {
                failure = std::current_exception();
                return E_FAIL;
            }
        }
    };

    TextLayout Shape(const std::wstring& text, int size)
    {
        if (text.empty()) return {};

        if (text.size() > UINT32_MAX) throw FontLayoutError("Text exceeds the DirectWrite length limit");

        Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
        if (FAILED(factory->CreateTextLayout(text.data(), static_cast<UINT32>(text.size()), format.Get(), 1.0e8f, 1.0e8f, &layout)))
        {
            throw FontLayoutError("Cannot shape text");
        }
        DWRITE_TEXT_METRICS dimensions{};
        DWRITE_LINE_METRICS line{};
        UINT32 count = 0;
        if (FAILED(layout->GetMetrics(&dimensions)) || FAILED(layout->GetLineMetrics(&line, 1, &count)))
        {
            throw FontLayoutError("Cannot measure the text line");
        }
        Collector collector(*this, EmSize(size) / kLayoutEm);
        const HRESULT result = layout->Draw(nullptr, &collector, 0, -line.baseline);

        if (collector.failure) std::rethrow_exception(collector.failure);

        if (FAILED(result)) throw FontLayoutError("Cannot position glyphs");

        collector.result.width = dimensions.widthIncludingTrailingWhitespace * collector.scale;
        return std::move(collector.result);
    }

    GlyphKey ResolveScalar(unsigned int cp)
    {
        UINT16 glyph = 0;
        CheckFont(faces[0].font->GetGlyphIndices(&cp, 1, &glyph));

        if (glyph) return GlyphKey::FromShapedGlyph(0, glyph);

        if (const decltype(fallback)::iterator it = fallback.find(cp); it != fallback.end()) return it->second;

        std::wstring text;
        AppendScalar(text, cp);
        const TextLayout layout = Shape(text, 16);
        GlyphKey key = GlyphKey::FromShapedGlyph(0, 0);

        if (!layout.glyphs.empty() && layout.glyphs.front().key.IsShaped()) key = layout.glyphs.front().key;

        if (fallback.size() >= 8192) fallback.erase(fallback.begin());

        fallback.emplace(cp, key);
        return key;
    }
};

FontSource::FontSource(std::string_view path) : impl_(std::make_unique<Impl>(path)) {}
FontSource::~FontSource() = default;

LineMetrics FontSource::GetLineMetrics(int size) const
{
    const DWRITE_FONT_METRICS& m = impl_->metrics;
    const float scale = static_cast<float>(size) / (m.ascent + m.descent);
    return {m.ascent * scale, m.descent * scale, m.lineGap * scale};
}

TextLayout FontSource::Shape(std::string_view text, int size) const
{
    std::wstring wide;
    const char* cursor = text.data();
    const char* end = cursor + text.size();
    while (cursor != end)
    {
        unsigned int cp;
        cursor = DecodeUtf8(cursor, end, &cp);
        AppendScalar(wide, cp);
    }
    return impl_->Shape(wide, size);
}

RasterGlyph FontSource::Rasterize(GlyphKey key, int size, float shift) const
{
    if (!key.IsShaped())
    {
        const unsigned int cp = key.GetCodepoint();

        if (IsVariationSelector(cp) || IsLineControl(cp) || cp == 0x200b || cp == 0x200c || cp == 0x200d) return {.available = true};

        key = impl_->ResolveScalar(cp);
    }
    const UINT16 glyph = static_cast<UINT16>(key.GetGlyphId());

    if (!glyph) return {};

    const Impl::Face& face = impl_->faces[key.GetFaceIndex()];
    const float advance = 0;
    const DWRITE_GLYPH_OFFSET offset{};
    DWRITE_GLYPH_RUN run{face.font.Get(), impl_->EmSize(size) * face.relative_size, 1, &glyph, &advance, &offset, FALSE, 0};
    Microsoft::WRL::ComPtr<IDWriteGlyphRunAnalysis> analysis;
    IDWriteFactory2* factory = static_cast<IDWriteFactory2*>(impl_->factory.Get());
    if (FAILED(factory->CreateGlyphRunAnalysis(&run, nullptr, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, DWRITE_MEASURING_MODE_NATURAL,
                                               DWRITE_GRID_FIT_MODE_DISABLED, DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE, shift, 0, &analysis)))
    {
        throw FontRasterizationError("Cannot analyze the glyph");
    }
    RECT bounds{};

    if (FAILED(analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_ALIASED_1x1, &bounds))) throw FontRasterizationError("Cannot measure glyph coverage");

    const int64_t width = int64_t(bounds.right) - bounds.left, height = int64_t(bounds.bottom) - bounds.top;

    if (width < 0 || height < 0 || width > 16384 || height > 16384) throw FontRasterizationError("Glyph bitmap exceeds supported dimensions");

    RasterGlyph result{.width = static_cast<int>(width),
                       .height = static_cast<int>(height),
                       .offset_x = static_cast<int>(bounds.left),
                       .offset_y = static_cast<int>(bounds.top),
                       .available = true};

    if (!width || !height) return result;

    result.pixels.resize(static_cast<std::size_t>(width * height));
    if (FAILED(analysis->CreateAlphaTexture(DWRITE_TEXTURE_ALIASED_1x1, &bounds, result.pixels.data(), static_cast<UINT32>(result.pixels.size()))))
    {
        throw FontRasterizationError("Cannot rasterize the glyph");
    }
    return result;
}
}
