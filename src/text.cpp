#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <vk_window_lib/errors.hpp>

#include "text.hpp"
#include "vulkan/resources.hpp"

namespace vk_window_lib
{
bool IsVariationSelector(unsigned int cp)
{
    return (cp >= 0x180b && cp <= 0x180d) || cp == 0x180f || (cp >= 0xfe00 && cp <= 0xfe0f) || (cp >= 0xe0100 && cp <= 0xe01ef);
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
    const std::size_t start = cursor;
    const std::size_t newline = text.find('\n', start);
    if (newline == std::string_view::npos)
    {
        cursor = text.size();
        return text.substr(start);
    }
    cursor = newline + 1;
    std::string_view line = text.substr(start, newline - start);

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
    const decltype(sizes_)::const_iterator entry = sizes_.find(pixel_size);

    if (entry == sizes_.end()) return nullptr;

    return &entry->second;
}

const FontRenderer::Glyph* FontRenderer::FindGlyph(const SizeCache* cache, GlyphKey key, int phase)
{
    if (!cache) return nullptr;

    const decltype(cache->glyphs)::const_iterator entry = cache->glyphs.find(key.Value());

    if (entry == cache->glyphs.end()) return nullptr;

    return &entry->second[phase];
}

std::optional<GlyphKey> FontRenderer::FindMissingGlyph(const SizeCache* cache, std::span<const GlyphKey> keys)
{
    for (const GlyphKey key : keys)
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
        const std::string_view line = NextTextLine(text, cursor);

        std::shared_ptr<const TextLayout> layout;
        if (!line.empty())
        {
            layout = GetLayout(line, pixel_size);

            if (const std::optional<GlyphKey> missing = FindMissingGlyph(cache, layout->GetRequiredGlyphs(line))) return missing;
        }

        if (line_layouts) line_layouts->push_back(std::move(layout));
    }
    return std::nullopt;
}

bool FontRenderer::IsFontCached(std::string_view text, int pixel_size)
{
    if (text.empty()) return true;

    const FontRenderer::SizeCache* cache = FindSize(pixel_size);
    return cache && !FindMissingTextGlyph(cache, text, pixel_size);
}

std::vector<std::shared_ptr<const TextLayout>> FontRenderer::GetCachedLineLayouts(std::string_view text, int pixel_size)
{
    std::vector<std::shared_ptr<const TextLayout>> lines;

    const std::optional<GlyphKey> missing = FindMissingTextGlyph(FindSize(pixel_size), text, pixel_size, &lines);

    if (missing) ThrowUncachedGlyph(*missing, pixel_size);

    return lines;
}

void FontRenderer::CacheText(std::string_view text, int pixel_size)
{
    if (text.empty()) return;

    const decltype(sizes_)::iterator existing = sizes_.find(pixel_size);
    if (existing != sizes_.end() && !FindMissingTextGlyph(&existing->second, text, pixel_size)) return;

    std::vector<GlyphKey> keys;
    {
        std::unordered_set<uint64_t> seen;

        if (text.find('\n') != std::string_view::npos) AppendUniqueGlyph(keys, seen, kNewlineGlyph);

        for (std::size_t cursor = 0; cursor < text.size();)
        {
            const std::string_view line = NextTextLine(text, cursor);

            if (line.empty()) continue;

            const std::shared_ptr<const TextLayout> layout = GetLayout(line, pixel_size);
            for (const GlyphKey key : layout->GetRequiredGlyphs(line))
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
    for (const GlyphKey key : keys)
    {
        const std::pair<decltype(cache.glyphs)::iterator, bool> insertion = cache.glyphs.try_emplace(key.Value());

        // LF and CRLF share a cache marker. Line breaks have no glyph bitmap.
        if (!insertion.second || key.Value() == kNewlineGlyph.Value()) continue;

        for (int phase = 0; phase < kFontSubpixelPhases; ++phase)
        {
            insertion.first->second[phase] = PrepareGlyph(cache, pixel_size, key, phase, uploads);
        }
    }
    backend_.SubmitUploads(uploads);
}

FontRenderer::AtlasPlacement FontRenderer::ReserveAtlasRegion(SizeCache& cache, PixelSize bitmap_size)
{
    const int width = bitmap_size.width, height = bitmap_size.height;
    const int atlas_side = config_.atlas_size;
    if (width > atlas_side - 2 * kAtlasPadding || height > atlas_side - 2 * kAtlasPadding)
    {
        throw FontCapacityError("A glyph bitmap exceeds the atlas page size");
    }

    const int inner_edge = atlas_side - kAtlasPadding;
    std::size_t page_index = 0;
    for (; page_index < cache.pages.size(); ++page_index)
    {
        AtlasPage& page = cache.pages[page_index];
        if (page.next_x > inner_edge - width)
        {
            page.next_x = kAtlasPadding;
            page.row_y += page.row_height + kAtlasPadding;
            page.row_height = 0;
        }

        if (page.row_y <= inner_edge - height) break;
    }

    if (page_index == cache.pages.size()) cache.pages.push_back({backend_.CreateAtlas({atlas_side, atlas_side})});

    AtlasPage& page = cache.pages[page_index];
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
    RasterGlyph bitmap = source_.Rasterize(key, pixel_size, shift);
    const int width = bitmap.width;
    const int height = bitmap.height;

    // A glyph with no visible ink may have no bitmap; only a font completely lacking the glyph is an error.
    if (!bitmap.available) ThrowUnavailableGlyph(key, pixel_size);

    if (bitmap.pixels.empty() || width <= 0 || height <= 0) return {};

    const AtlasPlacement placement = ReserveAtlasRegion(cache, {width, height});
    const std::size_t page_index = placement.page_index;
    const PixelRegion& region = placement.region;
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
    const std::vector<std::uint8_t>::iterator first = std::find_if(bitmap.pixels.begin(), bitmap.pixels.end(), GlyphHasAlpha);
    if (first != bitmap.pixels.end())
    {
        const std::vector<std::uint8_t>::reverse_iterator last = std::find_if(bitmap.pixels.rbegin(), bitmap.pixels.rend(), GlyphHasAlpha);
        glyph.ink_top = bitmap.offset_y + static_cast<int>((first - bitmap.pixels.begin()) / width);
        glyph.ink_bottom = bitmap.offset_y + height - static_cast<int>((last - bitmap.pixels.rbegin()) / width);
    }

    uploads.push_back({cache.pages[page_index].texture, region, std::move(bitmap.pixels)});
    return glyph;
}

void FontRenderer::RemoveTextCache(std::string_view text, int pixel_size)
{
    const decltype(sizes_)::iterator entry = sizes_.find(pixel_size);

    if (text.empty() || entry == sizes_.end()) return;

    if (text.find('\n') != std::string_view::npos) entry->second.glyphs.erase(kNewlineGlyph.Value());

    // Remove shaped glyphs selected by the same text; a codepoint-only sweep cannot reach ligatures or fallback glyph IDs.
    for (std::size_t line_cursor = 0; line_cursor < text.size();)
    {
        const std::string_view line = NextTextLine(text, line_cursor);

        if (line.empty()) continue;

        try
        {
            const std::shared_ptr<const TextLayout> layout = GetLayout(line, pixel_size);
            for (const GlyphKey key : layout->GetRequiredGlyphs(line))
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
    for (const ShapedGlyph& glyph : glyphs)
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
    const FontRenderer::SizeCache* cache = FindSize(pixel_size);
    std::vector<TextRun> runs;
    for (const ShapedGlyph& placed : layout.glyphs)
    {
        const GlyphPosition position = QuantizeGlyphPosition<true>(subpixel_x + placed.x);
        const int pixel_y = ToPixelCoordinate(std::round(placed.y));
        const FontRenderer::Glyph* glyph = FindGlyph(cache, placed.key, position.phase);

        if (!glyph) ThrowUncachedGlyph(placed.key, pixel_size);

        if (glyph->width <= 0 || glyph->height <= 0) continue;

        const std::shared_ptr<VulkanTexture>& texture = cache->pages[glyph->page].texture;

        if (runs.empty() || runs.back().texture != texture) runs.push_back({texture, {}});

        const float x0 = static_cast<float>(position.pixel_x) + static_cast<float>(glyph->offset_x);
        const float y0 = static_cast<float>(pixel_y) + static_cast<float>(glyph->offset_y);
        const float x1 = x0 + static_cast<float>(glyph->width);
        const float y1 = y0 + static_cast<float>(glyph->height);
        const TextureVertex quad[]{{x0, y0, glyph->u0, glyph->v0}, {x1, y0, glyph->u1, glyph->v0}, {x1, y1, glyph->u1, glyph->v1},
                                   {x0, y0, glyph->u0, glyph->v0}, {x1, y1, glyph->u1, glyph->v1}, {x0, y1, glyph->u0, glyph->v1}};
        std::vector<TextureVertex>& vertices = runs.back().vertices;
        vertices.insert(vertices.end(), std::begin(quad), std::end(quad));
    }
    return runs;
}

std::shared_ptr<const TextLayout> FontRenderer::GetLayout(std::string_view text, int font_pixel_size)
{
    const std::size_t key = std::hash<std::string_view>{}(text) ^ (std::hash<int>{}(font_pixel_size) + 0x9e3779b9);
    const decltype(layouts_)::iterator hit = layouts_.find(key);
    // The same hash may correspond to different text or font sizes. A layout can only be reused when both match.
    if (hit != layouts_.end() && hit->second.font_pixel_size == font_pixel_size && hit->second.text == text)
    {
        return hit->second.layout;
    }
    std::shared_ptr<const TextLayout> layout = std::make_shared<const TextLayout>(source_.Shape(text, font_pixel_size));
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

    const std::shared_ptr<const TextLayout> layout = GetLayout(text, pixel_size);
    const FontRenderer::SizeCache* cache = FindSize(pixel_size);
    std::optional<GlyphKey> missing;

    if (text.find('\n') == std::string_view::npos) missing = FindMissingGlyph(cache, layout->GetRequiredGlyphs(text));

    else missing = FindMissingTextGlyph(cache, text, pixel_size);

    if (missing) ThrowUncachedGlyph(*missing, pixel_size);

    TextInkBounds bounds;
    bool has_ink = false;
    for (const ShapedGlyph& placed : layout->glyphs)
    {
        const int phase = QuantizeGlyphPosition<false>(placed.x).phase;
        const FontRenderer::Glyph* glyph = FindGlyph(cache, placed.key, phase);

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
