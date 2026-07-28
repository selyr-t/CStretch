#ifndef FFT_H
#define FFT_H

#include <complex.h>

void fft(complex float* x, int N);
void ifft(complex float* x, int N);

#endif // FFT_H