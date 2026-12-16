/*
 * tft_app.c
 *
 * Integracion del display: crea el driver (y, con UI_PANTALLA_DIAGNOSTICO,
 * la pantalla de diagnostico de Danmuse). Ver tft_app.h.
 */

#include "tft_app.h"

#include "main.h"
#include "ili9341.h"
#include "tft_diagnostico.h"
#include "tft_rre_ext.h"

/* Handle de SPI2 generado por CubeMX en main.c */
extern SPI_HandleTypeDef hspi2;

static ili9341_t *s_lcd = NULL;

#if UI_PANTALLA_DIAGNOSTICO
static void update_statistics(float temp, int32_t enc_pos)
{
	pantalla_stats_t datos;

	datos.temp = temp;
	datos.enc_pos = enc_pos;
	pantallas_stats(&datos);
}
#endif

void tft_app_init(void)
{
  s_lcd = ili9341_new(&hspi2,
                      RST_TFT_GPIO_Port, RST_TFT_Pin,
                      CS_TFT_GPIO_Port,  CS_TFT_Pin,
                      DC_TFT_GPIO_Port,  DC_TFT_Pin,
                      isoPortrait,
                      NULL, 0, NULL, 0, itsNotSupported, itnNONE);
  rre_init(&g_font, s_lcd, 240, 320);
#if UI_PANTALLA_DIAGNOSTICO
  if (NULL == s_lcd)
    return;   /* sin memoria o parametros invalidos */
  pantallas_init_stats(s_lcd);
#endif
}

ili9341_t *tft_app_lcd(void)
{
  return s_lcd;
}

#if UI_PANTALLA_DIAGNOSTICO
void tft_app_statistics(float temp, int32_t enc_pos)
{
  if (NULL == s_lcd)
    return;

  update_statistics(temp, enc_pos);
}
#endif
