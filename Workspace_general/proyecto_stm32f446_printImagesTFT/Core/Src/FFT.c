/*/*!
 * @file FFT.c
 * @par Company
 *  HITEC SRL ~ Sensing & Control
 * @authors Martin Mello Teggia ~ <a href = "mailto: mmello@hitec.com.ar">mmello@@hitec.com.ar</a> @n
 *  Santiago Esteva ~ <a href = "mailto: sesteva@hitec.com.ar">sesteva@@hitec.com.ar</a>
 * @par Doxygen Editor
 * 	Daniel Di Módica ~ <a href = "mailto: ddimodica@hitec.com.ar">ddimodica@@hitec.com.ar</a>
 * @date 2/12/2022 14:10:36
 * @version 1.0
 * @brief FFT
 */

#include <stdint.h>
#include "FFT.h"
#include "Tables.h"

void FFT(float real[MaxValues], float imag[MaxValues])
{
	uint16_t i = 0;
	uint16_t numOfProblems = 1;
	uint16_t problemSize = MaxValues;
	uint16_t halfSize = 0;
	uint16_t valueLast, valueFirst, twiddleFactor;
	float temporalReal, temporalImaginary, auxReal, auxImaginary;
	uint16_t j, k;
	
	// Radix2 fft algorithm
	while (problemSize > 1) 
	{
		halfSize = problemSize/2;
		for (k=0; k<=(numOfProblems - 1); k++) 
		{
			valueFirst = k * problemSize;
			valueLast = valueFirst + halfSize - 1;
			twiddleFactor = 0;
			for (j=valueFirst; j<=valueLast; j++) 
			{
				temporalReal = real[j];
				temporalImaginary = imag[j];
				real[j] = temporalReal + real[j + halfSize];
				imag[j] = temporalImaginary + imag[j + halfSize];
				auxReal = real[j + halfSize];
				auxImaginary = imag[j + halfSize];
				real[j + halfSize] = (temporalReal - auxReal) * cos_table[twiddleFactor] + (temporalImaginary - auxImaginary) * sin_table[twiddleFactor];
				imag[j + halfSize] = (-1.0f) * (temporalReal - auxReal) * sin_table[twiddleFactor] + (temporalImaginary - auxImaginary) * cos_table[twiddleFactor];
				twiddleFactor = twiddleFactor + numOfProblems;
			}
		}
		numOfProblems = 2 * numOfProblems;
		problemSize = halfSize;
	}

	// Reorder values so they make sense.
	// The output of the algorithm previously used has the results in bit reversed order (i.e. 100 result is on position 001).
	for(i=0; i<MaxValues; i++) 
	{
		j = reverseBits(i);
		if (j>i) {	// Only swap the values which weren't already swapped
			temporalReal = real[i];
			real[i] = real[j];
			real[j] = temporalReal;
			temporalImaginary = imag[i];
			imag[i] = imag[j];
			imag[j] = temporalImaginary;
		}
		if (i==j){
			real[i] = real[i];
			imag[i] = imag[i];
		}
	}
}

void IFFT(float real[MaxValues], float imag[MaxValues])
{
	FFT(imag, real);
}

void FFTScale(float real[MaxValues], float imag[MaxValues]) 
{
	real[0] = real[0] / ScalingFactor;
	imag[0] = imag[0] / ScalingFactor;
	for (uint16_t i = 1; i < MaxValues; i++) 
	{
		real[i] = (real[i] * 2) / ScalingFactor;
		imag[i] = (imag[i] * 2) / ScalingFactor;
	}
}

void FFTScaleTruncated(float real[MaxValues], float imag[MaxValues], float offset, float underfrequencyValues) 
{
	real[0] = real[0] / ScalingFactor;
	imag[0] = imag[0] / ScalingFactor;
	for (uint16_t i = 1; i < MaxValues; i++) {
		real[i] = (real[i] * 2) / ScalingFactor;
		imag[i] = (imag[i] * 2) / ScalingFactor;
	}
	for (uint16_t i = 0; i < MaxValues; i++) {
		if (i < underfrequencyValues) {
			real[i] = 0;
			imag[i] = 0;
		} else {
			if (absoluteValue(real[i]) < offset) real[i] = 0;
			else if (real[i] > 0) real[i] = real[i] - offset;
			else real[i] = real[i] + offset;
			
			if (absoluteValue(imag[i]) < offset) imag[i] = 0;
			else if (imag[i] > 0) imag[i] = imag[i] - offset;
			else imag[i] = imag[i] + offset;
		}
	}
}

void FFTScaleHalf(float real[MaxValues], float imag[MaxValues])
{
	real[0] = real[0] / ScalingFactor;
	imag[0] = imag[0] / ScalingFactor;
	for (uint16_t i=1; i<MaxValues/2; i++){
		real[i] = (real[i] * 2) / ScalingFactor;
		imag[i] = (imag[i] * 2) / ScalingFactor;
	}
}

void IFFTScale(float real[MaxValues], float imag[MaxValues])
{
	real[0] = real[0];
	imag[0] = imag[0];
	for (uint16_t i=1; i<MaxValues; i++){
		real[i] = real[i];
		imag[i] = imag[i];
	}
}

void FFTModule(float real[MaxValues], float imag[MaxValues], float *output)
{
	uint16_t i=0;
	for (i=0; i<MaxValues; i++){
		output[i] = squareRootOptimized((real[i]*real[i])+(imag[i]*imag[i]));
	}
}

void FFTModuleHalf(float real[MaxValues], float imag[MaxValues], float *output)
{
	uint16_t i=0;
	for (i=0; i<MaxFFTValues; i++){
		output[i] = squareRootOptimized((real[i]*real[i])+(imag[i]*imag[i]));
	}
}

// Computes the maximum frequency from the vector input, and loads it into the peakFrequency pointer.
void FFTMaxFrecuency(float *vectorInput, float *peakFrequency)
{
	uint16_t i, j;
	j = 1;
	for (i=1; i<(MaxFFTValues); i++){
		if (vectorInput[i] > vectorInput[j]) j=i;
	}
	*peakFrequency = j*1.0;
}

// Computes the maximum frequency from the vector input, and loads it into the peakFrequency pointer.
void FFTMaxFrecuencyIndex(float *vectorInput, uint16_t *maxFrequencyIndex)
{
	uint16_t i, j;
	j = 1;
	for (i=1; i<(MaxFFTValues); i++)
	{
		if (vectorInput[i] > vectorInput[j])
		{
			j=i;
		}
	}
	*maxFrequencyIndex = j;
}

// Computes the reverse bit to bit from the input number (for example, 1000b transforms into 0001b).
uint16_t reverseBits(uint16_t x) 
{
	uint16_t result = 0;
	for (int i = 0; i < 11; i++, x >>= 1)
	result = (result << 1) | (x & 0b1);
	return result;
}

// Receives a real and imaginary vector, and computes over the output vector the arc tan of the division of input vectors.
void FFTPhase(float real[MaxValues], float imag[MaxValues], float *output)
{
	uint16_t i=0;
	for (i=0; i<MaxValues; i++){
		output[i] = ApproxAtan2Bett(imag[i],real[i]); // you must add *SacleFFTPhase if you want a degrees vector
	}
}

// Receives a real and imaginary vector, and computes over the output vector the arc tan of the division of input vectors (up to half the range).
void FFTPhaseHalf(float real[MaxValues], float imag[MaxValues], float *output)
{
	uint16_t i=0;
	for (i=0; i<MaxFFTValues; i++){
		output[i] = ApproxAtan2Bett(imag[i],real[i]); // you must add *SacleFFTPhase if you want a degrees vector
	}
}