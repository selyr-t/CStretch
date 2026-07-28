//  standard c library
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//  math libraries
#include <math.h>
#include <time.h>
#include <complex.h>

// header files
#include "include/fft.h"

//  custom declarations
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

//=============================================================// 
//                FFT COMPUTATION (COOLEY-TUKEY)
//=============================================================//
/*  
    Overview:
    -   Implementation of the recursive Cooley-Tukey Fast Fourier 
        Transform (FFT)
    
    -   Takes an array of complex numbers and computes 
        their discrete Fourier transform in an efficient way.

    -   Reduces computational efficiency from (N)^2 to N Log(N) 
        which allows for real-time operations
    
    -   Recursively splits data into "even" and "odd" indices 
        until reaching a base case which 

    Parameters:
    -   x   : a float pointer to an array of N complex float numbers
    -   N   : the number of elements in the array
*/

void fft(complex float* x, int N) {          
    if (N <= 1) return;                                             // If there are less than 2 elements terminate recursion     
    //——————————————————————————————————————————————————————————————//
    // allocate two arrays that will evenlly split the data
    //——————————————————————————————————————————————————————————————//
    complex float* even = malloc(N / 2 * sizeof(complex float));    // store even indices
    complex float* odd  = malloc(N / 2 * sizeof(complex float));    // store odd indices

    for (int i = 0; i < N / 2; ++i) {                               // split the data in half
        even[i] = x[i*2];                                           // Populate the "even" index array
        odd[i]  = x[i*2 + 1];                                       // Populate the "odd" index array
    }
    //——————————————————————————————————————————————————————————————//
    // recursive calls on each array until base case is reached
    //——————————————————————————————————————————————————————————————//
    fft(even, N / 2);           // recursion for "even" array
    fft(odd, N / 2);            // recursion for "odd" array
    //——————————————————————————————————————————————————————————————//
    // combine results using a "twiddle factor" after recursion 
    //——————————————————————————————————————————————————————————————//
    for (int k = 0; k < N / 2; ++k) {                               // for each index k...
        complex float t = cexpf(-2.0f * I * M_PI * k / N) * odd[k]; // rotate the phase of the odd-indexed part of the transform so that it can be combined...
        x[k]        = even[k] + t;                                  // Lower Frequencies:   Compute the sum of the even component and the phase-rotated odd component
        x[k + N/2]  = even[k] - t;                                  // Higher Frequencies:  Compute the difference between the even component and the same rotated odd component
    }
    //——————————————————————————————————————————————————————————————//
    // release the allocated memory for both the temporary arrays
    //——————————————————————————————————————————————————————————————//
    free(even);
    free(odd);
}

//=============================================================// 
//                IFFT COMPUTATION (COOLEY-TUKEY)
//=============================================================//
/*  
    Overview:
        -   Reverse process of the FFT 
            (reverse sign of the exponent in the FFT)
        
        -   Computed by taking the conjugate of the input, 
            applying the forward FFT, and then conjugating the result
    
    Parameters:
    -   x   : a float pointer to an array of N complex float numbers
    -   N   : the number of elements in the array
*/
void ifft(complex float* x, int N) {
    //——————————————————————————————————————————————————————————————//
    // The first conjugation computes the FFT with an inverted sign 
    // in the exponent compared to the standard DFT 
    //——————————————————————————————————————————————————————————————//
    for (int i = 0; i < N; ++i)                                     // for each element "i" in the input array
        x[i] = conjf(x[i]);                                         // take the complex conjugate (reverse sign of the imaginary)
    //——————————————————————————————————————————————————————————————//
    // The standard FFT is performed
    //——————————————————————————————————————————————————————————————//
    fft(x, N);                                                      // Compute the FFT

    //——————————————————————————————————————————————————————————————//
    // Each element is then conjugated again which reverses the effect 
    // of the first conjugation but only after the FFT has been applied
    //——————————————————————————————————————————————————————————————//
    for (int i = 0; i < N; ++i)                                     // for each element "i" in the post-FFT array
        
        //——————————————————————————————————————————————————————————//
        // Conjugate and Normalize by dividing each element by N
        //——————————————————————————————————————————————————————————//
        x[i] = conjf(x[i]) / N;                                     // 1/N is required because the forward FFT does not include this scaling
}