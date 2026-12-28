#pragma once

#include <JuceHeader.h>
#include "NamLibrary.h"
#include "NAM/get_dsp.h"

#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <vector>

struct FastBiquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0;
    double a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    void reset() noexcept { z1 = 0.0; z2 = 0.0; }

    void setPeak (double fc, double q, double db, double sr) noexcept
    {
        fc = juce::jlimit (20.0, sr * 0.45, fc);
        q  = juce::jlimit (0.1, 12.0, q);
        const double A = std::pow (10.0, db * 0.025);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * fc / sr;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        const double a0 = 1.0 + alpha / A;
        b0 = (1.0 + alpha * A) / a0;
        b1 = (-2.0 * cw) / a0;
        b2 = (1.0 - alpha * A) / a0;
        a1 = (-2.0 * cw) / a0;
        a2 = (1.0 - alpha / A) / a0;
    }

    void setLowShelf (double fc, double q, double db, double sr) noexcept
    {
        fc = juce::jlimit (20.0, sr * 0.45, fc);
        const double A = std::pow (10.0, db * 0.025);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * fc / sr;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        const double sqA = 2.0 * std::sqrt (A) * alpha;
        const double a0 = (A + 1.0) + (A - 1.0) * cw + sqA;
        b0 = (A * ((A + 1.0) - (A - 1.0) * cw + sqA)) / a0;
        b1 = (2.0 * A * ((A - 1.0) - (A + 1.0) * cw)) / a0;
        b2 = (A * ((A + 1.0) - (A - 1.0) * cw - sqA)) / a0;
        a1 = (-2.0 * ((A - 1.0) + (A + 1.0) * cw)) / a0;
        a2 = ((A + 1.0) + (A - 1.0) * cw - sqA) / a0;
    }

    void setHighShelf (double fc, double q, double db, double sr) noexcept
    {
        fc = juce::jlimit (20.0, sr * 0.45, fc);
        const double A = std::pow (10.0, db * 0.025);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * fc / sr;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        const double sqA = 2.0 * std::sqrt (A) * alpha;
        const double a0 = (A + 1.0) - (A - 1.0) * cw + sqA;
        b0 = (A * ((A + 1.0) + (A - 1.0) * cw + sqA)) / a0;
        b1 = (-2.0 * A * ((A - 1.0) + (A + 1.0) * cw)) / a0;
        b2 = (A * ((A + 1.0) + (A - 1.0) * cw - sqA)) / a0;
        a1 = (2.0 * ((A - 1.0) - (A + 1.0) * cw)) / a0;
        a2 = ((A + 1.0) - (A - 1.0) * cw - sqA) / a0;
    }

    void setHighPass (double fc, double q, double sr) noexcept
    {
        fc = juce::jlimit (20.0, sr * 0.45, fc);
        q  = juce::jlimit (0.3, 4.0, q);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * fc / sr;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = ((1.0 + cw) * 0.5) / a0;
        b1 = (-(1.0 + cw)) / a0;
        b2 = ((1.0 + cw) * 0.5) / a0;
        a1 = (-2.0 * cw) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    void setLowPass (double fc, double q, double sr) noexcept
    {
        fc = juce::jlimit (200.0, sr * 0.47, fc);
        q  = juce::jlimit (0.3, 4.0, q);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * fc / sr;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = ((1.0 - cw) * 0.5) / a0;
        b1 = (1.0 - cw) / a0;
        b2 = ((1.0 - cw) * 0.5) / a0;
        a1 = (-2.0 * cw) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    inline float process (float x) noexcept
    {
        const double y = b0 * static_cast<double> (x) + z1;
        z1 = b1 * static_cast<double> (x) - a1 * y + z2;
        z2 = b2 * static_cast<double> (x) - a2 * y;
        return static_cast<float> (y);
    }
};

struct ABState
{
    juce::String namPathL;
    juce::String namPathR;
    juce::String irPath;
    bool irEnabled = false;
    std::unique_ptr<juce::XmlElement> paramsXml;
};

class NAMPlayerAudioProcessor : public juce::AudioProcessor
{
public:
    NAMPlayerAudioProcessor();
    ~NAMPlayerAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NAMPlayer"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    NamLibrary& getLibrary() noexcept { return library; }
    const NamLibrary& getLibrary() const noexcept { return library; }
    IrLibrary& getIrLibrary() noexcept { return irLibrary; }
    const IrLibrary& getIrLibrary() const noexcept { return irLibrary; }
    SnapshotStore& getSnapshots() noexcept { return snapshots; }
    const SnapshotStore& getSnapshots() const noexcept { return snapshots; }

    bool loadNamFile (const juce::File& file, bool autoApplyIr = true);
    bool loadNamFileR (const juce::File& file);
    void clearNam();
    void clearNamR();
    juce::String getActiveNamPath() const { return activeNamPath; }
    juce::String getActiveNamName() const { return activeNamName; }
    juce::String getActiveNamPathR() const { return activeNamPathR; }
    juce::String getActiveNamNameR() const { return activeNamNameR; }
    bool isActiveNamHeadOnly() const;
    void toggleActiveNamHeadOnly();
    juce::String getStatusText() const { return statusText; }
    double getCurrentSampleRate() const noexcept { return currentSR; }

    void loadIrFile (const juce::File& file, bool saveToActiveNam = true);
    void clearIr (bool saveToActiveNam = true);
    void setActiveNamIrEnabled (bool enabled);
    juce::String getIrName() const { return irName; }
    juce::String getIrPath() const { return irPath; }
    bool isIrLoaded() const noexcept { return irLoaded.load(); }

    void switchAB (bool toB);
    void copyActiveToOtherAB();
    bool isSlotB() const noexcept { return slotBActive; }

    void saveSnapshot (const juce::String& name);
    bool loadSnapshot (const juce::String& name);
    bool deleteSnapshot (const juce::String& name);

    // Live meters
    std::atomic<float> meterIn { 0.0f };
    std::atomic<float> meterOutL { 0.0f };
    std::atomic<float> meterOutR { 0.0f };
    std::atomic<bool>  meterGateOpen { true };
    std::atomic<bool>  meterGateReducing { false };
    std::atomic<bool>  meterGateMuted { false };
    std::atomic<float> meterLimGrDb { 0.0f };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    static float computeLoudnessMakeupLin (const juce::String& jsonText, double targetDb = -14.0) noexcept;
    void setBoolParam (const char* paramId, bool value);
    void saveCurrentToSlot (ABState& slot);
    void restoreFromSlot (const ABState& slot);

    NamLibrary library;
    IrLibrary irLibrary;
    SnapshotStore snapshots;

    double currentSR = 48000.0;
    int currentBlockSize = 512;

    std::mutex modelMutex;
    std::unique_ptr<nam::DSP> activeModel;
    std::unique_ptr<nam::DSP> activeModelR;
    std::vector<NAM_SAMPLE> scratchIn, scratchOut;
    std::vector<NAM_SAMPLE> scratchInR, scratchOutR;
    float modelMakeupLin = 1.0f;
    float modelMakeupLinR = 1.0f;

    juce::String activeNamPath;
    juce::String activeNamName { "None" };
    juce::String activeNamPathR;
    juce::String activeNamNameR { "Same as L" };
    juce::String statusText { "Ready" };

    ABState slotA, slotB;
    bool slotBActive = false;

    std::mutex irMutex;
    juce::dsp::Convolution irConv;
    std::atomic<bool> irLoaded { false };
    juce::String irPath;
    juce::String irName { "None" };

    // Independent Stereo 3-Band Tone Stack + HPF / LPF + Dual Doubler Tilt
    FastBiquad bassL, bassR, midL, midR, trebL, trebR;
    FastBiquad hpfL, hpfR, lpfL, lpfR;
    FastBiquad dblTiltL, dblTiltR;

    // Boss NS-2 Noise Suppressor state
    float ngEnv = 0.0f;
    float ngGain = 1.0f;
    int   ngHoldCnt = 0;
    bool  ngIsOpen = true;

    // Soft -0.3 dB Output Peak Limiter
    float limGain = 1.0f;

    // DC Blocker
    float dcX1L = 0.0f, dcY1L = 0.0f;
    float dcX1R = 0.0f, dcY1R = 0.0f;
    float dcR = 0.998f;

    // Parameter smoothing
    float smIn = 1.0f;
    float smOut = 1.0f;
    float smBass = 0.0f, smMid = 0.0f, smTreb = 0.0f;
    float smHpf = 40.0f, smLpf = 14000.0f;

    // Stereo Doubler
    std::vector<float> dblBuf;
    size_t dblPos = 0;
    double dblLfoPhase = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NAMPlayerAudioProcessor)
};
