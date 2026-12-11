/*
 * app.h
 *
 * Composicion de la aplicacion y planificador del bucle principal. main.c
 * llama a app_iniciar() una vez (despues de inicializar los perifericos)
 * y a app_tick() en cada vuelta del bucle.
 *
 * app_iniciar():
 *  1. crea el LCD (tft_app_init);
 *  2. arranca la interfaz: lee las cabeceras de la W25Q128 y dibuja el
 *     encabezado y el splash; desde aca la API (interfaz.h) acepta datos;
 *  3. arranca los modulos, clientes de interfaz.h (sim_medicion,
 *     stub_generador, stub_ajustes, srv_bateria), y registra sus
 *     despachos.
 * Con UI_PANTALLA_DIAGNOSTICO solo crea el LCD y la pantalla de Danmuse.
 *
 * app_tick(): un TimeEvent_run_iteration por cada ms transcurrido segun
 * HAL_GetTick (si el bucle se atraso, recupera todos) y, despues de cada
 * uno, el despacho de todos los objetos activos.
 *
 * PARA AGREGAR UN MODULO con objeto activo: su funcion de inicio y su
 * despacho van en app_iniciar (ver CONTEXTO.md).
 */

#ifndef _APP_H_
#define _APP_H_

void app_iniciar(void);
void app_tick(void);

#endif /* _APP_H_ */
