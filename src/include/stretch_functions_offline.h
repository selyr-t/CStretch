#ifndef PITCH_TIME_H
#define PITCH_TIME_H

// Standard C library
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Math libraries
#include <math.h>
#include <time.h>
#include <complex.h>

// Audio libraries
#include "/opt/homebrew/include/sndfile.h"
#include "/opt/homebrew/include/portaudio.h"

// Custom headers
#include "fft.h"
#include "constants.h"
#include "audio_utility.h"

// Custom declarations
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

float* ola_stretch(
    const float* input, 
    int input_length,
    int samplerate, 
    float stretch_factor,
    int window_size,
    int hop_size);

float* sola_stretch(
    const float* input, 
    int input_length,
    int samplerate, 
    float stretch_factor,
    int window_size, 
    int hop_size);

void phase_vocoder(
    const float* input, 
    float* output, 
    int input_len, 
    int out_len, 
    float stretch_factor
);

#endif