#include "PluginProcessor.h"
#include "PluginEditor.h"

NAMPlayerAudioProcessor::NAMPlayerAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    saveCurrentToSlot (slotA);
    saveCurrentToSlot (slotB);
}

juce::AudioProcessorValueTreeState::ParameterLayout NAMPlayerAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    p.push_back (std::make_unique<juce::AudioParameterFloat> ("input",    "Input (dB)",     juce::NormalisableRange<float> (-18.0f, 12.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("ng",       "Noise Gate",     juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterBool>  ("autoNorm", "Auto-Norm",      true));

    p.push_back (std::make_unique<juce::AudioParameterBool>  ("eqOn",     "EQ On",          true));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("bass",     "Bass (dB)",      juce::NormalisableRange<float> (-12.0f, 12.0f, 0.25f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("mid",      "Mid (dB)",       juce::NormalisableRange<float> (-12.0f, 12.0f, 0.25f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("treble",   "Treble (dB)",    juce::NormalisableRange<float> (-12.0f, 12.0f, 0.25f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("hpf",      "HPF (Hz)",       juce::NormalisableRange<float> (40.0f, 180.0f, 1.0f), 40.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("lpf",      "LPF (Hz)",       juce::NormalisableRange<float> (4500.0f, 14000.0f, 50.0f), 14000.0f));

    p.push_back (std::make_unique<juce::AudioParameterChoice>("stereo",   "Output Mode",    juce::StringArray { "Mono", "Stereo" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterBool>  ("doubler",  "Doubler",        false));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("dblDelay", "Doubler (ms)",   juce::NormalisableRange<float> (8.0f, 32.0f, 0.5f), 18.0f));

    p.push_back (std::make_unique<juce::AudioParameterFloat> ("pan",      "Pan (%)",        juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("output",   "Output (dB)",    juce::NormalisableRange<float> (-24.0f, 18.0f, 0.5f), 0.0f));

    return { p.begin(), p.end() };
}

bool NAMPlayerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto outSet = layouts.getMainOutputChannelSet();
    return (outSet == juce::AudioChannelSet::mono() || outSet == juce::AudioChannelSet::stereo());
}

float NAMPlayerAudioProcessor::computeLoudnessMakeupLin (const juce::String& jsonText, double targetDb) noexcept
{
    try
    {
        const auto parsed = juce::JSON::parse (jsonText);
        if (auto* root = parsed.getDynamicObject())
        {
            const auto metaVar = root->getProperty ("metadata");
            if (auto* meta = metaVar.getDynamicObject())
            {
                if (meta->hasProperty ("loudness"))
                {
                    const double loudDb = static_cast<double> (meta->getProperty ("loudness"));
                    const double deltaDb = juce::jlimit (-14.0, 24.0, targetDb - loudDb);
                    return static_cast<float> (std::pow (10.0, deltaDb / 20.0));
                }
            }
        }
    }
    catch (...) {}
    return 1.0f;
}

bool NAMPlayerAudioProcessor::loadNamFile (const juce::File& file)
{
    if (! file.existsAsFile())
    {
        statusText = "ERR: File not found";
        return false;
    }

    std::unique_ptr<nam::DSP> loaded;
    float makeup = 1.0f;

    try
    {
        makeup = computeLoudnessMakeupLin (file.loadFileAsString(), -14.0);

       #if JUCE_WINDOWS
        const std::filesystem::path namPath (file.getFullPathName().toWideCharPointer());
       #else
        const std::filesystem::path namPath (file.getFullPathName().toRawUTF8());
       #endif

        loaded = nam::get_dsp (namPath);
        if (loaded == nullptr)
        {
            statusText = "ERR: get_dsp returned null";
            return false;
        }

        loaded->Reset (currentSR, currentBlockSize);
        loaded->prewarm();
    }
    catch (const std::exception& e)
    {
        statusText = juce::String ("ERR: ") + e.what();
        return false;
    }
    catch (...)
    {
        statusText = "ERR: Failed to load NAM file";
        return false;
    }

    {
        std::lock_guard<std::mutex> lock (modelMutex);
        activeModel = std::move (loaded);
        modelMakeupLin = makeup;
    }

    activeNamPath = file.getFullPathName();
    activeNamName = file.getFileNameWithoutExtension();
    statusText = "Loaded: " + activeNamName;
    return true;
}

void NAMPlayerAudioProcessor::clearNam()
{
    std::lock_guard<std::mutex> lock (modelMutex);
    activeModel.reset();
    modelMakeupLin = 1.0f;
    activeNamPath.clear();
    activeNamName = "None (Double-click a NAM)";
    statusText = "Bypass (no NAM loaded)";
}

void NAMPlayerAudioProcessor::loadIrFile (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irConv.loadImpulseResponse (file,
                                juce::dsp::Convolution::Stereo::no,
                                juce::dsp::Convolution::Trim::yes,
                                0,
                                juce::dsp::Convolution::Normalise::yes);
    irPath = file.getFullPathName();
    irName = file.getFileName();
    irLoaded.store (true);
}

void NAMPlayerAudioProcessor::clearIr()
{
    irLoaded.store (false);
    irPath.clear();
    irName = "Off (Amp+Cab Mode)";
}

void NAMPlayerAudioProcessor::saveCurrentToSlot (ABState& slot)
{
    slot.namPath = activeNamPath;
    auto state = apvts.copyState();
    slot.paramsXml = state.createXml();
}

void NAMPlayerAudioProcessor::restoreFromSlot (const ABState& slot)
{
    if (slot.paramsXml != nullptr)
        apvts.replaceState (juce::ValueTree::fromXml (*slot.paramsXml));

    if (slot.namPath.isNotEmpty() && juce::File (slot.namPath).existsAsFile())
        loadNamFile (juce::File (slot.namPath));
    else if (slot.namPath.isEmpty())
        clearNam();
}

void NAMPlayerAudioProcessor::switchAB (bool toB)
{
    if (toB == slotBActive)
        return;

    saveCurrentToSlot (slotBActive ? slotB : slotA);
    slotBActive = toB;
    restoreFromSlot (slotBActive ? slotB : slotA);
}

void NAMPlayerAudioProcessor::copyActiveToOtherAB()
{
    saveCurrentToSlot (slotBActive ? slotA : slotB);
    statusText = slotBActive ? "Copied Slot B -> A" : "Copied Slot A -> B";
}

void NAMPlayerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSR = std::max (44100.0, sampleRate);
    currentBlockSize = std::max (64, samplesPerBlock);

    scratchIn.assign  (static_cast<size_t> (currentBlockSize), static_cast<NAM_SAMPLE> (0));
    scratchOut.assign (static_cast<size_t> (currentBlockSize), static_cast<NAM_SAMPLE> (0));

    {
        std::lock_guard<std::mutex> lock (modelMutex);
        if (activeModel != nullptr)
        {
            activeModel->Reset (currentSR, currentBlockSize);
            activeModel->prewarm();
        }
    }

    juce::dsp::ProcessSpec monoSpec;
    monoSpec.sampleRate = currentSR;
    monoSpec.maximumBlockSize = static_cast<juce::uint32> (currentBlockSize);
    monoSpec.numChannels = 1;
    irConv.prepare (monoSpec);

    bassFilt.reset(); midFilt.reset(); trebFilt.reset();
    hpfL.reset(); hpfR.reset(); lpfL.reset(); lpfR.reset();
    dblTilt.reset();
    dblTilt.setHighShelf (2600.0, 0.707, 1.5, currentSR);

    dblBuf.assign (std::max (512, static_cast<int> (0.060 * currentSR)), 0.0f);
    dblPos = 0;

    dcR = static_cast<float> (std::exp (-2.0 * juce::MathConstants<double>::pi * 12.0 / currentSR));
    dcX1L = dcY1L = dcX1R = dcY1R = 0.0f;
    ngEnv = 0.0f; ngGain = 1.0f; ngHoldCnt = 0; ngIsOpen = true;
}

void NAMPlayerAudioProcessor::releaseResources()
{
    irConv.reset();
}

void NAMPlayerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numInCh = getTotalNumInputChannels();
    const int numOutCh = getTotalNumOutputChannels();
    if (numSamples <= 0 || numOutCh <= 0) return;

    const float inLin     = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("input")->load());
    const float ngKnob    = apvts.getRawParameterValue ("ng")->load();
    const bool  autoNorm  = apvts.getRawParameterValue ("autoNorm")->load() > 0.5f;

    const bool  eqOn      = apvts.getRawParameterValue ("eqOn")->load() > 0.5f;
    const float bassDb    = apvts.getRawParameterValue ("bass")->load();
    const float midDb     = apvts.getRawParameterValue ("mid")->load();
    const float trebDb    = apvts.getRawParameterValue ("treble")->load();
    const float hpfFreq   = apvts.getRawParameterValue ("hpf")->load();
    const float lpfFreq   = apvts.getRawParameterValue ("lpf")->load();

    const bool  isStereo  = apvts.getRawParameterValue ("stereo")->load() > 0.5f;
    const bool  isDoubler = apvts.getRawParameterValue ("doubler")->load() > 0.5f;
    const float dblMs     = apvts.getRawParameterValue ("dblDelay")->load();

    const float panNorm   = apvts.getRawParameterValue ("pan")->load() * 0.01f;
    const float outLin    = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());

    bassFilt.setLowShelf  (120.0,  0.707, bassDb, currentSR);
    midFilt.setPeak       (750.0,  1.250, midDb,  currentSR);
    trebFilt.setHighShelf (3800.0, 0.707, trebDb, currentSR);

    hpfL.setHighPass (hpfFreq, 0.707, currentSR);
    hpfR.setHighPass (hpfFreq, 0.707, currentSR);
    lpfL.setLowPass  (lpfFreq, 0.707, currentSR);
    lpfR.setLowPass  (lpfFreq, 0.707, currentSR);

    if (static_cast<int> (scratchIn.size()) < numSamples)
    {
        scratchIn.resize  (static_cast<size_t> (numSamples), static_cast<NAM_SAMPLE> (0));
        scratchOut.resize (static_cast<size_t> (numSamples), static_cast<NAM_SAMPLE> (0));
    }

    const float* inL = (numInCh >= 1) ? buffer.getReadPointer (0) : nullptr;
    const float* inR = (numInCh >= 2) ? buffer.getReadPointer (1) : nullptr;

    // ---- Pre-NAM Noise Gate (6 dB dual-threshold hysteresis + 55 ms hold) ----
    float peakIn = 0.0f;
    const bool  ngActive      = (ngKnob > 0.5f);
    const float openThreshDb  = -82.0f + ngKnob * 0.58f;
    const float closeThreshDb = openThreshDb - 6.0f;
    const float openLin       = juce::Decibels::decibelsToGain (openThreshDb);
    const float closeLin      = juce::Decibels::decibelsToGain (closeThreshDb);

    const float envAtt    = std::exp (-1.0f / static_cast<float> (0.0010 * currentSR));
    const float envRel    = std::exp (-1.0f / static_cast<float> (0.0800 * currentSR));
    const float gainAtt   = std::exp (-1.0f / static_cast<float> (0.0015 * currentSR));
    const float gainRel   = std::exp (-1.0f / static_cast<float> (0.1200 * currentSR));
    const int   ngHoldLen = static_cast<int> (0.055 * currentSR);

    for (int n = 0; n < numSamples; ++n)
    {
        const float l = inL ? inL[n] : 0.0f;
        const float r = inR ? inR[n] : 0.0f;
        float x = ((std::abs (l) >= std::abs (r)) ? l : r) * inLin;
        const float absX = std::abs (x);
        if (absX > peakIn) peakIn = absX;

        if (ngActive)
        {
            if (absX > ngEnv) ngEnv = envAtt * ngEnv + (1.0f - envAtt) * absX;
            else              ngEnv = envRel * ngEnv + (1.0f - envRel) * absX;

            if (ngEnv >= openLin)
            {
                ngIsOpen = true;
                ngHoldCnt = ngHoldLen;
            }
            else if (ngIsOpen)
            {
                if (ngEnv >= closeLin)
                    ngHoldCnt = ngHoldLen;
                else if (ngHoldCnt > 0)
                    --ngHoldCnt;
                else
                    ngIsOpen = false;
            }

            const float target = ngIsOpen ? 1.0f : 0.0f;
            if (target > ngGain) ngGain = gainAtt * ngGain + (1.0f - gainAtt) * target;
            else                 ngGain = gainRel * ngGain + (1.0f - gainRel) * target;

            x *= ngGain;
        }
        else
        {
            ngEnv = 0.0f; ngGain = 1.0f; ngHoldCnt = 0; ngIsOpen = true;
        }

        scratchIn[static_cast<size_t> (n)] = static_cast<NAM_SAMPLE> (x);
    }

    meterIn.store (peakIn);
    meterGateOpen.store (ngIsOpen);

    // ---- NAM Processing ----
    bool hasModel = false;
    float makeup = 1.0f;
    {
        std::unique_lock<std::mutex> lock (modelMutex, std::try_to_lock);
        if (lock.owns_lock() && activeModel != nullptr)
        {
            NAM_SAMPLE* inPtrs[1]  = { scratchIn.data() };
            NAM_SAMPLE* outPtrs[1] = { scratchOut.data() };
            activeModel->process (inPtrs, outPtrs, numSamples);
            makeup = autoNorm ? modelMakeupLin : 1.0f;
            hasModel = true;
        }
    }

    // ---- Optional Single External IR (only if user loaded a DI head IR) ----
    juce::AudioBuffer<float> work (1, numSamples);
    float* wm = work.getWritePointer (0);

    for (int n = 0; n < numSamples; ++n)
    {
        float y = hasModel
                ? static_cast<float> (scratchOut[static_cast<size_t> (n)]) * makeup
                : static_cast<float> (scratchIn[static_cast<size_t> (n)]);

        if (eqOn)
        {
            y = bassFilt.process (y);
            y = midFilt.process (y);
            y = trebFilt.process (y);
        }
        wm[n] = y;
    }

    if (irLoaded.load())
    {
        juce::dsp::AudioBlock<float> blk (&wm, 1, static_cast<size_t> (numSamples));
        juce::dsp::ProcessContextReplacing<float> ctx (blk);
        irConv.process (ctx);
    }

    // ---- Stereo Doubler + HPF/LPF + DC Blocker + Pan + Output ----
    float* outL = buffer.getWritePointer (0);
    float* outR = (numOutCh >= 2) ? buffer.getWritePointer (1) : nullptr;
    float peakL = 0.0f, peakR = 0.0f;

    const double dblLfoInc = (2.0 * juce::MathConstants<double>::pi * 0.42) / currentSR;
    const float  dblBaseSamps = (dblMs * 0.001f) * static_cast<float> (currentSR);
    const size_t dblLen = dblBuf.size();

    const float panAngle = (panNorm + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
    const float panGainL = std::cos (panAngle) * 1.41421356f;
    const float panGainR = std::sin (panAngle) * 1.41421356f;

    for (int n = 0; n < numSamples; ++n)
    {
        smOut += 0.004f * (outLin - smOut);
        const float y = wm[n];

        dblBuf[dblPos] = y;
        dblLfoPhase += dblLfoInc;
        if (dblLfoPhase >= 2.0 * juce::MathConstants<double>::pi)
            dblLfoPhase -= 2.0 * juce::MathConstants<double>::pi;

        float sL = y;
        float sR = y;
        if (isStereo && isDoubler && dblLen > 32)
        {
            const float modS = static_cast<float> (std::sin (dblLfoPhase)) * (0.0005f * static_cast<float> (currentSR));
            const float rd = juce::jlimit (16.0f, static_cast<float> (dblLen - 4), dblBaseSamps + modS);
            float rp = static_cast<float> (dblPos) - rd;
            if (rp < 0.0f) rp += static_cast<float> (dblLen);
            const size_t ri = static_cast<size_t> (rp);
            const float rf = rp - static_cast<float> (ri);
            const size_t ri2 = (ri + 1 >= dblLen) ? 0 : (ri + 1);
            sR = dblTilt.process (dblBuf[ri] * (1.0f - rf) + dblBuf[ri2] * rf);
        }
        if (++dblPos >= dblLen) dblPos = 0;

        if (hpfFreq > 41.0f) { sL = hpfL.process (sL); sR = hpfR.process (sR); }
        if (lpfFreq < 13950.0f) { sL = lpfL.process (sL); sR = lpfR.process (sR); }

        const float dL = sL - dcX1L + dcR * dcY1L; dcX1L = sL; dcY1L = dL;
        const float dR = sR - dcX1R + dcR * dcY1R; dcX1R = sR; dcY1R = dR;

        sL = juce::jlimit (-2.0f, 2.0f, dL * smOut * panGainL);
        sR = juce::jlimit (-2.0f, 2.0f, dR * smOut * panGainR);

        outL[n] = sL;
        if (outR) outR[n] = sR;

        if (std::abs (sL) > peakL) peakL = std::abs (sL);
        if (std::abs (sR) > peakR) peakR = std::abs (sR);
    }

    meterOutL.store (peakL);
    meterOutR.store (peakR);
}

void NAMPlayerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    xml->setAttribute ("activeNamPath", activeNamPath);
    xml->setAttribute ("irPath", irPath);
    xml->setAttribute ("slotBActive", slotBActive);
    copyXmlToBinary (*xml, destData);
}

void NAMPlayerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
    {
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
        slotBActive = xmlState->getBoolAttribute ("slotBActive", false);

        const juce::String p = xmlState->getStringAttribute ("activeNamPath");
        if (p.isNotEmpty() && juce::File (p).existsAsFile())
            loadNamFile (juce::File (p));

        const juce::String irp = xmlState->getStringAttribute ("irPath");
        if (irp.isNotEmpty() && juce::File (irp).existsAsFile())
            loadIrFile (juce::File (irp));
    }
}

juce::AudioProcessorEditor* NAMPlayerAudioProcessor::createEditor()
{
    return new NAMPlayerAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NAMPlayerAudioProcessor();
}
