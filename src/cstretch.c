//=============================================================//
//              DECLARATIONS & UTILITY FUNCTIONS
//=============================================================//

//  standard c library
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//  math libraries
#include <math.h>
#include <time.h>
#include <complex.h>

//  audio libraries
#include "/opt/homebrew/include/sndfile.h"
#include "/opt/homebrew/include/portaudio.h"

//  custom functions
#include "include/fft.h"
#include "include/audio_utility.h"
#include "include/stretch_functions_offline.h"
#include "include/constants.h"

//  custom declarations
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

//=============================================================//
//                    MAIN FUNCTION
//=============================================================// 
int main(int argc, char* argv[]) {
    printf("\nStretch Factor: %s\nStretch Type: \t%s\nFilename: \t%s\n", argv[1], argv[2], argv[3]);
    if (argc != 4) {
        printf("Usage: %s <stretch_factor[float]> <ola|sola|pv> <audio_file.wav>\n", argv[0]);
        return 1;
    }

    //——————————————————————————————————————————————————————————————//
    // Read audio file
    //——————————————————————————————————————————————————————————————//
    SF_INFO sfinfo;
    AudioData audio = file_read(argv[3], &sfinfo);
    if (audio.mono == NULL) {
        fprintf(stderr, "Error reading audio file.\n");
        return 1;
    }

    //——————————————————————————————————————————————————————————————//
    // Step 1: Time-Stretching
    //——————————————————————————————————————————————————————————————//
    float stretch_factor = atof(argv[1]);
    char* choice = argv[2];

    int stretched_length = (int)(audio.num_frames * stretch_factor);
    
    printf("\n------------------------------------------------------------\n");
    printf("[INFO] Allocating memory for processed audio...");
    printf("\n------------------------------------------------------------\n");

    if (!audio.mono) {
        fprintf(stderr, "Memory allocation failed for time-stretching output.\n");
        free(audio.mono);
        return 1;
    }
    printf("Successful");
    float* time_stretch = NULL;
    if(strcmp(choice, "ola")==0){
        printf("\n------------------------------------------------------------\n");
        printf("[INFO] Performing time-stretching with Direct Shift (OLA)...");
        printf("\n------------------------------------------------------------\n");
        time_stretch = ola_stretch(
            audio.mono, 
            audio.num_frames, 
            audio.samplerate, 
            stretch_factor,
            FRAME_SIZE, 
            HOP_SIZE
        );
    } else if(strcmp(choice, "sola")==0){
        printf("\n------------------------------------------------------------\n");
        printf("[INFO] Performing time-stretching with SOLA...");
        printf("\n------------------------------------------------------------\n");
        time_stretch = sola_stretch(
            audio.mono, 
            audio.num_frames, 
            audio.samplerate, 
            stretch_factor, 
            FRAME_SIZE, 
            HOP_SIZE
        );
    } else if(strcmp(choice, "pv")==0) {
        time_stretch = (float*)calloc(stretched_length, sizeof(float));
        printf("\n------------------------------------------------------------\n");
        printf("[INFO] Performing time-stretching with Phase Vocoder...");
        printf("\n------------------------------------------------------------\n");
        phase_vocoder(
            audio.mono, 
            time_stretch, 
            audio.num_frames, 
            stretched_length, 
            stretch_factor
        );
    }
    printf("\n------------------------------------------------------------\n");
    float peak = 0.0f;
    normalize(time_stretch, stretched_length, 0.95f);
    for (int i = 0; i < stretched_length; i++) {
        if (fabsf(time_stretch[i]) > peak) peak = fabsf(time_stretch[i]);
    }
    printf("[DEBUG] Output peak amplitude: %f\n", peak);

    //——————————————————————————————————————————————————————————————//
    // Write final audio output to disk
    //——————————————————————————————————————————————————————————————//
    AudioData audio_output;
    audio_output.samplerate = audio.samplerate;
    audio_output.num_frames = stretched_length;
    audio_output.mono = time_stretch;

    if(strcmp(choice, "ola")==0){
        const char *output_filename = "audio_output/audio_stretched_ola.wav";
        write_audio_output(output_filename, &sfinfo, &audio_output, time_stretch);
    }
    else if(strcmp(choice, "sola")==0){
            const char *output_filename = "audio_output/audio_stretched_sola.wav";
            write_audio_output(output_filename, &sfinfo, &audio_output, time_stretch);
    }
    else if(strcmp(choice, "pv")==0){
            const char *output_filename = "audio_output/audio_stretched_pv.wav";
            write_audio_output(output_filename, &sfinfo, &audio_output, time_stretch);
    }
    //——————————————————————————————————————————————————————————————//
    // Free memory
    //——————————————————————————————————————————————————————————————//
    free(audio.mono);
    free(time_stretch);
    return EXIT_SUCCESS;
}