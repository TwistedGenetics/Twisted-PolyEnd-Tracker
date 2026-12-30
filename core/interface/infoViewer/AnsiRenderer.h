#ifndef INTERFACE_INFOVIEWER_ANSIRENDERER_H_
#define INTERFACE_INFOVIEWER_ANSIRENDERER_H_

#include <cstddef>
#include <cstdint>

namespace AnsiRenderer
{
static constexpr int kMaxCols = 100;
static constexpr int kDefaultCols = 80;
static constexpr int kMaxRows = 1000;
static constexpr int kGlyphWidth = 8;
static constexpr int kGlyphHeight = 16;
static constexpr int kVisibleRows = 24;
static constexpr int kViewportWidth = kMaxCols * kGlyphWidth;      // 800 px
static constexpr int kViewportHeight = kVisibleRows * kGlyphHeight; // 384 px
static constexpr uint32_t kFontBytes = 256 * kGlyphHeight;         // 4096 B

struct Cell
{
    uint8_t ch;   // 0..255 CP437 / Amiga glyph index
    uint8_t attr; // bits 0..3: fg (0..15), bits 4..7: bg (0..15)
};

struct SauceInfo
{
    bool present = false;
    uint16_t width = 0;
    uint16_t height = 0;
    bool iceColors = false;
    char fontName[23]{}; // 22-byte TInfoS + NUL
};

struct ParseResult
{
    int cols = kDefaultCols;
    int rows = 1;
    SauceInfo sauce{};
};

// Parse trailing SAUCE00 metadata (if present) and return body length excluding SAUCE/COMNT/0x1A.
size_t parseSauce(const uint8_t* data, size_t len, SauceInfo& outSauce);

// Returns true if raw buffer contains ANSI CSI escapes or 8-bit CP437/Amiga bytes (>= 0x80) that are not UTF-8 text.
bool looksLikeAnsiOrArt(const uint8_t* data, size_t len);

// Parse raw ANSI / CP437 / Amiga ASCII stream into a cols x rows cell grid.
// gridCapacity must hold at least kMaxCols * kMaxRows cells (or desired maxRows * cols).
ParseResult parse(const uint8_t* data, size_t len, Cell* grid, size_t gridCapacity);

// Render one text row (16 scanlines x 800 px RGB565 = 12,800 uint16_t) using a 4 KB 8x16 1-bit font.
void renderRowRgb565(const Cell* grid,
                     int cols,
                     int totalRows,
                     int rowIdx,
                     const uint8_t* font4k,
                     uint16_t* outPixels);

enum class Font : uint8_t { kTopaz, kVga, kPotNoodle, kMicroKnight, kMosoul };
// The one the file asks for. If it does not say: the PC's when it has the PC's blocks and lines, otherwise Topaz
Font fontFor(const char* sauceFontName, const uint8_t* data, size_t len);
const uint8_t* font(Font which);         // kFontBytes

// Make a text file (up to len bytes, text[len] must exist) fit the plain text screen, in place: ends at the first 0 or 0x1A,
// no control characters, and UTF-8 punctuation as the nearest plain character ('?' for what the screen has no sign for).
size_t toPlainText(char* text, size_t len);

} // namespace AnsiRenderer

#endif /* INTERFACE_INFOVIEWER_ANSIRENDERER_H_ */
