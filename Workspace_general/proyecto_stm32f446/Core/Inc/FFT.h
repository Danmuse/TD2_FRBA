/*!
 * @file FFT.h
 * @par Company
 *  HITEC SRL ~ Sensing & Control
 * @authors Martin Mello Teggia ~ <a href = "mailto: mmello@hitec.com.ar">mmello@@hitec.com.ar</a> @n
 *  Santiago Esteva ~ <a href = "mailto: sesteva@hitec.com.ar">sesteva@@hitec.com.ar</a>
 * @par Doxygen Editor
 * 	Daniel Di Módica ~ <a href = "mailto: ddimodica@hitec.com.ar">ddimodica@@hitec.com.ar</a>
 * @date 2/12/2022 14:10:36
 * @version 1.0
 * @brief FFT API
 * @details @par Description
 * 	The <b>FFT</b> library computes the fast fourier transform of a <tt>2048</tt> complex vector input.
 *  The transform is done operating with the complex values split into <tt>2</tt> floating point vectors, one with the imaginary part, and one with the real part of the complex vector. @n
 * 	Functions in this library allow the user to compute the fast fourier transform and its inverse with complex Input/Output (<tt>I/O</tt>).
 * 	If the input is a real vector, the output will be symmetrical, so a reduced output can be computed using the "moduleHalf" function, 
 *  resulting in a <tt>1024</tt> values output vector containing the module of the complex output vector.
 */

#ifndef _FFT_H_
#define _FFT_H_

#include "MathEQSL.h"

//! @hideinitializer Number that scales or multiplies a certain amount. Equivalent to operating @f$ \frac{MaxValues}{\sqrt{2}} @f$.
#define ScalingFactor MaxValues / 1.4142 //!< <pre><strong>Value:</strong> 1448.1685
//! @hideinitializer Number that scales or multiplies a certain amount.
#define SacleFFTPhase	180.0 / Pi

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FFT functions, taking into account a 2048 input vector size (for real and imaginary parts)
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*!
 * @brief Takes the real and imaginary vectors from the original domain, and gives back the FFT of the input, split into real and imaginary parts.
 * Does not compute the module of the output, so output information is in the form of complex vectors instead of module and fase.
 * A scaling is done taking into account the input size, since the algorithm itself scales the input as it progresses.
 * @param real: pointer to a float array to store the real vector of the FFT
 * @param img: pointer to a float array to store the imaginary vector of the FFT
 * @return no return value
 */
void FFT(float [MaxValues], float [MaxValues]);
/*!
 * @brief Computes the Inverse FFT of the input vectors, to return to the time domain.
 * The output is swaped, so the real vector is actually the imaginary part, and vice versa.
 * @param real: pointer to a float array to store the real vector of the FFT
 * @param img: pointer to a float array to store the imaginary vector of the FFT
 * @return no return value
 */
void IFFT(float [MaxValues], float [MaxValues]);
/*!
 * @brief Scales the real and imaginary vectors taking into account the input vector size
 * @param real: pointer to a float array to store the real vector of the FFT
 * @param img: pointer to a float array to store the imaginary vector of the FFT
 * @return no return value
 */
void FFTScale(float [MaxValues], float [MaxValues]);
/*!
 * @brief Scales the real and imaginary vectors taking into account the input vector size, and a minimum value to consider it valid.
 * @param real: pointer to a float array to store the real vector of the FFT
 * @param img: pointer to a float array to store the imaginary vector of the FFT
 * @param offset : offset value to truncate the vectors
 * @param underfrequencyValues : minimum frequency value to consider the data valid
 * @return no return value
 */
void FFTScaleTruncated(float [MaxValues], float [MaxValues], float, float);
/*!
 * @brief Scales the real and imaginary vectors taking into account the input vector size
 * @param real: pointer to a float array to store the real vector of the FFT
 * @param img: pointer to a float array to store the imaginary vector of the FFT
 * @return no return value
 */
void FFTScaleHalf(float [MaxValues], float [MaxValues]);
/*!
 * @brief Scales the real and imaginary vectors.
 * Since the vectors were scaled by 1/sqrt(2) when doing the FFT, they need to be resized by multiplying them by sqrt(2)
 * @param real: pointer to a float array to store the real vector of the FFT
 * @param img: pointer to a float array to store the imaginary vector of the FFT
 * @return no return value
 */
void IFFTScale(float [MaxValues], float [MaxValues]);
/*!
 * @brief Receives a real and imaginary vector, and computes over the output vector the square root of the sum of input vector squares.
 * @param real: pointer to a float array that store the real vector of the FFT
 * @param img: pointer to a float array that store the imaginary vector of the FFT
 * @param output: pointer to a float array to store the Module vector of the FFT
 * @return no return value
 */
void FFTModule(float [MaxValues], float [MaxValues], float *output);
/*!
 * @brief Receives a real and imaginary vector, and computes over the output vector the square root of the sum of input vector squares (up to half the range).
 * @param real: pointer to a float array that store the real vector of the FFT
 * @param img: pointer to a float array that store the imaginary vector of the FFT
 * @param output: pointer to a float array to store the Module vector of the FFT
 * @return no return value
 */
void FFTModuleHalf(float [MaxValues], float [MaxValues], float *output);
/*!
 * @brief Computes the maximum frequency from the vector input, and loads it into the peakFrequency pointer.
 * @param vectorInput: pointer to a float array that store the vector of the FFT to compute
 * @param peakFrequency: pointer to a float to store the maximun frequency of the FFT
 * @return no return value
 */
void FFTMaxFrecuency(float *, float *);

void FFTMaxFrecuencyIndex(float *vectorInput, uint16_t *maxFrequencyIndex);

/*!
 * @brief Computes the reverse bit to bit from the input number (for example, 1000b transforms into 0001b).
 * @param x: input number to compute the reverse
 * @return reverse number
 */
uint16_t reverseBits(uint16_t );
/*!
 * @brief Receives a real and imaginary vector, and computes over the output vector the arc tan of the division of input vectors.
 * @param real: pointer to a float array that store the real vector of the FFT
 * @param img: pointer to a float array that store the imaginary vector of the FFT
 * @param output: pointer to a float array to store the Phase vector of the FFT
 * @return no return value
 */
void FFTPhase(float real[MaxValues], float imag[MaxValues], float *output);
/*!
 * @brief Receives a real and imaginary vector, and computes over the output vector the arc tan of the division of input vectors (up to half the range).
 * @param real: pointer to a float array that store the real vector of the FFT
 * @param img: pointer to a float array that store the imaginary vector of the FFT
 * @param output: pointer to a float array to store the Phase vector of the FFT
 * @return no return value
 */
void FFTPhaseHalf(float real[MaxValues], float imag[MaxValues], float *output);

#endif
