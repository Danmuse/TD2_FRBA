/*
 * tft_ui.h
 *
 * Campos de texto con redibujado parcial (diff por caracter) para el ILI9341.
 *
 * Idea central: cada valor dinamico de la pantalla es un "campo" de ancho
 * FIJO en caracteres. El campo guarda dos strings: lo que hay en pantalla
 * (shown) y lo que deberia haber (wanted). Actualizar un valor solo escribe
 * RAM; el render compara caracter por caracter y transmite por SPI unicamente
 * las celdas que cambiaron.
 *
 * Por que no parpadea:
 *  - Cada celda se dibuja COMPLETA (frente + fondo) de forma opaca: pisar
 *    un caracter con otro no requiere borrar antes, y por lo tanto nunca
 *    existe un estado intermedio visible.
 *  - El ancho fijo con relleno de espacios garantiza que los digitos
 *    sobrantes de un valor anterior mas largo se pisen con espacios
 *    (celda pintada del fondo). No pueden quedar "fantasmas".
 *
 * Fondo de la celda:
 *  - liso (por defecto): color bg, con ili9341_draw_char;
 *  - capas (ui_field_set_capas): la celda se arma en RAM con los pixeles
 *    de la imagen de fondo y el glifo encima (tft_capas_caracter), asi el
 *    texto sobre una imagen no deja rectangulos de color. Un espacio
 *    muestra el fondo: sirve para el parpadeo.
 *  - escala 2 (ui_field_set_escala): cada pixel del glifo ocupa 2x2 (el
 *    valor principal grande de las pantallas de medicion).
 *
 * Reglas de uso:
 *  1) El layout debe garantizar que el campo entre COMPLETO en pantalla
 *     (una celda que no entra no se dibuja).
 *  2) Formatear siempre con ancho <= len. Si el texto no entra, el campo
 *     se llena de '#': un instrumento nunca muestra un numero recortado,
 *     porque un valor plausible pero falso es peor que un error evidente.
 *  3) Los formatos con enteros (%d, %ld) funcionan siempre. Para usar %f
 *     hay que tildar "Use float with printf from newlib-nano
 *     (-u _printf_float)" en Project -> Properties -> C/C++ Build ->
 *     Settings -> Tool Settings -> MCU/MPU Settings (cuesta ~8 KB de
 *     flash). El truco de punto fijo evita esa dependencia:
 *         ui_field_printf(&f, "%4ld.%ld", (long)(v/10), (long)(v%10));
 *  4) Ademas de ASCII 0x20..0x7E, las fuentes tienen la mu (TFT_MU) y la
 *     omega (TFT_OHM): ver ili9341_font.h.
 *
 * Flujo tipico:
 *     ui_field_init(&f, 120, 50, 6, &ili9341_font_16x26,
 *                   ILI9341_GREEN, ILI9341_BLACK);
 *     ...
 *     ui_field_printf(&f, "%6ld", (long)watts);   // solo RAM
 *     ui_field_render(lcd, &f);                   // solo celdas cambiadas
 */

#ifndef _TFT_UI_H_
#define _TFT_UI_H_

#include <stdbool.h>
#include <stdint.h>

#include "ili9341.h"
#include "ili9341_gfx.h"
#include "ili9341_font.h"
#include "tft_image.h"

/* Ancho maximo de un campo, en caracteres (todo el ancho con la fuente
 * 7x10: 34 x 7 px) */
#define UI_FIELD_MAX_LEN  34u

typedef struct {
  uint16_t x;                          /* esquina sup. izq. de la 1ra celda */
  uint16_t y;
  const ili9341_font_t *font;
  ili9341_color_t fg;
  ili9341_color_t bg;                  /* fondo liso (si no hay capas)      */
  const tft_capas_t *capas;            /* fondo de imagen (NULL: liso)      */
  uint8_t  escala;                     /* 1 o 2                             */
  uint8_t  len;                        /* ancho FIJO del campo, en chars    */
  bool     force;                      /* proximo render repinta todo       */
  char shown[UI_FIELD_MAX_LEN + 1u];   /* lo que hay en pantalla            */
  char wanted[UI_FIELD_MAX_LEN + 1u];  /* lo que deberia haber              */
} ui_field_t;

/*
 * Inicializa un campo en (x, y) de `len` caracteres, con fondo liso y
 * escala 1. Deja wanted y shown en espacios y marca force: el primer
 * render pinta el area completa del campo.
 * len se recorta a [1, UI_FIELD_MAX_LEN].
 */
void ui_field_init(ui_field_t *f, uint16_t x, uint16_t y, uint8_t len,
                   const ili9341_font_t *font,
                   ili9341_color_t fg, ili9341_color_t bg);

/*
 * Formatea el contenido deseado del campo (solo escribe RAM, cero SPI).
 * Si el resultado es mas corto que len, se rellena con espacios a la
 * derecha (la alineacion se controla desde el formato: "%6ld" alinea a
 * la derecha). Si es mas largo que len, el campo se llena de '#'.
 */
void ui_field_printf(ui_field_t *f, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

/*
 * Fuerza el repintado completo del campo en el proximo render. Usarlo si
 * algo ajeno al campo pudo haber pisado su area (una imagen, un fill).
 */
void ui_field_invalidate(ui_field_t *f);

/*
 * Transmite al display SOLO las celdas cuyo caracter cambio desde el
 * ultimo render (o todas, si force esta activo). Llamarlo desde el bucle
 * principal a cadencia fija; nunca desde una interrupcion.
 */
void ui_field_render(ili9341_t *lcd, ui_field_t *f);

/*
 * Cambia los colores del campo. Si realmente cambian, marca force para
 * que el proximo render repinte todo el campo con los colores nuevos.
 * Pensado para alarmas en video inverso (ej: fg=NEGRO, bg=ROJO) y para el
 * foco (rotulo en rojo).
 */
void ui_field_set_colors(ui_field_t *f, ili9341_color_t fg, ili9341_color_t bg);

/* Fondo de imagen (NULL vuelve al fondo liso). Las capas tienen que
 * seguir existiendo mientras se use el campo. Marca force si cambia. */
void ui_field_set_capas(ui_field_t *f, const tft_capas_t *capas);

/* Escala 1 o 2 (otro valor se toma como 1). Marca force si cambia. */
void ui_field_set_escala(ui_field_t *f, uint8_t escala);

/* Ancho del campo en pixeles */
uint16_t ui_field_ancho_px(const ui_field_t *f);

/* Texto fijo con fondo liso (titulos y rotulos que no cambian): se dibuja
 * una vez, caracter por caracter. Tiene que entrar completo en pantalla. */
void ui_texto(ili9341_t *lcd, uint16_t x, uint16_t y, const ili9341_font_t *font,
              ili9341_color_t fg, ili9341_color_t bg, const char *txt);

/* Idem sobre una imagen de fondo: cada celda se arma en RAM con los
 * pixeles de las capas y el glifo encima (tft_capas_caracter), sin
 * rectangulos de color. */
void ui_texto_capas(ili9341_t *lcd, uint16_t x, uint16_t y, const ili9341_font_t *font,
                    ili9341_color_t fg, const tft_capas_t *capas, const char *txt);

#endif /* _TFT_UI_H_ */
