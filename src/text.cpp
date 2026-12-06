#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>

#include <vk_window_lib/errors.hpp>

#include "text.hpp"
#include "vulkan/resources.hpp"

namespace vk_window_lib
{
// Releases an owning reference created or explicitly retained by Core Foundation.
template <typename T> struct CFReleaseObject
{
    void operator()(const T* object) const noexcept
    {
        if (object) CFRelease(object);
    }
};
typedef std::unique_ptr<const __CTFont, CFReleaseObject<__CTFont>> FontHandle;

static bool IsVariationSelector(unsigned int cp)
{
    return (cp >= 0x180b && cp <= 0x180d) || cp == 0x180f || (cp >= 0xfe00 && cp <= 0xfe0f) || (cp >= 0xe0100 && cp <= 0xe01ef);
}

static CFIndex Encode(unsigned int cp, UniChar* text)
{
    if (cp <= 0xffff)
    {
        text[0] = static_cast<UniChar>(cp);
        return 1;
    }
    cp -= 0x10000;
    text[0] = static_cast<UniChar>(0xd800 + (cp >> 10));
    text[1] = static_cast<UniChar>(0xdc00 + (cp & 0x3ff));
    return 2;
}

static CGGlyph Glyph(CTFontRef font, unsigned int cp)
{
    UniChar text[2]{};
    CGGlyph glyphs[2]{};
    const CFIndex length = Encode(cp, text);
    CTFontGetGlyphsForCharacters(font, text, glyphs, length);
    return glyphs[0];
}

static FontHandle LoadFontFile(std::string_view path)
{
    std::unique_ptr<const __CFURL, CFReleaseObject<__CFURL>> url(
        CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8*>(path.data()), static_cast<CFIndex>(path.size()), false));

    if (!url) return {};

    std::unique_ptr<const __CFArray, CFReleaseObject<__CFArray>> descriptors(CTFontManagerCreateFontDescriptorsFromURL(url.get()));

    if (!descriptors || CFArrayGetCount(descriptors.get()) == 0) return {};

    const auto descriptor = static_cast<CTFontDescriptorRef>(CFArrayGetValueAtIndex(descriptors.get(), 0));
    return FontHandle(CTFontCreateWithFontDescriptor(descriptor, 1000, nullptr));
}

struct CoreTextFontSource::Impl
{
    explicit Impl(std::string_view path) : faces_(1)
    {
        FontHandle font;

        if (path.empty()) font.reset(CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, 0, nullptr));

        else font = LoadFontFile(path);

        if (!font && path.empty()) throw FontLoadError("Cannot load the system UI font");

        if (!font) throw FontLoadError("Cannot load font: " + std::string(path));

        // Use design units for the reference font so metrics and shaping share the same scale.
        faces_[0].font.reset(CTFontCreateCopyWithAttributes(font.get(), CTFontGetUnitsPerEm(font.get()), nullptr, nullptr));

        if (!faces_[0].font) throw FontLoadError("Cannot create the reference font");

        faces_[0].height = CTFontGetAscent(faces_[0].font.get()) + CTFontGetDescent(faces_[0].font.get());

        if (!(faces_[0].height > 0)) throw FontLoadError("Font has invalid vertical metrics");
    }
    uint8_t FaceForCodepoint(unsigned int cp) const
    {
        if (const auto it = codepoint_faces_.find(cp); it != codepoint_faces_.end()) return it->second;

        uint8_t face = 0;
        if (!Glyph(faces_[0].font.get(), cp))
        {
            UniChar characters[2]{};
            const CFIndex length = Encode(cp, characters);
            std::unique_ptr<const __CFString, CFReleaseObject<__CFString>> string(CFStringCreateWithCharacters(nullptr, characters, length));
            FontHandle fallback(CTFontCreateForString(faces_[0].font.get(), string.get(), CFRangeMake(0, length)));

            if (fallback && Glyph(fallback.get(), cp)) face = RegisterFont(fallback.get());
        }
        if (codepoint_faces_.size() >= 8192) codepoint_faces_.erase(codepoint_faces_.begin());

        codepoint_faces_.emplace(cp, face);
        return face;
    }
    LineMetrics GetLineMetrics(int size) const
    {
        const auto& [font, height] = faces_[0];
        const float scale = static_cast<float>(size / height);
        return {static_cast<float>(std::lround(CTFontGetAscent(font.get()))) * scale,
                static_cast<float>(std::lround(CTFontGetDescent(font.get()))) * scale,
                static_cast<float>(std::lround(CTFontGetLeading(font.get()))) * scale};
    }
    TextLayout Shape(std::string_view text, int size) const
    {
        TextLayout result;

        if (text.empty()) return result;

        std::vector<UniChar> characters;
        std::vector<unsigned int> codepoints;
        const char* cursor = text.data();
        const char* end = cursor + text.size();
        while (cursor != end)
        {
            unsigned int cp;
            cursor = DecodeUtf8(cursor, end, &cp);
            UniChar encoded[2]{};
            const auto count = Encode(cp, encoded);
            for (CFIndex i = 0; i < count; ++i)
            {
                characters.push_back(encoded[i]);
                // Maps back to codepoints using the UTF-16 lead unit's position; the second unit of a surrogate pair stays as a sentinel.
                unsigned int codepoint = 0;

                if (i == 0) codepoint = cp;

                codepoints.push_back(codepoint);
            }
        }
        std::unique_ptr<const __CFString, CFReleaseObject<__CFString>> string(
            CFStringCreateWithCharacters(nullptr, characters.data(), static_cast<CFIndex>(characters.size())));
        const void* keys[]{kCTFontAttributeName};
        const void* values[]{faces_[0].font.get()};
        std::unique_ptr<const __CFDictionary, CFReleaseObject<__CFDictionary>> attributes(
            CFDictionaryCreate(nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
        std::unique_ptr<const __CFAttributedString, CFReleaseObject<__CFAttributedString>> attributed(
            CFAttributedStringCreate(nullptr, string.get(), attributes.get()));
        std::unique_ptr<const __CTLine, CFReleaseObject<__CTLine>> line(CTLineCreateWithAttributedString(attributed.get()));

        if (!line) throw FontLayoutError("Cannot shape text");

        // The whole line uses the primary font's scale so fallback glyphs and spacing keep CoreText's relative layout.
        const float scale = static_cast<float>(size / faces_[0].height);
        result.width = static_cast<float>(CTLineGetTypographicBounds(line.get(), nullptr, nullptr, nullptr)) * scale;
        const auto runs = CTLineGetGlyphRuns(line.get());
        for (CFIndex i = 0; i < CFArrayGetCount(runs); ++i)
        {
            const auto run = static_cast<CTRunRef>(CFArrayGetValueAtIndex(runs, i));
            const auto run_font = static_cast<CTFontRef>(CFDictionaryGetValue(CTRunGetAttributes(run), kCTFontAttributeName));
            const auto face = RegisterFont(run_font);
            const auto count = CTRunGetGlyphCount(run);
            std::vector<CGGlyph> glyphs(count);
            std::vector<CGPoint> positions(count);
            std::vector<CFIndex> indices(count);
            CTRunGetGlyphs(run, CFRangeMake(0, 0), glyphs.data());
            CTRunGetPositions(run, CFRangeMake(0, 0), positions.data());
            CTRunGetStringIndices(run, CFRangeMake(0, 0), indices.data());
            for (CFIndex j = 0; j < count; ++j)
            {
                auto key = GlyphKey::FromShapedGlyph(face, glyphs[j]);
                // Results from the primary font that match the codepoint's original glyph can reuse existing atlas entries.
                if (face == 0 && indices[j] >= 0 && static_cast<std::size_t>(indices[j]) < codepoints.size())
                {
                    const auto cp = codepoints[indices[j]];

                    if (cp != 0 && !IsVariationSelector(cp) && Glyph(faces_[0].font.get(), cp) == glyphs[j]) key = GlyphKey::FromCodepoint(cp);
                }
                result.glyphs.push_back({key, static_cast<float>(positions[j].x) * scale, -static_cast<float>(positions[j].y) * scale});
            }
        }
        return result;
    }
    RasterGlyph Rasterize(GlyphKey key, int size, float shift) const
    {
        const bool shaped = key.IsShaped();

        // Variation selectors only affect shaping, so codepoint-only caches need no bitmap. Glyphs chosen by shaping are rasterized by glyph ID.
        if (!shaped && IsVariationSelector(key.GetCodepoint())) return {.available = true};

        uint8_t face = 0;

        if (shaped) face = key.GetFaceIndex();
        else face = FaceForCodepoint(key.GetCodepoint());

        const auto base = faces_[face].font.get();
        // Shaped items scale with the primary font and standalone codepoints with their actual font; the size cache distinguishes both cases.
        const uint64_t size_key = (uint64_t(face) << 33) | (uint64_t(shaped) << 32) | uint32_t(size);
        auto it = sized_fonts_.find(size_key);
        if (it == sized_fonts_.end())
        {
            uint8_t font_slot = face;

            if (shaped) font_slot = 0;

            const float scale = static_cast<float>(size / faces_[font_slot].height);
            FontHandle sized(CTFontCreateCopyWithAttributes(base, CTFontGetSize(base) * scale, nullptr, nullptr));

            if (!sized) throw FontLoadError("Cannot size font");

            if (sized_fonts_.size() >= 32)
            {
                sized_fonts_.erase(size_order_.front());
                size_order_.pop_front();
            }
            it = sized_fonts_.emplace(size_key, std::move(sized)).first;
            size_order_.push_back(size_key);
        }
        const auto& font = it->second;

        if (!font) throw FontLoadError("Cannot size font");

        CGGlyph glyph = Glyph(font.get(), key.GetCodepoint());

        if (shaped) glyph = static_cast<CGGlyph>(key.GetGlyphId());

        if (!glyph) return {};

        const CGRect bounds = CTFontGetBoundingRectsForGlyphs(font.get(), kCTFontOrientationHorizontal, &glyph, nullptr, 1);

        if (CGRectIsEmpty(bounds)) return {.available = true};

        const double x0 = std::floor(CGRectGetMinX(bounds) + shift);
        const double x1 = std::ceil(CGRectGetMaxX(bounds) + shift);
        const double y0 = std::floor(CGRectGetMinY(bounds));
        const double y1 = std::ceil(CGRectGetMaxY(bounds));
        if (!std::isfinite(x0) || !std::isfinite(x1) || !std::isfinite(y0) || !std::isfinite(y1) || x0 < std::numeric_limits<int>::min() ||
            x1 > std::numeric_limits<int>::max() || y0 < -double(std::numeric_limits<int>::max()) || y1 > std::numeric_limits<int>::max() ||
            x1 - x0 > 16384 || y1 - y0 > 16384)
        {
            throw FontRasterizationError("Glyph bitmap exceeds supported dimensions");
        }
        RasterGlyph result{.available = true};
        result.offset_x = static_cast<int>(x0);
        // Atlas space starts at the top and counts downward from the baseline, so the negated glyph top bound is used.
        result.offset_y = -static_cast<int>(y1);
        result.width = static_cast<int>(x1 - x0);
        result.height = static_cast<int>(y1 - y0);
        result.pixels.resize(static_cast<std::size_t>(result.width) * result.height);
        // Uses a one-byte-per-pixel alpha image that uploads directly into the R8 glyph atlas.
        std::unique_ptr<CGContext, decltype(&CGContextRelease)> context(
            CGBitmapContextCreate(result.pixels.data(), result.width, result.height, 8, result.width, nullptr, kCGImageAlphaOnly), CGContextRelease);

        if (!context) throw FontRasterizationError("Cannot allocate glyph bitmap context");

        CGContextSetShouldAntialias(context.get(), true);
        CGContextSetShouldSmoothFonts(context.get(), false);
        CGContextSetGrayFillColor(context.get(), 1, 1);
        const CGPoint position{shift - x0, -y0};
        CTFontDrawGlyphs(font.get(), &glyph, &position, 1, context.get());
        return result;
    }

  private:
    uint8_t RegisterFont(CTFontRef font) const
    {
        for (std::size_t i = 0; i < faces_.size(); ++i)
        {
            if (CFEqual(faces_[i].font.get(), font)) return static_cast<uint8_t>(i);
        }
        if (faces_.size() >= 256) throw FontCapacityError("Too many fallback fonts in one font source");

        FontHandle retained(static_cast<CTFontRef>(CFRetain(font)));
        const double height = CTFontGetAscent(font) + CTFontGetDescent(font);
        faces_.push_back({std::move(retained), height});
        return static_cast<uint8_t>(faces_.size() - 1);
    }
    struct Face
    {
        FontHandle font;
        double height = 0;
    };

    mutable std::vector<Face> faces_;
    mutable std::unordered_map<unsigned int, uint8_t> codepoint_faces_;
    mutable std::unordered_map<uint64_t, FontHandle> sized_fonts_;
    mutable std::deque<uint64_t> size_order_;
};

CoreTextFontSource::CoreTextFontSource(std::string_view path) : impl_(std::make_unique<Impl>(path)) {}

CoreTextFontSource::~CoreTextFontSource() = default;

LineMetrics CoreTextFontSource::GetLineMetrics(int size) const
{
    return impl_->GetLineMetrics(size);
}

RasterGlyph CoreTextFontSource::Rasterize(GlyphKey key, int size, float shift) const
{
    return impl_->Rasterize(key, size, shift);
}

TextLayout CoreTextFontSource::Shape(std::string_view text, int size) const
{
    return impl_->Shape(text, size);
}

GlyphKey::GlyphKey(uint64_t value) noexcept : value_(value) {}

bool GlyphKey::IsShaped() const noexcept
{
    return (value_ & kShapedBit) != 0;
}

uint8_t GlyphKey::GetFaceIndex() const noexcept
{
    return static_cast<uint8_t>(value_ >> 32);
}

unsigned int GlyphKey::GetCodepoint() const noexcept
{
    return static_cast<unsigned int>(value_);
}

unsigned int GlyphKey::GetGlyphId() const noexcept
{
    return static_cast<unsigned int>(value_);
}

uint64_t GlyphKey::Value() const noexcept
{
    return value_;
}

GlyphKey GlyphKey::FromCodepoint(unsigned int codepoint) noexcept
{
    return GlyphKey(codepoint);
}

GlyphKey GlyphKey::FromShapedGlyph(uint8_t face_index, unsigned int glyph_id) noexcept
{
    return GlyphKey(kShapedBit | (uint64_t{face_index} << 32) | glyph_id);
}

static const GlyphKey kNewlineGlyph = GlyphKey::FromCodepoint('\n');

[[noreturn]] static void ThrowUncachedGlyph(GlyphKey key, int pixel_size)
{
    char message[160];

    if (!key.IsShaped())
    {
        snprintf(message, sizeof(message), "Glyph U+%04X is not pre-cached for font size %d; call CacheText first", key.GetCodepoint(), pixel_size);
    }

    else snprintf(message, sizeof(message), "Shaped glyph is not pre-cached for font size %d; call CacheText with the complete text", pixel_size);

    throw GlyphCacheMissError(message);
}

[[noreturn]] static void ThrowUnavailableGlyph(GlyphKey key, int pixel_size)
{
    char message[160];

    if (!key.IsShaped())
    {
        snprintf(message, sizeof(message), "Glyph U+%04X is unavailable in the selected font for size %d", key.GetCodepoint(), pixel_size);
    }

    else snprintf(message, sizeof(message), "Shaped glyph is unavailable in the selected font for size %d", pixel_size);

    throw GlyphUnavailableError(message);
}

static std::string_view NextTextLine(std::string_view text, std::size_t& cursor)
{
    const auto start = cursor;
    const auto newline = text.find('\n', start);
    if (newline == std::string_view::npos)
    {
        cursor = text.size();
        return text.substr(start);
    }
    cursor = newline + 1;
    auto line = text.substr(start, newline - start);

    if (line.ends_with('\r')) line.remove_suffix(1);

    return line;
}

static void AppendUniqueGlyph(std::vector<GlyphKey>& keys, std::unordered_set<uint64_t>& seen, GlyphKey key)
{
    if (seen.insert(key.Value()).second) keys.push_back(key);
}

FontRenderer::FontRenderer(VulkanSharedResources& backend, const Canvas::Font& config) : backend_(backend), source_(config.path), config_(config) {}

const FontRenderer::SizeCache* FontRenderer::FindSize(int pixel_size) const
{
    const auto entry = sizes_.find(pixel_size);

    if (entry == sizes_.end()) return nullptr;

    return &entry->second;
}

const FontRenderer::Glyph* FontRenderer::FindGlyph(const SizeCache* cache, GlyphKey key, int phase)
{
    if (!cache) return nullptr;

    const auto entry = cache->glyphs.find(key.Value());

    if (entry == cache->glyphs.end()) return nullptr;

    return &entry->second[phase];
}

std::optional<GlyphKey> FontRenderer::FindMissingGlyph(const SizeCache* cache, std::span<const GlyphKey> keys)
{
    for (const auto key : keys)
    {
        if (!cache || !cache->glyphs.contains(key.Value())) return key;
    }
    return std::nullopt;
}

std::optional<GlyphKey> FontRenderer::FindMissingTextGlyph(const SizeCache* cache, std::string_view text, int pixel_size,
                                                           std::vector<std::shared_ptr<const TextLayout>>* line_layouts)
{
    if (text.find('\n') != std::string_view::npos && (!cache || !cache->glyphs.contains(kNewlineGlyph.Value()))) return kNewlineGlyph;

    for (std::size_t cursor = 0; cursor < text.size();)
    {
        const auto line = NextTextLine(text, cursor);

        std::shared_ptr<const TextLayout> layout;
        if (!line.empty())
        {
            layout = GetLayout(line, pixel_size);

            if (const auto missing = FindMissingGlyph(cache, layout->GetRequiredGlyphs(line))) return missing;
        }

        if (line_layouts) line_layouts->push_back(std::move(layout));
    }
    return std::nullopt;
}

bool FontRenderer::IsFontCached(std::string_view text, int pixel_size)
{
    if (text.empty()) return true;

    const auto* cache = FindSize(pixel_size);
    return cache && !FindMissingTextGlyph(cache, text, pixel_size);
}

std::vector<std::shared_ptr<const TextLayout>> FontRenderer::GetCachedLineLayouts(std::string_view text, int pixel_size)
{
    std::vector<std::shared_ptr<const TextLayout>> lines;

    if (const auto missing = FindMissingTextGlyph(FindSize(pixel_size), text, pixel_size, &lines)) ThrowUncachedGlyph(*missing, pixel_size);

    return lines;
}

void FontRenderer::CacheText(std::string_view text, int pixel_size)
{
    if (text.empty()) return;

    const auto existing = sizes_.find(pixel_size);
    if (existing != sizes_.end() && !FindMissingTextGlyph(&existing->second, text, pixel_size)) return;

    std::vector<GlyphKey> keys;
    {
        std::unordered_set<uint64_t> seen;

        if (text.find('\n') != std::string_view::npos) AppendUniqueGlyph(keys, seen, kNewlineGlyph);

        for (std::size_t cursor = 0; cursor < text.size();)
        {
            const auto line = NextTextLine(text, cursor);

            if (line.empty()) continue;

            const auto layout = GetLayout(line, pixel_size);
            for (const auto key : layout->GetRequiredGlyphs(line))
            {
                AppendUniqueGlyph(keys, seen, key);
            }
        }
    }

    // Copies the atlas cursors and glyph indices. New writes only use unpublished regions while the original indices stay readable.
    SizeCache candidate;

    if (existing != sizes_.end()) candidate = existing->second;

    AppendGlyphs(candidate, pixel_size, keys);

    // Completes the upload before replacing the queryable indices; on failure the published cache is kept.
    sizes_.insert_or_assign(pixel_size, std::move(candidate));
}

void FontRenderer::AppendGlyphs(SizeCache& cache, int pixel_size, std::span<const GlyphKey> keys)
{
    std::vector<GlyphUpload> uploads;
    for (const auto key : keys)
    {
        auto [entry, inserted] = cache.glyphs.try_emplace(key.Value());

        // LF and CRLF share a cache marker. Line breaks have no glyph bitmap.
        if (!inserted || key.Value() == kNewlineGlyph.Value()) continue;

        for (int phase = 0; phase < kFontSubpixelPhases; ++phase)
        {
            entry->second[phase] = PrepareGlyph(cache, pixel_size, key, phase, uploads);
        }
    }
    backend_.SubmitUploads(uploads);
}

FontRenderer::AtlasPlacement FontRenderer::ReserveAtlasRegion(SizeCache& cache, PixelSize bitmap_size)
{
    const auto [width, height] = bitmap_size;
    const int atlas_side = config_.atlas_size;
    if (width > atlas_side - 2 * kAtlasPadding || height > atlas_side - 2 * kAtlasPadding)
    {
        throw FontCapacityError("A glyph bitmap exceeds the atlas page size");
    }

    const int inner_edge = atlas_side - kAtlasPadding;
    std::size_t page_index = 0;
    for (; page_index < cache.pages.size(); ++page_index)
    {
        auto& page = cache.pages[page_index];
        if (page.next_x > inner_edge - width)
        {
            page.next_x = kAtlasPadding;
            page.row_y += page.row_height + kAtlasPadding;
            page.row_height = 0;
        }

        if (page.row_y <= inner_edge - height) break;
    }

    if (page_index == cache.pages.size()) cache.pages.push_back({backend_.CreateAtlas({atlas_side, atlas_side})});

    auto& page = cache.pages[page_index];
    const PixelRegion region{page.next_x, page.row_y, width, height};
    page.next_x += width + kAtlasPadding;
    page.row_height = std::max(page.row_height, height);
    return {page_index, region};
}

static bool GlyphHasAlpha(unsigned char alpha)
{
    return alpha != 0;
}

FontRenderer::Glyph FontRenderer::PrepareGlyph(SizeCache& cache, int pixel_size, GlyphKey key, int phase, std::vector<GlyphUpload>& uploads)
{
    const float shift = static_cast<float>(phase) / kFontSubpixelPhases;
    auto bitmap = source_.Rasterize(key, pixel_size, shift);
    const int width = bitmap.width;
    const int height = bitmap.height;

    // A glyph with no visible ink may have no bitmap; only a font completely lacking the glyph is an error.
    if (!bitmap.available) ThrowUnavailableGlyph(key, pixel_size);

    if (bitmap.pixels.empty() || width <= 0 || height <= 0) return {};

    const auto [page_index, region] = ReserveAtlasRegion(cache, {width, height});
    const float atlas_side = static_cast<float>(config_.atlas_size);
    Glyph glyph{.page = page_index,
                .u0 = static_cast<float>(region.x) / atlas_side,
                .v0 = static_cast<float>(region.y) / atlas_side,
                .u1 = static_cast<float>(region.x + width) / atlas_side,
                .v1 = static_cast<float>(region.y + height) / atlas_side,
                .width = width,
                .height = height,
                .offset_x = bitmap.offset_x,
                .offset_y = bitmap.offset_y};
    // Count only rows containing nonzero coverage, converting the result into a half-open range relative to the baseline.
    const auto first = std::find_if(bitmap.pixels.begin(), bitmap.pixels.end(), GlyphHasAlpha);
    if (first != bitmap.pixels.end())
    {
        const auto last = std::find_if(bitmap.pixels.rbegin(), bitmap.pixels.rend(), GlyphHasAlpha);
        glyph.ink_top = bitmap.offset_y + static_cast<int>((first - bitmap.pixels.begin()) / width);
        glyph.ink_bottom = bitmap.offset_y + height - static_cast<int>((last - bitmap.pixels.rbegin()) / width);
    }

    uploads.push_back({cache.pages[page_index].texture, region, std::move(bitmap.pixels)});
    return glyph;
}

void FontRenderer::RemoveTextCache(std::string_view text, int pixel_size)
{
    const auto entry = sizes_.find(pixel_size);

    if (text.empty() || entry == sizes_.end()) return;

    if (text.find('\n') != std::string_view::npos) entry->second.glyphs.erase(kNewlineGlyph.Value());

    // Remove shaped glyphs selected by the same text; a codepoint-only sweep cannot reach ligatures or fallback glyph IDs.
    for (std::size_t line_cursor = 0; line_cursor < text.size();)
    {
        const auto line = NextTextLine(text, line_cursor);

        if (line.empty()) continue;

        try
        {
            const auto layout = GetLayout(line, pixel_size);
            for (const auto key : layout->GetRequiredGlyphs(line))
            {
                entry->second.glyphs.erase(key.Value());
            }
        }
        catch (const FontError&)
        {
            // A failed layout still allows removal of this line's codepoint keys.
            for (const char *cursor = line.data(), *end = cursor + line.size(); cursor != end;)
            {
                unsigned int codepoint;
                cursor = DecodeUtf8(cursor, end, &codepoint);
                entry->second.glyphs.erase(GlyphKey::FromCodepoint(codepoint).Value());
            }
        }
    }

    if (entry->second.glyphs.empty()) sizes_.erase(entry);
}

std::span<const GlyphKey> TextLayout::GetRequiredGlyphs(std::string_view text) const
{
    if (required_glyphs_) return *required_glyphs_;

    std::vector<GlyphKey> keys;
    std::unordered_set<uint64_t> seen;
    const char* cursor = text.data();
    const char* end = cursor + text.size();
    while (cursor != end)
    {
        unsigned int cp;
        cursor = DecodeUtf8(cursor, end, &cp);
        AppendUniqueGlyph(keys, seen, GlyphKey::FromCodepoint(cp));
    }
    for (const auto& glyph : glyphs)
    {
        AppendUniqueGlyph(keys, seen, glyph.key);
    }
    return required_glyphs_.emplace(std::move(keys));
}

struct GlyphPosition
{
    int pixel_x = 0;
    int phase = 0;
};

template <bool AdvancePixel> GlyphPosition QuantizeGlyphPosition(float pen_x)
{
    int pixel_x = ToPixelCoordinate(std::floor(static_cast<double>(pen_x)));
    int phase = (int)floorf((pen_x - (float)pixel_x) * (float)kFontSubpixelPhases + 0.5f);
    // When rounding up to the next integer pixel, reset the phase to zero and advance the position if needed.
    if (phase >= kFontSubpixelPhases)
    {
        phase = 0;

        if constexpr (AdvancePixel) pixel_x = ToPixelCoordinate(static_cast<double>(pixel_x) + 1.0);
    }
    return {pixel_x, phase};
}

std::vector<TextRun> FontRenderer::BuildLineRuns(int pixel_size, float subpixel_x, const TextLayout& layout)
{
    const auto* cache = FindSize(pixel_size);
    std::vector<TextRun> runs;
    for (const auto& placed : layout.glyphs)
    {
        const auto [pixel_x, phase] = QuantizeGlyphPosition<true>(subpixel_x + placed.x);
        const int pixel_y = ToPixelCoordinate(std::round(placed.y));
        const auto* glyph = FindGlyph(cache, placed.key, phase);

        if (!glyph) ThrowUncachedGlyph(placed.key, pixel_size);

        if (glyph->width <= 0 || glyph->height <= 0) continue;

        const auto& texture = cache->pages[glyph->page].texture;

        if (runs.empty() || runs.back().texture != texture) runs.push_back({texture, {}});

        const float x0 = static_cast<float>(pixel_x) + static_cast<float>(glyph->offset_x);
        const float y0 = static_cast<float>(pixel_y) + static_cast<float>(glyph->offset_y);
        const float x1 = x0 + static_cast<float>(glyph->width);
        const float y1 = y0 + static_cast<float>(glyph->height);
        const TextureVertex quad[]{{x0, y0, glyph->u0, glyph->v0}, {x1, y0, glyph->u1, glyph->v0}, {x1, y1, glyph->u1, glyph->v1},
                                   {x0, y0, glyph->u0, glyph->v0}, {x1, y1, glyph->u1, glyph->v1}, {x0, y1, glyph->u0, glyph->v1}};
        auto& vertices = runs.back().vertices;
        vertices.insert(vertices.end(), std::begin(quad), std::end(quad));
    }
    return runs;
}

std::shared_ptr<const TextLayout> FontRenderer::GetLayout(std::string_view text, int font_pixel_size)
{
    const auto key = std::hash<std::string_view>{}(text) ^ (std::hash<int>{}(font_pixel_size) + 0x9e3779b9);
    const auto hit = layouts_.find(key);
    // The same hash may correspond to different text or font sizes. A layout can only be reused when both match.
    if (hit != layouts_.end() && hit->second.font_pixel_size == font_pixel_size && hit->second.text == text)
    {
        return hit->second.layout;
    }
    auto layout = std::make_shared<const TextLayout>(source_.Shape(text, font_pixel_size));
    if (text.size() <= kMaxCachedLayoutTextBytes && layout->glyphs.size() <= kMaxCachedLayoutGlyphs)
    {
        if (hit == layouts_.end() && layouts_.size() >= kMaxCachedLayouts) layouts_.erase(layouts_.begin());

        layouts_.insert_or_assign(key, CachedLayout{font_pixel_size, std::string(text), layout});
    }
    return layout;
}

float FontRenderer::GetTextWidth(std::string_view text, int pixel_size)
{
    if (text.empty()) return 0.0f;

    return GetLayout(text, pixel_size)->width;
}

TextInkBounds FontRenderer::GetTextInkBounds(std::string_view text, int pixel_size)
{
    if (text.empty()) return {};

    const auto layout = GetLayout(text, pixel_size);
    const auto* cache = FindSize(pixel_size);
    std::optional<GlyphKey> missing;

    if (text.find('\n') == std::string_view::npos) missing = FindMissingGlyph(cache, layout->GetRequiredGlyphs(text));

    else missing = FindMissingTextGlyph(cache, text, pixel_size);

    if (missing) ThrowUncachedGlyph(*missing, pixel_size);

    TextInkBounds bounds;
    bool has_ink = false;
    for (const auto& placed : layout->glyphs)
    {
        const int phase = QuantizeGlyphPosition<false>(placed.x).phase;
        const auto* glyph = FindGlyph(cache, placed.key, phase);

        if (!glyph) ThrowUncachedGlyph(placed.key, pixel_size);

        if (glyph->ink_top >= glyph->ink_bottom) continue;

        const float top = static_cast<float>(glyph->ink_top) + std::round(placed.y);
        const float bottom = static_cast<float>(glyph->ink_bottom) + std::round(placed.y);

        if (has_ink) bounds.top = std::min(bounds.top, top);
        else bounds.top = top;

        if (has_ink) bounds.bottom = std::max(bounds.bottom, bottom);
        else bounds.bottom = bottom;

        has_ink = true;
    }
    return bounds;
}

LineMetrics FontRenderer::GetLineMetrics(int pixel_size)
{
    return source_.GetLineMetrics(pixel_size);
}

static bool IsContinuation(unsigned char c)
{
    return (c & 0xC0) == 0x80;
}

const char* DecodeUtf8(const char* s, const char* end, unsigned int* cp)
{
    if (s == end)
    {
        *cp = 0xFFFD;
        return s;
    }

    unsigned char c = (unsigned char)*s++;
    if (c < 0x80)
    {
        *cp = c;
        return s;
    }

    int extra = 0;
    unsigned int value = 0;
    unsigned int minimum = 0;
    if ((c & 0xE0) == 0xC0)
    {
        extra = 1;
        value = c & 0x1Fu;
        minimum = 0x80u;
    }
    else if ((c & 0xF0) == 0xE0)
    {
        extra = 2;
        value = c & 0x0Fu;
        minimum = 0x800u;
    }
    else if ((c & 0xF8) == 0xF0)
    {
        extra = 3;
        value = c & 0x07u;
        minimum = 0x10000u;
    }
    else
    {
        *cp = 0xFFFD;
        return s;
    }

    for (int i = 0; i < extra; ++i)
    {
        // Replace the consumed invalid prefix, leaving the first non-continuation byte for the next call.
        if (s == end)
        {
            *cp = 0xFFFD;
            return s;
        }
        unsigned char next = (unsigned char)*s;
        if (!IsContinuation(next))
        {
            *cp = 0xFFFD;
            return s;
        }
        value = (value << 6) | (next & 0x3Fu);
        ++s;
    }

    if (value < minimum || value > 0x10FFFFu || (value >= 0xD800u && value <= 0xDFFFu))
    {
        *cp = 0xFFFD;
        return s;
    }

    *cp = value;
    return s;
}
}
