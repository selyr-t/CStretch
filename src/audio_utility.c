//  standard c library
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//  math libraries
#include <math.h>
#include <time.h>
#include <complex.h>

//  audio libraries
#include "include/audio_utility.h"

//  custom declarations
#define FRAME_SIZE 2048  // Frame size of each bin
#define HOP_SIZE   1024   // Hop size between bins
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

//——————————————————————————————————————————————————————————————//
//                          File Read
//——————————————————————————————————————————————————————————————//
/*
    Overview:
        -   Opens and reads an audio file using libsndfile.
        -   Converts multi-channel input to mono by averaging channels.
        -   Populates and returns an AudioData structure containing
            sample rate, number of frames, and a pointer to the mono buffer.

    Parameters:
        -   filename     : const char pointer to the input audio file path
        -   sfinfo_ptr   : pointer to an SF_INFO struct to store file metadata
                          (e.g., sample rate, channels, format, etc.)

    Returns:
        -   AudioData struct with:
            - samplerate : the sampling rate of the input audio
            - num_frames : the total number of frames (samples per channel)
            - mono       : pointer to mono audio buffer (float array)

    Notes:
        -   Caller must free the `mono` buffer after use.
        -   SF_INFO is populated for later use in writing or analysis.
*/
AudioData file_read(const char *filename, SF_INFO *sfinfo_ptr) {
    AudioData data = {0, 0, NULL};                              // Initialize return struct with default values

    //——————————————————————————————————————————————————————————//
    //  Open input audio file using libsndfile
    //——————————————————————————————————————————————————————————//
    SNDFILE *infile = sf_open(filename, SFM_READ, sfinfo_ptr);  // open file using provided path and metadata struct
    if (!infile) {                                              // check if file open failed
        fprintf(stderr, "Failed to open file: %s\n",            // print system error message
            sf_strerror(NULL));
        return data;                                            // return empty struct to signal failure
    }

    //——————————————————————————————————————————————————————————//
    //  Extract header metadata from SF_INFO and allocate buffers
    //——————————————————————————————————————————————————————————//
    data.samplerate = sfinfo_ptr->samplerate;                   // extract sample rate from file
    data.num_frames = sfinfo_ptr->frames;                       // extract total number of frames (per channel)
    int channels = sfinfo_ptr->channels;                        // extract number of channels (e.g., 2 for stereo)

    float *buffer = malloc(sizeof(float)                        // allocate buffer for raw multi-channel audio
    * data.num_frames * channels);     
    data.mono = malloc(sizeof(float) * data.num_frames);        // allocate buffer for mono-converted output
    if (!buffer || !data.mono) {                                // if either allocation fails...
        fprintf(stderr,                                         // report failure
            "Memory allocation failed for audio buffers.\n");   
        sf_close(infile);                                       // close file to avoid resource leak
        free(buffer);                                           // free potentially valid buffer
        data.mono = NULL;                                       // set output pointer to NULL to signal invalid result
        return data;
    }

    //——————————————————————————————————————————————————————————//
    //  Read interleaved audio data and convert to mono
    //——————————————————————————————————————————————————————————//
    sf_readf_float(infile, buffer, data.num_frames);            // read all frames (interleaved if multichannel)
    sf_close(infile);                                           // close input file once read is complete

    for (int i = 0; i < data.num_frames; i++) {                 // iterate over each frame
        float sum = 0.0f;                                       // accumulator for averaging
        for (int ch = 0; ch < channels; ch++)                   // iterate over all channels in frame
            sum += buffer[i * channels + ch];                   // accumulate channel samples
        data.mono[i] = sum / channels;                          // average channel values and store to mono buffer
    }

    //——————————————————————————————————————————————————————————//
    //  Free temporary buffer and return encapsulated result
    //——————————————————————————————————————————————————————————//
    free(buffer);                                               // free multi-channel buffer (no longer needed)
    return data;                                                // return AudioData struct with populated mono buffer
}


//——————————————————————————————————————————————————————————————//
//       Encapsulated function for writing output audio
//——————————————————————————————————————————————————————————————//
/*
    Overview:
        -   Writes a mono float buffer to a WAV file using libsndfile.
        -   Copies relevant metadata from the input file

    Parameters:
        -   output_filename : const char pointer to desired output path
        -   original_sfinfo : pointer to SF_INFO from the input file, used 
                              to copy sample rate and format
        -   audio           : pointer to AudioData containing frame count
        -   output_buffer   : pointer to mono float buffer to be written

    Returns:
        -   0 on success
        -   1 on failure (e.g., file could not be opened or written)

    Notes:
        -   Output format matches input in terms of sample rate and type.
        -   Channels are explicitly set to 1 regardless of original value.
        -   Caller is responsible for freeing the `output_buffer`.
*/
int write_audio_output(const char *output_filename,
                       const SF_INFO *original_sfinfo,
                       const AudioData *audio,
                       const float *output_buffer) {

    //——————————————————————————————————————————————————————————————//
    //  Create and configure output metadata
    //——————————————————————————————————————————————————————————————//
    SF_INFO outinfo;                                                // declare new SF_INFO to describe output format
    memcpy(&outinfo, original_sfinfo, sizeof(SF_INFO));             // copy original metadata from input file
    outinfo.channels = 1;                                           // force mono output regardless of input channels
    outinfo.frames = audio->num_frames;                             // update frame count based on processed buffer

    //——————————————————————————————————————————————————————————————//
    //  Open output audio file using libsndfile
    //——————————————————————————————————————————————————————————————//
    SNDFILE *outfile = sf_open(                                     // open output file with write permissions
        output_filename, 
        SFM_WRITE, 
        &outinfo); 
    if (!outfile) {                                                 // check for failure
        fprintf(stderr, 
                "Failed to open output file '%s' for writing: %s\n",
                output_filename, sf_strerror(NULL));                // report error to stderr
        return 1;                                                   // signal failure
    }

    //——————————————————————————————————————————————————————————————//
    //  Write mono audio buffer to file
    //——————————————————————————————————————————————————————————————//
    sf_count_t written = sf_writef_float(                           // write all frames to disk
        outfile, 
        output_buffer, 
        audio->num_frames);  
    if (written <= 0) {                                             // if nothing was written...
        fprintf(stderr,                                             // report write failure
            "No frames were written to output file '%s'.\n", 
            output_filename);  
        sf_close(outfile);                                          // ensure file is closed
        return 1;                                                   // signal failure
    } else {
        printf("[INFO] Successfully wrote %lld frames to '%s'.\n",
               (long long)written, output_filename);                // confirm success
    }

    //——————————————————————————————————————————————————————————————//
    //  Clean up and return success
    //——————————————————————————————————————————————————————————————//
    sf_close(outfile);                                              // close output file
    return 0;                                                       // signal success
}

//——————————————————————————————————————————————————————————————//
//                    Window Function: Hann
//——————————————————————————————————————————————————————————————//
/*
    Overview:
    -   Implementation of the Hann window function, a tapering 
        window commonly used in digital signal processing.

    -   Fills a pre-allocated float array with smooth values that 
        rise and fall between 0 and 1 across the window length.

    -   Reduces spectral leakage in FFT-based analysis and 
        eliminates discontinuities in time-domain overlap–add 
        processes.

    -   Each value is computed using the standard Hann formula:  
        w[i] = 0.5 * (1 - cos(2πi / (N - 1))) for i in [0, N-1]

    Parameters:
    -   window  : a float pointer to a pre-allocated array 
                  to store the Hann window coefficients
    -   size    : the total number of elements in the window 
                  (length of the array)
*/
void hann_window(float *window, int size) {                     // pointer to the first element of a float array
    for (int i = 0; i < size; i++) {                            // fills values in the total array (pass-by-reference)
        window[i] = 0.5f * (1.0f - cosf((2.0f * M_PI * i)       // compute Hann window equation wrt each index position
        / (size - 1)));
    }
}
//——————————————————————————————————————————————————————————————//
//                    Audio Normalization Function
//——————————————————————————————————————————————————————————————//
/*
    Overview:
    -   Performs peak normalization of a floating-point audio buffer.

    -   Scans the buffer to find the maximum absolute amplitude 
        (peak value) and rescales all samples so that this peak 
        reaches a target amplitude of 0.95.

    -   Used to prevent clipping and ensure uniform output levels 
        across different audio transformations (e.g., pitch shift, 
        time stretch, synthesis).

    -   If the signal is effectively silent (max amplitude < 1e-6), 
        no normalization is applied to avoid division by near-zero.

    Parameters:
    -   data            :   a float pointer to the audio buffer to be normalized
    -   output_length   :   the number of samples in the buffer (array length)
    -   maximum_level   :   the linear gain factor that will scale the output
                            (the range is from 0 - .99)
*/
void normalize(float *data, int output_length, float maximum_level){
    maximum_level = fmaxf(maximum_level, 1e-6f);
    float peak = 0.0f;
    for (int i = 0; i < output_length; ++i) {
        float abs_val = fabsf(data[i]);
        if (abs_val > peak)
            peak = abs_val;
    }
    if (peak > 1e-6f) {
        float normalization_factor = 0.95f / peak;
        for (int i = 0; i < output_length; ++i)
            data[i] *= normalization_factor;
    }

}

//——————————————————————————————————————————————————————————————//
//        Cross-Correlation-Based Offset Search (SOLA)
//——————————————————————————————————————————————————————————————//
int sola_align(const float *output, int output_len,
               const float *window, int window_len,
               int last_output_idx, int search_radius) {
    int best_offset = 0;
    float max_corr = -INFINITY;

    // Search within search_radius from last output position
    int start = fmax(0, last_output_idx - search_radius);
    int end = fmin(output_len - window_len, last_output_idx + search_radius);

    for (int j = start; j <= end; j++) {
        float corr = 0.0f;

        // Compute dot product between output[j...j+window_len] and window[]
        for (int k = 0; k < window_len; k++) {
            corr += output[j + k] * window[k];
        }

        if (corr > max_corr) {
            max_corr = corr;
            best_offset = j;
        }
    }

    return best_offset;
}



//=============================================================//
//                    NOVLETY FUNCTION
//=============================================================//
float* compute_spectral_flux(const float* audio, int num_samples, int samplerate, int* num_flux_frames) {
    int frame_size = FRAME_SIZE;
    int hop_size = HOP_SIZE;
    int num_frames = 1 + (num_samples - frame_size) / hop_size;

    *num_flux_frames = num_frames;
    float* novelty = calloc(num_frames, sizeof(float));
    if (!novelty) {
        fprintf(stderr, "Memory allocation failed for novelty function.\n");
        return NULL;
    }

    float* window = malloc(sizeof(float) * frame_size);
    hann_window(window, frame_size); // Use your existing Hann window function

    complex float* prev_fft = calloc(frame_size, sizeof(complex float));
    complex float* curr_fft = calloc(frame_size, sizeof(complex float));

    for (int i = 0; i < num_frames; ++i) {
        int start = i * hop_size;
        for (int j = 0; j < frame_size; ++j) {
            int idx = start + j;
            curr_fft[j] = (idx < num_samples ? audio[idx] * window[j] : 0.0f);
        }

        fft(curr_fft, frame_size);

        float flux = 0.0f;
        for (int k = 0; k < frame_size / 2; ++k) {
            float mag_curr = cabsf(curr_fft[k]);
            float mag_prev = cabsf(prev_fft[k]);
            float diff = mag_curr - mag_prev;
            flux += (diff > 0.0f) ? diff : 0.0f; // half-wave rectified spectral flux
        }
        novelty[i] = flux;

        // Copy curr_fft to prev_fft for next iteration
        for (int k = 0; k < frame_size; ++k)
            prev_fft[k] = curr_fft[k];
    }

    free(window);
    free(prev_fft);
    free(curr_fft);

    return novelty;
}



