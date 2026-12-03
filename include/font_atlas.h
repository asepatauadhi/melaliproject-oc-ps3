#ifndef MELALI_FONT_ATLAS_H
#define MELALI_FONT_ATLAS_H

#include <stdint.h>

#define FONT_ATLAS_W 512
#define FONT_ATLAS_H 256
#define FONT_BASE_SIZE 24
#define FONT_FIRST_CHAR 32
#define FONT_LAST_CHAR 126
#define FONT_NUM_CHARS 95

typedef struct {
    uint16_t x;
    uint16_t y;
    uint8_t  w;
    uint8_t  h;
    int8_t   xoff;
    int8_t   yoff;
    uint8_t  adv;
} FontGlyph;

extern const FontGlyph g_font_glyphs[FONT_NUM_CHARS];
extern const uint8_t   g_font_alpha[FONT_ATLAS_W * FONT_ATLAS_H];

#endif
