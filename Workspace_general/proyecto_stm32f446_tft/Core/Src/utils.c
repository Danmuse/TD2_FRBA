/*
 * utils.c
 *
 * Created: 5/1/2025 22:29:52
 */ 

// #include <asf.h>
#include <MathEQSL.h>

// #include "arm_math.h"
#include "FFT.h"
#include "utils.h"


/***************************************************************************//**

 @brief		Checks if a number is a power of two or not.

 @details	A power of two number is represented in bits as:
			2    = 0000000010
			4    = 0000000100
			8    = 0000001000
			...
			1024 = 10000000000

			If 1024 = x, by doing y = x - 1, then
			y = 1023 = 0111111111
			
			Finally the operation x AND y = 
			1000000000 AND 0111111111 = 0000000000

			The same is valid for every power of two number.

 @param		x	the number to check if it is power of two or not.

 @return	- true:		The number corresponds to a valid handle.
			- false:	The number does not correspond to a valid handle.

*******************************************************************************/
/*
static Bool_t is_power_of_two(uint32_t x)
{
	if( (x & (x - 1)) == 0 )
	{
		return TRUE;
	}
	
	return FALSE;
}

static void sort_interleaved_array_float(float *arr, uint32_t len)
{
	uint32_t start;
	uint32_t end;
	uint32_t startQ1;
	uint32_t endQ1;
	uint32_t startQ2;
	uint32_t endQ2;
	float aux;
	uint32_t groups;
	uint32_t i;
	uint32_t lenGroups;
	
	ASSERT(arr!=NULL);
	ASSERT(is_power_of_two(len));
	
	// Si el array es de longitud 2 --> no hay nada por hacer
	if( len == 2)
	{
		return;
	}

	// �Cuantos grupos de 4 se pueden formar?
	groups = len >> 2;
	lenGroups = 4;

	// Mientras haya grupos por ordenar:
	while(groups > 0)
	{
		start = 0;
		end = lenGroups-1;
		
		for(i = 0; i < groups; i++)
		{
			// Una vez ordenadas ambas mitades, se divde el array en 4 y se intercambian Q1 con Q2:
			// arr = {Q0; Q1; Q2; Q3} --> {Q0; Q2; Q1; Q3}
			startQ1 = start + lenGroups/4;
			endQ1   = start + lenGroups/2-1;
			startQ2 = endQ1+1;
			endQ2   = start + lenGroups - lenGroups/4 - 1;
			
			// La longitud de ambos cuartos debe ser igual, sino es un bug
			ASSERT((endQ1 - startQ1) == (endQ2 - startQ2));
			
			// Se hace un swap 1 a 1 de ambos cuartos
			while(startQ1 <= endQ1)
			{
				aux = arr[startQ1];
				arr[startQ1] = arr[startQ2];
				arr[startQ2] = aux;
				startQ1++;
				startQ2++;
			}

			start += lenGroups;
			end+=lenGroups;
		}
		// Ahora se van a formar grupos de 8
		// La cantidad de grupos baja a la mitad
		groups = groups >> 1;
		// La longitud de los grupos se duplica
		lenGroups = lenGroups<<1;
	}

	return;
}

void compute_statistics_vibration(float * const samples, uint16_t const lenSamples, struct StatisticsVibration_t * const statistics)
{
	float maximum =- 2000000, minimum = 2000000;
	uint32_t i;
	float aux = 0;
	
	ASSERT(samples!=NULL);
	ASSERT(statistics!=NULL);
	ASSERT(lenSamples!=0);
	
	statistics->m_average  = 0;
	statistics->m_valueRMS = 0;
	statistics->m_skewness = 0;
	statistics->m_kurtosis = 0;
	
	// Se calcula el valor medio:
	for (i = 0; i < lenSamples; i++)
	{
		statistics->m_average += samples[i];
	}
	statistics->m_average = statistics->m_average/lenSamples;
	
	for ( i = 0; i < lenSamples; i++)
	{		
		aux = samples[i]-statistics->m_average;
		statistics->m_valueRMS = statistics->m_valueRMS + aux * aux;
		statistics->m_skewness = statistics->m_skewness + aux * aux * aux;
		statistics->m_kurtosis = statistics->m_kurtosis + aux * aux * aux * aux;
		
		if(samples[i]>maximum)
		{
			maximum = samples[i];
		}
		
		if(samples[i] < minimum)
		{
			minimum = samples[i];
		}
	}
	
	// Valor RMS
	statistics->m_valueRMS = statistics->m_valueRMS / lenSamples;
	statistics->m_valueRMS = squareRootOptimized(statistics->m_valueRMS);
	
	// Skewness y kurtosis: se considera el caso particular donde el valor RMS dio exactamente 0
	// if(statistics->m_valueRMS != 0) <-- no le gusta al compilador
	if( statistics->m_valueRMS > 0.0 || statistics->m_valueRMS < 0.0)
	{
		statistics->m_skewness = statistics->m_skewness / lenSamples / (statistics->m_valueRMS * statistics->m_valueRMS * statistics->m_valueRMS);
		statistics->m_kurtosis = statistics->m_kurtosis / lenSamples / (statistics->m_valueRMS * statistics->m_valueRMS * statistics->m_valueRMS * statistics->m_valueRMS);
	}
	else
	{
		statistics->m_skewness = 0;
		statistics->m_kurtosis = 0;
	}
	
	maximum = (square((float)maximum-(statistics->m_average)));
	minimum = (square((float)minimum-(statistics->m_average)));
	
	if (maximum > minimum)
	{
		(statistics->m_peak) = squareRootOptimized(maximum);
	}
	else
	{
		(statistics->m_peak) = squareRootOptimized(minimum);
	}
	
	// Factor de cresta: se considera el caso particular donde el valor RMS dio exactamente 0. Se lo fuerza a 0 para salvar la divis�n por 0.
	// if(statistics->m_valueRMS != 0) <- no le gusta al compilador
	if( statistics->m_valueRMS > 0.0 || statistics->m_valueRMS < 0.0)
	{
		statistics->m_crestFactor = statistics->m_peak/statistics->m_valueRMS;
	}
	else
	{
		statistics->m_crestFactor = 0;
	}
}

void compute_fft(float * const samples, float * const auxFFTreal, float * const auxFFTimag, float * const fftModOutput, float * const fftPhaseOutput, uint16_t const lenSamples)
{
	uint16_t i;
	
	ASSERT(samples!=NULL);
	ASSERT(fftModOutput!=NULL);
	ASSERT(fftPhaseOutput!=NULL);
	ASSERT(lenSamples==MaxValues);
	
	for (i = 0; i < lenSamples; i++)
	{
		auxFFTreal[i] = samples[i];
		auxFFTimag[i] = 0.0;
	}
	
	FFT(auxFFTreal, auxFFTimag);
	FFTScaleHalf(auxFFTreal, auxFFTimag);
	FFTModuleHalf(auxFFTreal, auxFFTimag, fftModOutput);
	FFTPhaseHalf(auxFFTreal, auxFFTimag, fftPhaseOutput);
}

void compute_statistics_temperature(float * const samples, uint16_t const lenSamples, struct StatisticsTemp_t * const statistics)
{
	ASSERT(samples!=NULL);
	ASSERT(statistics!=NULL);
	
	statistics->m_average = getTruncatedMean(samples, lenSamples);
}

void spi_master_transfer(Spi* handler, void *p_tbuf, uint32_t tsize, void *p_rbuf, uint32_t rsize)
{
	ASSERT(handler!=NULL);
	ASSERT(p_tbuf!=NULL);
	ASSERT(p_rbuf!=NULL);
	
	pdc_packet_t pdc_spi_packet;

	pdc_spi_packet.ul_addr = (uint32_t)p_rbuf;
	pdc_spi_packet.ul_size = rsize;
	pdc_rx_init(spi_get_pdc_base(handler), &pdc_spi_packet, NULL);

	pdc_spi_packet.ul_addr = (uint32_t)p_tbuf;
	pdc_spi_packet.ul_size = tsize;
	pdc_tx_init(spi_get_pdc_base(handler), &pdc_spi_packet, NULL);
	
	// Enable the RX and TX PDC transfer requests
	pdc_enable_transfer(spi_get_pdc_base(handler), PERIPH_PTCR_RXTEN | PERIPH_PTCR_TXTEN);

	// Waiting transfer done
	while((spi_read_status(handler) & SPI_SR_RXBUFF) == 0);
	
	// Disable the RX and TX PDC transfer requests
	pdc_disable_transfer(spi_get_pdc_base(handler), PERIPH_PTCR_RXTDIS | PERIPH_PTCR_TXTDIS);
}

void compute_fft_2048(float * const samples, float * fftOut, uint16_t lenSamples)
{
	uint16_t i;
	arm_rfft_fast_instance_f32 instRfftF32;
	float real;
	float imag;
	
	ASSERT(samples!=NULL);
	ASSERT(fftOut!=NULL);
	ASSERT(lenSamples==4096);
	
	// C�lculo de la FFT, parte real e imaginaria. En el array
	// fftOut se guardan los valores intercalados:
	// fftOut = {real[0], imag[0], real[1], imag[1], ..., real[2047], imag[2047]}
	ASSERT(arm_rfft_fast_init_f32(&instRfftF32, 4096)==ARM_MATH_SUCCESS);
	arm_rfft_fast_f32(&instRfftF32, samples, fftOut, 0);
	
	// Se calcula m�dulo y fase y se reemplazan en el array fftOut.
	// El array tiene la siguiente forma:
	// fftOut = {real[0], imag[0], real[1], imag[1], ..., real[2047], imag[2047]}
	// Luego tendr� la siguiente forma:
	// fftOut = {G[0], phi[0], G[1], phi[1], ..., G[2047], phi[2047]}
	
	// Caso particular para la continua: no se divide por ra�z de dos,
	// ni se multiplica por 2.
	real = fftOut[0];
	imag = fftOut[1];
	arm_sqrt_f32(real * real + imag * imag, &(fftOut[0]));
	fftOut[0] = fftOut[0] / 4096;
	fftOut[1] = ApproxAtan2Bett(imag, real);
	
	// Resto de los puntos: se dividen por raiz de 2 para obtener el valor RMS.
	// Se multiplican por 2 porque la FFT es sim�trica.
	for (i = 1; i < 2048; i++)
	{
		real = fftOut[2*i];
		imag = fftOut[2*i+1];
		arm_sqrt_f32(real * real + imag * imag, &(fftOut[2*i]));
		fftOut[2*i] = fftOut[2*i] * 2 * M_SQRT1_2 / 4096;
		fftOut[2*i+1] = ApproxAtan2Bett(imag, real);
	}
	
	// Se reordena el array fftOut para que tenga la siguiente pinta:
	// fftOut = {G[0], G[1], ..., G[2047], phi[0], phi[1], ..., phi[2047]}
	sort_interleaved_array_float(fftOut, 4096);
}

void uart_send_array_float(Uart *p_uart, float *arr, uint32_t len)
{
	uint32_t i,j;
	float *aux;
	
	ASSERT(arr!=NULL);
	ASSERT(len>0);
	
	for(i = 0; i < len; i++)
	{
		aux = &(arr[i]);
		
		for(j = 0; j < 4; j++)
		{
			while(!(uart_is_tx_ready(p_uart)));
			uart_write(p_uart, ((uint8_t*)aux)[j]);
		}
	}
}
*/
