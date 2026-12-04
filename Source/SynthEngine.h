#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <algorithm>

struct StepData
{
    bool active = false;
    int note = 48;          // C3 par défaut
    int gatePercent = 75;   // Gate Time (10..100%)
    bool slide = false;     // Portamento par pas
    float motionCutoff = -1.0f; // -1 = pas de motion enregistré
};

struct PartParameters
{
    int osc1Wave = 0;       // 0: Saw, 1: Square, 2: Triangle, 3: AudioIn/Noise
    int osc2Wave = 0;       // 0: Saw, 1: Square, 2: Triangle
    int oscMod = 0;         // 0: Off, 1: Ring, 2: Sync, 3: Cross (FM)
    float portamento = 0.0f;// 0..1
    float oscBalance = 0.5f;// 0 (OSC1) .. 1 (OSC2)
    float osc2Pitch = 0.0f; // -24..+24 demi-tons
    float cutoff = 0.75f;   // 0..1
    float resonance = 0.25f;// 0..1
    float egInt = 0.35f;    // -1..+1
    float decay = 0.35f;    // 0..1
    bool distortion = false;
    float level = 0.8f;     // 0..1
    bool motionSeq = false;
    bool motionSmooth = true;
};

class EA1PartVoice
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        lp1 = lp2 = lp3 = lp4 = 0.0f;
        envValue = 0.0f;
        gateOpen = false;
        currentFreq = targetFreq = 130.81f;
        phase1 = phase2 = 0.0;
        noiseSeed = 22222u;
    }

    void noteOn(int midiNote, float velocity, bool triggerEnv = true)
    {
        targetFreq = 440.0f * std::pow(2.0f, (static_cast<float>(midiNote) - 69.0f) / 12.0f);
        if (!gateOpen && currentFreq <= 1.0f)
            currentFreq = targetFreq;

        gateOpen = true;
        velGain = juce::jlimit(0.1f, 1.0f, velocity);
        if (triggerEnv)
            envValue = 1.0f;
    }

    void noteOff()
    {
        gateOpen = false;
    }

    float renderSample(const PartParameters& p, float externalAudioIn, float motionCutoffOverride)
    {
        // Glide / Portamento
        const float glideMs = (p.portamento * p.portamento) * 450.0f;
        if (glideMs > 0.5f)
        {
            const float coeff = std::exp(-1.0f / static_cast<float>(sr * (glideMs * 0.001f)));
            currentFreq = targetFreq + coeff * (currentFreq - targetFreq);
        }
        else
        {
            currentFreq = targetFreq;
        }

        // Enveloppe Decay (EA-1 style : attaque rapide, déclin exponentiel)
        const float decayTimeSec = 0.02f + std::pow(p.decay, 2.2f) * 3.5f;
        const float decayCoeff = std::exp(-1.0f / static_cast<float>(sr * decayTimeSec));
        if (gateOpen)
            envValue = std::max(0.18f, envValue * decayCoeff);
        else
            envValue *= std::exp(-1.0f / static_cast<float>(sr * 0.035f));

        if (envValue < 1.0e-5f && !gateOpen)
            return 0.0f;

        // Fréquences OSC1 & OSC2
        const double f1 = static_cast<double>(currentFreq);
        const double pitchRatio2 = std::pow(2.0, static_cast<double>(p.osc2Pitch) / 12.0);
        double f2 = f1 * pitchRatio2;

        // Cross modulation (FM légère OSC2 -> OSC1)
        const double prevOsc2 = generateWave(p.osc2Wave, phase2);
        const double fmOffset = (p.oscMod == 3) ? (prevOsc2 * f1 * 1.8) : 0.0;

        const double prevPhase1 = phase1;
        phase1 += (f1 + fmOffset) / sr;
        bool osc1Wrapped = false;
        if (phase1 >= 1.0)
        {
            phase1 -= std::floor(phase1);
            osc1Wrapped = true;
        }
        if (phase1 < 0.0)
            phase1 += 1.0;

        // Hard Sync (OSC1 réinitialise OSC2)
        if (p.oscMod == 2 && osc1Wrapped)
            phase2 = 0.0;
        else
        {
            phase2 += f2 / sr;
            if (phase2 >= 1.0)
                phase2 -= std::floor(phase2);
        }

        float s1 = 0.0f;
        if (p.osc1Wave == 3)
        {
            // Audio In ou générateur de bruit interne si aucune entrée audio n'est routée
            noiseSeed = noiseSeed * 1664525u + 1013904223u;
            const float white = (static_cast<float>(noiseSeed >> 9) / 4194304.0f) - 1.0f;
            s1 = (std::abs(externalAudioIn) > 1.0e-5f) ? externalAudioIn : (white * 0.65f);
        }
        else
        {
            s1 = static_cast<float>(generateWave(p.osc1Wave, phase1));
        }

        const float s2 = static_cast<float>(generateWave(p.osc2Wave, phase2));

        // Mix / Ring Mod
        float oscMix = 0.0f;
        if (p.oscMod == 1) // Ring Mod
        {
            const float ring = s1 * s2 * 1.4f;
            oscMix = juce::jmap(p.oscBalance, s1, ring);
        }
        else
        {
            oscMix = s1 * (1.0f - p.oscBalance) + s2 * p.oscBalance;
        }

        // Filtre passe-bas résonnant 4 pôles (24 dB/oct) avec EG Int
        const float baseCut = (motionCutoffOverride >= 0.0f) ? motionCutoffOverride : p.cutoff;
        const float modCut = juce::jlimit(0.01f, 0.99f, baseCut + p.egInt * envValue * 0.75f);
        const float cutoffHz = 28.0f * std::pow(650.0f, modCut); // ~28 Hz à ~18.2 kHz
        const float f = std::min(0.92f, 2.0f * std::sin(juce::MathConstants<float>::pi * cutoffHz / static_cast<float>(sr)));
        const float k = p.resonance * 3.85f;

        const float input = oscMix - k * lp4;
        lp1 += f * (std::tanh(input) - lp1);
        lp2 += f * (lp1 - lp2);
        lp3 += f * (lp2 - lp3);
        lp4 += f * (lp3 - lp4);

        float out = lp4;

        // Distortion (clipping asymétrique type EA-1)
        if (p.distortion)
            out = std::tanh(out * 4.5f) * 0.85f;

        return out * envValue * velGain * p.level;
    }

private:
    static double generateWave(int type, double ph)
    {
        switch (type)
        {
            case 0: // Saw
                return 2.0 * ph - 1.0;
            case 1: // Square
                return (ph < 0.5) ? 0.85 : -0.85;
            case 2: // Triangle
            default:
                return (ph < 0.5) ? (4.0 * ph - 1.0) : (3.0 - 4.0 * ph);
        }
    }

    double sr = 44100.0;
    double phase1 = 0.0;
    double phase2 = 0.0;
    float currentFreq = 130.81f;
    float targetFreq = 130.81f;
    float envValue = 0.0f;
    float velGain = 1.0f;
    bool gateOpen = false;
    float lp1 = 0.0f, lp2 = 0.0f, lp3 = 0.0f, lp4 = 0.0f;
    uint32_t noiseSeed = 22222u;
};

class EA1EffectUnit
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        const size_t maxSamples = static_cast<size_t>(sr * 2.5);
        delayL.assign(maxSamples, 0.0f);
        delayR.assign(maxSamples, 0.0f);
        writePos = 0;
        lfoPhase = 0.0;
    }

    void processStereo(float& left, float& right, int type, float depth, float timeNorm, double bpm)
    {
        if (delayL.empty() || depth <= 0.001f)
            return;

        const size_t bufSize = delayL.size();

        if (type == 0) // Tempo Delay
        {
            // Subdivisions rythmiques synchronisées au tempo
            static constexpr double mults[6] = { 0.25, 0.375, 0.5, 0.75, 1.0, 1.5 };
            const int idx = juce::jlimit(0, 5, static_cast<int>(timeNorm * 5.99f));
            const double beatSec = 60.0 / std::max(40.0, bpm);
            const size_t delaySamples = std::min(bufSize - 2, std::max<size_t>(64, static_cast<size_t>(beatSec * mults[idx] * sr)));

            const size_t readPos = (writePos + bufSize - delaySamples) % bufSize;
            const float dL = delayL[readPos];
            const float dR = delayR[readPos];

            const float feedback = 0.25f + depth * 0.48f;
            delayL[writePos] = std::tanh(left + dR * feedback);
            delayR[writePos] = std::tanh(right + dL * feedback);

            left += dL * depth * 0.65f;
            right += dR * depth * 0.65f;
        }
        else // Chorus / Flanger
        {
            const double rateHz = 0.15 + static_cast<double>(timeNorm) * 4.5;
            lfoPhase += rateHz / sr;
            if (lfoPhase >= 1.0) lfoPhase -= 1.0;

            const double mod = 0.5 + 0.5 * std::sin(lfoPhase * juce::MathConstants<double>::twoPi);
            const double baseMs = 3.0 + mod * (3.0 + depth * 14.0);
            const size_t delaySamples = std::min(bufSize - 2, std::max<size_t>(16, static_cast<size_t>((baseMs * 0.001) * sr)));

            const size_t readPos = (writePos + bufSize - delaySamples) % bufSize;
            const float dL = delayL[readPos];
            const float dR = delayR[readPos];

            delayL[writePos] = left + dL * (depth * 0.35f);
            delayR[writePos] = right + dR * (depth * 0.35f);

            left = left * (1.0f - depth * 0.35f) + dR * (depth * 0.65f);
            right = right * (1.0f - depth * 0.35f) + dL * (depth * 0.65f);
        }

        writePos = (writePos + 1) % bufSize;
    }

private:
    double sr = 44100.0;
    std::vector<float> delayL;
    std::vector<float> delayR;
    size_t writePos = 0;
    double lfoPhase = 0.0;
};