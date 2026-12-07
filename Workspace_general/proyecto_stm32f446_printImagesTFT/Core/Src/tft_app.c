/*
 * tft_app.c
 *
 * Integracion del display: crea el driver, lee el tick y SW_ENC y
 * refresca la pantalla de prueba a 4 Hz. Ver tft_app.h.
 */

#include "tft_app.h"

#include "main.h"
#include "ili9341.h"
#include "tft_pantallas.h"

/* Handle de SPI2 generado por CubeMX en main.c */
extern SPI_HandleTypeDef hspi2;

static ili9341_t *s_lcd = NULL;
static uint32_t   s_ultimo_refresco = 0u;

/* Arma el modelo con el estado actual y lo manda a la pantalla */
static void refrescar(uint32_t ahora)
{
  pantalla_datos_t datos;

  datos.segundos = ahora / 1000u;
  /* nivel crudo, sin antirrebote: en la Nucleo es B1 (1 suelto, 0
   * apretado); en la placa el pulsador es activo en alto */
  datos.sw_enc = (GPIO_PIN_SET == HAL_GPIO_ReadPin(SW_ENC_GPIO_Port,
                                                   SW_ENC_Pin)) ? 1u : 0u;
  pantallas_tick(&datos);
  s_ultimo_refresco = ahora;
}

static void update_statistics(float temp, int32_t enc_pos)
{
	pantalla_stats_t datos;

	datos.temp = temp;
	datos.enc_pos = enc_pos;
	pantallas_stats(&datos);
}

void tft_app_init(void)
{
  s_lcd = ili9341_new(&hspi2,
                      RST_TFT_GPIO_Port, RST_TFT_Pin,
                      CS_TFT_GPIO_Port,  CS_TFT_Pin,
                      DC_TFT_GPIO_Port,  DC_TFT_Pin,
                      isoPortrait,
                      NULL, 0, NULL, 0, itsNotSupported, itnNONE);
  if (NULL == s_lcd)
    return;   /* sin memoria o parametros invalidos: tick no hace nada */

  pantallas_init_stats(s_lcd);
  // refrescar(HAL_GetTick());   /* primer valor sin esperar 250 ms */
}

void tft_app_tick(void)
{
  if (NULL == s_lcd)
    return;

  uint32_t ahora = HAL_GetTick();

  /* resta sin signo: funciona igual cuando el tick vuelve a 0 */
  if ((uint32_t)(ahora - s_ultimo_refresco) >= TFT_APP_PERIODO_MS)
    refrescar(ahora);
}

void tft_app_statistics(float temp, int32_t enc_pos)
{
  if (NULL == s_lcd)
    return;

  update_statistics(temp, enc_pos);
}
