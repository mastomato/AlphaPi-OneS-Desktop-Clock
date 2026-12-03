/*******************************************************************************
 * Size: 12 px
 * Bpp: 2
 * Opts: --font C:\Windows\Fonts\simhei.ttf --symbols 0123456789日一二三四五六 --size 12 --bpp 2 --format lvgl --lv-font-name desk_cal_12 --no-kerning --no-compress --no-prefilter -o C:\esp\xiaozhi-clock\main\boards\alphapi\alphapi-one-s\desk_cal_12.c --lv-include lvgl.h
 ******************************************************************************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl.h"
#endif

#ifndef DESK_CAL_12
#define DESK_CAL_12 1
#endif

#if DESK_CAL_12

/*-----------------
 *    BITMAPS
 *----------------*/

/*Store the image of the glyphs*/
static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    /* U+0030 "0" */
    0x1f, 0x3, 0xc, 0x60, 0x89, 0x9, 0x90, 0x99,
    0x9, 0x60, 0xc3, 0x5c, 0xf, 0x0, 0x0,

    /* U+0031 "1" */
    0x19, 0xe9, 0x86, 0x18, 0x61, 0x86, 0x18,

    /* U+0032 "2" */
    0x0, 0x2, 0xf4, 0x70, 0xc0, 0xc, 0x0, 0xc0,
    0x24, 0x7, 0x0, 0xc0, 0x34, 0x7, 0xfd,

    /* U+0033 "3" */
    0x1b, 0x43, 0xc, 0x10, 0xc0, 0x1c, 0x7, 0x40,
    0xc, 0x0, 0x97, 0xc, 0x1f, 0x40,

    /* U+0034 "4" */
    0x1, 0x80, 0x38, 0xa, 0x81, 0xd8, 0x31, 0x89,
    0x18, 0xff, 0xe0, 0x18, 0x1, 0x80,

    /* U+0035 "5" */
    0x3f, 0xc3, 0x0, 0x20, 0x7, 0xf4, 0x50, 0xc0,
    0x9, 0x40, 0xca, 0x1c, 0x2f, 0x0,

    /* U+0036 "6" */
    0x3, 0x0, 0x90, 0xc, 0x3, 0xe4, 0x35, 0xd6,
    0x6, 0x50, 0x63, 0xd, 0x1f, 0x80,

    /* U+0037 "7" */
    0x7f, 0xe0, 0x8, 0x0, 0x80, 0x24, 0x3, 0x0,
    0x60, 0xc, 0x0, 0xc0, 0x18, 0x0,

    /* U+0038 "8" */
    0x2f, 0x42, 0xc, 0x60, 0xc3, 0x5c, 0x3f, 0x46,
    0xc, 0x90, 0x96, 0x1c, 0x2f, 0x40,

    /* U+0039 "9" */
    0x2f, 0x46, 0x1c, 0x90, 0xd9, 0xc, 0x76, 0xc1,
    0xb4, 0x3, 0x0, 0x90, 0xc, 0x0,

    /* U+4E00 "一" */
    0x0, 0x0, 0x0, 0x3f, 0xff, 0xfe, 0x0, 0x0,
    0x0,

    /* U+4E09 "三" */
    0x1f, 0xff, 0xf0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0xf, 0xff, 0xd0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x7f, 0xff, 0xfc, 0x0, 0x0, 0x0,

    /* U+4E8C "二" */
    0x1f, 0xff, 0xf0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0xbf, 0xff, 0xfc,

    /* U+4E94 "五" */
    0xf, 0xff, 0xf8, 0x0, 0x30, 0x0, 0x0, 0x30,
    0x0, 0xa, 0xba, 0x90, 0x0, 0x60, 0x90, 0x0,
    0x90, 0x90, 0x0, 0x90, 0x90, 0x0, 0xc0, 0x90,
    0x3f, 0xff, 0xfc, 0x0, 0x0, 0x0,

    /* U+516D "六" */
    0x0, 0x0, 0x0, 0x0, 0x30, 0x0, 0x0, 0x28,
    0x0, 0x10, 0x14, 0x0, 0x3a, 0xaa, 0xac, 0x0,
    0x0, 0x0, 0x0, 0xc2, 0x40, 0x3, 0x81, 0xc0,
    0x7, 0x0, 0xb0, 0x1c, 0x0, 0x38, 0x34, 0x0,
    0x4, 0x0, 0x0, 0x0,

    /* U+56DB "四" */
    0xff, 0xff, 0xfc, 0x22, 0x3, 0xc3, 0x20, 0x3c,
    0x32, 0x3, 0xc6, 0x20, 0x3d, 0xc2, 0xf7, 0xc0,
    0x0, 0x3c, 0x0, 0x3, 0xff, 0xff, 0xfc, 0x0,
    0x3, 0x0, 0x0, 0x0,

    /* U+65E5 "日" */
    0xff, 0xff, 0xc0, 0x3, 0xc0, 0x3, 0xc0, 0x3,
    0xff, 0xff, 0xc0, 0x3, 0xc0, 0x3, 0xc0, 0x3,
    0xff, 0xff, 0xc0, 0x3
};


/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 96, .box_w = 6, .box_h = 10, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 15, .adv_w = 96, .box_w = 3, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 22, .adv_w = 96, .box_w = 6, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 37, .adv_w = 96, .box_w = 6, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 51, .adv_w = 96, .box_w = 6, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 65, .adv_w = 96, .box_w = 6, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 79, .adv_w = 96, .box_w = 6, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 93, .adv_w = 96, .box_w = 6, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 107, .adv_w = 96, .box_w = 6, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 121, .adv_w = 96, .box_w = 6, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 135, .adv_w = 192, .box_w = 12, .box_h = 3, .ofs_x = 0, .ofs_y = 3},
    {.bitmap_index = 144, .adv_w = 192, .box_w = 12, .box_h = 10, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 174, .adv_w = 192, .box_w = 12, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 198, .adv_w = 192, .box_w = 12, .box_h = 10, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 228, .adv_w = 192, .box_w = 12, .box_h = 12, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 264, .adv_w = 192, .box_w = 10, .box_h = 11, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 292, .adv_w = 192, .box_w = 8, .box_h = 10, .ofs_x = 2, .ofs_y = -1}
};

/*---------------------
 *  CHARACTER MAPPING
 *--------------------*/

static const uint16_t unicode_list_1[] = {
    0x0, 0x9, 0x8c, 0x94, 0x36d, 0x8db, 0x17e5
};

/*Collect the unicode lists and glyph_id offsets*/
static const lv_font_fmt_txt_cmap_t cmaps[] =
{
    {
        .range_start = 48, .range_length = 10, .glyph_id_start = 1,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 19968, .range_length = 6118, .glyph_id_start = 11,
        .unicode_list = unicode_list_1, .glyph_id_ofs_list = NULL, .list_length = 7, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
    }
};



/*--------------------
 *  ALL CUSTOM DATA
 *--------------------*/

#if LVGL_VERSION_MAJOR == 8
/*Store all the custom data of the font*/
static  lv_font_fmt_txt_glyph_cache_t cache;
#endif

#if LVGL_VERSION_MAJOR >= 8
static const lv_font_fmt_txt_dsc_t font_dsc = {
#else
static lv_font_fmt_txt_dsc_t font_dsc = {
#endif
    .glyph_bitmap = glyph_bitmap,
    .glyph_dsc = glyph_dsc,
    .cmaps = cmaps,
    .kern_dsc = NULL,
    .kern_scale = 0,
    .cmap_num = 2,
    .bpp = 2,
    .kern_classes = 0,
    .bitmap_format = 0,
#if LVGL_VERSION_MAJOR == 8
    .cache = &cache
#endif
};



/*-----------------
 *  PUBLIC FONT
 *----------------*/

/*Initialize a public general font descriptor*/
#if LVGL_VERSION_MAJOR >= 8
const lv_font_t desk_cal_12 = {
#else
lv_font_t desk_cal_12 = {
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,    /*Function pointer to get glyph's data*/
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,    /*Function pointer to get glyph's bitmap*/
    .line_height = 12,          /*The maximum line height required by the font*/
    .base_line = 2,             /*Baseline measured from the bottom of the line*/
#if !(LVGL_VERSION_MAJOR == 6 && LVGL_VERSION_MINOR == 0)
    .subpx = LV_FONT_SUBPX_NONE,
#endif
#if LV_VERSION_CHECK(7, 4, 0) || LVGL_VERSION_MAJOR >= 8
    .underline_position = -1,
    .underline_thickness = 1,
#endif
    .dsc = &font_dsc,          /*The custom font data. Will be accessed by `get_glyph_bitmap/dsc` */
#if LV_VERSION_CHECK(8, 2, 0) || LVGL_VERSION_MAJOR >= 9
    .fallback = NULL,
#endif
    .user_data = NULL,
};



#endif /*#if DESK_CAL_12*/
