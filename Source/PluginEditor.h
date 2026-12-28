#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class NAMPlayerAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      public juce::FileDragAndDropTarget,
                                      private juce::ListBoxModel,
                                      private juce::Timer
{
public:
    explicit NAMPlayerAudioProcessorEditor (NAMPlayerAudioProcessor&);
    ~NAMPlayerAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    // FileDragAndDropTarget
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    // ListBoxModel (NadIR-style double-click browser)
    int getNumRows() override;
    void paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int lastRowSelected) override;

    void timerCallback() override;
    void setupHSlider (juce::Slider& s, juce::Label& l, const juce::String& text, const juce::String& suffix = "");
    void refreshFolderCombo (bool keepSelection = true);
    void refreshList();
    void loadRow (int row);
    void updateABButtons();
    void updateIrLabel();

    NAMPlayerAudioProcessor& processor;

    // Drag & drop visual state
    bool isDraggingFiles = false;

    // Left: NadIR-style Browser
    juce::ComboBox folderBox;
    juce::TextButton importBtn { "+ Import" };
    juce::TextEditor searchBox;
    juce::TextButton favBtn { "Star" };
    juce::TextButton delBtn { "Del" };
    juce::ListBox namList;
    juce::Label libCountLbl;

    std::vector<NamLibraryItem> visibleItems;
    juce::String currentFolderFilter; // "" = All, "__FAV__" = Favorites, else folder name

    // Right: Controls
    juce::Label activeNamLbl;
    juce::Label statusLbl;
    juce::Label srBadgeLbl;

    juce::TextButton btnA { "A" }, btnB { "B" }, btnCopyAB { "Copy" };

    juce::Slider inputSlider, ngSlider, bassSlider, midSlider, trebSlider;
    juce::Label  inputLbl,    ngLbl,    bassLbl,    midLbl,    trebLbl;
    juce::Slider hpfSlider,   lpfSlider, dblDelaySlider, panSlider, outputSlider;
    juce::Label  hpfLbl,      lpfLbl,    dblDelayLbl,    panLbl,    outputLbl;

    juce::ToggleButton autoNormBtn { "Auto-Norm" };
    juce::ToggleButton eqOnBtn     { "EQ On" };
    juce::ComboBox stereoBox;
    juce::ToggleButton doublerBtn  { "Doubler" };

    // Optional DI IR slot (OFF by default)
    juce::TextButton loadIrBtn { "Load IR (.wav)" };
    juce::TextButton clearIrBtn { "Clear" };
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
