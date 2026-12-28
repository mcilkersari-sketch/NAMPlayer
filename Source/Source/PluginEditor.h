#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class MetalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MetalLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId,       juce::Colour (0xffe5e9f0));
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0c0e12));
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colour (0xff2c313c));
        setColour (juce::ComboBox::backgroundColourId,      juce::Colour (0xff0f1217));
        setColour (juce::ComboBox::outlineColourId,         juce::Colour (0xff343a46));
        setColour (juce::ComboBox::textColourId,            juce::Colour (0xffe5e9f0));
        setColour (juce::PopupMenu::backgroundColourId,     juce::Colour (0xff12151b));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff8c1d24));
        setColour (juce::TextButton::buttonColourId,        juce::Colour (0xff1f242d));
        setColour (juce::TextButton::textColourOffId,       juce::Colour (0xffe5e9f0));
        setColour (juce::ToggleButton::tickColourId,        juce::Colour (0xffff3b3f));
        setColour (juce::ToggleButton::textColourId,        juce::Colour (0xffe5e9f0));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, const float rotaryStartAngle,
                           const float rotaryEndAngle, juce::Slider&) override
    {
        const float radius = static_cast<float> (juce::jmin (width, height)) * 0.42f;
        const float cx = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
        const float cy = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        // Outer recessed track arc
        juce::Path bgArc;
        bgArc.addCentredArc (cx, cy, radius + 5.0f, radius + 5.0f, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (juce::Colour (0xff262b35));
        g.strokePath (bgArc, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Glowing crimson value arc
        if (sliderPos > 0.001f)
        {
            juce::Path valArc;
            valArc.addCentredArc (cx, cy, radius + 5.0f, radius + 5.0f, 0.0f,
                                  rotaryStartAngle, angle, true);
            g.setColour (juce::Colour (0x44ff3b3f));
            g.strokePath (valArc, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (juce::Colour (0xffff3b3f));
            g.strokePath (valArc, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Brushed gunmetal knob body
        juce::ColourGradient bodyGrad (juce::Colour (0xff3a404c), cx - radius * 0.4f, cy - radius * 0.5f,
                                       juce::Colour (0xff12151a), cx + radius * 0.5f, cy + radius * 0.6f, true);
        g.setGradientFill (bodyGrad);
        g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

        // Metallic rim border
        g.setColour (juce::Colour (0xff525967));
        g.drawEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.4f);

        // Inner dark cap
        const float ir = radius * 0.72f;
        g.setColour (juce::Colour (0xff161920));
        g.fillEllipse (cx - ir, cy - ir, ir * 2.0f, ir * 2.0f);
        g.setColour (juce::Colour (0xff2c323d));
        g.drawEllipse (cx - ir, cy - ir, ir * 2.0f, ir * 2.0f, 1.0f);

        // Crisp crimson/silver pointer needle
        juce::Path pointer;
        const float pLen = radius * 0.85f;
        const float pW = 2.8f;
        pointer.addRoundedRectangle (-pW * 0.5f, -pLen, pW, radius * 0.42f, 1.2f);
        pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (cx, cy));
        g.setColour (juce::Colour (0xffff4757));
        g.fillPath (pointer);
    }
};

class NAMPlayerAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      public juce::FileDragAndDropTarget,
                                      private juce::ListBoxModel,
                                      private juce::Timer
{
public:
    explicit NAMPlayerAudioProcessorEditor (NAMPlayerAudioProcessor&);
    ~NAMPlayerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    // FileDragAndDropTarget
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    int getNumRows() override;
    void paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int lastRowSelected) override;

    void timerCallback() override;
    void setupHSlider (juce::Slider& s, juce::Label& l, const juce::String& text, const juce::String& suffix = "");
    void setupKnob (juce::Slider& s, juce::Label& l, const juce::String& text, const juce::String& suffix = "");
    void refreshFolderCombo (bool keepSelection = true);
    void refreshList();
    void loadRow (int row);
    void updateABButtons();
    void updateIrLabel();

    MetalLookAndFeel metalLnf;
    NAMPlayerAudioProcessor& processor;

    bool isDraggingFiles = false;

    // Left: Library Browser
    juce::ComboBox folderBox;
    juce::TextButton importBtn { "+ IMPORT" };
    juce::TextEditor searchBox;
    juce::TextButton favBtn { "STAR" };
    juce::TextButton delBtn { "DEL" };
    juce::ListBox namList;
    juce::Label libCountLbl;

    std::vector<NamLibraryItem> visibleItems;
    juce::String currentFolderFilter;

    // Right: Controls
    juce::Label activeNamLbl;
    juce::Label statusLbl;
    juce::Label srBadgeLbl;

    juce::TextButton btnA { "A" }, btnB { "B" }, btnCopyAB { "COPY" };

    // Input / Gate sliders
    juce::Slider inputSlider, ngSlider;
    juce::Label  inputLbl,    ngLbl;
    juce::ToggleButton autoNormBtn { "AUTO-NORM" };

    // Tone Stack KNOBS (Bass / Mid / Treble / HPF / LPF)
    juce::ToggleButton eqOnBtn { "EQ ON" };
    juce::Slider bassKnob, midKnob, trebKnob, hpfKnob, lpfKnob;
    juce::Label  bassLbl,  midLbl,  trebLbl,  hpfLbl,  lpfLbl;

    // Doubler / Pan / Output sliders
    juce::ComboBox stereoBox;
    juce::ToggleButton doublerBtn { "DOUBLER" };
    juce::Slider dblDelaySlider, panSlider, outputSlider;
    juce::Label  dblDelayLbl,    panLbl,    outputLbl;

    // Optional DI IR slot (OFF by default)
    juce::TextButton loadIrBtn { "LOAD IR (.WAV)" };
    juce::TextButton clearIrBtn { "CLEAR" };
    juce::Label irStatusLbl;

    // APVTS attachments
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    std::unique_ptr<SliderAtt> inputAtt, ngAtt, bassAtt, midAtt, trebAtt;
    std::unique_ptr<SliderAtt> hpfAtt, lpfAtt, dblDelayAtt, panAtt, outputAtt;
    std::unique_ptr<ButtonAtt> autoNormAtt, eqOnAtt, doublerAtt;
    std::unique_ptr<ComboAtt>  stereoAtt;

    std::unique_ptr<juce::FileChooser> fileChooser;

    float dispIn = 0.0f, dispOutL = 0.0f, dispOutR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NAMPlayerAudioProcessorEditor)
};
