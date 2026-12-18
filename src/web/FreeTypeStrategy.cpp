#include <iostream>
#include <cstdint>
#include "math.h"
#include "FreeTypeStrategy.h"

// EMSCRIPTEN WASM
#include <emscripten.h>

// FREETYPE
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MODULE_H

// HARFBUZZ
#include <hb.h>
#include <hb-ft.h>

/*
    How far, in pixels, the signed distance fields of bordered glyphs reach
    past each glyph's edge. FreeType's default is 8 and its largest is 32.
    An outline can only be as wide as the spread, and charts draw a 10 pixel
    clear area around labels over patterns, times the interface scale, so
    the largest is used. It must equal the standard library's
    FontManager:DISTANCE_FIELD_SPREAD, which the bordered font shaders use.
*/
#define SDF_SPREAD 32

FT_Library library;
FT_Face face;
FT_Error error;
FT_GlyphSlot glyph;
// The shaper for face, made by CreateShaperC, or null.
hb_font_t* shaper = nullptr;

int InitializeFreeTypeC() {
    // Initialize FreeType
    error = FT_Init_FreeType(&library);
    if (error) {
        std::cerr << "Error initializing FreeType" << std::endl;
    }
    else {
        // Both SDF renderers: "bsdf" makes fields from bitmaps, as
        // loadSDFCharC does, and "sdf" from outlines.
        FT_Int spread = SDF_SPREAD;
        FT_Property_Set(library, "bsdf", "spread", &spread);
        FT_Property_Set(library, "sdf", "spread", &spread);
    }

    return error;
}

// faceIndex picks the face of a TrueType collection (.ttc), from 0.
int LoadFontC(char* font, int faceIndex)
{
    // Load font
    error = FT_New_Face(library, font, (FT_Long)faceIndex, &face);
    if (error == FT_Err_Unknown_File_Format) {
        std::cerr << "Font format is unsupported" << std::endl;
        return 1;
    }
    else if (error) {
        std::cerr << "Font file is missing or corrupted" << std::endl;
        return 1;
    }
    return 0;
}

int IsFontAvailableC(char* font)
{
    char arialFont[] = "Arial"; // Only using Arial right now...
    return strcmp(font, arialFont); // Return 1 (True) if font == 'Arial'
}

void SetSizeC(int size)
{
    error = FT_Set_Char_Size(face, size << 6, 0, 72, 0);
}

void SetAngleC(double angle)
{
    FT_Matrix matrix;

    matrix.xx = (FT_Fixed)(cos(angle) * 0x10000L);
    matrix.xy = (FT_Fixed)(-sin(angle) * 0x10000L);
    matrix.yx = (FT_Fixed)(sin(angle) * 0x10000L);
    matrix.yy = (FT_Fixed)(cos(angle) * 0x10000L);

    FT_Set_Transform(face, &matrix, 0);
}


void DisposeC()
{
    FT_Done_Face(face);
}

// current and next are Unicode code points.
int GetKerningC(int current, int next)
{
    if (FT_HAS_KERNING(face)) {
        FT_Vector delta;
        FT_UInt current_index = FT_Get_Char_Index(face, (FT_ULong)current);
        FT_UInt next_index = FT_Get_Char_Index(face, (FT_ULong)next);
        FT_Get_Kerning(face, current_index, next_index,
            FT_KERNING_DEFAULT, &delta);
        return (int)(delta.x >> 6);
    } else
        return 0;
}

long GetUnderlinePositionC()
{
    return FT_MulFix(face->underline_position, face->size->metrics.y_scale);
}

long GetUnderlineThicknessC()
{
    return FT_MulFix(face->underline_thickness, face->size->metrics.y_scale);
}

int GetLineHeightC()
{
    return face->size->metrics.height;
}

int GetMaximumAscentC()
{
    return face->size->metrics.ascender;
}

int GetMaximumDescentC()
{
    return face->size->metrics.descender;
}

// codePoint is a full Unicode code point, so characters above U+FFFF load too.
int loadCharC(int codePoint)
{
    FT_ULong sym = (FT_ULong)codePoint;
    glyph = face->glyph;

    // If an error occurs during FT_Load_Char, return 1.
    error = FT_Load_Char(face, sym, FT_LOAD_RENDER);
    if (error) {
        std::cerr << "Error: FT_Load_Char " << error << std::endl;
        return 1;
    }
    else {
        return 0;
    }
}

// codePoint is a full Unicode code point, so characters above U+FFFF load too.
int loadSDFCharC(int codePoint)
{
    FT_ULong sym = (FT_ULong)codePoint;
    glyph = face->glyph;

    // If an error occurs during FT_Load_Char, return 1.
    error = FT_Load_Char(face, sym, FT_LOAD_DEFAULT);
    if (error) {
        std::cerr << "Error loading SDF: FT_Load_Char(FT_LOAD_DEFAULT) " << error << std::endl;
        return 1;
    }

    /*
    Before rendering to signed distance fields, render the bitmap normally.
    Rendering to bitmap before rendering to SDF forces Freetype to use an
    alternative SDF generating strategy (generation from the bitmap instead
    of from contour information). The bitmap strategy is more stable and more
    likely to work for arbitrary fonts.
    */
    error = FT_Render_Glyph(glyph, FT_RENDER_MODE_NORMAL);
    if (error)
    {
        std::cerr << "Error loading SDF: FT_Render_Glyph(FT_RENDER_MODE_NORMAL) " << error << std::endl;
        return 1;
    }

    error = FT_Render_Glyph(glyph, FT_RENDER_MODE_SDF);
    if (error)
    {
        std::cerr << "Error loading SDF: FT_Render_Glyph(FT_RENDER_MODE_SDF) " << error << std::endl;
        return 1;
    }

    return 0;
}

void getBitmapC(unsigned int output_ptr, int num_bytes) {
    // Get FreeType bitmap buffer
    unsigned char* buf = glyph->bitmap.buffer;
    // Set output pointer
    uint8_t* dst = (uint8_t*)output_ptr;
    // Write data to output
    for (int i = 0; i < num_bytes; i++) {
        dst[i] = (uint8_t)buf[i];
    }
}

int getBitmapDataC(int* bitmapData)
{
    bitmapData[0] = glyph->bitmap_left;
    bitmapData[1] = glyph->bitmap_top;
    bitmapData[2] = glyph->bitmap.rows;
    bitmapData[3] = glyph->bitmap.width;
    bitmapData[4] = glyph->advance.x;
    bitmapData[5] = glyph->advance.y;
    bitmapData[6] = glyph->bitmap.pitch;

    return 0;
}

int main() {
    return InitializeFreeTypeC();
}

int GetLastError()
{
    return (int)error;
}

/*
    Shaping, with HarfBuzz. Nothing above uses these: loadCharC and
    loadSDFCharC still load one glyph per character.
*/

// The most font features ShapeC takes, such as "-liga,-calt".
const unsigned int MAXIMUM_FEATURES = 16;

/*
    Reads font features separated by commas, such as "-liga,-calt", into
    list. Returns how many were read; any that HarfBuzz doesn't understand
    are skipped.
*/
static unsigned int ReadFeatures(const char* value, hb_feature_t* list, unsigned int maximum)
{
    unsigned int count = 0;
    if (value == nullptr)
        return 0;

    const char* start = value;
    while (*start != 0 && count < maximum)
    {
        const char* end = start;
        while (*end != 0 && *end != ',')
            end++;
        if (end > start && hb_feature_from_string(start, (int)(end - start), &list[count]))
            count++;
        start = (*end == ',') ? end + 1 : end;
    }
    return count;
}

/*
    Makes the shaper for the face LoadFontC opened. Dispose it with
    DisposeShaperC before DisposeC closes the face, since the shaper holds a
    reference to the face. Returns 0 if it was made, 1 if not.
*/
int CreateShaperC()
{
    DisposeShaperC();
    if (face == nullptr)
        return 1;
    shaper = hb_ft_font_create_referenced(face);
    return 0;
}

void DisposeShaperC()
{
    if (shaper != nullptr)
    {
        hb_font_destroy(shaper);
        shaper = nullptr;
    }
}

/*
    Shapes the part of text that starts at start and is length characters
    long. text holds total UTF-16 units, as JavaScript's strings do, and the
    text around that part is used as context.

    direction: 0 to guess from the text, 1 left to right, 2 right to left.
    language: a tag such as "ar" or "ja", or "" to guess.
    features: such as "-liga,-calt" to turn ligatures off, or "".

    Writes 6 numbers per glyph into result, which holds resultSize numbers:
    the glyph number (for loadGlyphC), the position in text of the first
    character it came from, the x and y advance, and the x and y offset.
    Distances are in 1/64 of a pixel, like getBitmapDataC's advance.

    Returns the number of glyphs, or minus that number if result is too small
    to hold them (call again with a larger array).
*/
int ShapeC(const uint16_t* text, int total, int start, int length, int direction, char* language, char* features, int* result, int resultSize)
{
    if (shaper == nullptr)
        return 0;
    // Picks up the size SetSizeC gave the face since the last call.
    hb_ft_font_changed(shaper);

    hb_buffer_t* buffer = hb_buffer_create();
    hb_buffer_add_utf16(buffer, text, total, (unsigned int)start, length);

    if (direction == 1)
        hb_buffer_set_direction(buffer, HB_DIRECTION_LTR);
    else if (direction == 2)
        hb_buffer_set_direction(buffer, HB_DIRECTION_RTL);

    if (language != nullptr && language[0] != 0)
        hb_buffer_set_language(buffer, hb_language_from_string(language, -1));

    // Fills in whatever is still unset: the script, direction and language.
    hb_buffer_guess_segment_properties(buffer);

    hb_feature_t list[MAXIMUM_FEATURES];
    unsigned int featureCount = ReadFeatures(features, list, MAXIMUM_FEATURES);
    hb_shape(shaper, buffer, list, featureCount);

    unsigned int count = 0;
    hb_glyph_info_t* info = hb_buffer_get_glyph_infos(buffer, &count);
    hb_glyph_position_t* position = hb_buffer_get_glyph_positions(buffer, &count);

    if (resultSize < (int)(count * 6))
    {
        hb_buffer_destroy(buffer);
        return -(int)count;
    }

    for (unsigned int i = 0; i < count; i++)
    {
        // After shaping, codepoint holds the glyph number, not a character.
        result[i * 6] = (int)info[i].codepoint;
        result[i * 6 + 1] = (int)info[i].cluster;
        result[i * 6 + 2] = (int)position[i].x_advance;
        result[i * 6 + 3] = (int)position[i].y_advance;
        result[i * 6 + 4] = (int)position[i].x_offset;
        result[i * 6 + 5] = (int)position[i].y_offset;
    }
    hb_buffer_destroy(buffer);
    return (int)count;
}

// As loadCharC, but by glyph number (from ShapeC) instead of by character.
int loadGlyphC(int glyphNumber)
{
    glyph = face->glyph;

    error = FT_Load_Glyph(face, (FT_UInt)glyphNumber, FT_LOAD_RENDER);
    if (error) {
        std::cerr << "Error: FT_Load_Glyph " << error << std::endl;
        return 1;
    }
    return 0;
}

// As loadSDFCharC, but by glyph number (from ShapeC) instead of by character.
int loadSDFGlyphC(int glyphNumber)
{
    glyph = face->glyph;

    error = FT_Load_Glyph(face, (FT_UInt)glyphNumber, FT_LOAD_DEFAULT);
    if (error) {
        std::cerr << "Error loading SDF: FT_Load_Glyph(FT_LOAD_DEFAULT) " << error << std::endl;
        return 1;
    }

    // Rendered normally first, then to signed distance fields, for the same
    // reason as in loadSDFCharC.
    error = FT_Render_Glyph(glyph, FT_RENDER_MODE_NORMAL);
    if (error)
    {
        std::cerr << "Error loading SDF: FT_Render_Glyph(FT_RENDER_MODE_NORMAL) " << error << std::endl;
        return 1;
    }

    error = FT_Render_Glyph(glyph, FT_RENDER_MODE_SDF);
    if (error)
    {
        std::cerr << "Error loading SDF: FT_Render_Glyph(FT_RENDER_MODE_SDF) " << error << std::endl;
        return 1;
    }

    return 0;
}