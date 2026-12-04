#include "PluginEditor.h"
#include "VisciousAssets.h"

SharkVisciousEditor::SharkVisciousEditor(SharkVisciousProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    faceplateImage = juce::ImageCache::getFromMemory(
        VisciousAssets::faceplate_jpg,
        VisciousAssets::faceplate_jpgSize);

    const int initW = 1040;
    const int initH = (faceplateImage.isValid() && faceplateImage.getWidth() > 0)
        ? juce::roundToInt(initW * (static_cast<double>(faceplateImage.getHeight()) / faceplateImage.getWidth()))
        : 760;

    setResizable(true, true);
    if (faceplateImage.isValid() && faceplateImage.getHeight() > 0)
        setFixedAspectRatio(static_cast<double>(faceplateImage.getWidth()) / faceplateImage.getHeight());

    setSize(initW, initH);
    buildHotSpots();
    startTimerHz(30);
}

void SharkVisciousEditor::buildHotSpots()
{
    hotSpots.clear();

    // Zones calibrées sur la façade EA-1 mkII (coordonnées normalisées x, y, w, h)
    // Gauche : Master Volume, Audio In Thru, Transport, Part Select, 16 Steps
    hotSpots.push_back({ ControlKind::ParamFloat, { 0.075f, 0.20f, 0.055f, 0.09f }, "master_vol", 0, "MASTER" });
    hotSpots.push_back({ ControlKind::AudioInThru, { 0.078f, 0.305f, 0.048f, 0.055f }, "", 0, "THRU" });

    hotSpots.push_back({ ControlKind::PlayToggle, { 0.095f, 0.61f, 0.075f, 0.085f }, "", 0, "PLAY" });
    hotSpots.push_back({ ControlKind::StopAction, { 0.180f, 0.61f, 0.075f, 0.085f }, "", 0, "STOP" });
    hotSpots.push_back({ ControlKind::TapTempo,   { 0.365f, 0.61f, 0.075f, 0.085f }, "", 0, "TAP" });

    // 16 touches de séquenceur en bas
    const float padStartX = 0.125f;
    const float padWidth = 0.048f;
    const float padStepX = 0.0505f;
    for (int i = 0; i < 16; ++i)
    {
        hotSpots.push_back({
            ControlKind::StepPad,
            { padStartX + i * padStepX, 0.79f, padWidth, 0.095f },
            "",
            i,
            "STEP " + juce::String(i + 1)
        });
    }

    // Droite : Oscillateur, Filtre, Amp, Effet (liés à la partie active)
    hotSpots.push_back({ ControlKind::ParamFloat, { 0.520f, 0.21f, 0.055f, 0.085f }, "portamento", 0, "PORTA" });
    hotSpots.push_back({ ControlKind::ParamFloat, { 0.585f, 0.21f, 0.055f, 0.085f }, "osc_balance", 0, "BAL" });
    hotSpots.push_back({ ControlKind::ParamFloat, { 0.650f, 0.21f, 0.055f, 0.085f }, "osc2_pitch", 0, "PITCH2" });

    hotSpots.push_back({ ControlKind::ParamChoice, { 0.525f, 0.32f, 0.045f, 0.045f }, "osc1_wave", 0, "OSC1" });
    hotSpots.push_back({ ControlKind::ParamChoice, { 0.625f, 0.32f, 0.045f, 0.045f }, "osc2_wave", 0, "OSC2" });
    hotSpots.push_back({ ControlKind::ParamChoice, { 0.625f, 0.40f, 0.045f, 0.045f }, "osc_mod", 0, "MOD" });

    hotSpots.push_back({ ControlKind::PartSelect, { 0.525f, 0.50f, 0.050f, 0.045f }, "", 0, "PART" });
    hotSpots.push_back({ ControlKind::ParamBool,  { 0.630f, 0.50f, 0.050f, 0.045f }, "motion_seq", 0, "MOTION" });

    hotSpots.push_back({ ControlKind::ParamFloat, { 0.765f, 0.21f, 0.055f, 0.085f }, "cutoff", 0, "CUTOFF" });
    hotSpots.push_back({ ControlKind::ParamFloat, { 0.850f, 0.21f, 0.055f, 0.085f }, "resonance", 0, "RESO" });
    hotSpots.push_back({ ControlKind::ParamFloat, { 0.765f, 0.32f, 0.055f, 0.085f }, "eg_int", 0, "EG INT" });
    hotSpots.push_back({ ControlKind::ParamFloat, { 0.850f, 0.32f, 0.055f, 0.085f }, "decay", 0, "DECAY" });

    hotSpots.push_back({ ControlKind::ParamBool,  { 0.765f, 0.45f, 0.055f, 0.045f }, "distortion", 0, "DIST" });
    hotSpots.push_back({ ControlKind::ParamFloat, { 0.850f, 0.44f, 0.055f, 0.085f }, "level", 0, "LEVEL" });

    hotSpots.push_back({ ControlKind::ParamFloat, { 0.765f, 0.57f, 0.055f, 0.085f }, "fx_depth", 0, "DEPTH" });
    hotSpots.push_back({ ControlKind::ParamFloat, { 0.850f, 0.57f, 0.055f, 0.085f }, "fx_time", 0, "TIME" });
    hotSpots.push_back({ ControlKind::ParamChoice, { 0.765f, 0.67f, 0.055f, 0.045f }, "fx_type", 0, "FX TYPE" });
}

juce::String SharkVisciousEditor::formatLedValue(int val) const
{
    const int clamped = juce::jlimit(-99, 999, val);
    return juce::String(clamped);
}

void SharkVisciousEditor::timerCallback()
{
    const int playStep = processor.currentPlayStep.load();
    const int part = processor.activePart.load();
    const int sel = processor.selectedStep.load();

    // Enregistrement Motion Seq si actif pendant la lecture
    if (playStep >= 0 && playStep < 16)
    {
        const juce::String pre = (part == 0) ? "p1_" : "p2_";
        if (processor.apvts.getRawParameterValue(pre + "motion_seq")->load() >= 0.5f)
            processor.patterns[part][playStep].motionCutoff = processor.apvts.getRawParameterValue(pre + "cutoff")->load();
    }

    if (displayHoldTimer > 0)
    {
        --displayHoldTimer;
    }
    else
    {
        ledValue = juce::roundToInt(processor.internalBpm.load());
        statusText = "PART " + juce::String(part + 1)
            + " | STEP " + juce::String(sel + 1)
            + " | NOTE " + juce::MidiMessage::getMidiNoteName(processor.patterns[part][sel].note, true, true, 3)
            + (processor.patterns[part][sel].slide ? " [SLIDE]" : "");
    }

    repaint();
}

void SharkVisciousEditor::resized()
{
    auto bounds = getLocalBounds().toFloat();
    if (faceplateImage.isValid() && faceplateImage.getWidth() > 0 && faceplateImage.getHeight() > 0)
    {
        const float imgRatio = static_cast<float>(faceplateImage.getWidth()) / static_cast<float>(faceplateImage.getHeight());
        float w = bounds.getWidth();
        float h = w / imgRatio;
        if (h > bounds.getHeight())
        {
            h = bounds.getHeight();
            w = h * imgRatio;
        }
        imageBounds = juce::Rectangle<float>(
            bounds.getCentreX() - w * 0.5f,
            bounds.getCentreY() - h * 0.5f,
            w, h);
    }
    else
    {
        imageBounds = bounds;
    }
}

juce::Rectangle<float> SharkVisciousEditor::toScreenRect(juce::Rectangle<float> normRect) const
{
    return juce::Rectangle<float>(
        imageBounds.getX() + normRect.getX() * imageBounds.getWidth(),
        imageBounds.getY() + normRect.getY() * imageBounds.getHeight(),
        normRect.getWidth() * imageBounds.getWidth(),
        normRect.getHeight() * imageBounds.getHeight());
}

const SharkVisciousEditor::HotSpot* SharkVisciousEditor::findHotSpot(juce::Point<float> normPt) const
{
    for (const auto& hs : hotSpots)
    {
        if (hs.normRect.contains(normPt))
            return &hs;
    }
    return nullptr;
}

void SharkVisciousEditor::applyHotSpotClick(const HotSpot& hs, const juce::MouseEvent& e)
{
    const int part = processor.activePart.load();
    const juce::String pre = (part == 0) ? "p1_" : "p2_";
    const juce::String fullId = (hs.paramId.startsWith("fx_") || hs.paramId == "master_vol")
        ? hs.paramId
        : (pre + hs.paramId);

    switch (hs.kind)
    {
        case ControlKind::PlayToggle:
        {
            const bool nextState = !processor.seqPlaying.load();
            processor.seqPlaying.store(nextState);
            ledValue = nextState ? 1 : 0;
            displayHoldTimer = 25;
            statusText = nextState ? "SEQ PLAY" : "SEQ PAUSE";
            break;
        }
        case ControlKind::StopAction:
        {
            processor.seqPlaying.store(false);
            processor.currentPlayStep.store(-1);
            ledValue = 0;
            displayHoldTimer = 25;
            statusText = "SEQ STOP";
            break;
        }
        case ControlKind::TapTempo:
        {
            const auto now = juce::Time::currentTimeMillis();
            if (lastTapTimeMs > 0 && (now - lastTapTimeMs) > 150 && (now - lastTapTimeMs) < 2500)
            {
                const float bpm = juce::jlimit(40.0f, 240.0f, 60000.0f / static_cast<float>(now - lastTapTimeMs));
                processor.internalBpm.store(bpm);
                ledValue = juce::roundToInt(bpm);
                displayHoldTimer = 45;
                statusText = "BPM " + juce::String(ledValue);
            }
            lastTapTimeMs = now;
            break;
        }
        case ControlKind::PartSelect:
        {
            const int nextPart = (part == 0) ? 1 : 0;
            processor.activePart.store(nextPart);
            ledValue = nextPart + 1;
            displayHoldTimer = 30;
            statusText = "ACTIVE PART " + juce::String(nextPart + 1);
            break;
        }
        case ControlKind::AudioInThru:
        {
            const bool nextThru = !processor.audioInThru.load();
            processor.audioInThru.store(nextThru);
            ledValue = nextThru ? 1 : 0;
            displayHoldTimer = 30;
            statusText = nextThru ? "AUDIO IN THRU ON" : "AUDIO IN THRU OFF";
            break;
        }
        case ControlKind::StepPad:
        {
            processor.selectedStep.store(hs.index);
            if (e.mods.isRightButtonDown())
            {
                const bool nextSlide = !processor.patterns[part][hs.index].slide;
                processor.setStepSlide(part, hs.index, nextSlide);
                ledValue = nextSlide ? 1 : 0;
                statusText = "STEP " + juce::String(hs.index + 1) + (nextSlide ? " SLIDE ON" : " SLIDE OFF");
            }
            else
            {
                processor.toggleStep(part, hs.index);
                const bool active = processor.patterns[part][hs.index].active;
                ledValue = processor.patterns[part][hs.index].note;
                statusText = "STEP " + juce::String(hs.index + 1) + (active ? " ON" : " OFF")
                    + " (" + juce::MidiMessage::getMidiNoteName(processor.patterns[part][hs.index].note, true, true, 3) + ")";
            }
            displayHoldTimer = 35;
            break;
        }
        case ControlKind::ParamChoice:
        {
            if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(processor.apvts.getParameter(fullId)))
            {
                const int nextIdx = (p->getIndex() + 1) % p->choices.size();
                *p = nextIdx;
                ledValue = nextIdx + 1;
                displayHoldTimer = 35;
                statusText = hs.displayLabel + ": " + p->choices[nextIdx];
            }
            break;
        }
        case ControlKind::ParamBool:
        {
            if (auto* p = dynamic_cast<juce::AudioParameterBool*>(processor.apvts.getParameter(fullId)))
            {
                const bool nextVal = !(*p);
                *p = nextVal;
                ledValue = nextVal ? 1 : 0;
                displayHoldTimer = 35;
                statusText = hs.displayLabel + ": " + (nextVal ? "ON" : "OFF");
            }
            break;
        }
        case ControlKind::ParamFloat:
        {
            if (auto* p = processor.apvts.getParameter(fullId))
            {
                const int scaled = juce::roundToInt(p->getValue() * 127.0f);
                ledValue = scaled;
                displayHoldTimer = 35;
                statusText = hs.displayLabel + ": " + juce::String(scaled);
            }
            break;
        }
        default:
            break;
    }
}

void SharkVisciousEditor::applyHotSpotDrag(const HotSpot& hs, float deltaY)
{
    const int part = processor.activePart.load();
    const juce::String pre = (part == 0) ? "p1_" : "p2_";
    const juce::String fullId = (hs.paramId.startsWith("fx_") || hs.paramId == "master_vol")
        ? hs.paramId
        : (pre + hs.paramId);

    if (hs.kind == ControlKind::ParamFloat)
    {
        if (auto* p = processor.apvts.getParameter(fullId))
        {
            const float nextNorm = juce::jlimit(0.0f, 1.0f, p->getValue() - deltaY * 0.0045f);
            p->setValueNotifyingHost(nextNorm);
            const float actualVal = p->convertFrom0to1(nextNorm);
            ledValue = juce::roundToInt(nextNorm * 127.0f);
            displayHoldTimer = 35;
            statusText = hs.displayLabel + ": " + juce::String(actualVal, 2) + " (" + juce::String(ledValue) + ")";
        }
    }
    else if (hs.kind == ControlKind::StepPad)
    {
        dragAccumY += deltaY;
        const int stepDelta = static_cast<int>(-dragAccumY / 12.0f);
        if (stepDelta != 0)
        {
            dragAccumY += stepDelta * 12.0f;
            const int newNote = processor.patterns[part][hs.index].note + stepDelta;
            processor.setStepNote(part, hs.index, newNote);
            const int clamped = processor.patterns[part][hs.index].note;
            ledValue = clamped;
            displayHoldTimer = 35;
            statusText = "STEP " + juce::String(hs.index + 1) + " NOTE: "
                + juce::MidiMessage::getMidiNoteName(clamped, true, true, 3) + " (" + juce::String(clamped) + ")";
        }
    }
}

void SharkVisciousEditor::mouseDown(const juce::MouseEvent& e)
{
    if (imageBounds.getWidth() <= 0.0f || imageBounds.getHeight() <= 0.0f)
        return;

    const juce::Point<float> normPt(
        (e.position.x - imageBounds.getX()) / imageBounds.getWidth(),
        (e.position.y - imageBounds.getY()) / imageBounds.getHeight());

    lastMousePos = e.position;
    dragAccumY = 0.0f;

    if (const auto* hs = findHotSpot(normPt))
    {
        activeDragSpot = hs;
        applyHotSpotClick(*hs, e);
        repaint();
    }
}

void SharkVisciousEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (activeDragSpot == nullptr)
        return;

    const float dy = e.position.y - lastMousePos.y;
    lastMousePos = e.position;
    applyHotSpotDrag(*activeDragSpot, dy);
    repaint();
}

void SharkVisciousEditor::mouseUp(const juce::MouseEvent&)
{
    activeDragSpot = nullptr;
    dragAccumY = 0.0f;
}

void SharkVisciousEditor::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (imageBounds.getWidth() <= 0.0f || imageBounds.getHeight() <= 0.0f)
        return;

    const juce::Point<float> normPt(
        (e.position.x - imageBounds.getX()) / imageBounds.getWidth(),
        (e.position.y - imageBounds.getY()) / imageBounds.getHeight());

    if (const auto* hs = findHotSpot(normPt))
    {
        const float deltaY = -wheel.deltaY * 18.0f;
        applyHotSpotDrag(*hs, deltaY);
        repaint();
    }
}

void SharkVisciousEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff141619));

    if (faceplateImage.isValid())
    {
        g.drawImage(faceplateImage, imageBounds, juce::RectanglePlacement::stretchToFit);
    }

    const int part = processor.activePart.load();
    const int playStep = processor.currentPlayStep.load();
    const int selStep = processor.selectedStep.load();

    // Indicateurs visuels légers des 16 pas et du pas actif
    for (int i = 0; i < 16; ++i)
    {
        const auto padRect = toScreenRect({ 0.125f + i * 0.0505f, 0.79f, 0.048f, 0.095f });
        const bool isActive = processor.patterns[part][i].active;
        const bool isPlaying = (playStep == i);
        const bool isSelected = (selStep == i);

        if (isPlaying)
        {
            g.setColour(juce::Colour(0x66ff3b30));
            g.fillRoundedRectangle(padRect, 3.0f);
        }
        else if (isActive)
        {
            g.setColour(juce::Colour(0x3300ffd5));
            g.fillRoundedRectangle(padRect, 3.0f);
        }

        if (isSelected)
        {
            g.setColour(juce::Colours::white);
            g.drawRoundedRectangle(padRect, 3.0f, 1.5f);
        }
    }

    // Cadran digital LED rouge (3 chiffres)
    const auto ledRect = toScreenRect({ 0.172f, 0.268f, 0.135f, 0.088f });
    g.setColour(juce::Colour(0xff1b0506));
    g.fillRoundedRectangle(ledRect, 3.0f);
    g.setColour(juce::Colour(0xffff2b2b));
    g.setFont(juce::FontOptions(ledRect.getHeight() * 0.72f, juce::Font::bold));
    g.drawText(formatLedValue(ledValue), ledRect, juce::Justification::centred, false);

    // Bandeau discret d'état en bas de fenêtre
    g.setColour(juce::Colour(0xcc0d0f12));
    g.fillRect(0.0f, getHeight() - 22.0f, static_cast<float>(getWidth()), 22.0f);
    g.setColour(juce::Colours::white.withAlpha(0.85f));
    g.setFont(juce::FontOptions(12.5f));
    g.drawText(statusText, 12, getHeight() - 22, getWidth() - 24, 22, juce::Justification::centredLeft, false);
}