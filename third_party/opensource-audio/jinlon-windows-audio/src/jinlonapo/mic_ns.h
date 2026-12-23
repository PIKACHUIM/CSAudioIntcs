/*
 * mic_ns.h - Real-time 4-band Adaptive Noise Suppressor for Jinlon Built-in DMIC
 * Zero-latency filterbank Wiener-style noise suppressor:
 *   - Splits into 4 speech-aligned bands (<300 Hz, 300-1200 Hz, 1200-3600 Hz, >3600 Hz)
 *   - Minimum-statistics adaptive noise floor tracker per band (learns fan/room noise in ~1s)
 *   - Smooth soft-knee Wiener attenuation (-18 dB on rumble/hiss, -14 dB on speech bands)
 *   - 120 Hz rumble HPF + gentle 2.5 kHz voice clarity + -1 dBFS safety limiter
 * Zero heap allocations, 8-sample control-rate blocks, mono & stereo safe.
 */
#pragma once

#include <cmath>
#include "drc.h"

namespace jinlon {

struct NoiseBand {
    float env = 0.0f;
    float floor = 0.002f;
    float gain = 1.0f;
    float minGain = 0.125f;       // -18 dB floor
    float envAtk = 0.0f;
    float envRel = 0.0f;
    float floorUp = 0.0f;
    float floorDown = 0.0f;
    float gainSmooth = 0.0f;

    void Configure(float fs, float maxAttenDb, float blockSamples = 8.0f) {
        minGain = powf(10.0f, -maxAttenDb / 20.0f);
        envAtk = expf(-blockSamples / (fs * 0.003f));      // 3 ms fast attack
        envRel = expf(-blockSamples / (fs * 0.065f));      // 65 ms natural speech tail
        floorUp = expf(-blockSamples / (fs * 1.800f));     // 1.8 s slow rise (ignores speech)
        floorDown = expf(-blockSamples / (fs * 0.080f));   // 80 ms fast drop to true floor
        gainSmooth = expf(-blockSamples / (fs * 0.025f));  // 25 ms click-free gain smoothing
        Reset();
    }

    void Reset() {
        env = 0.0f;
        floor = 0.0015f;
        gain = 1.0f;
    }

    inline float ComputeBlockGain(float blockPeak) {
        // Track fast signal envelope
        float cEnv = (blockPeak > env) ? envAtk : envRel;
        env = cEnv * env + (1.0f - cEnv) * blockPeak;

        // Track slow adaptive noise floor (clamped to sane mic noise bounds)
        float cFlr = (env > floor) ? floorUp : floorDown;
        floor = cFlr * floor + (1.0f - cFlr) * env;
        if (floor < 1e-5f) floor = 1e-5f;
        if (floor > 0.06f) floor = 0.06f; // never mistake loud speech for noise floor

        // Soft Wiener-like gain curve from instantaneous SNR
        float snr = env / (floor + 1e-6f);
        float target = 1.0f;
        if (snr <= 1.35f) {
            target = minGain;
        } else if (snr < 3.2f) {
            float t = (snr - 1.35f) / (3.2f - 1.35f);
            // Smoothstep interpolation
            t = t * t * (3.0f - 2.0f * t);
            target = minGain + (1.0f - minGain) * t;
        }

        gain = gainSmooth * gain + (1.0f - gainSmooth) * target;
        return gain;
    }
};

class MicNoiseSuppressor {
public:
    void Configure(float fs) {
        for (int ch = 0; ch < 2; ch++) {
            hpIn_[ch].SetHighpass(fs, 120.0f);
            lp0_[ch].SetLowpass(fs, 300.0f);
            hp0_[ch].SetHighpass(fs, 300.0f);
            lp1_[ch].SetLowpass(fs, 1200.0f);
            hp1_[ch].SetHighpass(fs, 1200.0f);
            lp2_[ch].SetLowpass(fs, 3600.0f);
            hp2_[ch].SetHighpass(fs, 3600.0f);
            presence_[ch].SetPeaking(fs, 2500.0f, 1.1f, 2.0f);
        }
        // Stronger suppression on rumble (<300 Hz) and hiss (>3600 Hz), gentler on speech core
        band_[0].Configure(fs, 18.0f, 8.0f);
        band_[1].Configure(fs, 14.0f, 8.0f);
        band_[2].Configure(fs, 14.0f, 8.0f);
        band_[3].Configure(fs, 18.0f, 8.0f);
        limiter_.Configure(fs, 0.89125f, 0.04f);
        Reset();
    }

    void Reset() {
        for (int ch = 0; ch < 2; ch++) {
            hpIn_[ch].Reset();
            lp0_[ch].Reset(); hp0_[ch].Reset();
            lp1_[ch].Reset(); hp1_[ch].Reset();
            lp2_[ch].Reset(); hp2_[ch].Reset();
            presence_[ch].Reset();
        }
        for (int b = 0; b < 4; b++) band_[b].Reset();
        limiter_.Reset();
    }

    void Process(float* buf, unsigned int frames, unsigned int channels) {
        if (channels < 1 || channels > 2) return;

        unsigned int pos = 0;
        while (pos < frames) {
            unsigned int blk = (frames - pos >= 8) ? 8 : (frames - pos);
            float b0[2][8], b1[2][8], b2[2][8], b3[2][8];
            float pk[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

            for (unsigned int k = 0; k < blk; k++) {
                for (unsigned int ch = 0; ch < channels; ch++) {
                    float x = hpIn_[ch].Process(buf[(pos + k) * channels + ch]);
                    float v0 = lp0_[ch].Process(x);
                    float r0 = hp0_[ch].Process(x);
                    float v1 = lp1_[ch].Process(r0);
                    float r1 = hp1_[ch].Process(r0);
                    float v2 = lp2_[ch].Process(r1);
                    float v3 = hp2_[ch].Process(r1);

                    b0[ch][k] = v0; b1[ch][k] = v1; b2[ch][k] = v2; b3[ch][k] = v3;
                    float a0 = fabsf(v0); if (a0 > pk[0]) pk[0] = a0;
                    float a1 = fabsf(v1); if (a1 > pk[1]) pk[1] = a1;
                    float a2 = fabsf(v2); if (a2 > pk[2]) pk[2] = a2;
                    float a3 = fabsf(v3); if (a3 > pk[3]) pk[3] = a3;
                }
            }

            float g0 = band_[0].ComputeBlockGain(pk[0]);
            float g1 = band_[1].ComputeBlockGain(pk[1]);
            float g2 = band_[2].ComputeBlockGain(pk[2]);
            float g3 = band_[3].ComputeBlockGain(pk[3]);

            for (unsigned int k = 0; k < blk; k++) {
                float out[2] = { 0.0f, 0.0f };
                for (unsigned int ch = 0; ch < channels; ch++) {
                    float s = b0[ch][k] * g0 + b1[ch][k] * g1 + b2[ch][k] * g2 + b3[ch][k] * g3;
                    out[ch] = presence_[ch].Process(s);
                }
                float gLim = limiter_.ComputeGain(out[0], (channels == 2) ? out[1] : out[0]);
                for (unsigned int ch = 0; ch < channels; ch++) {
                    float s = out[ch] * gLim;
                    if (s > 0.98f) s = 0.98f; else if (s < -0.98f) s = -0.98f;
                    buf[(pos + k) * channels + ch] = s;
                }
            }
            pos += blk;
        }
    }

private:
    Biquad hpIn_[2], presence_[2];
    LR4Filter lp0_[2], hp0_[2], lp1_[2], hp1_[2], lp2_[2], hp2_[2];
    NoiseBand band_[4];
    FastLimiter limiter_;
};

} // namespace jinlon
