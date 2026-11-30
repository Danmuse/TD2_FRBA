/*
 * holdingregobservers.h
 *
 * Created: 29/1/2025 14:24:19
 *  Author: fnunez
 */ 

#ifndef HOLDINGREGOBSERVERS_H_
#define HOLDINGREGOBSERVERS_H_

// #include <asf.h>

// Modos de funcionamiento del Modbus Adapter. Cuando se recibe un mensaje de ModBus se interrumpe
// el ciclo de adquisici�n, se env�a una respuesta y dependiendo del modo, se toma una acci�n u otra:
// - MODE_NORMAL: cada vez que se termina de enviar la respuesta de ModBus, el sensor
//                reinicia el ciclo de adquisici�n.
// - MODE_SUSPENDED: no se reinicia el ciclo de adquisici�n, se queda detenido hasta que se solicite nuevamente.
#define MODE_NORMAL    1
#define MODE_SUSPENDED 0

void callback_write_modbus_address         ( void *obs );
void callback_write_modbus_baudrate        ( void *obs );
void callback_write_accel_fsr              ( void *obs );
void callback_write_acquisition_start_stop ( void *obs );
void callback_write_clear_teSensor_status  ( void *obs );
void callback_write_reset_device           ( void *obs );
void callback_write_id_sensor              ( void *obs );
void callback_write_serial_number          ( void *obs );
void callback_write_firmware_version       ( void *obs );
void callback_write_hardware_version       ( void *obs );

#endif /* HOLDINGREGOBSERVERS_H_ */
