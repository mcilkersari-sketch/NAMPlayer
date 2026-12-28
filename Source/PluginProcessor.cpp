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

    p.push_back (std::make_unique<juce::AudioParameterFloat> ("input",    "Input (dB)",     juce::NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("ng",       "Noise Gate",     juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterBool>  ("autoNorm", "Auto-Norm",      true));

    p.push_back (std::make_unique<juce::AudioParameterBool>  ("eqOn",     "EQ On",          true));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("bass",     "Bass (dB)",      juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("mid",      "Mid (dB)",       juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("treble",   "Treble (dB)",    juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("hpf",      "HPF (Hz)",       juce::NormalisableRange<float> (40.0f, 180.0f, 1.0f), 40.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("lpf",      "LPF (Hz)",       juce::NormalisableRange<float> (4500.0f, 14000.0f, 50.0f), 14000.0f));

    p.push_back (std::make_unique<juce::AudioParameterChoice>("stereo",   "Output Mode",    juce::StringArray { "Mono", "Stereo" }, 1));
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
    activeNamName = "None";
    statusText = "Bypass";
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
    irName = "Off (Amp+Cab)";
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
    statusText = slotBActive ? "Copied B -> A" : "Copied A -> B";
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

    // Complementary stereo tilt EQ for huge, unmistakable Doubler width
    dblTiltL.reset();
    dblTiltR.reset();
    dblTiltL.setHighShelf (2400.0, 0.707, -1.6, currentSR);
    dblTiltR.setHighShelf (2400.0, 0.707,  1.8, currentSR);

    dblBuf.assign (std::max (512, static_cast<int> (0.060 * currentSR)), 0.0f);
    dblPos = 0;

    dcR = static_cast<float> (std::exp (-2.0 * juce::MathConstants<double>::pi * 12.0 / currentSR));
    dcX1L = dcY1L = dcX1R = dcY1R = 0.0f;

    ngRmsSq = 0.0f; ngGain = 1.0f; ngHoldCnt = 0; ngIsOpen = true;
    smIn = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("input")->load());
    smOut = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());
    smBass = apvts.getRawParameterValue ("bass")->load();
    smMid  = apvts.getRawParameterValue ("mid")->load();
    smTreb = apvts.getRawParameterValue ("treble")->load();
    smHpf  = apvts.getRawParameterValue ("hpf")->load();
    smLpf  = apvts.getRawParameterValue ("lpf")->load();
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

    const float tgtInLin  = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("input")->load());
    const float ngKnob    = apvts.getRawParameterValue ("ng")->load();
    const bool  autoNorm  = apvts.getRawParameterValue ("autoNorm")->load() > 0.5f;

    const bool  eqOn      = apvts.getRawParameterValue ("eqOn")->load() > 0.5f;
    const float tgtBass   = apvts.getRawParameterValue ("bass")->load();
    const float tgtMid    = apvts.getRawParameterValue ("mid")->load();
    const float tgtTreb   = apvts.getRawParameterValue ("treble")->load();
    const float tgtHpf    = apvts.getRawParameterValue ("hpf")->load();
    const float tgtLpf    = apvts.getRawParameterValue ("lpf")->load();

    const bool  isStereo  = apvts.getRawParameterValue ("stereo")->load() > 0.5f;
    const bool  isDoubler = apvts.getRawParameterValue ("doubler")->load() > 0.5f;
    const float dblMs     = apvts.getRawParameterValue ("dblDelay")->load();

    const float panNorm   = apvts.getRawParameterValue ("pan")->load() * 0.01f;
    const float tgtOutLin = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());

    // Smooth EQ parameters per block to avoid zipper noise while staying super responsive
    smBass += 0.35f * (tgtBass - smBass);
    smMid  += 0.35f * (tgtMid  - smMid);
    smTreb += 0.35f * (tgtTreb - smTreb);
    smHpf  += 0.35f * (tgtHpf  - smHpf);
    smLpf  += 0.35f * (tgtLpf  - smLpf);

    // Musical, high-responsiveness guitar Tone Stack
    bassFilt.setLowShelf  (105.0,  0.707, smBass, currentSR);
    midFilt.setPeak       (800.0,  0.900, smMid,  currentSR);
    trebFilt.setHighShelf (3200.0, 0.707, smTreb, currentSR);

    hpfL.setHighPass (smHpf, 0.707, currentSR);
    hpfR.setHighPass (smHpf, 0.707, currentSR);
    lpfL.setLowPass  (smLpf, 0.707, currentSR);
    lpfR.setLowPass  (smLpf, 0.707, currentSR);

    if (static_cast<int> (scratchIn.size()) < numSamples)
    {
        scratchIn.resize  (static_cast<size_t> (numSamples), static_cast<NAM_SAMPLE> (0));
        scratchOut.resize (static_cast<size_t> (numSamples), static_cast<NAM_SAMPLE> (0));
    }

    const float* inL = (numInCh >= 1) ? buffer.getReadPointer (0) : nullptr;
    const float* inR = (numInCh >= 2) ? buffer.getReadPointer (1) : nullptr;

    // ---- Ultra-Smooth Studio RMS Noise Gate (Soft-Floor + 8 dB Hysteresis + 90 ms Hold) ----
    // 0 = completely OFF; 1..100 maps smoothly from -96 dB to -28 dB so 14 is gentle (-86.5 dB)!
    float peakIn = 0.0f;
    const bool  ngActive      = (ngKnob > 0.5f);
    const float openThreshDb  = -96.0f + ngKnob * 0.68f;        // 14 -> -86.5 dB, 50 -> -62 dB, 100 -> -28 dB
    const float closeThreshDb = openThreshDb - 8.0f;            // 8 dB hysteresis eliminates chattering
    const float openSq        = juce::Decibels::decibelsToGain (openThreshDb);
    const float closeSq       = juce::Decibels::decibelsToGain (closeThreshDb);
    const float openPow       = openSq * openSq;
    const float closePow      = closeSq * closeSq;
    const float gateFloorLin  = 0.004f;                         // -48 dB soft floor (no abrupt digital click/cut)

    const float rmsAtt    = std::exp (-1.0f / static_cast<float> (0.0040 * currentSR)); // 4 ms RMS attack
    const float rmsRel    = std::exp (-1.0f / static_cast<float> (0.0450 * currentSR)); // 45 ms RMS release
    const float gainAtt   = std::exp (-1.0f / static_cast<float> (0.0020 * currentSR)); // 2 ms open
    const float gainRel   = std::exp (-1.0f / static_cast<float> (0.2200 * currentSR)); // 220 ms natural decay
    const int   ngHoldLen = static_cast<int> (0.090 * currentSR);                       // 90 ms hold

    for (int n = 0; n < numSamples; ++n)
    {
        smIn += 0.01f * (tgtInLin - smIn);

        const float l = inL ? inL[n] : 0.0f;
        const float r = inR ? inR[n] : 0.0f;
        float x = ((std::abs (l) >= std::abs (r)) ? l : r) * smIn;
        const float absX = std::abs (x);
        if (absX > peakIn) peakIn = absX;

        if (ngActive)
        {
            const float x2 = x * x;
            if (x2 > ngRmsSq) ngRmsSq = rmsAtt * ngRmsSq + (1.0f - rmsAtt) * x2;
            else              ngRmsSq = rmsRel * ngRmsSq + (1.0f - rmsRel) * x2;

            if (ngRmsSq >= openPow)
            {
                ngIsOpen = true;
                ngHoldCnt = ngHoldLen;
            }
            else if (ngIsOpen)
            {
                if (ngRmsSq >= closePow)
                    ngHoldCnt = ngHoldLen;
                else if (ngHoldCnt > 0)
                    --ngHoldCnt;
                else
                    ngIsOpen = false;
            }

            const float target = ngIsOpen ? 1.0f : gateFloorLin;
            if (target > ngGain) ngGain = gainAtt * ngGain + (1.0f - gainAtt) * target;
            else                 ngGain = gainRel * ngGain + (1.0f - gainRel) * target;

            x *= ngGain;
        }
        else
        {
            ngRmsSq = 0.0f; ngGain = 1.0f; ngHoldCnt = 0; ngIsOpen = true;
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

    // ---- Tone Stack (Bass / Mid / Treble) ----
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

    // ---- Optional Single External IR (only if user loaded a DI head IR) ----
    if (irLoaded.load())
    {
        juce::dsp::AudioBlock<float> blk (&wm, 1, static_cast<size_t> (numSamples));
        juce::dsp::ProcessContextReplacing<float> ctx (blk);
        irConv.process (ctx);
    }

    // ---- Stereo Doubler (ALWAYS active when Doubler is checked!) + HPF/LPF + Pan + Output ----
    float* outL = buffer.getWritePointer (0);
    float* outR = (numOutCh >= 2) ? buffer.getWritePointer (1) : nullptr;
    float peakL = 0.0f, peakR = 0.0f;

    const double dblLfoInc    = (2.0 * juce::MathConstants<double>::pi * 0.45) / currentSR;
    const float  dblBaseSamps = (dblMs * 0.001f) * static_cast<float> (currentSR);
    const size_t dblLen       = dblBuf.size();

    const float panAngle = (panNorm + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
    const float panGainL = std::cos (panAngle) * 1.41421356f;
    const float panGainR = std::sin (panAngle) * 1.41421356f;

    const bool doHpf = (smHpf > 41.0f);
    const bool doLpf = (smLpf < 13950.0f);

    for (int n = 0; n < numSamples; ++n)
    {
        smOut += 0.008f * (tgtOutLin - smOut);
        const float y = wm[n];

        dblBuf[dblPos] = y;
        dblLfoPhase += dblLfoInc;
        if (dblLfoPhase >= 2.0 * juce::MathConstants<double>::pi)
            dblLfoPhase -= 2.0 * juce::MathConstants<double>::pi;

        float sL = y;
        float sR = y;

        // Doubler always creates real L/R width (even if user forgot to switch MONO -> STEREO)
        if (isDoubler && dblLen > 32)
        {
            const float modS = static_cast<float> (std::sin (dblLfoPhase)) * (0.00065f * static_cast<float> (currentSR));
            const float rd = juce::jlimit (16.0f, static_cast<float> (dblLen - 4), dblBaseSamps + modS);
            float rp = static_cast<float> (dblPos) - rd;
            if (rp < 0.0f) rp += static_cast<float> (dblLen);
            const size_t ri = static_cast<size_t> (rp);
            const float rf = rp - static_cast<float> (ri);
            const size_t ri2 = (ri + 1 >= dblLen) ? 0 : (ri + 1);

            sL = dblTiltL.process (y);
            sR = dblTiltR.process (dblBuf[ri] * (1.0f - rf) + dblBuf[ri2] * rf);
        }
        if (++dblPos >= dblLen) dblPos = 0;

        if (doHpf) { sL = hpfL.process (sL); sR = hpfR.process (sR); }
        if (doLpf) { sL = lpfL.process (sL); sR = lpfR.process (sR); }

        const float dL = sL - dcX1L + dcR * dcY1L; dcX1L = sL; dcY1L = dL;
        const float dR = sR - dcX1R + dcR * dcY1R; dcX1R = sR; dcY1R = dR;

        if (! isStereo && ! isDoubler)
        {
            // True MONO sum (with pan applied cleanly)
            const float m = 0.5f * (dL + dR) * smOut;
            sL = juce::jlimit (-2.0f, 2.0f, m * panGainL);
            sR = juce::jlimit (-2.0f, 2.0f, m * panGainR);
        }
        else
        {
            sL = juce::jlimit (-2.0f, 2.0f, dL * smOut * panGainL);
            sR = juce::jlimit (-2.0f, 2.0f, dR * smOut * panGainR);
        }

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
