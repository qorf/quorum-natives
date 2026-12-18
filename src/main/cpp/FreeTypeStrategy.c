#include "FreeTypeStrategy.h"
#include "math.h"
#include "jni.h"
#include <stdlib.h>

// #include "stdio.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MODULE_H
//#pragma comment(lib, "freetype255b64.lib")
//#include FT_CACHE_H
#include <hb.h>
#include <hb-ft.h>

FT_Library library;
FT_Face *face;
FT_Error error;

/*
    How far, in pixels, the signed distance fields of bordered glyphs reach
    past each glyph's edge. FreeType's default is 8 and its largest is 32.
    An outline can only be as wide as the spread, and charts draw a 10 pixel
    clear area around labels over patterns, times the interface scale, so
    the largest is used. It must equal the standard library's
    FontManager:DISTANCE_FIELD_SPREAD, which the bordered font shaders use.
*/
#define SDF_SPREAD 32

JNIEXPORT jlong JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_InitFreeType(JNIEnv * env, jobject clazz)
{
    error = FT_Init_FreeType(&library);
    if (error)
        return 0;

    /*
        Both SDF renderers: "bsdf" makes fields from bitmaps, as
        LoadSDFBitmap does, and "sdf" from outlines.
    */
    FT_Int spread = SDF_SPREAD;
    FT_Property_Set(library, "bsdf", "spread", &spread);
    FT_Property_Set(library, "sdf", "spread", &spread);
    
    return (jlong)&library;
}

/*
    Opens one face of a font file. faceIndex picks the face of a TrueType
    collection (.ttc), counting from 0; a file with one face uses 0.
    Returns 0 if FreeType can't open it; GetLastError gives FreeType's code.
*/
JNIEXPORT jlong JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_LoadFontC(JNIEnv * env, jobject jobj, jlong libHandle, jstring text, jint faceIndex)
{
    const char * path;
    
    face = (FT_Face *)malloc(sizeof(FT_Face));

    path = (*env)->GetStringUTFChars( env, text, NULL );
    
    FT_Library *lib = (FT_Library*)libHandle;
    
    error = FT_New_Face(*lib, path, (FT_Long)faceIndex, face);
    (*env)->ReleaseStringUTFChars(env, text, path);
    if (error)
    {
        free(face);
        face = NULL;
        return 0;
    }
    
    return (jlong)face;
}

/*
    The number of faces in the opened font's file: more than 1 for a
    TrueType collection (.ttc), 1 otherwise.
*/
JNIEXPORT jint JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_GetFaceCountC(JNIEnv * env, jobject jobj, jlong faceHandle)
{
    if (faceHandle == 0)
        return 0;
    FT_Face *f = (FT_Face*)faceHandle;
    return (jint)(*f)->num_faces;
}

JNIEXPORT void JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_SetSizeC(JNIEnv * env, jobject jobj, jlong faceHandle, jint size)
{
    long *ptr = (long*)faceHandle;
    FT_Face *f = (FT_Face*)ptr;
    
    error = FT_Set_Char_Size(*f, size << 6, 0, 72, 0);
}

JNIEXPORT void JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_SetAngleC(JNIEnv * env, jobject jobj, jlong faceHandle, jdouble jAngle)
{
    FT_Matrix matrix;
    
    matrix.xx = (FT_Fixed)( cos( jAngle ) * 0x10000L );
    matrix.xy = (FT_Fixed)(-sin( jAngle ) * 0x10000L );
    matrix.yx = (FT_Fixed)( sin( jAngle ) * 0x10000L );
    matrix.yy = (FT_Fixed)( cos( jAngle ) * 0x10000L );
    
    FT_Face *f = (FT_Face*)faceHandle;
    
    FT_Set_Transform(*f, &matrix, 0);
}

JNIEXPORT jobject JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_LoadBitmap(JNIEnv * env, jobject jobj, jlongArray bitmapData, jint sym, jlong faceHandle)
{
    /* sym is a full Unicode code point, so characters above U+FFFF load too. */
    FT_ULong symbol = (FT_ULong)sym;
    
    FT_Face *face = (FT_Face*)faceHandle;
    
    FT_GlyphSlot glyph = (*face)->glyph;
    
    // If an error occurs during FT_Load_Char, return null.
    if (FT_Load_Char(*face, symbol, FT_LOAD_RENDER))
        return NULL;
    
    jlong* data = (jlong*)(*env)->GetPrimitiveArrayCritical(env, bitmapData, 0);
    data[0] = glyph->bitmap_left;
    data[1] = glyph->bitmap_top;
    data[2] = glyph->bitmap.rows;
    data[3] = glyph->bitmap.width;
    data[4] = glyph->advance.x;
    data[5] = glyph->advance.y;
        
    (*env)->ReleasePrimitiveArrayCritical(env, bitmapData, data, 0);
    
    // If no error occurs, the bitmap must be retrieved and returned as a ByteBuffer.
    int size = glyph->bitmap.pitch;
    if (size < 0)
        size = -size;
    size *= glyph->bitmap.rows;
    
    // (*env)-> ?
    return (*env)->NewDirectByteBuffer(env, glyph->bitmap.buffer, size);
}

JNIEXPORT jobject JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_LoadSDFBitmap(JNIEnv * env, jobject jobj, jlongArray bitmapData, jint sym, jlong faceHandle)
{
    /* sym is a full Unicode code point, so characters above U+FFFF load too. */
    FT_ULong symbol = (FT_ULong)sym;
    
    FT_Face *face = (FT_Face*)faceHandle;
    
    FT_GlyphSlot glyph = (*face)->glyph;

    // If an error occurs during FT_Load_Char, return null.
    error = FT_Load_Char(*face, symbol, FT_LOAD_DEFAULT);
    if (error)
        return NULL;

    /*
    Before rendering to signed distance fields, render the bitmap normally.
    Rendering to bitmap before rendering to SDF forces Freetype to use an
    alternative SDF generating strategy (generation from the bitmap instead
    of from contour information). The bitmap strategy is more stable and more
    likely to work for arbitrary fonts.
    */
    error = FT_Render_Glyph(glyph, FT_RENDER_MODE_NORMAL);
    if (error)
        return NULL;

    error = FT_Render_Glyph(glyph, FT_RENDER_MODE_SDF);
    if (error)
        return NULL;
    
    jlong* data = (jlong*)(*env)->GetPrimitiveArrayCritical(env, bitmapData, 0);
    data[0] = glyph->bitmap_left;
    data[1] = glyph->bitmap_top;
    data[2] = glyph->bitmap.rows;
    data[3] = glyph->bitmap.width;
    data[4] = glyph->advance.x;
    data[5] = glyph->advance.y;
        
    (*env)->ReleasePrimitiveArrayCritical(env, bitmapData, data, 0);
    
    // If no error occurs, the bitmap must be retrieved and returned as a ByteBuffer.
    int size = glyph->bitmap.pitch;
    if (size < 0)
        size = -size;
    size *= glyph->bitmap.rows;
    
    return (*env)->NewDirectByteBuffer(env, glyph->bitmap.buffer, size);
}

JNIEXPORT jstring JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_GetFamily(JNIEnv * env, jobject jobj, jlong faceHandle)
{
    // The font's family name, such as "Times New Roman", or "" if unknown.
    const char* name = "";
    if (faceHandle != 0)
    {
        FT_Face *face = (FT_Face*)faceHandle;
        if ((*face)->family_name != NULL)
            name = (*face)->family_name;
    }
    return (*env)->NewStringUTF(env, name);
}

JNIEXPORT jstring JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_GetStyleName(JNIEnv * env, jobject jobj, jlong faceHandle)
{
    // The font's style, such as "Bold Italic", or "" if unknown.
    const char* name = "";
    if (faceHandle != 0)
    {
        FT_Face *face = (FT_Face*)faceHandle;
        if ((*face)->style_name != NULL)
            name = (*face)->style_name;
    }
    return (*env)->NewStringUTF(env, name);
}

JNIEXPORT jlong JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_GetLineHeightNative(JNIEnv * env, jobject jobj, jlong faceHandle)
{
    FT_Face *face = (FT_Face*)faceHandle; 
    return (*face)->size->metrics.height;
}

JNIEXPORT jlong JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_GetMaximumAscentNative(JNIEnv* env, jobject jobj, jlong faceHandle)
{
    FT_Face* face = (FT_Face*)faceHandle;
    return (*face)->size->metrics.ascender;
}

JNIEXPORT jlong JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_GetMaximumDescentNative(JNIEnv* env, jobject jobj, jlong faceHandle)
{
    FT_Face* face = (FT_Face*)faceHandle;
    return (*face)->size->metrics.descender;
}

JNIEXPORT jlong JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_GetUnderlinePositionNative(JNIEnv* env, jobject jobj, jlong faceHandle)
{
    FT_Face* face = (FT_Face*)faceHandle;
    /*
    FT_MulFix is used in combination with the underline position (expressed in font units) and the y scale
    to convert to fractional pixel coordinates (the same format used for the other getter functions here).
    */
    return FT_MulFix((*face)->underline_position, (*face)->size->metrics.y_scale);
}

JNIEXPORT jlong JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_GetUnderlineThicknessNative(JNIEnv* env, jobject jobj, jlong faceHandle)
{
    FT_Face* face = (FT_Face*)faceHandle;
    /*
    FT_MulFix is used in combination with the underline position (expressed in font units) and the y scale
    to convert to fractional pixel coordinates (the same format used for the other getter functions here).
    */
    return FT_MulFix((*face)->underline_thickness, (*face)->size->metrics.y_scale);
}

JNIEXPORT void JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_DisposeC(JNIEnv * env, jobject jobj, jlong faceHandle)
{
    if (faceHandle == 0)
        return;
    FT_Face *face = (FT_Face*)faceHandle;
    FT_Done_Face(*face);
    /* LoadFontC allocated the handle itself. */
    free(face);
}

/*
    Shaping, with HarfBuzz. Nothing above uses these: LoadBitmap and
    LoadSDFBitmap still load one glyph per character.
*/

/* The most font features ShapeC takes, such as "-liga,-calt". */
#define MAXIMUM_FEATURES 16

/*
    Fills data with a rendered glyph's placement and returns its bitmap, as
    LoadBitmap and LoadSDFBitmap do.
*/
static jobject CopyGlyph(JNIEnv * env, FT_GlyphSlot glyph, jlongArray bitmapData)
{
    jlong* data = (jlong*)(*env)->GetPrimitiveArrayCritical(env, bitmapData, 0);
    data[0] = glyph->bitmap_left;
    data[1] = glyph->bitmap_top;
    data[2] = glyph->bitmap.rows;
    data[3] = glyph->bitmap.width;
    data[4] = glyph->advance.x;
    data[5] = glyph->advance.y;
    (*env)->ReleasePrimitiveArrayCritical(env, bitmapData, data, 0);

    int size = glyph->bitmap.pitch;
    if (size < 0)
        size = -size;
    size *= glyph->bitmap.rows;

    return (*env)->NewDirectByteBuffer(env, glyph->bitmap.buffer, size);
}

/*
    Reads font features separated by commas, such as "-liga,-calt", into
    list. Returns how many were read; any that HarfBuzz doesn't understand
    are skipped.
*/
static unsigned int ReadFeatures(JNIEnv * env, jstring features, hb_feature_t* list, unsigned int maximum)
{
    unsigned int count = 0;
    if (features == NULL)
        return 0;

    const char* value = (*env)->GetStringUTFChars(env, features, NULL);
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
    (*env)->ReleaseStringUTFChars(env, features, value);
    return count;
}

/*
    A shaper for one face from LoadFontC. Make it after the face is opened,
    and dispose it with DisposeShaperC before DisposeC closes the face, since
    the shaper holds a reference to the face. Returns 0 if there is no face.
*/
JNIEXPORT jlong JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_CreateShaperC(JNIEnv * env, jobject jobj, jlong faceHandle)
{
    if (faceHandle == 0)
        return 0;
    FT_Face *face = (FT_Face*)faceHandle;
    return (jlong)hb_ft_font_create_referenced(*face);
}

JNIEXPORT void JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_DisposeShaperC(JNIEnv * env, jobject jobj, jlong shaperHandle)
{
    if (shaperHandle != 0)
        hb_font_destroy((hb_font_t*)shaperHandle);
}

/*
    Shapes the part of text that starts at start and is length characters
    long. Positions are UTF-16 units, the same as Quorum's text, and the text
    around that part is used as context.

    direction: 0 to guess from the text, 1 left to right, 2 right to left.
    language: a tag such as "ar" or "ja", or "" to guess.
    features: such as "-liga,-calt" to turn ligatures off, or "".

    Writes 6 numbers per glyph into result: the glyph number (for
    LoadGlyphBitmap), the position in text of the first character it came
    from, the x and y advance, and the x and y offset. Distances are in 1/64
    of a pixel, like LoadBitmap's advance.

    Returns the number of glyphs, or minus that number if result is too small
    to hold them (call again with a larger array).
*/
JNIEXPORT jint JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_ShapeC(JNIEnv * env, jobject jobj, jlong shaperHandle, jstring text, jint start, jint length, jint direction, jstring language, jstring features, jintArray result)
{
    if (shaperHandle == 0)
        return 0;
    hb_font_t *font = (hb_font_t*)shaperHandle;
    // Picks up the size SetSizeC gave the face since the last call.
    hb_ft_font_changed(font);

    hb_buffer_t *buffer = hb_buffer_create();
    const jchar *characters = (*env)->GetStringChars(env, text, NULL);
    jsize total = (*env)->GetStringLength(env, text);
    // HarfBuzz copies the characters, so they can be released at once.
    hb_buffer_add_utf16(buffer, (const uint16_t*)characters, (int)total, (unsigned int)start, (int)length);
    (*env)->ReleaseStringChars(env, text, characters);

    if (direction == 1)
        hb_buffer_set_direction(buffer, HB_DIRECTION_LTR);
    else if (direction == 2)
        hb_buffer_set_direction(buffer, HB_DIRECTION_RTL);

    if (language != NULL)
    {
        const char *tag = (*env)->GetStringUTFChars(env, language, NULL);
        if (tag[0] != 0)
            hb_buffer_set_language(buffer, hb_language_from_string(tag, -1));
        (*env)->ReleaseStringUTFChars(env, language, tag);
    }

    // Fills in whatever is still unset: the script, direction and language.
    hb_buffer_guess_segment_properties(buffer);

    hb_feature_t list[MAXIMUM_FEATURES];
    unsigned int featureCount = ReadFeatures(env, features, list, MAXIMUM_FEATURES);
    hb_shape(font, buffer, list, featureCount);

    unsigned int count = 0;
    hb_glyph_info_t *info = hb_buffer_get_glyph_infos(buffer, &count);
    hb_glyph_position_t *position = hb_buffer_get_glyph_positions(buffer, &count);

    if ((*env)->GetArrayLength(env, result) < (jsize)(count * 6))
    {
        hb_buffer_destroy(buffer);
        return -(jint)count;
    }

    jint *out = (jint*)(*env)->GetPrimitiveArrayCritical(env, result, 0);
    for (unsigned int i = 0; i < count; i++)
    {
        // After shaping, codepoint holds the glyph number, not a character.
        out[i * 6] = (jint)info[i].codepoint;
        out[i * 6 + 1] = (jint)info[i].cluster;
        out[i * 6 + 2] = (jint)position[i].x_advance;
        out[i * 6 + 3] = (jint)position[i].y_advance;
        out[i * 6 + 4] = (jint)position[i].x_offset;
        out[i * 6 + 5] = (jint)position[i].y_offset;
    }
    (*env)->ReleasePrimitiveArrayCritical(env, result, out, 0);
    hb_buffer_destroy(buffer);
    return (jint)count;
}

/* As LoadBitmap, but by glyph number (from ShapeC) instead of by character. */
JNIEXPORT jobject JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_LoadGlyphBitmap(JNIEnv * env, jobject jobj, jlongArray bitmapData, jint glyphNumber, jlong faceHandle)
{
    FT_Face *face = (FT_Face*)faceHandle;
    error = FT_Load_Glyph(*face, (FT_UInt)glyphNumber, FT_LOAD_RENDER);
    if (error)
        return NULL;
    return CopyGlyph(env, (*face)->glyph, bitmapData);
}

/* As LoadSDFBitmap, but by glyph number (from ShapeC) instead of by character. */
JNIEXPORT jobject JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_LoadGlyphSDFBitmap(JNIEnv * env, jobject jobj, jlongArray bitmapData, jint glyphNumber, jlong faceHandle)
{
    FT_Face *face = (FT_Face*)faceHandle;
    FT_GlyphSlot glyph = (*face)->glyph;

    error = FT_Load_Glyph(*face, (FT_UInt)glyphNumber, FT_LOAD_DEFAULT);
    if (error)
        return NULL;

    // Rendered normally first, then to signed distance fields, for the same
    // reason as in LoadSDFBitmap.
    error = FT_Render_Glyph(glyph, FT_RENDER_MODE_NORMAL);
    if (error)
        return NULL;
    error = FT_Render_Glyph(glyph, FT_RENDER_MODE_SDF);
    if (error)
        return NULL;

    return CopyGlyph(env, glyph, bitmapData);
}

JNIEXPORT jint JNICALL Java_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_GetLastError(JNIEnv * env, jobject jobj)
{
    return (jint)error;
}