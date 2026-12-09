/*
 * tft_colores.h
 *
 * Colores de la interfaz, RGB565 nativo. Los de texto vienen del
 * prototipo de Arduino (processFunctions.h).
 */

#ifndef _TFT_COLORES_H_
#define _TFT_COLORES_H_

#define TFT_COLOR_NEGRO        0x0000u
#define TFT_COLOR_BLANCO       0xFFFFu
#define TFT_COLOR_TEXTO        0xEF7Du   /* TEXT_COLOR_MENU (239,239,239)       */
#define TFT_COLOR_ROTULO       0xB596u   /* FRAME_CHARTS_COLOR (181,178,181)    */
#define TFT_COLOR_FOCO         0xFA08u   /* rojo del elemento con foco          */
#define TFT_COLOR_VALOR        0xFFFFu   /* valores                             */
#define TFT_COLOR_LINEA        0x2945u   /* FRAME_PANEL_ELEMENTS_COLOR (41,41,41) */
#define TFT_COLOR_SEPARADOR    0x4208u
#define TFT_COLOR_OK           0x07E0u   /* verde                               */
#define TFT_COLOR_AVISO        0xFD20u   /* naranja                             */
#define TFT_COLOR_ALARMA       0xFA08u   /* rojo                                */
#define TFT_COLOR_PROGRESO     0xFFE0u   /* amarillo                            */
#define TFT_COLOR_BARRA_VACIA  0x4208u
#define TFT_COLOR_MENU_INTERIOR 0x1085u  /* MENU_FRAME_BACKGROUND_COLOR (16,16,41) */

/* Bateria */
#define TFT_COLOR_BAT_BARRA    0x07E0u   /* verde                               */
#define TFT_COLOR_BAT_VACIA    0x4208u
#define TFT_COLOR_BAT_RAYO     0xFFE0u   /* amarillo                            */

/* El fondo de la franja superior es el de la esquina del logo (54,54,54):
 * se toma de la imagen en tiempo de ejecucion (tft_img_pixel). */

#endif /* _TFT_COLORES_H_ */
