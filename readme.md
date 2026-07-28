# Offline Time-Stretching Program

This program performs offline time-stretching on mono audio files using one of three algorithms:

- **OLA** (Overlap-Add)
- **SOLA** (Synchronous Overlap-Add)
- **PV** (Phase Vocoder)

## Usage

Run the shell script from the command line:

```
./cstretch.sh <stretch_factor> <stretch_type> <filename.wav>
```

- `stretch_factor`: A float value indicating how much to stretch (e.g., `1.5` = 150% duration)
- `stretch_type`: One of `ola`, `sola`, or `pv`
- `filename.wav`: The name of the file located in the `audio_source/` directory

### Example

```
./cstretch.sh 1.5 ola pottery.wav
```

This will stretch `pottery.wav` by 1.5× using the OLA method.

## Notes

- Output files are written to the `audio_output/` directory and automatically named.
- The shell script dynamically determines its base path, so it can be run from any working directory as long as the folder structure remains intact.

## **Overlap-Add (OLA)**

Overlap-Add (OLA) is a foundational time-domain technique for time-stretching and pitch-shifting of audio signals.  
It involves slicing the signal into overlapping frames, applying a window function to reduce discontinuities, and reassembling the frames with modified timing. 

- OLA is fast and can produce high-quality results for transients and noise bursts.
- However, for pitched content or highly periodic signals, OLA often produces artifacts.

---

### **Principle of OLA**

In OLA, the input audio is divided into **fixed-length overlapping windows**. Each window is tapered (e.g., with a Hann window), then added to an output buffer at intervals determined by the **synthesis hop size**.

**Time-stretching** is achieved by adjusting the spacing of output hops relative to the input hops.

Because OLA does not adjust phase between overlapping frames, it works best for **broadband, noisy, or percussive content**, where phase coherence is less perceptually important.

---

### **OLA Signal Construction**

The reconstruction process follows these steps:

Given:  
- Analysis hop size: $H_a$  
- Synthesis hop size: $H_s$  
- Windowed frame $w[n] \cdot x[n + kH_a]$

The output is generated as:

$$
y[n] = \sum_k w[n - kH_s] \cdot x[n - kH_s + kH_a]
$$

Where:  
- $x[n]$ is the input signal  
- $w[n]$ is the window function  
- $y[n]$ is the time-stretched output

---

### **Implementation Overview**

The execution of OLA consists of:

1. **Frame Extraction:**  
   - Divide the signal into overlapping frames of fixed size (e.g., 1024 samples).
   - The overlap is determined by the hop size (e.g., 75% overlap = 256 hop on 1024 window).

2. **Windowing:**  
   - Apply a smooth window (e.g., Hann) to each frame to reduce boundary discontinuities.

3. **Frame Placement:**  
   - Each windowed frame is added to the output buffer at the next synthesis position.
   - The synthesis hop is scaled to control time-stretching:  
     - $H_s = H_a \times \text{stretch factor}$

4. **Overlap Energy Accumulation:**  
   - Track the sum of window contributions to normalize the output and avoid gain fluctuations.

5. **Normalization:**  
   - Normalize the final output by dividing each sample by the accumulated window energy.

---

### **Text References**

- Zölzer, U. (Ed.). (2011). *DAFX: Digital Audio Effects* (2nd ed.). Wiley.  
  (Chapter 4: Time-Stretching and Pitch-Shifting Techniques)

- Smith, J. O. (2010). *Spectral Audio Signal Processing*. W3K Publishing.  
  (Chapter 8: Overlap-Add Methods)

---

## **Synchronous Overlap Add (SOLA)**

Synchronous Overlap Add (SOLA) is an extension of standard Overlap-Add (OLA) that introduces a dynamic alignment step to improve the temporal coherence between overlapping frames.  
It is designed to correct for phase discontinuities and transient misalignment that occur when stretching or compressing time-domain audio signals.

- SOLA is particularly effective for signals with strong periodicity (e.g., voiced speech, musical instruments) where waveform continuity is perceptually important.
- It assumes a relatively small amount of deformation per frame to maintain time coherence.
- Larger stretch factors may require additional smoothing (e.g., crossfade shaping) to maintain high-quality output.

---

### **Principle of SOLA**

In basic OLA, consecutive frames are overlapped at fixed synthesis hop intervals but this often introduces audible artifacts because the frames may not naturally align in phase. SOLA addresses these discontinuities by **searching within a the target synthesis window** to find the best local alignment between the current frame and the already synthesized output. The objective is to **maximize similarity** at the overlap region.

- **Cross-correlation** is used to measure the similarity between the overlapping portion of the output and the candidate frame.
- The candidate frame is then shifted to the position that **maximizes** this cross-correlation score before overlap-add is performed.

This local adjustment preserves waveform continuity, minimizes phase discontinuities, and reduces artifacts such as clicks, smearing, and loss of transient sharpness.

---

### **Cross-Correlation in SOLA**

The local alignment step in SOLA relies on a **short-term cross-correlation** between the overlapping segments:

Given:
- `existing[n]`: output signal segment already written
- `candidate[n]`: current windowed frame segment to be inserted

The cross-correlation score at a candidate offset is computed as:

$\text{Score} = \sum_{n} \text{existing}[n] \cdot \text{candidate}[n]$

- A higher score indicates better similarity and thus a better match.
- The best offset is chosen where the score is maximized.

In discrete time, given two sequences:

- $x[n]$: reference signal (e.g., already synthesized output segment)
- $y[n]$: comparison signal (e.g., candidate frame to insert)

The cross-correlation $R_{xy}[\ell]$ at lag (offset) $\ell$ is defined as:

$\
R_{xy}[\ell] = \sum_{n} x[n] \times y[n+\ell]
$

Where:

- $\ell > 0$: compares $y$ delayed relative to $x$
- $\ell < 0$: compares $y$ advanced relative to $x$

This search typically occurs within a constrained range (e.g., ±10 ms) to maintain time synchronization and limit computational cost.

---

### **Implementation Overview**

The execution of SOLA follows these main steps:

1. **Frame Extraction:**  
   - Extract a frame from the input signal.
   - Apply a window function (e.g., Hanning window) to taper the frame.

2. **Target Positioning:**  
   - Define the nominal target output position based on the stretch factor.

3. **SOLA Search:**  
   - Search around the target position within a defined range.
   - At each test offset, compute the cross-correlation score between the frame and the existing output.
   - Identify the offset yielding the maximum cross-correlation.

4. **Placement and Overlap-Add:**  
   - Overlap-add the windowed frame at the best offset determined by the search.
   - Accumulate the window function energy to later normalize for overlap variations.

5. **Normalization:**  
   - After all frames are placed, divide the output sample-wise by the accumulated window energy to correct for overlap-induced amplitude variations.
   - Optionally normalize the final signal by its peak amplitude for playback or output file storage.

---

### **Text References**

- Zölzer, U. (Ed.). (2011). *DAFX: Digital Audio Effects* (2nd ed.). Wiley.  
  (Chapter 4: Time-Stretching and Pitch-Shifting Techniques)
  
- Laroche, J., & Dolson, M. (1999). *Improved phase vocoder time-scale modification of audio.* IEEE Transactions on Speech and Audio Processing, 7(3), 323-332.  
  (Reference for analysis of phase-coherent time-stretching methods)

- Smith, J. O. (2010). *Spectral Audio Signal Processing*. W3K Publishing.  
  (Chapter 8: Overlap-Add Methods)

---
## **Phase Vocoder**

The Phase Vocoder is a spectral-domain algorithm used fortime-stretchin g and pitch-shifting of audio signals.  
Unlike OLA and SOLA methods, it operates in the frequency domain and explicitily tracks phase evolution to maintain spectral coherence across frames. 

- The phase vocoder preserves spectral coherence better than OLA, especially for tonal signals.
- Without transient handling, it may introduce smearing or phasiness at attack onsets.
- Techniques such as transient detection and reinitialization can mitigate these issues (see Method 2.2).

---

### **Principle of the Phase Vocoder**

The core idea of the phase vocoder is to **analyze the instantaneous frequency of each spectral bin** in a short-time Fourier transform (STFT), and adjust it for a desired time-scale modification. This enables the algorithm to retain harmonic and phase structure even when stretching the signal in time.

The vocoder works by:

- Performing an STFT on overlapping windows of the input signal.
- Computing the magnitude and phase of each FFT bin.
- Tracking phase deviation across frames to estimate true frequency.
- Re-synthesizing a time-stretched signal by interpolating both phase and magnitude.

---

### **Phase Tracking and Modification**

The key to accurate time-scaling lies in modifying phase information while keeping magnitude intact.

Given:
- $\phi_k[m]$: phase of bin $k$ at frame $m$
- $\Delta \phi_k[m]$: deviation from expected phase progression
- $H_a$: analysis hop
- $H_s$: synthesis hop
- $f_s$: sampling rate

The instantaneous frequency is estimated as:

$$
\omega_k[m] = \frac{\phi_k[m] - \phi_k[m-1] - \omega_k^{\text{expected}}}{H_a} + \omega_k^{\text{expected}}
$$

This is then integrated over time to produce the correct synthesis phase.

---

### **Implementation Overview**

The phase vocoder pipeline consists of:

1. **STFT Analysis:**
   - Slice signal into overlapping windows)
   - Apply a window function and compute FFT

2. **Phase Deviation and Frequency Estimation:**
   - Track phase changes per bin
   - Estimate true instantaneous frequency via phase unwrapping

3. **Time-Scale Modification:**
   - Resample phases at new synthesis time steps by integrating scaled frequency
   - Interpolate phase over a non-uniform time base if stretching

4. **Synthesis via IFFT:**
   - Combine modified phase and original magnitude
   - Perform inverse FFT and apply synthesis window
   - Overlap-add the output frames

5. **Normalization:**
   - Correct for window overlap energy
   - Normalize final output amplitude

---

### **Text References**

- Zölzer, U. (Ed.). (2011). *DAFX: Digital Audio Effects* (2nd ed.). Wiley.  
  (Chapter 4: Time-Scaling Using the Phase Vocoder)

- Laroche, J., & Dolson, M. (1999). *Improved phase vocoder time-scale modification of audio.* IEEE Transactions on Speech and Audio Processing, 7(3), 323-332.

- Smith, J. O. (2010). *Spectral Audio Signal Processing*. W3K Publishing.  
  (Chapter 7: The Phase Vocoder)

---