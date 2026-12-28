#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <filesystem>

NAMPlayerAudioProcessor::NAMPlayerAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout NAMPlayerAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "input", 1 }, "Input",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));

    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ng", 1 }, "NS-2 Threshold",
        juce::NormalisableRange<float> (-100.0f, -20.0f, 0.5f), -100.0f));

    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ngDecay", 1 }, "NS-2 Decay",
        juce::NormalisableRange<float> (10.0f, 1000.0f, 1.0f, 0.45f), 180.0f));

    p.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "ngMode", 1 }, "NS-2 Mode",
        juce::StringArray { "REDUCTION", "MUTE" }, 0));

    p.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "autoNorm", 1 }, "Auto-Norm", false));

    p.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "limiterOn", 1 }, "Limiter", false));

    p.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "eqOn", 1 }, "EQ On", true));

    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "bass", 1 }, "Bass",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));

    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mid", 1 }, "Mid",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));

    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "treble", 1 }, "Treble",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));

    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "hpf", 1 }, "HPF",
        juce::NormalisableRange<float> (20.0f, 350.0f, 1.0f, 0.6f), 40.0f));

    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "lpf", 1 }, "LPF",
        juce::NormalisableRange<float> (2500.0f, 20000.0f, 10.0f, 0.5f), 14000.0f));

    p.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "stereo", 1 }, "Mode",
        juce::StringArray { "MONO", "STEREO" }, 0));

    p.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "doubler", 1 }, "Doubler", false));

    p.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "dualNam", 1 }, "Dual-NAM", false));

    p.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "irOn", 1 }, "IR On", false));

    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "dblDelay", 1 }, "Doubler Delay",
        juce::NormalisableRange<float> (8.0f, 32.0f, 0.5f), 18.0f));

    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "pan", 1 }, "Pan",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f));

    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "output", 1 }, "Output",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));

    return { p.begin(), p.end() };
}

void NAMPlayerAudioProcessor::setBoolParam (const char* paramId, bool value)
{
    if (auto* p = apvts.getParameter (paramId))
        p->setValueNotifyingHost (value ? 1.0f : 0.0f);
}

float NAMPlayerAudioProcessor::computeLoudnessMakeupLin (const juce::String& jsonText, double targetDb) noexcept
{
    try
    {
        auto parsed = juce::JSON::parse (jsonText);
        if (auto* root = parsed.getDynamicObject())
        {
            if (auto* meta = root->getProperty ("metadata").getDynamicObject())
            {
                if (meta->hasProperty ("loudness"))
                {
                    const double loud = static_cast<double> (meta->getProperty ("loudness"));
                    if (std::isfinite (loud) && loud > -80.0 && loud < 20.0)
                    {
                        const double gainDb = juce::jlimit (-12.0, 9.0, targetDb - loud);
                        return static_cast<float> (std::pow (10.0, gainDb / 20.0));
                    }
                }
            }
        }
    }
    catch (...) {}
    return 1.0f;
}

bool NAMPlayerAudioProcessor::isActiveNamHeadOnly() const
{
    if (activeNamPath.isEmpty()) return false;
    if (const auto* it = library.findByPath (activeNamPath))
        return it->isHeadOnly;
    return false;
}

void NAMPlayerAudioProcessor::toggleActiveNamHeadOnly()
{
    if (activeNamPath.isEmpty()) return;
    const bool newHead = library.toggleHeadOnlyByPath (activeNamPath);
    setBoolParam ("irOn", newHead);
    statusText = newHead ? "Marked as HEAD (IR On)" : "Marked as FULL (IR Off)";
}

bool NAMPlayerAudioProcessor::loadNamFile (const juce::File& file, bool autoApplyIr)
{
    if (! file.existsAsFile())
    {
        statusText = "File not found";
        return false;
    }

    try
    {
        const juce::String jsonText = file.loadFileAsString();
        const float makeup = computeLoudnessMakeupLin (jsonText, -18.0);

        std::filesystem::path fsPath (file.getFullPathName().toWideCharPointer());
        auto dsp = nam::get_dsp (fsPath);
        if (! dsp)
        {
            statusText = "Invalid NAM file";
            return false;
        }

        dsp->Reset (currentSR, currentBlockSize);

        {
            std::lock_guard<std::mutex> lock (modelMutex);
            activeModel = std::move (dsp);
            modelMakeupLin = makeup;
        }

        activeNamPath = file.getFullPathName();
        activeNamName = file.getFileNameWithoutExtension();

        if (autoApplyIr)
        {
            if (const auto* item = library.findByPath (activeNamPath))
            {
                if (item->irEnabled)
                {
                    if (item->irPath.isNotEmpty() && juce::File (item->irPath).existsAsFile())
                        loadIrFile (juce::File (item->irPath), false);
                    setBoolParam ("irOn", true);
                    statusText = isIrLoaded() ? ("Loaded HEAD: " + activeNamName)
                                              : ("HEAD (pick IR): " + activeNamName);
                }
                else
                {
                    setBoolParam ("irOn", false);
                    statusText = "Loaded FULL: " + activeNamName;
                }
            }
            else
            {
                statusText = "Loaded: " + activeNamName;
            }
        }
        else
        {
            statusText = "Loaded: " + activeNamName;
        }

        return true;
    }
    catch (const std::exception& e)
    {
        statusText = "Load error: " + juce::String (e.what()).substring (0, 36);
        return false;
    }
    catch (...)
    {
        statusText = "Unknown NAM load error";
        return false;
    }
}

bool NAMPlayerAudioProcessor::loadNamFileR (const juce::File& file)
{
    if (! file.existsAsFile())
    {
        statusText = "Slot R file not found";
        return false;
    }

    try
    {
        const juce::String jsonText = file.loadFileAsString();
        const float makeup = computeLoudnessMakeupLin (jsonText, -18.0);

        std::filesystem::path fsPath (file.getFullPathName().toWideCharPointer());
        auto dsp = nam::get_dsp (fsPath);
        if (! dsp)
        {
            statusText = "Invalid Slot R NAM";
            return false;
        }

        dsp->Reset (currentSR, currentBlockSize);

        {
            std::lock_guard<std::mutex> lock (modelMutex);
            activeModelR = std::move (dsp);
            modelMakeupLinR = makeup;
        }

        activeNamPathR = file.getFullPathName();
        activeNamNameR = file.getFileNameWithoutExtension();
        setBoolParam ("dualNam", true);
        if (auto* p = apvts.getParameter ("stereo"))
            p->setValueNotifyingHost (1.0f); // Switch to STEREO for Dual-NAM
        statusText = "Slot R: " + activeNamNameR;
        return true;
    }
    catch (...)
    {
        statusText = "Slot R load error";
        return false;
    }
}

void NAMPlayerAudioProcessor::clearNam()
{
    {
        std::lock_guard<std::mutex> lock (modelMutex);
        activeModel.reset();
        modelMakeupLin = 1.0f;
    }
    activeNamPath.clear();
    activeNamName = "None";
    statusText = "Bypassed";
}

void NAMPlayerAudioProcessor::clearNamR()
{
    {
        std::lock_guard<std::mutex> lock (modelMutex);
        activeModelR.reset();
        modelMakeupLinR = 1.0f;
    }
    activeNamPathR.clear();
    activeNamNameR = "Same as L";
    statusText = "Slot R cleared";
}

void NAMPlayerAudioProcessor::loadIrFile (const juce::File& file, bool saveToActiveNam)
{
    if (! file.existsAsFile()) return;
    irLoaded.store (false);
    try
    {
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = currentSR;
        spec.maximumBlockSize = static_cast<juce::uint32> (currentBlockSize);
        spec.numChannels = 2;

        {
            std::lock_guard<std::mutex> lock (irMutex);
            irConv.loadImpulseResponse (file,
                                        juce::dsp::Convolution::Stereo::no,
                                        juce::dsp::Convolution::Trim::yes,
                                        0,
                                        juce::dsp::Convolution::Normalise::no);
            irConv.prepare (spec);
        }
        irPath = file.getFullPathName();
        irName = file.getFileNameWithoutExtension();
        irLoaded.store (true);

        if (saveToActiveNam)
        {
            setBoolParam ("irOn", true);
            if (activeNamPath.isNotEmpty())
                library.setIrStateForPath (activeNamPath, true, irPath);
        }
        statusText = "IR: " + irName;
    }
    catch (...)
    {
        irLoaded.store (false);
        irPath.clear();
        irName = "IR Error";
    }
}

void NAMPlayerAudioProcessor::clearIr (bool saveToActiveNam)
{
    irLoaded.store (false);
    irPath.clear();
    irName = "None";
    if (saveToActiveNam)
    {
        setBoolParam ("irOn", false);
        if (activeNamPath.isNotEmpty())
            library.setIrStateForPath (activeNamPath, false, {});
    }
}

void NAMPlayerAudioProcessor::setActiveNamIrEnabled (bool enabled)
{
    if (activeNamPath.isNotEmpty())
        library.setIrStateForPath (activeNamPath, enabled, irPath);
}

void NAMPlayerAudioProcessor::saveCurrentToSlot (ABState& slot)
{
    slot.namPathL  = activeNamPath;
    slot.namPathR  = activeNamPathR;
    slot.irPath    = irPath;
    slot.irEnabled = apvts.getRawParameterValue ("irOn")->load() > 0.5f;
    slot.paramsXml = apvts.copyState().createXml();
}

void NAMPlayerAudioProcessor::restoreFromSlot (const ABState& slot)
{
    if (slot.paramsXml != nullptr)
        apvts.replaceState (juce::ValueTree::fromXml (*slot.paramsXml));

    if (slot.namPathL.isNotEmpty() && slot.namPathL != activeNamPath)
        loadNamFile (juce::File (slot.namPathL), false);

    if (slot.namPathR.isNotEmpty() && slot.namPathR != activeNamPathR)
        loadNamFileR (juce::File (slot.namPathR));
    else if (slot.namPathR.isEmpty() && activeNamPathR.isNotEmpty())
        clearNamR();

    if (slot.irPath.isNotEmpty() && juce::File (slot.irPath).existsAsFile())
        loadIrFile (juce::File (slot.irPath), false);

    setBoolParam ("irOn", slot.irEnabled);
}

void NAMPlayerAudioProcessor::switchAB (bool toB)
{
    if (toB == slotBActive) return;

    if (slotBActive) saveCurrentToSlot (slotB);
    else             saveCurrentToSlot (slotA);

    slotBActive = toB;
    const ABState& target = slotBActive ? slotB : slotA;
    if (target.paramsXml != nullptr)
        restoreFromSlot (target);
}

void NAMPlayerAudioProcessor::copyActiveToOtherAB()
{
    ABState& other = slotBActive ? slotA : slotB;
    saveCurrentToSlot (other);
    statusText = slotBActive ? "Copied B -> A" : "Copied A -> B";
}

void NAMPlayerAudioProcessor::saveSnapshot (const juce::String& name)
{
    const juce::String clean = name.trim();
    if (clean.isEmpty()) return;

    SnapshotItem s;
    s.name      = clean;
    s.namPathL  = activeNamPath;
    s.namPathR  = activeNamPathR;
    s.irPath    = irPath;
    s.irEnabled = apvts.getRawParameterValue ("irOn")->load() > 0.5f;
    if (auto xml = apvts.copyState().createXml())
        s.paramsXml = xml->toString();

    snapshots.saveOrUpdate (s);
    statusText = "Saved snapshot: " + clean;
}

bool NAMPlayerAudioProcessor::loadSnapshot (const juce::String& name)
{
    const auto* s = snapshots.findByName (name);
    if (! s) return false;

    if (s->paramsXml.isNotEmpty())
    {
        if (auto xml = juce::XmlDocument::parse (s->paramsXml))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
    }

    if (s->namPathL.isNotEmpty() && juce::File (s->namPathL).existsAsFile())
        loadNamFile (juce::File (s->namPathL), false);

    if (s->namPathR.isNotEmpty() && juce::File (s->namPathR).existsAsFile())
        loadNamFileR (juce::File (s->namPathR));
    else if (s->namPathR.isEmpty() && activeNamPathR.isNotEmpty())
        clearNamR();

    if (s->irPath.isNotEmpty() && juce::File (s->irPath).existsAsFile())
        loadIrFile (juce::File (s->irPath), false);

    setBoolParam ("irOn", s->irEnabled);
    statusText = "Snapshot: " + s->name;
    return true;
}

bool NAMPlayerAudioProcessor::deleteSnapshot (const juce::String& name)
{
    const bool ok = snapshots.removeByName (name);
    if (ok) statusText = "Deleted snapshot";
    return ok;
}

void NAMPlayerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSR = sampleRate > 1000.0 ? sampleRate : 48000.0;
    currentBlockSize = juce::jmax (64, samplesPerBlock);

    scratchIn.assign (static_cast<size_t> (currentBlockSize), 0.0);
    scratchOut.assign (static_cast<size_t> (currentBlockSize), 0.0);
    scratchInR.assign (static_cast<size_t> (currentBlockSize), 0.0);
    scratchOutR.assign (static_cast<size_t> (currentBlockSize), 0.0);

    {
        std::lock_guard<std::mutex> lock (modelMutex);
        if (activeModel)  activeModel->Reset (currentSR, currentBlockSize);
        if (activeModelR) activeModelR->Reset (currentSR, currentBlockSize);
    }

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = currentSR;
    spec.maximumBlockSize = static_cast<juce::uint32> (currentBlockSize);
    spec.numChannels = 2;
    {
        std::lock_guard<std::mutex> lock (irMutex);
        irConv.prepare (spec);
    }

    bassL.reset(); bassR.reset();
    midL.reset();  midR.reset();
    trebL.reset(); trebR.reset();
    hpfL.reset();  hpfR.reset();
    lpfL.reset();  lpfR.reset();
    dblTiltL.reset(); dblTiltR.reset();
    dblTiltL.setHighShelf (2400.0, 0.707, -1.6, currentSR);
    dblTiltR.setHighShelf (2400.0, 0.707,  1.8, currentSR);

    dcX1L = dcY1L = dcX1R = dcY1R = 0.0f;
    dcR = static_cast<float> (std::exp (-2.0 * juce::MathConstants<double>::pi * 12.0 / currentSR));

    ngEnv = 0.0f;
    ngGain = 1.0f;
    ngHoldCnt = 0;
    ngIsOpen = true;
    limGain = 1.0f;

    smIn = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("input")->load());
    smOut = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());
    smBass = apvts.getRawParameterValue ("bass")->load();
    smMid  = apvts.getRawParameterValue ("mid")->load();
    smTreb = apvts.getRawParameterValue ("treble")->load();
    smHpf  = apvts.getRawParameterValue ("hpf")->load();
    smLpf  = apvts.getRawParameterValue ("lpf")->load();

    bassL.setLowShelf  (105.0,  0.707, smBass, currentSR);
    bassR.setLowShelf  (105.0,  0.707, smBass, currentSR);
    midL.setPeak       (800.0,  0.90,  smMid,  currentSR);
    midR.setPeak       (800.0,  0.90,  smMid,  currentSR);
    trebL.setHighShelf (3200.0, 0.707, smTreb, currentSR);
    trebR.setHighShelf (3200.0, 0.707, smTreb, currentSR);
    hpfL.setHighPass   (smHpf,  0.707, currentSR);
    hpfR.setHighPass   (smHpf,  0.707, currentSR);
    lpfL.setLowPass    (smLpf,  0.707, currentSR);
    lpfR.setLowPass    (smLpf,  0.707, currentSR);

    const size_t maxDbl = static_cast<size_t> (currentSR * 0.06);
    dblBuf.assign (maxDbl > 64 ? maxDbl : 2048, 0.0f);
    dblPos = 0;
    dblLfoPhase = 0.0;
}

void NAMPlayerAudioProcessor::releaseResources() {}

bool NAMPlayerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto outSet = layouts.getMainOutputChannelSet();
    const auto inSet  = layouts.getMainInputChannelSet();
    if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::stereo())
        return false;
    if (inSet != juce::AudioChannelSet::mono() && inSet != juce::AudioChannelSet::stereo())
        return false;
    return true;
}

void NAMPlayerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    if (numSamples <= 0 || numCh <= 0) return;

    const float inGain    = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("input")->load());
    const float ngThreshDb = apvts.getRawParameterValue ("ng")->load();
    const float ngDecayMs  = apvts.getRawParameterValue ("ngDecay")->load();
    const bool  ngMuteMode = apvts.getRawParameterValue ("ngMode")->load() > 0.5f;
    const bool  autoNorm  = apvts.getRawParameterValue ("autoNorm")->load() > 0.5f;
    const bool  limiterOn = apvts.getRawParameterValue ("limiterOn")->load() > 0.5f;
    const bool  eqOn      = apvts.getRawParameterValue ("eqOn")->load() > 0.5f;
    const float bassDb    = apvts.getRawParameterValue ("bass")->load();
    const float midDb     = apvts.getRawParameterValue ("mid")->load();
    const float trebDb    = apvts.getRawParameterValue ("treble")->load();
    const float hpfHz     = apvts.getRawParameterValue ("hpf")->load();
    const float lpfHz     = apvts.getRawParameterValue ("lpf")->load();
    const bool  isStereo  = apvts.getRawParameterValue ("stereo")->load() > 0.5f;
    const bool  isDoubler = apvts.getRawParameterValue ("doubler")->load() > 0.5f;
    const bool  isDualNam = apvts.getRawParameterValue ("dualNam")->load() > 0.5f;
    const bool  isIrOn    = apvts.getRawParameterValue ("irOn")->load() > 0.5f;
    const float dblMs     = apvts.getRawParameterValue ("dblDelay")->load();
    const float panNorm   = juce::jlimit (-1.0f, 1.0f, apvts.getRawParameterValue ("pan")->load() * 0.01f);
    const float outGain   = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());

    if (static_cast<int> (scratchIn.size()) < numSamples)
    {
        scratchIn.resize (static_cast<size_t> (numSamples), 0.0);
        scratchOut.resize (static_cast<size_t> (numSamples), 0.0);
        scratchInR.resize (static_cast<size_t> (numSamples), 0.0);
        scratchOutR.resize (static_cast<size_t> (numSamples), 0.0);
    }

    const float* inL = buffer.getReadPointer (0);
    const float* inR = numCh > 1 ? buffer.getReadPointer (1) : inL;

    // Detect mono-only input so single-channel guitar DI (e.g. Scarlett Input 1) doesn't lose 6 dB
    float blkMaxL = 0.0f, blkMaxR = 0.0f;
    if (numCh > 1)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float aL = std::fabs (inL[i]);
            const float aR = std::fabs (inR[i]);
            if (aL > blkMaxL) blkMaxL = aL;
            if (aR > blkMaxR) blkMaxR = aR;
        }
    }
    const bool useLeftOnly  = (numCh == 1) || (blkMaxR < 0.00003f && blkMaxL >= blkMaxR);
    const bool useRightOnly = (numCh > 1)  && (blkMaxL < 0.00003f && blkMaxR > blkMaxL);

    // Boss NS-2 Noise Suppressor (-100 dB = OFF, -99.5..-20 dB, Decay 10..1000 ms, Reduction / Mute)
    const bool  gateActive    = (ngThreshDb > -99.5f) && (! ngMuteMode);
    const float openThreshDb  = ngThreshDb;
    const float closeThreshDb = openThreshDb - 6.0f;
    const float openLin       = juce::Decibels::decibelsToGain (openThreshDb);
    const float closeLin      = juce::Decibels::decibelsToGain (closeThreshDb);
    const float gateFloorLin  = 0.002f; // -54 dB soft floor in Reduction mode

    const float decaySec  = juce::jlimit (0.010f, 1.0f, ngDecayMs * 0.001f);
    const float envAtkC   = static_cast<float> (std::exp (-1.0 / (0.001 * currentSR)));
    const float envRelC   = static_cast<float> (std::exp (-1.0 / (0.060 * currentSR)));
    const float gAtkC     = static_cast<float> (std::exp (-1.0 / (0.0012 * currentSR)));
    const float gRelC     = static_cast<float> (std::exp (-1.0 / (decaySec * currentSR)));
    const int   holdSamps = static_cast<int> (juce::jlimit (0.030f, 0.250f, decaySec * 0.35f) * currentSR);

    float peakIn = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        smIn += (inGain - smIn) * 0.005f;
        const float rawIn = useLeftOnly ? inL[i] : (useRightOnly ? inR[i] : 0.5f * (inL[i] + inR[i]));
        float x = rawIn * smIn;
        const float absX = std::fabs (x);
        if (absX > peakIn) peakIn = absX;

        if (ngMuteMode)
        {
            // Boss NS-2 MUTE mode (clean killswitch fade)
            const float muteC = static_cast<float> (std::exp (-1.0 / (0.005 * currentSR)));
            ngGain = muteC * ngGain;
            x *= ngGain;
            ngIsOpen = false;
            ngHoldCnt = 0;
        }
        else if (gateActive)
        {
            ngEnv = (absX > ngEnv) ? (envAtkC * ngEnv + (1.0f - envAtkC) * absX)
                                   : (envRelC * ngEnv + (1.0f - envRelC) * absX);

            if (ngIsOpen)
            {
                if (ngEnv >= closeLin)
                {
                    ngHoldCnt = holdSamps;
                }
                else if (ngHoldCnt > 0)
                {
                    --ngHoldCnt;
                }
                else
                {
                    ngIsOpen = false;
                }
            }
            else if (ngEnv >= openLin)
            {
                ngIsOpen = true;
                ngHoldCnt = holdSamps;
            }

            const float target = ngIsOpen ? 1.0f : gateFloorLin;
            const float c = target > ngGain ? gAtkC : gRelC;
            ngGain = c * ngGain + (1.0f - c) * target;
            x *= ngGain;
        }
        else
        {
            ngIsOpen = true;
            ngGain = 1.0f;
            ngHoldCnt = 0;
        }

        scratchIn[static_cast<size_t> (i)]  = static_cast<NAM_SAMPLE> (x);
        scratchInR[static_cast<size_t> (i)] = static_cast<NAM_SAMPLE> (x);
    }

    // Neural Amp Processing (Slot L + optional Slot R for Dual-NAM)
    bool hasRightModel = false;
    {
        std::unique_lock<std::mutex> lock (modelMutex, std::try_to_lock);
        if (lock.owns_lock() && activeModel)
        {
            NAM_SAMPLE* inPtrL[1]  = { scratchIn.data() };
            NAM_SAMPLE* outPtrL[1] = { scratchOut.data() };
            activeModel->process (inPtrL, outPtrL, numSamples);
            if (autoNorm && std::fabs (modelMakeupLin - 1.0f) > 0.001f)
            {
                for (int i = 0; i < numSamples; ++i)
                    scratchOut[static_cast<size_t> (i)] *= static_cast<NAM_SAMPLE> (modelMakeupLin);
            }

            if (isDualNam && activeModelR)
            {
                NAM_SAMPLE* inPtrR[1]  = { scratchInR.data() };
                NAM_SAMPLE* outPtrR[1] = { scratchOutR.data() };
                activeModelR->process (inPtrR, outPtrR, numSamples);
                if (autoNorm && std::fabs (modelMakeupLinR - 1.0f) > 0.001f)
                {
                    for (int i = 0; i < numSamples; ++i)
                        scratchOutR[static_cast<size_t> (i)] *= static_cast<NAM_SAMPLE> (modelMakeupLinR);
                }
                hasRightModel = true;
            }
        }
        else
        {
            for (int i = 0; i < numSamples; ++i)
                scratchOut[static_cast<size_t> (i)] = scratchIn[static_cast<size_t> (i)];
        }
    }

    if (! hasRightModel)
    {
        for (int i = 0; i < numSamples; ++i)
            scratchOutR[static_cast<size_t> (i)] = scratchOut[static_cast<size_t> (i)];
    }

    // Write raw stereo amp output into buffer for optional IR convolution
    float* outL = buffer.getWritePointer (0);
    float* outR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    const float dblBaseSamps = static_cast<float> (dblMs * 0.001 * currentSR);
    const float dblModDepth  = static_cast<float> (0.00065 * currentSR);
    const double lfoInc      = 2.0 * juce::MathConstants<double>::pi * 0.42 / currentSR;
    const size_t dblLen      = dblBuf.size();

    for (int i = 0; i < numSamples; ++i)
    {
        const float yL = static_cast<float> (scratchOut[static_cast<size_t> (i)]);
        const float yR = static_cast<float> (scratchOutR[static_cast<size_t> (i)]);

        if (dblLen > 32)
            dblBuf[dblPos] = yR;

        float sL = yL;
        float sR = yR;

        if (isDoubler && dblLen > 32)
        {
            const float modS = static_cast<float> (std::sin (dblLfoPhase)) * dblModDepth;
            dblLfoPhase += lfoInc;
            if (dblLfoPhase >= 2.0 * juce::MathConstants<double>::pi)
                dblLfoPhase -= 2.0 * juce::MathConstants<double>::pi;

            const float rd = juce::jlimit (16.0f, static_cast<float> (dblLen - 4), dblBaseSamps + modS);
            float rp = static_cast<float> (dblPos) - rd;
            if (rp < 0.0f) rp += static_cast<float> (dblLen);
            const size_t ri  = static_cast<size_t> (rp) % dblLen;
            const size_t ri2 = (ri + 1 >= dblLen) ? 0 : (ri + 1);
            const float rf   = rp - std::floor (rp);

            const float delayed = dblBuf[ri] * (1.0f - rf) + dblBuf[ri2] * rf;
            sL = dblTiltL.process (yL);
            sR = dblTiltR.process (delayed);
        }

        if (++dblPos >= dblLen) dblPos = 0;

        outL[i] = sL;
        if (outR != nullptr) outR[i] = sR;
    }

    // Optional Cabinet IR Convolution (for Head-only NAMs)
    if (isIrOn && irLoaded.load())
    {
        std::unique_lock<std::mutex> irLock (irMutex, std::try_to_lock);
        if (irLock.owns_lock())
        {
            juce::dsp::AudioBlock<float> block (buffer);
            juce::dsp::ProcessContextReplacing<float> ctx (block);
            irConv.process (ctx);
        }
    }

    // Smooth per-block EQ parameter updates
    if (eqOn)
    {
        const bool dirty = (std::fabs (bassDb - smBass) > 0.02f)
                        || (std::fabs (midDb  - smMid)  > 0.02f)
                        || (std::fabs (trebDb - smTreb) > 0.02f)
                        || (std::fabs (hpfHz  - smHpf)  > 0.5f)
                        || (std::fabs (lpfHz  - smLpf)  > 5.0f);
        if (dirty)
        {
            smBass += (bassDb - smBass) * 0.45f;
            smMid  += (midDb  - smMid)  * 0.45f;
            smTreb += (trebDb - smTreb) * 0.45f;
            smHpf  += (hpfHz  - smHpf)  * 0.45f;
            smLpf  += (lpfHz  - smLpf)  * 0.45f;

            bassL.setLowShelf  (105.0,  0.707, smBass, currentSR);
            bassR.setLowShelf  (105.0,  0.707, smBass, currentSR);
            midL.setPeak       (800.0,  0.90,  smMid,  currentSR);
            midR.setPeak       (800.0,  0.90,  smMid,  currentSR);
            trebL.setHighShelf (3200.0, 0.707, smTreb, currentSR);
            trebR.setHighShelf (3200.0, 0.707, smTreb, currentSR);
            hpfL.setHighPass   (smHpf,  0.707, currentSR);
            hpfR.setHighPass   (smHpf,  0.707, currentSR);
            lpfL.setLowPass    (smLpf,  0.707, currentSR);
            lpfR.setLowPass    (smLpf,  0.707, currentSR);
        }
    }

    // Equal-power pan
    const float panAngle = (panNorm + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
    const float panL = std::cos (panAngle) * 1.4142135f;
    const float panR = std::sin (panAngle) * 1.4142135f;

    // Transparent Soft-Knee Output Limiter (-0.5 dB ceiling, no audio-rate AM fizz)
    constexpr float limCeiling = 0.94406f;
    const float limAtkC = static_cast<float> (std::exp (-1.0 / (0.0035 * currentSR)));
    const float limRelC = static_cast<float> (std::exp (-1.0 / (0.1400 * currentSR)));
    float minLimGain = 1.0f;

    float peakOutL = 0.0f;
    float peakOutR = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        float sL = outL[i];
        float sR = outR != nullptr ? outR[i] : sL;

        // Independent Stereo Tone Stack
        if (eqOn)
        {
            sL = hpfL.process (sL);
            sL = bassL.process (sL);
            sL = midL.process (sL);
            sL = trebL.process (sL);
            sL = lpfL.process (sL);

            sR = hpfR.process (sR);
            sR = bassR.process (sR);
            sR = midR.process (sR);
            sR = trebR.process (sR);
            sR = lpfR.process (sR);
        }

        // DC blocker
        const float yDcL = sL - dcX1L + dcR * dcY1L;
        dcX1L = sL; dcY1L = yDcL; sL = yDcL;

        const float yDcR = sR - dcX1R + dcR * dcY1R;
        dcX1R = sR; dcY1R = yDcR; sR = yDcR;

        // Output Mono / Stereo Routing
        if (! isStereo && ! isDoubler && ! hasRightModel)
        {
            const float m = 0.5f * (sL + sR);
            sL = m;
            sR = m;
        }

        smOut += (outGain - smOut) * 0.005f;
        sL *= panL * smOut;
        sR *= panR * smOut;

        // Soft -0.3 dB Peak Limiter
        if (limiterOn)
        {
            const float pk = std::max (std::fabs (sL), std::fabs (sR));
            const float targetGain = (pk > limCeiling) ? (limCeiling / pk) : 1.0f;
            const float lc = targetGain < limGain ? limAtkC : limRelC;
            limGain = lc * limGain + (1.0f - lc) * targetGain;
            if (limGain < minLimGain) minLimGain = limGain;
            sL *= limGain;
            sR *= limGain;
            // Gentle soft-clip safety only above 0 dBFS (never hard-clips)
            if (std::fabs (sL) > 1.0f) sL = std::tanh (sL);
            if (std::fabs (sR) > 1.0f) sR = std::tanh (sR);
        }
        else
        {
            limGain = 1.0f;
        }

        if (! std::isfinite (sL)) sL = 0.0f;
        if (! std::isfinite (sR)) sR = 0.0f;
        if (outR != nullptr)
        {
            outL[i] = sL;
            outR[i] = sR;
        }
        else
        {
            outL[i] = 0.5f * (sL + sR);
        }

        const float aL = std::fabs (sL);
        const float aR = std::fabs (sR);
        if (aL > peakOutL) peakOutL = aL;
        if (aR > peakOutR) peakOutR = aR;
    }

    meterIn.store (peakIn);
    meterOutL.store (peakOutL);
    meterOutR.store (peakOutR);
    meterGateOpen.store (ngIsOpen);
    meterGateReducing.store (gateActive && ! ngIsOpen);
    meterGateMuted.store (ngMuteMode);
    meterLimGrDb.store (juce::Decibels::gainToDecibels (minLimGain, -24.0f));
}

juce::AudioProcessorEditor* NAMPlayerAudioProcessor::createEditor()
{
    return new NAMPlayerAudioProcessorEditor (*this);
}

void NAMPlayerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    xml->setAttribute ("activeNamPath", activeNamPath);
    xml->setAttribute ("activeNamPathR", activeNamPathR);
    xml->setAttribute ("irPath", irPath);
    copyXmlToBinary (*xml, destData);
}

void NAMPlayerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr) return;

    if (xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));

    const auto savedPath  = xml->getStringAttribute ("activeNamPath");
    const auto savedPathR = xml->getStringAttribute ("activeNamPathR");
    const auto savedIr    = xml->getStringAttribute ("irPath");
    const bool savedIrOn  = apvts.getRawParameterValue ("irOn")->load() > 0.5f;

    if (savedPath.isNotEmpty() && juce::File (savedPath).existsAsFile())
        loadNamFile (juce::File (savedPath), false);
    if (savedPathR.isNotEmpty() && juce::File (savedPathR).existsAsFile())
        loadNamFileR (juce::File (savedPathR));
    if (savedIr.isNotEmpty() && juce::File (savedIr).existsAsFile())
        loadIrFile (juce::File (savedIr), false);

    setBoolParam ("irOn", savedIrOn);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NAMPlayerAudioProcessor();
}
