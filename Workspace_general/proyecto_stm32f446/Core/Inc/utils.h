/*
 * utils.h
 *
 * Created: 5/1/2025 22:27:36
 *  Author: fnunez
 */ 

#ifndef UTILS_H_
#define UTILS_H_

// #include <asf.h>

#define CODE_PROFILER_TAG_STATE_INITIAL                  0
#define CODE_PROFILER_TAG_STATE_IDLE                     1
#define CODE_PROFILER_TAG_STATE_ACQUIRING_VIBRATION      2
#define CODE_PROFILER_TAG_STATE_ACQUIRING_SAMPLE_RATE    3
#define CODE_PROFILER_TAG_STATE_PROCESSING_VIBRATION     4
#define CODE_PROFILER_TAG_STATE_ACQUIRING_TEMPERATURE    5
#define CODE_PROFILER_TAG_STATE_PROCESSING_TEMPERATURE   6
#define CODE_PROFILER_TAG_STATE_SUSPENDED                7
#define CODE_PROFILER_TAG_STAGE_TIMEOUT                  8

#define CODE_PROFILER_TAG_STATE_VIBRATION_INITIAL                  9
#define CODE_PROFILER_TAG_STATE_VIBRATION_IDLE                     10
#define CODE_PROFILER_TAG_STATE_VIBRATION_WAITING_FIFO_THRESHOLD   11
#define CODE_PROFILER_TAG_STATE_VIBRATION_ACQUIRING_READING_FIFO   12
#define CODE_PROFILER_TAG_STATE_VIBRATION_ACQUIRING_FIFO_READ_DONE 13

#define CODE_PROFILER_TAG_STAGE_MODBUS_ADAPTER_IDLE    14
#define CODE_PROFILER_TAG_STAGE_MODBUS_ADAPTER_POLLING 15

#define CODE_PROFILER_TAG_POST_EV_START_POLLING 16
#define CODE_PROFILER_TAG_POST_EV_STOP_POLLING  17

#define CODE_PROFILER_TAG_STATE_PROCESSING_AND_UPDATING 22

/**
void compute_statistics_vibration       ( float * const samples, uint16_t const lenSamples, struct StatisticsVibration_t * const statistics );
void compute_statistics_temperature     ( float * const samples, uint16_t const lenSamples, struct StatisticsTemp_t * const statistics );
void compute_fft                        ( float * const samples, float * const auxFFTreal, float * const auxFFTimag, float * const fftModOutput, float * const fftPhaseOutput, uint16_t const len );
void compute_fft_2048                   ( float * const samples, float * fftOut, uint16_t lenSamples );
void spi_master_transfer                ( Spi* handler, void *p_tbuf, uint32_t tsize, void *p_rbuf, uint32_t rsize );
void uart_send_array_float              ( Uart *p_uart, float *arr, uint32_t len );
*/

#endif /* UTILS_H_ */
