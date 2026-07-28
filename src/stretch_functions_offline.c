#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "include/stretch_functions_offline.h"
#include "include/constants.h"
#include "include/audio_utility.h"


//==============================================================================//
//                               OLA TIME STRETCH
//==============================================================================//
/*
    Overview:
        -   Performs time-stretching on time-domain audio using an overlap-add
            method with interpolation-based window stretching.
        -   Resamples each window using linear interpolation, applies a Hann 
            window for smooth transitions, and overlaps frames into the output 
            buffer.
        -   Normalizes output amplitude to compensate for variable overlap 
            due to windowing.
    Parameters:
        -   input           : pointer to input audio (mono, float array)
        -   input_length    : number of samples in the input buffer
        -   samplerate      : sampling rate of the signal (e.g. 44100 Hz)
        -   stretch_factor  : time-domain stretch factor
        -   window_size     : analysis window size in samples
        -   hop_size        : hop size between windows
*/
float* ola_stretch(const float* input, int input_length,
                    int samplerate, float stretch_factor,
                    int window_size, int hop_size) { // main OLA time-stretch function

    //——————————————————————————————————————————————————————————————————————————//
    //  CALCULATE SIZES
    //——————————————————————————————————————————————————————————————————————————//
    int analysis_window_size = window_size;                                     
    int analysis_hop_size = hop_size;                                           
    int synthesis_window_size = analysis_window_size;                           
    int synthesis_hop_size = (int)(analysis_hop_size * stretch_factor);         
    int num_frames = (input_length + analysis_hop_size - 1) / analysis_hop_size;
    int output_length = num_frames * synthesis_hop_size + synthesis_window_size;

    //——————————————————————————————————————————————————————————————————————————//
    //  ALLOCATE BUFFERS
    //——————————————————————————————————————————————————————————————————————————//
    float* output = (float*)calloc(output_length, sizeof(float));               // output buffer initialized to zero
    float* window_energy = (float*)calloc(output_length, sizeof(float));        // buffer to accumulate window weights
    float* temp_window = (float*)malloc(sizeof(float) * synthesis_window_size); // temporary buffer for one window
    float* win_f = (float*)malloc(sizeof(float) * synthesis_window_size);       // synthesis window coefficients

    //——————————————————————————————————————————————————————————————————————————//
    //  CHECK ALLOCATIONS
    //——————————————————————————————————————————————————————————————————————————//
    if (!output || !window_energy || !temp_window || !win_f) {                  // verify memory allocation
        fprintf(stderr, "Memory allocation failed in direct_shift.\n");         // report error
        free(output); free(window_energy); free(temp_window); free(win_f);      // clean up on failure
        return NULL;                                                            // abort function
    }

    //——————————————————————————————————————————————————————————————————————————//
    //  GENERATE WINDOW
    //——————————————————————————————————————————————————————————————————————————//
    hann_window(win_f, synthesis_window_size);                                  // fill win_f with Hann window

    int input_pos = 0;                                                          // current read position in input
    int output_pos = 0;                                                         // current write position in output
    int window_idx = 0;                                                         // frame counter

    //——————————————————————————————————————————————————————————————————————————//
    //  MAIN OLA LOOP
    //——————————————————————————————————————————————————————————————————————————//
    while (output_pos < output_length) {                                        // process until output buffer filled
        printf("Window %d \n| input_pos: \t%.2f \n| output_pos: \t%.2f\n",
               window_idx, 
               (float)input_pos/(float)samplerate, 
               (float)output_pos/(float)samplerate);
        //——————————————————————————————————————————————————————————————————————//
        //  INPUT AVAILABILITY
        //——————————————————————————————————————————————————————————————————————//
        int avail_len = analysis_window_size;                                   // default avail_lenable input length
        if (input_pos + avail_len + 1 > input_length)                           // adjust if near end
            avail_len = input_length - input_pos - 2;                           // avoid out-of-bounds
        if (avail_len < 1) break;                                               // stop if no more data

        //——————————————————————————————————————————————————————————————————————//
        //  INTERPOLATE FRAME
        //——————————————————————————————————————————————————————————————————————//
        // for each sample in synthesis window perform linear interpolation between each sample
        for (int j = 0; j < synthesis_window_size; j++) {                       
            float idx_f = (float)input_pos + ((float)avail_len)                 // fractional input index
            * (float)j / (synthesis_window_size - 1); 
            int idx_i = (int)idx_f;                                             // integer part
            float frac = idx_f - idx_i;                                         // fractional part
            // interpolate + window
            temp_window[j] = ((1.0f - frac) * input[idx_i] + frac * input[idx_i + 1]) * win_f[j]; 
        }

        //——————————————————————————————————————————————————————————————————————//
        //  UNIFIED TILING OUTPUT
        //——————————————————————————————————————————————————————————————————————//
        int window_pos = 0;
        int target_output = output_pos + synthesis_hop_size;
        int tile_count = 0;
        while (output_pos < target_output && output_pos < output_length) {
            int avail_tile = synthesis_window_size - window_pos;
            if (output_pos + avail_tile > output_length)
                avail_tile = output_length - output_pos;
            if (output_pos + avail_tile > target_output)
                avail_tile = target_output - output_pos;
            printf("\t| Tile %d: \t%d\n", tile_count, output_pos);
            for (int j = 0; j < avail_tile; j++) {
                output[output_pos + j] += temp_window[window_pos + j];
                window_energy[output_pos + j] += win_f[window_pos + j];
            }
            output_pos += avail_tile;
            window_pos += avail_tile;
            tile_count++;
            if (window_pos >= synthesis_window_size)
                window_pos = 0;
        }
        input_pos += analysis_hop_size;
        window_idx++;                                                           // increment frame counter
    }                                                                           // end main loop
    printf("| Total Win: %d\n", (output_length/synthesis_hop_size));
    printf("| Output Pos %f\n", (float)output_pos/samplerate);
    printf("| Output Len %f", (float)output_length/samplerate);
    //——————————————————————————————————————————————————————————————————————————//
    //  NORMALIZE OUTPUT
    //——————————————————————————————————————————————————————————————————————————//
    for (int i = 0; i < output_length; i++) {                                   // normalize overlap energy
        float w = window_energy[i] > 1e-6f ? window_energy[i] : 1e-6f;          // avoid division by zero
        output[i] /= w;                                                         // apply normalization
    }

    //——————————————————————————————————————————————————————————————————————————//
    //  CLEANUP AND RETURN
    //——————————————————————————————————————————————————————————————————————————//
    free(temp_window);                                                          // free temp buffer
    free(win_f);                                                                // free window buffer
    free(window_energy);                                                        // free energy buffer
    return output;                                                              // return processed audio
}

//==========================================================================//
//                              SOLA TIME STRETCH
//==========================================================================//
/*
    Overview:
        -   Performs time-stretching in time-domain using an overlap-add
            method with adaptive alignment (SOLA) to minimize discontinuities.

        -   Resamples each window using linear interpolation, applies a Hann
            window for smooth transitions, and adaptively aligns each synthesis
            frame to maximize cross-correlation with previous output.

        -   Windowing is applied to both the output slice and the current frame
            during cross-correlation to ensure proper matching.

        -   Normalizes output amplitude to compensate for variable overlap
            due to windowing.

    Parameters:
        -   input           : pointer to input audio (mono, float array)
        -   input_length    : number of samples in the input buffer
        -   samplerate      : sampling rate of the signal (e.g. 44100 Hz)
        -   stretch_factor  : time-domain stretch factor
        -   window_size     : analysis window size in samples
        -   hop_size        : hop size between windows
*/
float* sola_stretch(const float* input, int input_length,
                  int samplerate, float stretch_factor,
                  int window_size, int hop_size) {

    //——————————————————————————————————————————————————————————————————————————//
    //  CALCULATE SIZES
    //——————————————————————————————————————————————————————————————————————————//
    int analysis_window_size = window_size;                                     
    int analysis_hop_size = hop_size;                                           
    int synthesis_window_size = analysis_window_size;                           
    int synthesis_hop_size = (int)(analysis_hop_size * stretch_factor);         
    int num_frames = (input_length + analysis_hop_size - 1) / analysis_hop_size;
    int output_length = num_frames * synthesis_hop_size + synthesis_window_size;

    //——————————————————————————————————————————————————————————————————————————//
    //  ALLOCATE BUFFERS
    //——————————————————————————————————————————————————————————————————————————//
    float* output = (float*)calloc(output_length, sizeof(float));               // output buffer initialized to zero
    float* window_energy = (float*)calloc(output_length, sizeof(float));        // buffer to accumulate window weights
    float* temp_window = (float*)malloc(sizeof(float) * synthesis_window_size); // temporary buffer for one window
    float* win_f = (float*)malloc(sizeof(float) * synthesis_window_size);       // synthesis window coefficients

    //——————————————————————————————————————————————————————————————————————————//
    //  CHECK ALLOCATIONS
    //——————————————————————————————————————————————————————————————————————————//
    if (!output || !window_energy || !temp_window || !win_f) {                  // verify memory allocation
        fprintf(stderr, "Memory allocation failed in direct_shift.\n");         // report error
        free(output); free(window_energy); free(temp_window); free(win_f);      // clean up on failure
        return NULL;                                                            // abort function
    }

    //——————————————————————————————————————————————————————————————————————————//
    //  GENERATE WINDOW
    //——————————————————————————————————————————————————————————————————————————//
    hann_window(win_f, synthesis_window_size);                                  // fill win_f with Hann window

    int input_pos = 0;                                                          // init read position
    int output_pos = 0;                                                         // init write position
    int window_idx = 0;                                                         // init frame counter
    int prev_align_pos = 0;                                                     // init previous alignment for adaptive advancing

    //——————————————————————————————————————————————————————————————————————————//
    //  MAIN SOLA LOOP
    //——————————————————————————————————————————————————————————————————————————//
    while (output_pos < output_length) {                             
        printf("Window %d \n| input_pos: \t%.2f \n| output_pos: \t%.2f\n",
               window_idx, 
               (float)input_pos/(float)samplerate, 
               (float)output_pos/(float)samplerate);

        //——————————————————————————————————————————————————————————————————————//
        //  INPUT AVAILABILITY
        //——————————————————————————————————————————————————————————————————————//
        int avail_len = analysis_window_size;                                   // default available input length
        if (input_pos + avail_len + 1 > input_length)                           // adjust if near end
            avail_len = input_length - input_pos - 2;                           // avoid out-of-bounds
        if (avail_len < 1) break;                                               // stop if no more data

        //——————————————————————————————————————————————————————————————————————//
        //  INTERPOLATE FRAME
        //——————————————————————————————————————————————————————————————————————//
        // for each sample in synthesis window perform linear interpolation between each sample
        for (int j = 0; j < synthesis_window_size; j++) {                      
            float idx_f = (float)input_pos + ((float)avail_len)                 // determine the fractional input position between two samples            
            * (float)j / (synthesis_window_size - 1);               
            int idx_i = (int)idx_f;                                             // integer part
            float frac = idx_f - idx_i;                                         // fractional part
            // interpolate + window
            temp_window[j] = ((1.0f - frac) * input[idx_i] + frac * input[idx_i + 1]) * win_f[j]; 
        }

        int align_pos = output_pos;                                             // init alignment position
        //——————————————————————————————————————————————————————————————————————//
        // SOLA adaptive alignment: Cross-correlation search
        //——————————————————————————————————————————————————————————————————————//
        // For all but first frame, search for best overlap position in output
        if (window_idx > 0) {
            int search_center   = prev_align_pos + synthesis_hop_size;          // Center search window at prev_align_pos + synthesis_hop_size
            int search_radius   = synthesis_hop_size/16;                        // Calculate search area
            int search_start    = search_center - search_radius;                // init search start position
            int search_end      = search_center + search_radius;                // init search end position

            if (search_start < 0) search_start = 0;                             
            if (search_end > output_length - synthesis_hop_size)                // if the calculated end exceeds output length...
                search_end = output_length - synthesis_hop_size;                // set the end to be the remaining samples

            float best_corr = -INFINITY;                                        // init score
            int best_offset = search_center;                                    // init best_offset to center
            // For cross-correlation, window both output and frame for accurate matching
            for (int candidate = search_start; candidate <= search_end; ++candidate) {
                // candidate = output buffer offset where we might place the current frame
                
                float corr = 0.0f;                                              // accumulator for cross-correlation (dot product between frame and output slice)
                float norm1 = 0.0f;                                             // accumulator for energy of frame (self dot product)
                float norm2 = 0.0f;                                             // accumulator for energy of output slice (self dot product)
                
                for (int k = 0; k < synthesis_hop_size; ++k) {
                    // k = index within current frame window
                    
                    float a = temp_window[k];                                   // current frame sample (already windowed when created)
                    float b = output[candidate + k] * win_f[k];                 // corresponding sample from output, windowed again
                    
                    corr  += a * b;                                             // accumulate cross-term a*b (for numerator of correlation)
                    norm1 += a * a;                                             // accumulate a^2 (for frame energy)
                    norm2 += b * b;                                             // accumulate b^2 (for output slice energy)
                }
            
                if (norm1 > 1e-8f && norm2 > 1e-8f)
                    corr /= sqrtf(norm1 * norm2);                               // normalize the correlation to [-1,1] range
                                                                                // prevents bias toward higher-energy frames
            
                if (corr > best_corr) {                                         // if this candidate position gives higher correlation
                    best_corr = corr;                                           // store new best correlation value
                    best_offset = candidate;                                    // store position that gives best alignment
                }
            }
            align_pos = best_offset;
        }

        //——————————————————————————————————————————————————————————————————————//
        //  TILING OUTPUT
        //——————————————————————————————————————————————————————————————————————//
        int window_pos = 0;
        int target_output = align_pos + synthesis_hop_size;
        int tile_count = 0;
        while (output_pos < target_output && output_pos < output_length) {
            int avail_tile = synthesis_window_size - window_pos;
            if (output_pos + avail_tile > output_length)
                avail_tile = output_length - output_pos;
            if (output_pos + avail_tile > target_output)
                avail_tile = target_output - output_pos;
            for (int j = 0; j < avail_tile; j++) {
                output[output_pos + j] += temp_window[window_pos + j];
                window_energy[output_pos + j] += win_f[window_pos + j];
            }
            output_pos += avail_tile;
            window_pos += avail_tile;
            tile_count++;
            if (window_pos >= synthesis_window_size)
                window_pos = 0;
        }            

        // Advance input and alignment
        input_pos += analysis_hop_size;
        prev_align_pos = target_output;

        window_idx++;
    }

    //——————————————————————————————————————————————————————————————————//
    // Normalize output by accumulated window energy
    //——————————————————————————————————————————————————————————————————//
    for (int i = 0; i < output_length; ++i) {
        float w = window_energy[i] > 1e-6f ? window_energy[i] : 1e-6f;
        output[i] /= w;
    }

    // Previous weak fade-out removed, replaced by stronger fade-out below

    //——————————————————————————————————————————————————————————————————//
    // Apply localized fade-in and fade-out (64 samples)
    //——————————————————————————————————————————————————————————————————//
    for (int i = 0; i < FRAME_SIZE; i++) {
        float fade_samples = 0.5f * (1.0f - cosf((float)i / (float)(FRAME_SIZE - 1) * M_PI));
        output[i] *= fade_samples;
    }

    // Apply strong cosine fade-out over last 512 samples to clean up any remaining artifacts
    for (int i = 0; i < FRAME_SIZE; i++) {
        int fade_out_pos = output_length - FRAME_SIZE + i;
        if (fade_out_pos < output_length) {
            float fade_samples = 0.5f * (1.0f + cosf((float)i / (FRAME_SIZE - 1) * M_PI));
            output[fade_out_pos] *= fade_samples;
        }
    }
    printf("| Total Win: %d\n", (output_length/synthesis_hop_size));
    printf("| Output Pos %f\n", (float)output_pos/samplerate);
    printf("| Output Len %f", (float)output_length/samplerate);

    //——————————————————————————————————————————————————————————————————//
    // Free memory and return processed buffer
    //——————————————————————————————————————————————————————————————————//
    free(win_f);
    free(temp_window);
    free(window_energy);
    return output;
}



//==========================================================================//
//                             PHASE VOCODER STRETCH
//==========================================================================//
/*
    Overview:
        -   Performs time-stretching using frequency-domain processing
            with phase vocoder method and phase accumulation.

        -   Each frame is windowed using a Hann window, transformed via FFT,
            and processed for phase correction to preserve temporal coherence.

        -   Accumulated phases are used to synthesize modified frequency bins.

        -   Inverse FFT is applied to return to the time domain, followed by
            overlap-add reconstruction.

        -   Normalizes output amplitude using accumulated window power.

    Parameters:
        -   input           : pointer to input audio (mono, float array)
        -   output          : pointer to output buffer (preallocated)
        -   input_len       : number of input samples
        -   out_len         : desired number of output samples
        -   stretch_factor  : time-domain stretch factor
*/
void phase_vocoder(const float* input, float* output, 
    int input_len, int out_len, float stretch_factor) {
    //——————————————————————————————————————————————————————————————————//
    // Initialize Variables
    //——————————————————————————————————————————————————————————————————//
    int window_size = FRAME_SIZE;                                       // Fixed processing window size
    int hop_in = HOP_SIZE/(4*stretch_factor);                           // Fixed hop size with overlap
    int hop_out = (int)(hop_in * stretch_factor);                       // Synthesis hop scaled by stretch factor
    int num_frames = (input_len - window_size) / hop_in + 1;            // Total number of frames
    int nyquist_limit = window_size / 2 + 1;                            // Only need to process up to the Nyquist frequency


    //——————————————————————————————————————————————————————————————————//
    // Hann window memory allocation
    //——————————————————————————————————————————————————————————————————//
    float* window = malloc(sizeof(float) * window_size);
    if (!window) {
        fprintf(stderr, "Memory allocation failed for window.\n");
        exit(1);
    }
    for (int i = 0; i < window_size; i++) {
        window[i] = 0.5f * (1.0f - cosf(2.0f * M_PI * i / (window_size - 1)));
    }
    //——————————————————————————————————————————————————————————————————//
    // Allocate buffers for phase processing
    //——————————————————————————————————————————————————————————————————//
    float* phase_accumulator = calloc(nyquist_limit, sizeof(float));
    float* prev_phase = calloc(nyquist_limit, sizeof(float));
    float* sum_window = calloc(out_len, sizeof(float));
    memset(output, 0, sizeof(float) * out_len);                         // initialize the output buffer with 0s
    if (!phase_accumulator || !prev_phase || !sum_window) {
        fprintf(stderr, "Memory allocation failed for phase buffers.\n");
        exit(1);
    }
    
    //——————————————————————————————————————————————————————————————————//
    // Initialize DFT Components
    //——————————————————————————————————————————————————————————————————//
    complex float* X = malloc(window_size * sizeof(complex float));
    complex float* Y = malloc(window_size * sizeof(complex float));
    if (!X || !Y) {
        fprintf(stderr, "Memory allocation failed for FFT buffers.\n");
        exit(1);
    }
    
    //——————————————————————————————————————————————————————————————————//
    // Process each frame
    //——————————————————————————————————————————————————————————————————//
    for (int frame = 0; frame < num_frames; ++frame) {
        int in_pos = frame * hop_in;
        int out_pos = frame * hop_out;
        
        //——————————————————————————————————————————————————————————————————//
        // Apply windowing to frame
        //——————————————————————————————————————————————————————————————————//
        for (int i = 0; i < window_size; ++i) {
            if (in_pos + i < input_len)
                X[i] = input[in_pos + i] * window[i];
            else
                X[i] = 0.0f;
        }
        //——————————————————————————————————————————————————————————————————//
        // Compute FFT of the windowed frame
        //——————————————————————————————————————————————————————————————————//
        fft(X, window_size);
        
        if (frame == 0) {
            //——————————————————————————————————————————————————————————————————//
            // For the first frame, initialize phase accumulators 
            // and store initial phases
            //——————————————————————————————————————————————————————————————————//
            for (int k = 0; k < nyquist_limit; ++k) {
                float magnitude = cabsf(X[k]);    
                float phase = cargf(X[k]);
                phase_accumulator[k] = phase;
                prev_phase[k] = phase;
                Y[k] = magnitude * cexpf(I * phase);
            }
        } else {
            //——————————————————————————————————————————————————————————————————//
            // For subsequent frames, compute phase differences 
            // and accumulate phase changes
            //——————————————————————————————————————————————————————————————————//
            for (int k = 0; k < nyquist_limit; ++k) {
                float magnitude = cabsf(X[k]);
                float phase = cargf(X[k]);
                float delta_phase = phase - prev_phase[k];
                prev_phase[k] = phase;

                //——————————————————————————————————————————————————————————————————//
                // Expected phase advancement based on analysis hop
                //——————————————————————————————————————————————————————————————————//
                float expected_phase_advancement = 2.0f * M_PI * k * hop_in / window_size;
                delta_phase -= expected_phase_advancement;
                delta_phase = fmodf(delta_phase + M_PI, 2.0f * M_PI) - M_PI;
                
                float true_freq = expected_phase_advancement + delta_phase;
                phase_accumulator[k] += true_freq * ((float)hop_out / hop_in);
                Y[k] = magnitude * cexpf(I * phase_accumulator[k]);
            }
        }
        //——————————————————————————————————————————————————————————————————//
        // Reconstruct full spectrum using conjugate symmetry
        //——————————————————————————————————————————————————————————————————//
        for (int k = nyquist_limit; k < window_size; ++k) {
            Y[k] = conjf(Y[window_size - k]);
        }
        //——————————————————————————————————————————————————————————————————//
        // Inverse FFT to get time-domain frame
        //——————————————————————————————————————————————————————————————————//
        ifft(Y, window_size);
        
        // Overlap-add synthesis into output buffer
        for (int i = 0; i < window_size; ++i) {
            if (out_pos + i < out_len) {
                float val = crealf(Y[i]) * window[i];
                output[out_pos + i] += val;
                sum_window[out_pos + i] += window[i] * window[i];
            }
        }
    }
    
    // Normalize the output by the sum of window contributions at each sample
    for (int i = 0; i < out_len; ++i) {
        if (sum_window[i] > 1e-6f)
            output[i] /= sum_window[i];
    }
    
    // Free allocated memory for this function
    free(window);
    free(phase_accumulator);
    free(prev_phase);
    free(sum_window);
    free(X);
    free(Y);
}