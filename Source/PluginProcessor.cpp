#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::String partPrefix(int part)
    {
        return (part == 0) ? "p1_" : "p2_";
    }
}

SharkVisciousProcessor::SharkVisciousProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "SHARK_VISCIOUS_EA1_STATE", createParameterLayout())
{
    // Motif de démonstration initial sur Part 1 et Part 2
    const int bassNotes[8] = { 36, 36, 48, 36, 41, 36, 43, 39 };
    for (int s = 0; s < 16; ++s)
    {
        patterns[0][s].active = (s % 2 == 0) || (s == 11) || (s == 14);
        patterns[0][s].note = bassNotes[(s / 2) % 8];
        patterns[0][s].slide = (s == 2 || s == 10);

        patterns[1][s].active = (s == 0 || s == 4 || s == 8 || s == 12 || s == 15);
        patterns[1][s].note = (s == 15) ? 67 : 60;
        patterns[1][s].slide = false;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout SharkVisciousProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "master_vol", 1 }, "Master Volume",
        juce::NormalisableRange<float>(0.0f, 1.0f), 0.85f));

    for (int p = 0; p < 2; ++p)
    {
        const juce::String pre = partPrefix(p);
        const juce::String labelPrefix = (p == 0) ? "P1 " : "P2 ";

        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { pre + "osc1_wave", 1 }, labelPrefix + "OSC1 Wave",
            juce::StringArray { "Saw", "Square", "Triangle", "Audio In" }, 0));

        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { pre + "osc2_wave", 1 }, labelPrefix + "OSC2 Wave",
            juce::StringArray { "Saw", "Square", "Triangle" }, 0));

        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { pre + "osc_mod", 1 }, labelPrefix + "OSC Mod",
            juce::StringArray { "Off", "Ring", "Sync", "Cross" }, 0));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pre + "portamento", 1 }, labelPrefix + "Portamento",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.05f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pre + "osc_balance", 1 }, labelPrefix + "OSC Balance",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.5f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pre + "osc2_pitch", 1 }, labelPrefix + "OSC2 Pitch Ofs",
            juce::NormalisableRange<float>(-24.0f, 24.0f, 1.0f), 0.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pre + "cutoff", 1 }, labelPrefix + "Cutoff",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.72f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pre + "resonance", 1 }, labelPrefix + "Resonance",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.25f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pre + "eg_int", 1 }, labelPrefix + "EG Int",
            juce::NormalisableRange<float>(-1.0f, 1.0f), 0.40f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pre + "decay", 1 }, labelPrefix + "Decay",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.35f));

        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { pre + "distortion", 1 }, labelPrefix + "Distortion", false));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { pre + "level", 1 }, labelPrefix + "Level",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.80f));

        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { pre + "motion_seq", 1 }, labelPrefix + "Motion Seq", false));

        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { pre + "motion_smooth", 1 }, labelPrefix + "Motion Smooth", true));
    }

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "fx_type", 1 }, "Effect Type",
        juce::StringArray { "Tempo Delay", "Chorus / Flanger" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "fx_depth", 1 }, "Effect Depth",
        juce::NormalisableRange<float>(0.0f, 1.0f), 0.25f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "fx_time", 1 }, "Effect Time",
        juce::NormalisableRange<float>(0.0f, 1.0f), 0.35f));

    return { params.begin(), params.end() };
}

PartParameters SharkVisciousProcessor::readPartParameters(int partIndex) const
{
    const juce::String pre = partPrefix(partIndex);
    PartParameters out;

    out.osc1Wave = static_cast<int>(apvts.getRawParameterValue(pre + "osc1_wave")->load());
    out.osc2Wave = static_cast<int>(apvts.getRawParameterValue(pre + "osc2_wave")->load());
    out.oscMod = static_cast<int>(apvts.getRawParameterValue(pre + "osc_mod")->load());
    out.portamento = apvts.getRawParameterValue(pre + "portamento")->load();
    out.oscBalance = apvts.getRawParameterValue(pre + "osc_balance")->load();
    out.osc2Pitch = apvts.getRawParameterValue(pre + "osc2_pitch")->load();
    out.cutoff = apvts.getRawParameterValue(pre + "cutoff")->load();
    out.resonance = apvts.getRawParameterValue(pre + "resonance")->load();
    out.egInt = apvts.getRawParameterValue(pre + "eg_int")->load();
    out.decay = apvts.getRawParameterValue(pre + "decay")->load();
    out.distortion = apvts.getRawParameterValue(pre + "distortion")->load() >= 0.5f;
    out.level = apvts.getRawParameterValue(pre + "level")->load();
    out.motionSeq = apvts.getRawParameterValue(pre + "motion_seq")->load() >= 0.5f;
    out.motionSmooth = apvts.getRawParameterValue(pre + "motion_smooth")->load() >= 0.5f;

    return out;
}

void SharkVisciousProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = std::max(8000.0, sampleRate);
    stepPhase = 0.0;
    lastTriggeredStep = -1;
    for (int p = 0; p < 2; ++p)
    {
        voices[p].prepare(currentSampleRate);
        activeNoteOnSent[p] = false;
        lastSentNote[p] = -1;
        midiNoteHeldCount[p] = 0;
    }
    effectUnit.prepare(currentSampleRate);
}

void SharkVisciousProcessor::releaseResources()
{
}

bool SharkVisciousProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    const auto inSet = layouts.getMainInputChannelSet();
    return inSet == juce::AudioChannelSet::stereo() || inSet == juce::AudioChannelSet::mono() || inSet.isDisabled();
}

void SharkVisciousProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numOutChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numOutChannels <= 0)
        return;

    // Récupération tempo et transport de l'hôte (Ableton Live)
    double bpm = static_cast<double>(internalBpm.load());
    bool hostPlaying = false;
    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            if (pos->getBpm().hasValue() && *pos->getBpm() > 20.0)
            {
                bpm = *pos->getBpm();
                internalBpm.store(static_cast<float>(bpm));
            }
            hostPlaying = pos->getIsPlaying();
        }
    }

    const bool running = hostPlaying || seqPlaying.load();

    // Traitement des messages MIDI entrants (Ch 1 -> Part 1, Ch 2 -> Part 2, autres -> activePart)
    MidiBuffer filteredMidi;
    for (const auto metadata : midiMessages)
    {
        const auto msg = metadata.getMessage();
        const int ch = msg.getChannel();
        int targetPart = activePart.load();
        if (ch == 1) targetPart = 0;
        else if (ch == 2) targetPart = 1;

        if (msg.isNoteOn() && msg.getVelocity() > 0)
        {
            voices[targetPart].noteOn(msg.getNoteNumber(), msg.getFloatVelocity(), true);
            midiNoteHeldCount[targetPart]++;
        }
        else if (msg.isNoteOff() || (msg.isNoteOn() && msg.getVelocity() == 0))
        {
            midiNoteHeldCount[targetPart] = std::max(0, midiNoteHeldCount[targetPart] - 1);
            if (midiNoteHeldCount[targetPart] == 0)
                voices[targetPart].noteOff();
        }
        filteredMidi.addEvent(msg, metadata.samplePosition);
    }

    const PartParameters p0 = readPartParameters(0);
    const PartParameters p1 = readPartParameters(1);
    const float masterVol = apvts.getRawParameterValue("master_vol")->load();
    const int fxType = static_cast<int>(apvts.getRawParameterValue("fx_type")->load());
    const float fxDepth = apvts.getRawParameterValue("fx_depth")->load();
    const float fxTime = apvts.getRawParameterValue("fx_time")->load();
    const bool thruEnabled = audioInThru.load();

    const int len = juce::jlimit(1, 16, patternLength.load());
    const int sc = scaleMode.load();
    const float swing = swingAmount.load();

    // Pas par temps fort (0 = 16e -> 0.25 beat, 1 = croche -> 0.5 beat, 2 = triolet -> 1/3 beat)
    const double beatsPerStep = (sc == 1) ? 0.5 : ((sc == 2) ? (1.0 / 3.0) : 0.25);
    const double stepsPerSecond = (bpm / 60.0) / beatsPerStep;
    const double stepIncrement = stepsPerSecond / currentSampleRate;

    const int totalInputChannels = getTotalNumInputChannels();
    float* leftOut = buffer.getWritePointer(0);
    float* rightOut = (numOutChannels > 1) ? buffer.getWritePointer(1) : nullptr;
    const float* leftIn = (totalInputChannels > 0) ? buffer.getReadPointer(0) : nullptr;
    const float* rightIn = (totalInputChannels > 1) ? buffer.getReadPointer(1) : leftIn;

    for (int i = 0; i < numSamples; ++i)
    {
        if (running)
        {
            stepPhase += stepIncrement;
            int stepIdx = static_cast<int>(std::floor(stepPhase)) % len;
            if (stepIdx < 0) stepIdx += len;

            // Application légère du swing sur les pas impairs
            const double swingOffset = (stepIdx % 2 == 1) ? (swing * 0.25) : 0.0;
            const double fracInStep = stepPhase - std::floor(stepPhase);

            if (stepIdx != lastTriggeredStep && fracInStep >= swingOffset)
            {
                lastTriggeredStep = stepIdx;
                currentPlayStep.store(stepIdx);

                for (int p = 0; p < 2; ++p)
                {
                    const auto& stepData = patterns[p][stepIdx];
                    if (stepData.active && midiNoteHeldCount[p] == 0)
                    {
                        const bool triggerEnv = !stepData.slide;
                        voices[p].noteOn(stepData.note, 0.85f, triggerEnv);
                        activeNoteOnSent[p] = true;
                        lastSentNote[p] = stepData.note;
                    }
                    else if (activeNoteOnSent[p] && midiNoteHeldCount[p] == 0)
                    {
                        voices[p].noteOff();
                        activeNoteOnSent[p] = false;
                    }
                }
            }
        }
        else if (currentPlayStep.load() != -1)
        {
            currentPlayStep.store(-1);
            lastTriggeredStep = -1;
            for (int p = 0; p < 2; ++p)
            {
                if (activeNoteOnSent[p])
                {
                    voices[p].noteOff();
                    activeNoteOnSent[p] = false;
                }
            }
        }

        const int activeS = std::max(0, currentPlayStep.load());
        const float m0 = (p0.motionSeq) ? patterns[0][activeS].motionCutoff : -1.0f;
        const float m1 = (p1.motionSeq) ? patterns[1][activeS].motionCutoff : -1.0f;

        const float inL = (leftIn != nullptr) ? leftIn[i] : 0.0f;
        const float inR = (rightIn != nullptr) ? rightIn[i] : inL;
        const float monoIn = 0.5f * (inL + inR);

        const float v0 = voices[0].renderSample(p0, monoIn, m0);
        const float v1 = voices[1].renderSample(p1, monoIn, m1);

        float outL = v0 + v1;
        float outR = v0 + v1;

        if (thruEnabled)
        {
            outL += inL;
            outR += inR;
        }

        effectUnit.processStereo(outL, outR, fxType, fxDepth, fxTime, bpm);

        outL *= masterVol;
        outR *= masterVol;

        leftOut[i] = outL;
        if (rightOut != nullptr)
            rightOut[i] = outR;
    }

    midiMessages.swapWith(filteredMidi);
}

void SharkVisciousProcessor::clearCurrentPart()
{
    const int p = activePart.load();
    for (auto& s : patterns[p])
    {
        s.active = false;
        s.slide = false;
        s.motionCutoff = -1.0f;
    }
}

void SharkVisciousProcessor::clearCurrentMotion()
{
    const int p = activePart.load();
    for (auto& s : patterns[p])
        s.motionCutoff = -1.0f;
}

void SharkVisciousProcessor::copyPart1ToPart2()
{
    patterns[1] = patterns[0];
}

void SharkVisciousProcessor::toggleStep(int part, int step)
{
    if (part >= 0 && part < 2 && step >= 0 && step < 16)
        patterns[part][step].active = !patterns[part][step].active;
}

void SharkVisciousProcessor::setStepNote(int part, int step, int midiNote)
{
    if (part >= 0 && part < 2 && step >= 0 && step < 16)
        patterns[part][step].note = juce::jlimit(12, 108, midiNote);
}

void SharkVisciousProcessor::setStepSlide(int part, int step, bool slide)
{
    if (part >= 0 && part < 2 && step >= 0 && step < 16)
        patterns[part][step].slide = slide;
}

void SharkVisciousProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    juce::ValueTree seqTree("SEQUENCER_DATA");
    seqTree.setProperty("patternLength", patternLength.load(), nullptr);
    seqTree.setProperty("scaleMode", scaleMode.load(), nullptr);
    seqTree.setProperty("swingAmount", swingAmount.load(), nullptr);
    seqTree.setProperty("internalBpm", internalBpm.load(), nullptr);
    seqTree.setProperty("audioInThru", audioInThru.load(), nullptr);

    for (int p = 0; p < 2; ++p)
    {
        for (int s = 0; s < 16; ++s)
        {
            juce::ValueTree stepNode("STEP");
            stepNode.setProperty("part", p, nullptr);
            stepNode.setProperty("idx", s, nullptr);
            stepNode.setProperty("active", patterns[p][s].active, nullptr);
            stepNode.setProperty("note", patterns[p][s].note, nullptr);
            stepNode.setProperty("slide", patterns[p][s].slide, nullptr);
            stepNode.setProperty("motion", patterns[p][s].motionCutoff, nullptr);
            seqTree.appendChild(stepNode, nullptr);
        }
    }

    state.appendChild(seqTree, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void SharkVisciousProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml(*xml);
        if (tree.isValid())
        {
            apvts.replaceState(tree);
            auto seqTree = tree.getChildWithName("SEQUENCER_DATA");
            if (seqTree.isValid())
            {
                patternLength.store(seqTree.getProperty("patternLength", 16));
                scaleMode.store(seqTree.getProperty("scaleMode", 0));
                swingAmount.store(seqTree.getProperty("swingAmount", 0.0f));
                internalBpm.store(seqTree.getProperty("internalBpm", 125.0f));
                audioInThru.store(seqTree.getProperty("audioInThru", false));

                for (int i = 0; i < seqTree.getNumChildren(); ++i)
                {
                    auto node = seqTree.getChild(i);
                    if (node.hasType("STEP"))
                    {
                        const int p = node.getProperty("part", 0);
                        const int s = node.getProperty("idx", 0);
                        if (p >= 0 && p < 2 && s >= 0 && s < 16)
                        {
                            patterns[p][s].active = static_cast<bool>(static_cast<int>(node.getProperty("active", 0)));
                            patterns[p][s].note = node.getProperty("note", 48);
                            patterns[p][s].slide = static_cast<bool>(static_cast<int>(node.getProperty("slide", 0)));
                            patterns[p][s].motionCutoff = node.getProperty("motion", -1.0f);
                        }
                    }
                }
            }
        }
    }
}

juce::AudioProcessorEditor* SharkVisciousProcessor::createEditor()
{
    return new SharkVisciousEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SharkVisciousProcessor();
}