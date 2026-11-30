/*
 * holdingregobservers.c
 *
 * Created: 29/1/2025 11:44:55
 *  Author: fnunez
 */ 
#include "holdingregobservers.h"
/*
#include "modbus_HTC.h"
#include "memorymap.h"
#include "systemsettings.h"
#include "types.h"
#include "bsp_eeprom.h"
#include "assert_HTC.h"
*/

/*
void callback_write_modbus_address(void *obs)
{
	uint16_t auxMbAddress;
	uint8_t  mbAddress;
	
	(void)obs;
	
	ASSERT(modbus_slave_read_register_holding(&auxMbAddress, MB_MBADDRESS_ADDRESS, 1) == 0);
	mbAddress = auxMbAddress;
	EEPROM_write_modbus_address(mbAddress);
}

void callback_write_modbus_baudrate(void *obs)
{
	uint16_t auxMbBaudrate;
	uint8_t  baudPar;
	
	(void)obs;
	
	ASSERT(modbus_slave_read_register_holding(&auxMbBaudrate, MB_MBBAUDRATE_ADDRESS, 1) == 0);
	baudPar = auxMbBaudrate;
	EEPROM_write_modbus_baudrate(baudPar);
}

void callback_write_id_sensor(void *obs)
{
	uint16_t auxSensorType;
	uint8_t  sensorType;
	
	(void)obs;
	
	ASSERT(modbus_slave_read_register_holding(&auxSensorType, MB_ID_SENSOR_PRELOAD_ADDRESS, MB_ID_SENSOR_PRELOAD_LEN) == 0);
	sensorType = auxSensorType;
	EEPROM_write_sensor_type(sensorType);
}

void callback_write_serial_number(void *obs)
{
	uint16_t i;
	uint16_t aux;
	uint8_t  serialNumber[M24C02_SERIAL_NUMBER_LENGTH];

	(void)obs;
	
	for( i = 0; i < M24C02_SERIAL_NUMBER_LENGTH/2; i++)
	{
		ASSERT(modbus_slave_read_register_holding(&aux, MB_SERIAL_NUMBER_PRELOAD_ADDRESS+i, 1) == 0);
		serialNumber[i*2] = aux >> 8;
		serialNumber[i*2 + 1] = aux & 0xFF;
	}
	EEPROM_write_serial_number(serialNumber);
}

void callback_write_firmware_version(void *obs)
{
	uint16_t auxFirmwareVersion;
	uint8_t  firmwareVersion;
	
	(void)obs;
	
	ASSERT(modbus_slave_read_register_holding(&auxFirmwareVersion, MB_FIRMWARE_VERSION_PRELOAD_ADDRESS, MB_FIRMWARE_VERSION_PRELOAD_LEN) == 0);
	firmwareVersion = auxFirmwareVersion;
	EEPROM_write_firmware_version(firmwareVersion);
}

void callback_write_hardware_version(void *obs)
{
	uint16_t auxHardwareVersion;
	uint8_t  hardwareVersion;
	
	(void)obs;
	
	ASSERT(modbus_slave_read_register_holding(&auxHardwareVersion, MB_HARDWARE_VERSION_PRELOAD_ADDRESS, MB_HARDWARE_VERSION_PRELOAD_LEN) == 0);
	hardwareVersion = auxHardwareVersion;
	EEPROM_write_hardware_version(hardwareVersion);	
}

void callback_write_accel_fsr(void *obs)
{
	uint16_t auxFSR;
	uint8_t  fsr;
	
	(void)obs;
	
	ASSERT(modbus_slave_read_register_holding(&auxFSR, MB_ACCEL_FSR_ADDRESS, 1) == 0);
	fsr = auxFSR;
	EEPROM_write_FSR(fsr);	
}

void callback_write_acquisition_start_stop(void *obs)
{
	uint16_t mbMode;
	
	(void)obs;

	ASSERT(modbus_slave_read_register_holding(&mbMode, MB_ACQ_RUN_STOP_ADDRESS, MB_ACQ_RUN_STOP_LEN)==0);
	
	if(mbMode == MODE_NORMAL)
	{
		ActiveObject_send_event(AOmeasuringSystem, SIG_ENABLE_ACQUISITION);
	}
	else
	{
		ActiveObject_send_event(AOmeasuringSystem, SIG_DISABLE_ACQUISITION);
	}
}

void callback_write_clear_teSensor_status(void *obs)
{
	uint16_t clearteSensorStatus;
	
	(void)obs;
	
	ASSERT( modbus_slave_read_register_holding(&clearteSensorStatus, MB_CLEAR_TESENSOR_STATUS_ADDRESS, MB_CLEAR_TESENSOR_STATUS_LEN) == 0 );
	
	if(clearteSensorStatus == 1)
	{
		ActiveObject_send_event(AOmeasuringSystem, SIG_CLEAR_TESENSOR_STATUS);
	}
	
	// Se resetea el valor de este registro
	clearteSensorStatus = 0;
	ASSERT(modbus_slave_write_register_holding(&clearteSensorStatus, MB_CLEAR_TESENSOR_STATUS_ADDRESS, MB_CLEAR_TESENSOR_STATUS_LEN)==0);
}

void callback_write_reset_device(void *obs)
{
	uint16_t resetDevice;
	
	(void)obs;
	
	ASSERT( modbus_slave_read_register_holding(&resetDevice, MB_RESET_DEVICE_ADDRESS, MB_RESET_DEVICE_LEN) == 0 );
	
	if(resetDevice == 1)
	{
		ActiveObject_send_event(AOmeasuringSystem, SIG_START_RESET_DEVICE);
	}	
}

*/
