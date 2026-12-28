#include "PluginEditor.h"

NAMPlayerAudioProcessorEditor::NAMPlayerAudioProcessorEditor (NAMPlayerAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&metalLnf);
    setSize (980, 660);

    // ---- Left Panel: Clean Library Browser ----
    addAndMakeVisible (folderBox);
    folderBox.onChange = [this]
    {
        const int id = folderBox.getSelectedId();
        if (id <= 1)      currentFolderFilter = "";
        else if (id == 2) currentFolderFilter = "__FAV__";
        else              currentFolderFilter = folderBox.getText();
        refreshList();
    };

    importBtn.setColour (juce::TextButton::buttonColourId,  juce::Colour (0xff2b1619));
    importBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffff4757));
    addAndMakeVisible (importBtn);
    importBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Import NAM Profiles", juce::File{}, "*.nam");
        fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                      | juce::FileBrowserComponent::canSelectFiles
                                      | juce::FileBrowserComponent::canSelectMultipleItems,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      juce::StringArray paths;
                                      for (const auto& f : fc.getResults())
                                          paths.add (f.getFullPathName());
                                      if (! paths.isEmpty())
                                      {
                                          const juce::String targetFolder =
                                              (currentFolderFilter.isNotEmpty() && currentFolderFilter != "__FAV__")
                                                  ? currentFolderFilter
                                                  : juce::String{};
                                          processor.getLibrary().importPaths (paths, targetFolder);
                                          refreshFolderCombo (true);
                                          refreshList();
                                      }
                                  });
    };

    searchBox.setTextToShowWhenEmpty ("Search...", juce::Colour (0xff5c6472));
    searchBox.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b0d11));
    searchBox.setColour (juce::TextEditor::outlineColourId,    juce::Colour (0xff2e3440));
    searchBox.setColour (juce::TextEditor::textColourId,       juce::Colour (0xffe5e9f0));
    addAndMakeVisible (searchBox);
    searchBox.onTextChange = [this] { refreshList(); };

    favBtn.setColour (juce::TextButton::buttonColourId,  juce::Colour (0xff1d2129));
    favBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffe5e9f0));
    addAndMakeVisible (favBtn);
    favBtn.onClick = [this]
    {
        const int row = namList.getSelectedRow();
        if (row >= 0 && row < static_cast<int> (visibleItems.size()))
        {
            processor.getLibrary().toggleFavoriteByPath (visibleItems[static_cast<size_t> (row)].filePath);
            refreshList();
            namList.selectRow (juce::jlimit (0, std::max (0, getNumRows() - 1), row));
        }
    };

    delBtn.setColour (juce::TextButton::buttonColourId,  juce::Colour (0xff3a171b));
    delBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffff6b6b));
    addAndMakeVisible (delBtn);
    delBtn.onClick = [this]
    {
        const int row = namList.getSelectedRow();
        if (row >= 0 && row < static_cast<int> (visibleItems.size()))
        {
            const juce::String path = visibleItems[static_cast<size_t> (row)].filePath;
            if (processor.getActiveNamPath() == path)
                processor.clearNam();
            processor.getLibrary().deleteByPath (path);
            refreshFolderCombo (true);
            refreshList();
        }
    };

    namList.setModel (this);
    namList.setRowHeight (26);
    namList.setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff0b0d11));
    namList.setColour (juce::ListBox::outlineColourId,    juce::Colour (0xff2e3440));
    addAndMakeVisible (namList);

    libCountLbl.setFont (juce::Font (11.0f, juce::Font::bold));
    libCountLbl.setColour (juce::Label::textColourId, juce::Colour (0xff8a93a2));
    addAndMakeVisible (libCountLbl);

    // ---- Right Panel ----
    activeNamLbl.setFont (juce::Font (15.5f, juce::Font::bold));
    activeNamLbl.setColour (juce::Label::textColourId, juce::Colour (0xffff4757));
    activeNamLbl.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (activeNamLbl);

    statusLbl.setFont (juce::Font (11.0f));
    statusLbl.setColour (juce::Label::textColourId, juce::Colour (0xff8a93a2));
    addAndMakeVisible (statusLbl);

    srBadgeLbl.setFont (juce::Font (10.5f, juce::Font::bold));
    srBadgeLbl.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (srBadgeLbl);

    addAndMakeVisible (btnA);
    addAndMakeVisible (btnB);
    addAndMakeVisible (btnCopyAB);
    btnA.onClick = [this] { processor.switchAB (false); updateABButtons(); refreshList(); };
    btnB.onClick = [this] { processor.switchAB (true);  updateABButtons(); refreshList(); };
    btnCopyAB.onClick = [this] { processor.copyActiveToOtherAB(); };

    // Input / Gate sliders
    setupHSlider (inputSlider, inputLbl, "INPUT",      " dB");
    setupHSlider (ngSlider,    ngLbl,    "GATE (0=Off)");
    addAndMakeVisible (autoNormBtn);

    // Tone Stack ROTARY KNOBS
    addAndMakeVisible (eqOnBtn);
    setupKnob (bassKnob, bassLbl, "BASS",   " dB");
    setupKnob (midKnob,  midLbl,  "MID",    " dB");
    setupKnob (trebKnob, trebLbl, "TREBLE", " dB");
    setupKnob (hpfKnob,  hpfLbl,  "HPF",    " Hz");
    setupKnob (lpfKnob,  lpfLbl,  "LPF",    " Hz");

    // Stereo / Doubler / Pan / Output
    stereoBox.addItem ("MONO", 1);
    stereoBox.addItem ("STEREO", 2);
    addAndMakeVisible (stereoBox);
    addAndMakeVisible (doublerBtn);
    doublerBtn.onClick = [this]
    {
        if (doublerBtn.getToggleState())
            stereoBox.setSelectedId (2, juce::sendNotificationSync);
    };

    setupHSlider (dblDelaySlider, dblDelayLbl, "DBL DELAY", " ms");
    setupHSlider (panSlider,      panLbl,      "PAN",       " %");
    setupHSlider (outputSlider,   outputLbl,   "OUTPUT",    " dB");

    // Optional DI IR loader (OFF by default)
    addAndMakeVisible (loadIrBtn);
    addAndMakeVisible (clearIrBtn);
    irStatusLbl.setFont (juce::Font (11.0f));
    irStatusLbl.setColour (juce::Label::textColourId, juce::Colour (0xff9da6b5));
    addAndMakeVisible (irStatusLbl);

    loadIrBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Select Optional DI IR (.wav)", juce::File{}, "*.wav");
        fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      auto f = fc.getResult();
                                      if (f.existsAsFile()) { processor.loadIrFile (f); updateIrLabel(); }
                                  });
    };
    clearIrBtn.onClick = [this] { processor.clearIr(); updateIrLabel(); };

    // APVTS Attachments (14 parameters, exact 1:1 with PluginProcessor.cpp)
    auto& a = processor.apvts;
    inputAtt    = std::make_unique<SliderAtt> (a, "input",    inputSlider);
    ngAtt       = std::make_unique<SliderAtt> (a, "ng",       ngSlider);
    autoNormAtt = std::make_unique<ButtonAtt> (a, "autoNorm", autoNormBtn);
    eqOnAtt     = std::make_unique<ButtonAtt> (a, "eqOn",     eqOnBtn);
    bassAtt     = std::make_unique<SliderAtt> (a, "bass",     bassKnob);
    midAtt      = std::make_unique<SliderAtt> (a, "mid",      midKnob);
    trebAtt     = std::make_unique<SliderAtt> (a, "treble",   trebKnob);
    hpfAtt      = std::make_unique<SliderAtt> (a, "hpf",      hpfKnob);
    lpfAtt      = std::make_unique<SliderAtt> (a, "lpf",      lpfKnob);
    stereoAtt   = std::make_unique<ComboAtt>  (a, "stereo",   stereoBox);
    doublerAtt  = std::make_unique<ButtonAtt> (a, "doubler",  doublerBtn);
    dblDelayAtt = std::make_unique<SliderAtt> (a, "dblDelay", dblDelaySlider);
    panAtt      = std::make_unique<SliderAtt> (a, "pan",      panSlider);
    outputAtt   = std::make_unique<SliderAtt> (a, "output",   outputSlider);

    refreshFolderCombo (false);
    refreshList();
    updateABButtons();
    updateIrLabel();
    startTimerHz (24);
}

NAMPlayerAudioProcessorEditor::~NAMPlayerAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void NAMPlayerAudioProcessorEditor::setupHSlider (juce::Slider& s, juce::Label& l,
                                                  const juce::String& text, const juce::String& suffix)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
    s.setTextValueSuffix (suffix);
    s.setColour (juce::Slider::thumbColourId, juce::Colour (0xffff3b3f));
    s.setColour (juce::Slider::trackColourId, juce::Colour (0xff2e3440));
    s.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffe5e9f0));
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (s);

    l.setText (text, juce::dontSendNotification);
    l.setFont (juce::Font (10.5f, juce::Font::bold));
    l.setJustificationType (juce::Justification::centredLeft);
    l.setColour (juce::Label::textColourId, juce::Colour (0xffcfd6e0));
    addAndMakeVisible (l);
}

void NAMPlayerAudioProcessorEditor::setupKnob (juce::Slider& s, juce::Label& l,
                                               const juce::String& text, const juce::String& suffix)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 68, 18);
    s.setTextValueSuffix (suffix);
    s.setDoubleClickReturnValue (true, (text == "HPF" ? 40.0 : (text == "LPF" ? 14000.0 : 0.0)));
    addAndMakeVisible (s);

    l.setText (text, juce::dontSendNotification);
    l.setFont (juce::Font (11.0f, juce::Font::bold));
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::textColourId, juce::Colour (0xffe5e9f0));
    addAndMakeVisible (l);
}

// ---- Drag & Drop ----
bool NAMPlayerAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray&)
{
    return true;
}

void NAMPlayerAudioProcessorEditor::fileDragEnter (const juce::StringArray&, int, int)
{
    isDraggingFiles = true;
    repaint();
}

void NAMPlayerAudioProcessorEditor::fileDragExit (const juce::StringArray&)
{
    isDraggingFiles = false;
    repaint();
}

void NAMPlayerAudioProcessorEditor::filesDropped (const juce::StringArray& files, int, int)
{
    isDraggingFiles = false;
    const juce::String targetFolder =
        (currentFolderFilter.isNotEmpty() && currentFolderFilter != "__FAV__")
            ? currentFolderFilter
            : juce::String{};
    const int added = processor.getLibrary().importPaths (files, targetFolder);
    refreshFolderCombo (true);
    refreshList();
    if (added > 0)
        statusLbl.setText ("Imported " + juce::String (added) + " file(s)", juce::dontSendNotification);
    repaint();
}

// ---- ListBox ----
int NAMPlayerAudioProcessorEditor::getNumRows()
{
    return static_cast<int> (visibleItems.size());
}

void NAMPlayerAudioProcessorEditor::paintListBoxItem (int row, juce::Graphics& g,
                                                      int width, int height, bool selected)
{
    if (row < 0 || row >= static_cast<int> (visibleItems.size()))
        return;

    const auto& it = visibleItems[static_cast<size_t> (row)];
    const bool isActive = (it.filePath == processor.getActiveNamPath());

    if (isActive)
        g.fillAll (juce::Colour (0xff3c1519));
    else if (selected)
        g.fillAll (juce::Colour (0xff20252f));
    else if (row % 2 == 1)
        g.fillAll (juce::Colour (0xff101319));

    g.setFont (juce::Font (12.5f, isActive ? juce::Font::bold : juce::Font::plain));
    g.setColour (isActive ? juce::Colour (0xffff4757) : juce::Colour (0xffe5e9f0));

    juce::String prefix = it.favorite ? "* " : "  ";
    g.drawText (prefix + it.name, 6, 0, width - 96, height, juce::Justification::centredLeft, true);

    if (currentFolderFilter.isEmpty() || currentFolderFilter == "__FAV__")
    {
        g.setFont (juce::Font (10.0f, juce::Font::bold));
        g.setColour (isActive ? juce::Colour (0xffff9aa2) : juce::Colour (0xff6a7382));
        g.drawText (it.folder, width - 92, 0, 86, height, juce::Justification::centredRight, true);
    }
}

void NAMPlayerAudioProcessorEditor::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    loadRow (row);
}

void NAMPlayerAudioProcessorEditor::returnKeyPressed (int lastRowSelected)
{
    loadRow (lastRowSelected);
}

void NAMPlayerAudioProcessorEditor::loadRow (int row)
{
    if (row < 0 || row >= static_cast<int> (visibleItems.size()))
        return;
    const auto& it = visibleItems[static_cast<size_t> (row)];
    processor.loadNamFile (juce::File (it.filePath));
    activeNamLbl.setText (processor.getActiveNamName(), juce::dontSendNotification);
    statusLbl.setText (processor.getStatusText(), juce::dontSendNotification);
    namList.repaint();
}

void NAMPlayerAudioProcessorEditor::refreshFolderCombo (bool keepSelection)
{
    const juce::String prev = keepSelection ? currentFolderFilter : juce::String{};
    folderBox.clear (juce::dontSendNotification);
    folderBox.addItem ("All Folders", 1);
    folderBox.addItem ("Favorites (*)", 2);

    const auto folders = processor.getLibrary().getFolders();
    int selectId = 1;
    for (int i = 0; i < folders.size(); ++i)
    {
        folderBox.addItem (folders[i], i + 3);
        if (prev == folders[i])
            selectId = i + 3;
    }
    if (prev == "__FAV__")
        selectId = 2;

    folderBox.setSelectedId (selectId, juce::dontSendNotification);
    if (selectId == 1) currentFolderFilter = "";
    else if (selectId == 2) currentFolderFilter = "__FAV__";
    else currentFolderFilter = folderBox.getText();
}

void NAMPlayerAudioProcessorEditor::refreshList()
{
    visibleItems = processor.getLibrary().getFiltered (currentFolderFilter, searchBox.getText());
    namList.updateContent();
    namList.repaint();
    libCountLbl.setText (juce::String (static_cast<int> (visibleItems.size())) + " / "
                         + juce::String (processor.getLibrary().getTotalCount()) + " NAMs",
                         juce::dontSendNotification);
}

void NAMPlayerAudioProcessorEditor::updateABButtons()
{
    const bool b = processor.isSlotB();
    btnA.setColour (juce::TextButton::buttonColourId, ! b ? juce::Colour (0xffc0392b) : juce::Colour (0xff1f242d));
    btnA.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffe5e9f0));
    btnB.setColour (juce::TextButton::buttonColourId,   b ? juce::Colour (0xffc0392b) : juce::Colour (0xff1f242d));
    btnB.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffe5e9f0));
    activeNamLbl.setText (processor.getActiveNamName(), juce::dontSendNotification);
}

void NAMPlayerAudioProcessorEditor::updateIrLabel()
{
    irStatusLbl.setText (processor.getIrName(), juce::dontSendNotification);
}

void NAMPlayerAudioProcessorEditor::timerCallback()
{
    const float i = processor.meterIn.load();
    const float l = processor.meterOutL.load();
    const float r = processor.meterOutR.load();
    dispIn   = std::max (i, dispIn   * 0.80f);
    dispOutL = std::max (l, dispOutL * 0.80f);
    dispOutR = std::max (r, dispOutR * 0.80f);

    const double sr = processor.getCurrentSampleRate();
    const bool is48k = (std::abs (sr - 48000.0) < 10.0);
    srBadgeLbl.setText (juce::String (sr * 0.001, 1) + " kHz", juce::dontSendNotification);
    srBadgeLbl.setColour (juce::Label::backgroundColourId, is48k ? juce::Colour (0xff1d2b22) : juce::Colour (0xff4d1f1f));
    srBadgeLbl.setColour (juce::Label::textColourId, is48k ? juce::Colour (0xff58d68d) : juce::Colour (0xffff6b6b));

    activeNamLbl.setText (processor.getActiveNamName(), juce::dontSendNotification);
    statusLbl.setText (processor.getStatusText(), juce::dontSendNotification);
    repaint (450, 0, 530, 54);
}

void NAMPlayerAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Deep obsidian brushed metal background
    juce::ColourGradient bg (juce::Colour (0xff111318), 0.0f, 0.0f,
                             juce::Colour (0xff090b0e), 0.0f, static_cast<float> (getHeight()), false);
    g.setGradientFill (bg);
    g.fillAll();

    // Top bar with crimson accent stripe
    g.setColour (juce::Colour (0xff161920));
    g.fillRect (0, 0, getWidth(), 54);
    g.setColour (juce::Colour (0xffc0392b));
    g.fillRect (0, 52, getWidth(), 2);

    g.setColour (juce::Colour (0xffe5e9f0));
    g.setFont (juce::Font (23.0f, juce::Font::bold));
    g.drawText ("NAM", 16, 10, 62, 30, juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xffff3b3f));
    g.drawText ("PLAYER", 70, 10, 110, 30, juce::Justification::centredLeft);

    // Live meters (steel / crimson)
    auto drawMeter = [&] (int x, const char* lbl, float val)
    {
        g.setColour (juce::Colour (0xffb8c0cc));
        g.setFont (juce::Font (9.5f, juce::Font::bold));
        g.drawText (lbl, x, 8, 90, 12, juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xff090b0e));
        g.fillRoundedRectangle (static_cast<float> (x), 22.0f, 108.0f, 12.0f, 2.0f);
        g.setColour (juce::Colour (0xff262b34));
        g.drawRoundedRectangle (static_cast<float> (x), 22.0f, 108.0f, 12.0f, 2.0f, 1.0f);
        const float w = juce::jlimit (0.0f, 1.0f, val) * 108.0f;
        g.setColour (val > 0.90f ? juce::Colour (0xffff2e43) : (val > 0.6f ? juce::Colour (0xffd63031) : juce::Colour (0xff58d68d)));
        g.fillRoundedRectangle (static_cast<float> (x), 22.0f, w, 12.0f, 2.0f);
    };
    drawMeter (560, "IN",    dispIn);
    drawMeter (684, "OUT L", dispOutL);
    drawMeter (808, "OUT R", dispOutR);

    const bool gateOpen = processor.meterGateOpen.load();
    g.setColour (gateOpen ? juce::Colour (0xffff3b3f) : juce::Colour (0xff3a3f4b));
    g.fillEllipse (934.0f, 21.0f, 14.0f, 14.0f);
    g.setColour (juce::Colour (0xffb8c0cc));
    g.setFont (juce::Font (9.0f, juce::Font::bold));
    g.drawText ("GATE", 922, 36, 38, 12, juce::Justification::centred);

    // Metallic bevel panels
    auto panel = [&] (int x, int y, int w, int h, const char* title)
    {
        juce::ColourGradient pg (juce::Colour (0xff181b23), static_cast<float> (x), static_cast<float> (y),
                                 juce::Colour (0xff11141a), static_cast<float> (x), static_cast<float> (y + h), false);
        g.setGradientFill (pg);
        g.fillRoundedRectangle (static_cast<float> (x), static_cast<float> (y),
                                static_cast<float> (w), static_cast<float> (h), 5.0f);
        g.setColour (juce::Colour (0xff2e3440));
        g.drawRoundedRectangle (static_cast<float> (x), static_cast<float> (y),
                                static_cast<float> (w), static_cast<float> (h), 5.0f, 1.0f);
        g.setColour (juce::Colour (0xffc0392b));
        g.fillRect (x + 1, y + 1, 3, 18);
        g.setColour (juce::Colour (0xffe5e9f0));
        g.setFont (juce::Font (10.5f, juce::Font::bold));
        g.drawText (title, x + 12, y + 5, w - 24, 14, juce::Justification::centredLeft);
    };

    panel (12,  64,  420, 582, "LIBRARY");
    panel (444, 64,  524, 86,  "ACTIVE PROFILE");
    panel (444, 160, 524, 102, "INPUT / NOISE GATE");
    panel (444, 272, 524, 198, "TONE STACK");
    panel (444, 480, 524, 100, "STEREO / DOUBLER / OUTPUT");
    panel (444, 590, 524, 56,  "OPTIONAL DI IR");
}

void NAMPlayerAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    if (! isDraggingFiles)
        return;

    g.fillAll (juce::Colour (0xbb090b0e));
    g.setColour (juce::Colour (0xffff3b3f));
    g.drawRoundedRectangle (16.0f, 16.0f, static_cast<float> (getWidth() - 32),
                            static_cast<float> (getHeight() - 32), 10.0f, 3.0f);
    g.setFont (juce::Font (24.0f, juce::Font::bold));
    g.drawText ("DROP .NAM FILES", getLocalBounds(), juce::Justification::centred);
}

void NAMPlayerAudioProcessorEditor::resized()
{
    srBadgeLbl.setBounds (466, 16, 76, 22);

    // ---- Left Panel: Library ----
    folderBox.setBounds (24, 90, 304, 26);
    importBtn.setBounds (334, 90, 86, 26);

    searchBox.setBounds (24, 124, 294, 26);
    favBtn.setBounds    (324, 124, 46, 26);
    delBtn.setBounds    (374, 124, 46, 26);

    namList.setBounds     (24, 158, 396, 456);
    libCountLbl.setBounds (24, 620, 396, 18);

    // ---- Right Panel ----
    activeNamLbl.setBounds (458, 86, 356, 26);
    btnA.setBounds         (820, 86, 40,  26);
    btnB.setBounds         (864, 86, 40,  26);
    btnCopyAB.setBounds    (908, 86, 48,  26);
    statusLbl.setBounds    (458, 118, 496, 20);

    auto row = [] (juce::Slider& s, juce::Label& l, int x, int y, int w)
    {
        l.setBounds (x, y, w, 14);
        s.setBounds (x, y + 14, w, 24);
    };

    row (inputSlider, inputLbl, 458, 184, 240);
    row (ngSlider,    ngLbl,    714, 184, 240);
    autoNormBtn.setBounds (458, 232, 160, 22);

    // ---- Tone Stack: 5 Metal Rotary Knobs ----
    eqOnBtn.setBounds (884, 277, 72, 20);
    const int kXs[5] = { 456, 558, 660, 762, 864 };
    juce::Slider* knobs[5] = { &bassKnob, &midKnob, &trebKnob, &hpfKnob, &lpfKnob };
    juce::Label*  kLbls[5] = { &bassLbl,  &midLbl,  &trebLbl,  &hpfLbl,  &lpfLbl };
    for (int i = 0; i < 5; ++i)
    {
        kLbls[i]->setBounds (kXs[i], 312, 92, 16);
        knobs[i]->setBounds (kXs[i], 332, 92, 116);
    }

    // ---- Stereo / Doubler / Pan / Output ----
    stereoBox.setBounds  (458, 506, 94, 24);
    doublerBtn.setBounds (560, 506, 86, 24);
    row (dblDelaySlider, dblDelayLbl, 654, 498, 300);
    row (panSlider,      panLbl,      458, 536, 240);
    row (outputSlider,   outputLbl,   714, 536, 240);

    // ---- Optional DI IR ----
    loadIrBtn.setBounds   (458, 612, 118, 24);
    clearIrBtn.setBounds  (582, 612, 56,  24);
    irStatusLbl.setBounds (646, 612, 310, 24);
}
