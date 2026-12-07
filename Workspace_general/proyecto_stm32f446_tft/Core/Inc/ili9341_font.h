/*
 * ili9341_font.h
 *
 *  Created on: Nov 28, 2019
 *      Author: andrew
 */

#ifndef __ILI9341_FONT_H
#define __ILI9341_FONT_H

#ifdef __cplusplus
extern "C" {
#endif

// ----------------------------------------------------------------- includes --

#include <stdint.h>

// ------------------------------------------------------------------ defines --

/* nothing */

// ------------------------------------------------------------------- macros --

/* nothing */

// ----------------------------------------------------------- exported types --

typedef struct
{
    const uint8_t width;
    const uint8_t height;
    const uint16_t glyph[];
}
ili9341_font_t;

// ------------------------------------------------------- exported variables --

extern ili9341_font_t const ili9341_font_7x10;
extern ili9341_font_t const ili9341_font_11x18;
extern ili9341_font_t const ili9341_font_16x26;

// ------------------------------------------------------ glifos agregados --

/* Ademas de ASCII 0x20..0x7E, las tres fuentes tienen dos glifos propios:
 * 0x7F mu (micro) y 0x80 omega (ohm). En cadenas se usan como literales
 * separados (asi un digito hexadecimal que siga no se pega al escape):
 *     "47.00 " TFT_MU "H"      "1.250 " TFT_OHM      "52.30 m" TFT_OHM
 * En ARM char es sin signo; los tests de host compilan con -funsigned-char. */
#define TFT_GLIFO_MU     0x7F
#define TFT_GLIFO_OHM    0x80
#define TFT_MU           "\x7F"
#define TFT_OHM          "\x80"

// ------------------------------------------------------- exported functions --

uint8_t glyph_index(unsigned char glyph);

#ifdef __cplusplus
}
#endif

#endif /* __ILI9341_FONT_H */