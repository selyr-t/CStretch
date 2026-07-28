#ifndef AUDIO_UTILITY_H
#define AUDIO_UTILITY_H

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

// Custom declarations
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

// Struct to encapsulate audio file information
typedef struct {
    int samplerate;
    int num_frames;
    float *mono;
} AudioData;

// Function declarations
AudioData file_read(const char *filename, SF_INFO *sfinfo_ptr);
int write_audio_output(const char *output_filename, const SF_INFO *original_sfinfo, const AudioData *audio, const float *output_buffer);
void hann_window(float *window, int size);
void normalize(float *data, int output_length, float maximum_level);
int sola_align(const float *output, int output_len, const float *window, int window_len, int last_output_idx, int search_radius);
float* compute_spectral_flux(const float* audio, int num_samples, int samplerate, int* num_flux_frames);

#endif // AUDIO_UTILITY_H