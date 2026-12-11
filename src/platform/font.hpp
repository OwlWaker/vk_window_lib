#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace vk_window_lib
{
// Baseline position and line spacing metrics provided by the font.
struct LineMetrics
{
    // Ascent height measured upward from the baseline.
    float ascent = 0.0f;
    // Descent distance measured downward from the baseline.
    float descent = 0.0f;
    // Additional spacing between adjacent lines beyond ascent and descent.
    float line_gap = 0.0f;
};

// Distinguishes Unicode codepoints from shaped glyphs that carry a face index.
class GlyphKey
{
  public:
    // Distinguishes Unicode codepoints from shaped glyphs that carry a face index.
    GlyphKey() = default;

    // Returns whether the key comes from a shaped font glyph.
    bool IsShaped() const noexcept;

    // Returns the face index of the shaped glyph.
    uint8_t GetFaceIndex() const noexcept;
    // Returns the Unicode scalar of a codepoint key.
    unsigned int GetCodepoint() const noexcept;
    // Returns the font glyph ID of a shaped key.
    unsigned int GetGlyphId() const noexcept;
    // Returns the cache key shared by all subpixel phases.
    uint64_t Value() const noexcept;

    // Builds a cache key for a standalone Unicode codepoint.
    static GlyphKey FromCodepoint(unsigned int codepoint) noexcept;
    // Builds a cache key for a shaped glyph of the given face.
    static GlyphKey FromShapedGlyph(uint8_t face_index, unsigned int glyph_id) noexcept;

  private:
    static constexpr uint64_t kShapedBit = uint64_t{1} << 40;

    // Distinguishes Unicode codepoints from shaped glyphs that carry a face index.
    explicit GlyphKey(uint64_t value) noexcept;

    uint64_t value_ = 0;
};

// Rasterization result and pixel offsets relative to the shaping pen position.
struct RasterGlyph
{
    int width = 0;
    int height = 0;
    // Pixel offset of the bitmap's left edge from the horizontal pen position.
    int offset_x = 0;
    // Pixel offset of the bitmap's top edge from the baseline, positive downward.
    int offset_y = 0;
    // Single-channel coverage bytes packed tightly by row.
    std::vector<unsigned char> pixels{};
    // Whether the font contains a usable glyph. A blank glyph without ink can still be valid.
    bool available = false;
};

// A shaped glyph and its pixel position relative to the line origin and baseline.
struct ShapedGlyph
{
    GlyphKey key;
    float x = 0;
    float y = 0;
};

// Glyph draw order, positions and advance width for one line.
struct TextLayout
{
    std::vector<ShapedGlyph> glyphs;
    float width = 0.0f;

    // Collects the distinct codepoint and shaped glyph keys on first use. Pass the source text of this layout.
    std::span<const GlyphKey> GetRequiredGlyphs(std::string_view text) const;

  private:
    mutable std::optional<std::vector<GlyphKey>> required_glyphs_;
};

// Handles fonts, shaping and bitmaps through the platform font engine.
class FontSource
{
  public:
    // Handles fonts, shaping and bitmaps through the platform font engine.
    explicit FontSource(std::string_view path);
    ~FontSource();

    // Reads the ascent, descent and additional line gap for the given pixel size.
    LineMetrics GetLineMetrics(int size) const;
    // Rasterizes a single-channel coverage bitmap for one glyph at a pixel size and horizontal fractional offset.
    RasterGlyph Rasterize(GlyphKey key, int size, float shift) const;
    // Shapes one line of UTF-8 at a pixel size, preserving fallback fonts and glyph positions.
    TextLayout Shape(std::string_view text, int size) const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

bool IsVariationSelector(unsigned int cp);

// Decodes one codepoint from a bounded byte range.
// `s` — Starting byte.
// `end` — Exclusive end of the byte range.
// `cp` — Decoded scalar; U+FFFD when the input is invalid.
// Returns the position where the next decode should start.
const char* DecodeUtf8(const char* s, const char* end, unsigned int* cp);
}
