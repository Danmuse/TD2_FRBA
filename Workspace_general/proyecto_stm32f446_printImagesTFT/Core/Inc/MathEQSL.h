#ifndef __MATH_EQSL_H
#define __MATH_EQSL_H

#include <math.h>
#include <stdint.h>

//! @hideinitializer Maximum number of samples.
#define MaxValues 2048 //!< <pre><strong>Value:</strong> 2048
//! @hideinitializer Maximum number of FFT's values. Equivalent to operating @f$ \frac{MaxValues}{2} @f$
#define MaxFFTValues MaxValues / 2 //!< <pre><strong>Value:</strong> 1024

//! @hideinitializer Represents the pi constant.
#define Pi 3.1415926535	//!< <pre><strong>Value:</strong> 3.1415926535
//! @hideinitializer Represents the time constant. Equivalent to operating @f$ 2\pi @f$
#define Tau 6.283185307	//!< <pre><strong>Value:</strong> 6.283185307
//! @hideinitializer Gravity coefficient for speed computation.
#define GravityFactor 9.79 //!< <pre><strong>Value:</strong> 9.79

// Constants for mathematical functions computation
//! @hideinitializer Square root of number <tt>2</tt>. Equivalent to operating @f$ \sqrt{2} @f$
#define ROOT2 1.4142135623730950488016887242096980785697 //!< <pre><strong>Value:</strong> 1.4142135623
//! @hideinitializer Logarithm in base <tt>2</tt> of number <tt>10</tt>. Equivalent to operating @f$ \log_{2}(10) @f$
#define LOG2_10 3.32192809489 //!< <pre><strong>Value:</strong> 3.3219280948

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Function prototypes
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/*!
 * @brief Computes the square of a float, returning its value over by name. 
 * @param a: float value to be compute
 * @return float result value
 */
float square(float a);
/*!
 * @brief omputes the square root of a float, it is very slow buy it works.
 * @param a: float value to be compute
 * @return float result value
 */
float squareRoot(float);
/*!
 * @brief Computes 10^num, as it is needed to calculate the square root of a number.
 * @param num: int value to compute the power of ten
 * @return float result value
 */
float powerOfTen(int);
/*!
 * @brief Converts the sound from db FS (decibels of Full Scale lecture) to db SPL. Since computing a log10() on the microcontroller is too expensive, the result is expressed as db.
 * @param value: float value to be compute
 * @return float result value
 */
float convertSoundToUsableValue(float);
/*!
 * @brief Convert two array of values from g/s to mm/s^2
 * @param real[MaxValues]: firt array to ve compute
 * @param imag[MaxValues]: second array to ve compute
 * @return no return value
 */
void AccelerationToSpeed(float [MaxValues], float [MaxValues], float odr);
/*!
 * @brief Computes the square root of a function, optimized for speed.
 * @param input: float value to be compute
 * @return float result value
 */
float squareRootOptimized (float);
/*!
 * @brief Computes the logarithm in base 10 of a given input number. Log10(x) = Log2(x)/log2(10).
 * @param input: float value to be compute
 * @return float result value
 */
float log10Optimized (float);
/*!
 * @brief Computes the mean value of a MaxValues size array
 * @param array: pointer to a float array to be compute
 * @return float result value
 */
float computeMeanValue(float *);
/*!
 * @brief Computes the peak value from a MaxValues size array, taking as input the array and its mean value (to avoid computing it multiple times). 
 * @param value: pointer to a float array to be compute
 * @param meanValue: float value of the array mean value
 * @return float result value
 */
float computePeakValue(float *, float);
/*!
 * @brief Computes the standard deviation from a MaxValues size array, and its mean value (to avoid computing it multiple times) 
 * @param value: pointer to a float array to be compute
 * @param meanValue: float value of the array mean value
 * @return float result value
 */
float computeSTDValue(float *, float);
/*!
 * @brief Converts any value which is closer to the offset than threshold to the offset value.
 * @param array: pointer to a float array to compute and store the result
 * @param threshold : float value of the threshold to compute
 * @param offset : float value of the offset to compute
 * @param a: float value to be compute
 * @return no param value
 */
void cropUnderresolutionValues(float *, float, float);
/*!
 * @brief Compute the truncated mean of the new array by getting rid of max and min value.
 * @param values: pointer to a float array to compute and store the result
 * @param numberOfValues : uint16_t value with the number of values in the array
 * @return float result value
 */
float getTruncatedMean (float *, uint16_t);
/*!
 * @brief Computes the absolute value of a float.
 * @param input: float value to be compute
 * @return float result value
 */
float absoluteValue(float input);
	
/************************************************************************************************************/
// mV/°K : Constante medida a mano para ajustar el sensor de temperatura. Deberia ser 10mV/°K
// Se puede hacer esto y en ese caso deberia medirse bien y guardarse en EEPROM o utilizarse resistencias
/************************************************************************************************************/
#define LM135_calibration 12.88f
/*!
 * @brief Convert the ADS115 lecture to a Temperature in celsius degrees
 * @param temperature: uint16_t lecture to be convert
 * @return float result value
 */
float convertADS115TemperatureToCelcius(uint16_t temperature);

/*!
 * @brief Computes the arctan of a float. Polynomial approximating arc tangent on the range -1,1. Max error < 0.005 (or 0.29 degrees)
 * @param z: float value to be compute
 * @return float result value
 */
float ApproxAtan(float );
/*!
 * @brief Computes the arctan of two floats numbers as numerator/denominator.
 * @param y: numerator float value to be compute
 * @param x: denominator float value to be compute
 * @return float result value
 */
float ApproxAtan2(float , float );
/*!
 * @brief Computes the arctan of a float. Same algorithm as ApproxAtan with one more order of approximation. Max error < 0.0005
 * @param z: float value to be compute
 * @return float result value
 */
float ApproxAtanBett(float );
/*!
 * @brief Computes the arctan of two floats numbers as numerator/denominator. Same algorithm as ApproxAtan2 with one more order of approximation.
 * @param y: numerator float value to be compute
 * @param x: denominator float value to be compute
 * @return float result value
 */
float ApproxAtan2Bett(float , float );

void multiply_ew(float * pOp1, float * pOp2, float * pRes, uint16_t size);

void searchMaxInArrayFloat(float *array, uint16_t lenArray, float *max, uint16_t *indexMax);

void copyArrayFloat(float *source, uint16_t lenSource, float *destiny, uint16_t lenDestiny);
	
#endif
