#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class SharkVisciousEditor : public juce::AudioProcessorEditor,
                             private juce::Timer
{
public:
    explicit SharkVisciousEditor(SharkVisciousProcessor&);
    ~SharkVisciousEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    enum class ControlKind
    {
        None,
        ParamFloat,
        ParamChoice,
        ParamBool,
        PlayToggle,
        StopAction,
        TapTempo,
        PartSelect,
        AudioInThru,
        StepPad,
        StepNote,
        StepSlide,
        ClearPartAction,
        CopyPartAction
    };

    struct HotSpot
    {
        ControlKind kind = ControlKind::None;
        juce::Rectangle<float> normRect; // Coordonnées normalisées 0..1 sur l'image
        juce::String paramId;
        int index = 0;
        juce::String displayLabel;
    };

    void timerCallback() override;
    void buildHotSpots();
    const HotSpot* findHotSpot(juce::Point<float> normPt) const;
    void applyHotSpotClick(const HotSpot& hs, const juce::MouseEvent& e);
    void applyHotSpotDrag(const HotSpot& hs, float deltaY);
    juce::String formatLedValue(int val) const;
    juce::Rectangle<float> toScreenRect(juce::Rectangle<float> normRect) const;

    SharkVisciousProcessor& processor;
    juce::Image faceplateImage;
    juce::Rectangle<float> imageBounds;
    std::vector<HotSpot> hotSpots;

    const HotSpot* activeDragSpot = nullptr;
    juce::Point<float> lastMousePos;
    float dragAccumY = 0.0f;
    int displayHoldTimer = 0;
    int ledValue = 125;
    juce::String statusText = "SHARK VISCIOUS EA-1 mkII";
    juce::int64 lastTapTimeMs = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SharkVisciousEditor)
};