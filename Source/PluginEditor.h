#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <vector>

class MetalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MetalLookAndFeel()
    {
        setColour (juce::Slider::thumbColourId, juce::Colour (0xffd62839));
        setColour (juce::Slider::trackColourId, juce::Colour (0xff4a5058));
        setColour (juce::Slider::backgroundColourId, juce::Colour (0xff181b1f));
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff181b20));
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a404a));
        setColour (juce::ComboBox::textColourId, juce::Colour (0xffe8eaed));
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff121418));
        setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff383e47));
        setColour (juce::TextEditor::textColourId, juce::Colour (0xffe8eaed));
        setColour (juce::TextButton::buttonColourId, juce::Colour (0xff23272e));
        setColour (juce::TextButton::textColourOffId, juce::Colour (0xffd8dce0));
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff181b20));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xffb01e2b));
        setColour (juce::ToggleButton::textColourId, juce::Colour (0xffd8dce0));
        setColour (juce::ToggleButton::tickColourId, juce::Colour (0xffd62839));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, const float rotaryStartAngle,
                           const float rotaryEndAngle, juce::Slider&) override
    {
        const float radius = static_cast<float> (juce::jmin (width, height)) * 0.42f;
        const float cx = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
        const float cy = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        juce::Path track;
        track.addCentredArc (cx, cy, radius + 4.5f, radius + 4.5f, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (juce::Colour (0xff2a2f37));
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path activeArc;
        activeArc.addCentredArc (cx, cy, radius + 4.5f, radius + 4.5f, 0.0f,
                                 rotaryStartAngle, angle, true);
        g.setColour (juce::Colour (0xffd62839));
        g.strokePath (activeArc, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float rx = cx - radius;
        const float ry = cy - radius;
        const float rw = radius * 2.0f;

        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (rx + 1.5f, ry + 2.5f, rw, rw);

        juce::ColourGradient outerGrad (juce::Colour (0xff49505a), cx - radius * 0.4f, cy - radius * 0.6f,
                                        juce::Colour (0xff15181c), cx + radius * 0.5f, cy + radius * 0.7f, false);
        g.setGradientFill (outerGrad);
        g.fillEllipse (rx, ry, rw, rw);

        g.setColour (juce::Colour (0xff67707c).withAlpha (0.45f));
        g.drawEllipse (rx, ry, rw, rw, 1.0f);

        const float capR = radius * 0.72f;
        juce::ColourGradient capGrad (juce::Colour (0xff23272d), cx, cy - capR,
                                      juce::Colour (0xff0e1013), cx, cy + capR, false);
        g.setGradientFill (capGrad);
        g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

        juce::Path pointer;
        const float pLen = radius * 0.82f;
        const float pWidth = 2.6f;
        pointer.addRoundedRectangle (-pWidth * 0.5f, -pLen, pWidth, pLen * 0.58f, 1.2f);
        pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (cx, cy));
        g.setColour (juce::Colour (0xfff03a47));
        g.fillPath (pointer);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float, float,
                           const juce::Slider::SliderStyle, juce::Slider&) override
    {
        const float cy = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const float trackH = 4.0f;
        const float startX = static_cast<float> (x);
        const float endX = static_cast<float> (x + width);

        g.setColour (juce::Colour (0xff1b1f25));
        g.fillRoundedRectangle (startX, cy - trackH * 0.5f, static_cast<float> (width), trackH, 2.0f);

        g.setColour (juce::Colour (0xffb01e2b));
        g.fillRoundedRectangle (startX, cy - trackH * 0.5f, juce::jmax (0.0f, sliderPos - startX), trackH, 2.0f);

        const float thumbW = 10.0f;
        const float thumbH = 14.0f;
        const float tx = juce::jlimit (startX, endX - thumbW, sliderPos - thumbW * 0.5f);
        g.setColour (juce::Colour (0xffcfd6de));
        g.fillRoundedRectangle (tx, cy - thumbH * 0.5f, thumbW, thumbH, 2.0f);
        g.setColour (juce::Colour (0xffd62839));
        g.fillRect (tx + 4.0f, cy - thumbH * 0.5f + 2.0f, 2.0f, thumbH - 4.0f);
    }
};

class NAMPlayerContent : public juce::Component,
                                      public juce::FileDragAndDropTarget,
                                      private juce::ListBoxModel,
                                      private juce::Timer
{
public:
    explicit NAMPlayerContent (NAMPlayerAudioProcessor&);
    ~NAMPlayerContent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    class IrListModel : public juce::ListBoxModel
    {
    public:
        explicit IrListModel (NAMPlayerContent& o) : owner (o) {}
        int getNumRows() override { return static_cast<int> (owner.filteredIrItems.size()); }
        void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override;
        void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    private:
        NAMPlayerContent& owner;
    };

    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void timerCallback() override;

    void refreshFolders();
    void refreshList();
    void refreshIrFolders();
    void refreshIrList();
    void refreshSnapshots();
    void updateActiveLabels();
    void updateABButtons();
    void setupSlider (juce::Slider& s, juce::Label& l, const juce::String& text, const juce::String& suffix);
    void setupKnob   (juce::Slider& s, juce::Label& l, const juce::String& text, const juce::String& suffix);

    NAMPlayerAudioProcessor& processor;
    MetalLookAndFeel metalLnf;

    // Left panel: NAM Browser
    juce::ComboBox folderBox;
    juce::TextEditor searchBox;
    juce::TextButton importBtn { "+ NAM" };
    juce::TextButton favBtn    { "Star" };
    juce::TextButton delBtn    { "Del" };
    juce::TextButton loadRBtn  { "-> R" };
    juce::ListBox namList;
    juce::Label libCountLabel;
    std::vector<NamLibraryItem> filteredItems;

    // Left panel bottom: Foldered IR Browser
    juce::ComboBox irFolderBox;
    juce::TextButton importIrBtn { "+ IR" };
    juce::TextButton delIrBtn    { "Del" };
    juce::TextButton clearIrBtn  { "Off" };
    juce::ListBox irList;
    IrListModel irListModel { *this };
    juce::Label irCountLabel;
    std::vector<IrLibraryItem> filteredIrItems;

    // Active Profiles + A/B + Snapshots
    juce::Label activeNamLabel;
    juce::Label activeNamRLabel;
    juce::TextButton headBadgeBtn { "FULL" };
    juce::TextButton clearRBtn    { "X" };
    juce::TextButton btnA      { "A" };
    juce::TextButton btnB      { "B" };
    juce::TextButton btnCopyAB { "Copy" };

    juce::ComboBox snapBox;
    juce::TextButton snapSaveBtn { "Save" };
    juce::TextButton snapDelBtn  { "Del" };
    juce::Label statusLabel;

    // Input / Boss NS-2 Noise Suppressor / Limiter
    juce::Slider inputKnob;
    juce::Label inputLbl;
    juce::ToggleButton autoNormBtn { "Auto-Norm" };
    juce::ToggleButton limiterBtn  { "Limiter (-0.3 dB)" };

    juce::Slider ngThreshKnob, ngDecayKnob;
    juce::Label ngThreshLbl, ngDecayLbl, ngModeLbl;
    juce::ComboBox ngModeBox;

    // Tone Stack (5 Metal Rotary Knobs)
    juce::ToggleButton eqOnBtn { "EQ On" };
    juce::Slider bassKnob, midKnob, trebKnob, hpfKnob, lpfKnob;
    juce::Label bassLbl, midLbl, trebLbl, hpfLbl, lpfLbl;

    // Stereo / Doubler / Dual-NAM / Pan / Output
    juce::ComboBox stereoBox;
    juce::ToggleButton doublerBtn { "Doubler" };
    juce::ToggleButton dualNamBtn { "Dual-NAM" };
    juce::Slider dblDelaySlider, panSlider, outKnob;
    juce::Label dblDelayLbl, panLbl, outLbl;

    // IR Toggle & Active Readout
    juce::ToggleButton irOnBtn { "IR On" };
    juce::Label irStatusLabel;

    // Live meters
    float dispIn = 0.0f, dispOutL = 0.0f, dispOutR = 0.0f;
    bool dispGateOpen = true;
    bool dispGateReducing = false;
    bool dispGateMuted = false;
    float dispLimGrDb = 0.0f;

    // Attachments
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    std::unique_ptr<SliderAtt> inputAtt, ngAtt, ngDecayAtt, bassAtt, midAtt, trebAtt, hpfAtt, lpfAtt;
    std::unique_ptr<SliderAtt> dblDelayAtt, panAtt, outAtt;
    std::unique_ptr<ButtonAtt> autoNormAtt, limiterAtt, eqOnAtt, doublerAtt, dualNamAtt, irOnAtt;
    std::unique_ptr<ComboAtt>  stereoAtt, ngModeAtt;

    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NAMPlayerContent)
};

class NAMPlayerAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit NAMPlayerAudioProcessorEditor (NAMPlayerAudioProcessor& p);
    ~NAMPlayerAudioProcessorEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0b0c0f)); }
    void resized() override;
private:
    juce::Viewport viewport;
    std::unique_ptr<NAMPlayerContent> content;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NAMPlayerAudioProcessorEditor)
};
