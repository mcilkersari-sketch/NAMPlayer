#include "PluginEditor.h"

NAMPlayerAudioProcessorEditor::NAMPlayerAudioProcessorEditor (NAMPlayerAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setSize (980, 652);

    // ---- Left Panel: NadIR-style Folder + Double-Click NAM Browser ----
    addAndMakeVisible (folderBox);
    folderBox.onChange = [this]
    {
        const int id = folderBox.getSelectedId();
        if (id <= 1)      currentFolderFilter = "";
        else if (id == 2) currentFolderFilter = "__FAV__";
        else              currentFolderFilter = folderBox.getText();
        refreshList();
    };

    importBtn.setColour (juce::TextButton::buttonColourId,  juce::Colour (0xff2b3a4a));
    importBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffffb84d));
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

    searchBox.setTextToShowWhenEmpty ("Search NAM...", juce::Colour (0xff6e7681));
    searchBox.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0e1218));
    searchBox.setColour (juce::TextEditor::outlineColourId,    juce::Colour (0xff31394a));
    searchBox.setColour (juce::TextEditor::textColourId,       juce::Colours::white);
    addAndMakeVisible (searchBox);
    searchBox.onTextChange = [this] { refreshList(); };

    favBtn.setColour (juce::TextButton::buttonColourId,  juce::Colour (0xff262c38));
    favBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffffd33d));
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

    delBtn.setColour (juce::TextButton::buttonColourId,  juce::Colour (0xff3d2226));
    delBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffff7b72));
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
    namList.setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff0e1218));
    namList.setColour (juce::ListBox::outlineColourId,    juce::Colour (0xff31394a));
    addAndMakeVisible (namList);

    libCountLbl.setFont (juce::Font (11.0f));
    libCountLbl.setColour (juce::Label::textColourId, juce::Colour (0xff8c96a6));
    addAndMakeVisible (libCountLbl);

    // ---- Right Panel: Active NAM + A/B + All Sliders ----
    activeNamLbl.setFont (juce::Font (15.0f, juce::Font::bold));
    activeNamLbl.setColour (juce::Label::textColourId, juce::Colour (0xffffb84d));
    activeNamLbl.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (activeNamLbl);

    statusLbl.setFont (juce::Font (11.0f));
    statusLbl.setColour (juce::Label::textColourId, juce::Colour (0xff9aa6b2));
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

    // All Horizontal Sliders (ZERO rotary knobs!)
    setupHSlider (inputSlider,    inputLbl,    "INPUT",        " dB");
    setupHSlider (ngSlider,       ngLbl,       "NG (0=Off)");
    setupHSlider (bassSlider,     bassLbl,     "BASS",         " dB");
    setupHSlider (midSlider,      midLbl,      "MID",          " dB");
    setupHSlider (trebSlider,     trebLbl,     "TREBLE",       " dB");
    setupHSlider (hpfSlider,      hpfLbl,      "HPF",          " Hz");
    setupHSlider (lpfSlider,      lpfLbl,      "LPF",          " Hz");
    setupHSlider (dblDelaySlider, dblDelayLbl, "DBL DELAY",    " ms");
    setupHSlider (panSlider,      panLbl,      "PAN",          " %");
    setupHSlider (outputSlider,   outputLbl,   "OUTPUT",       " dB");

    addAndMakeVisible (autoNormBtn);
    addAndMakeVisible (eqOnBtn);
    addAndMakeVisible (doublerBtn);
    autoNormBtn.setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    eqOnBtn.setColour     (juce::ToggleButton::textColourId, juce::Colours::white);
    doublerBtn.setColour  (juce::ToggleButton::textColourId, juce::Colours::white);

    stereoBox.addItem ("MONO", 1);
    stereoBox.addItem ("STEREO", 2);
    addAndMakeVisible (stereoBox);

    // Optional DI IR loader (OFF by default)
    addAndMakeVisible (loadIrBtn);
    addAndMakeVisible (clearIrBtn);
    irStatusLbl.setFont (juce::Font (11.0f));
    irStatusLbl.setColour (juce::Label::textColourId, juce::Colour (0xff9ad1ff));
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
    bassAtt     = std::make_unique<SliderAtt> (a, "bass",     bassSlider);
    midAtt      = std::make_unique<SliderAtt> (a, "mid",      midSlider);
    trebAtt     = std::make_unique<SliderAtt> (a, "treble",   trebSlider);
    hpfAtt      = std::make_unique<SliderAtt> (a, "hpf",      hpfSlider);
    lpfAtt      = std::make_unique<SliderAtt> (a, "lpf",      lpfSlider);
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

void NAMPlayerAudioProcessorEditor::setupHSlider (juce::Slider& s, juce::Label& l,
                                                  const juce::String& text, const juce::String& suffix)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
    s.setTextValueSuffix (suffix);
    s.setColour (juce::Slider::thumbColourId, juce::Colour (0xffffb84d));
    s.setColour (juce::Slider::trackColourId, juce::Colour (0xff3a4252));
    s.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (s);

    l.setText (text, juce::dontSendNotification);
    l.setFont (juce::Font (10.5f, juce::Font::bold));
    l.setJustificationType (juce::Justification::centredLeft);
    l.setColour (juce::Label::textColourId, juce::Colour (0xffcfd6e0));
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
        statusLbl.setText ("Imported " + juce::String (added) + " new NAM file(s)!", juce::dontSendNotification);
    repaint();
}

// ---- NadIR-style ListBox ----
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
        g.fillAll (juce::Colour (0xff3a2f1a));
    else if (selected)
        g.fillAll (juce::Colour (0xff232a36));
    else if (row % 2 == 1)
        g.fillAll (juce::Colour (0xff12161e));

    g.setFont (juce::Font (12.5f, isActive ? juce::Font::bold : juce::Font::plain));
    g.setColour (isActive ? juce::Colour (0xffffb84d) : juce::Colours::white);

    juce::String prefix = it.favorite ? "* " : "  ";
    g.drawText (prefix + it.name, 6, 0, width - 96, height, juce::Justification::centredLeft, true);

    if (currentFolderFilter.isEmpty() || currentFolderFilter == "__FAV__")
    {
        g.setFont (juce::Font (10.0f));
        g.setColour (juce::Colour (0xff7a869a));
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
                         + juce::String (processor.getLibrary().getTotalCount())
                         + " NAMs  |  Double-click to load  |  Drop files/folders",
                         juce::dontSendNotification);
}

void NAMPlayerAudioProcessorEditor::updateABButtons()
{
    const bool b = processor.isSlotB();
    btnA.setColour (juce::TextButton::buttonColourId, ! b ? juce::Colour (0xffffb84d) : juce::Colour (0xff262c38));
    btnA.setColour (juce::TextButton::textColourOffId, ! b ? juce::Colours::black : juce::Colours::white);
    btnB.setColour (juce::TextButton::buttonColourId,   b ? juce::Colour (0xffffb84d) : juce::Colour (0xff262c38));
    btnB.setColour (juce::TextButton::textColourOffId,   b ? juce::Colours::black : juce::Colours::white);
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
    srBadgeLbl.setColour (juce::Label::backgroundColourId, is48k ? juce::Colour (0xff1d3826) : juce::Colour (0xff5c3a14));
    srBadgeLbl.setColour (juce::Label::textColourId, is48k ? juce::Colour (0xff7ee787) : juce::Colour (0xffffb84d));

    activeNamLbl.setText (processor.getActiveNamName(), juce::dontSendNotification);
    statusLbl.setText (processor.getStatusText(), juce::dontSendNotification);
    repaint (450, 0, 530, 54);
}

void NAMPlayerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff12151a));

    // Top bar
    g.setColour (juce::Colour (0xff1a1f28));
    g.fillRect (0, 0, getWidth(), 54);
    g.setColour (juce::Colour (0xffffb84d));
    g.setFont (juce::Font (21.0f, juce::Font::bold));
    g.drawText ("NAMPlayer", 16, 6, 180, 26, juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff8c96a6));
    g.setFont (juce::Font (11.0f));
    g.drawText ("Amp+Cab NAM Library  |  Drag & Drop  |  NadIR-Style Browser", 16, 30, 380, 18, juce::Justification::centredLeft);

    // Meters
    auto drawMeter = [&] (int x, const char* lbl, float val)
    {
        g.setColour (juce::Colour (0xffcfd6e0));
        g.setFont (juce::Font (9.5f, juce::Font::bold));
        g.drawText (lbl, x, 8, 90, 12, juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xff0b0d11));
        g.fillRoundedRectangle (static_cast<float> (x), 22.0f, 108.0f, 12.0f, 3.0f);
        const float w = juce::jlimit (0.0f, 1.0f, val) * 108.0f;
        g.setColour (val > 0.92f ? juce::Colours::red : (val > 0.6f ? juce::Colours::orange : juce::Colour (0xff3fb950)));
        g.fillRoundedRectangle (static_cast<float> (x), 22.0f, w, 12.0f, 3.0f);
    };
    drawMeter (560, "IN",    dispIn);
    drawMeter (684, "OUT L", dispOutL);
    drawMeter (808, "OUT R", dispOutR);

    const bool gateOpen = processor.meterGateOpen.load();
    g.setColour (gateOpen ? juce::Colour (0xff3fb950) : juce::Colour (0xff555c68));
    g.fillEllipse (934.0f, 21.0f, 14.0f, 14.0f);
    g.setColour (juce::Colour (0xffcfd6e0));
    g.setFont (juce::Font (9.0f, juce::Font::bold));
    g.drawText ("GATE", 922, 36, 38, 12, juce::Justification::centred);

    // Panels
    auto panel = [&] (int x, int y, int w, int h, const char* title)
    {
        g.setColour (juce::Colour (0xff191e27));
        g.fillRoundedRectangle (static_cast<float> (x), static_cast<float> (y),
                                static_cast<float> (w), static_cast<float> (h), 8.0f);
        g.setColour (juce::Colour (0xff2b3342));
        g.drawRoundedRectangle (static_cast<float> (x), static_cast<float> (y),
                                static_cast<float> (w), static_cast<float> (h), 8.0f, 1.0f);
        g.setColour (juce::Colour (0xffffb84d));
        g.setFont (juce::Font (11.0f, juce::Font::bold));
        g.drawText (title, x + 12, y + 6, w - 24, 16, juce::Justification::centredLeft);
    };

    panel (12,  64,  420, 574, "NAM LIBRARY (DOUBLE-CLICK TO LOAD)");
    panel (444, 64,  524, 88,  "ACTIVE PROFILE & A / B COMPARE");
    panel (444, 162, 524, 108, "INPUT / NOISE GATE / AUTO-NORM");
    panel (444, 280, 524, 192, "TONE STACK (BASS / MID / TREBLE) & HPF / LPF");
    panel (444, 480, 524, 96,  "STEREO DOUBLER / PAN / OUTPUT");
    panel (444, 584, 524, 54,  "OPTIONAL DI IR (LEAVE OFF FOR AMP+CAB)");
}

void NAMPlayerAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    if (! isDraggingFiles)
        return;

    g.fillAll (juce::Colour (0xaa0e1218));
    g.setColour (juce::Colour (0xffffb84d));
    g.drawRoundedRectangle (16.0f, 16.0f, static_cast<float> (getWidth() - 32),
                            static_cast<float> (getHeight() - 32), 14.0f, 3.0f);
    g.setFont (juce::Font (24.0f, juce::Font::bold));
    g.drawText ("Drop .nam files or folders here", getLocalBounds(), juce::Justification::centred);
}

void NAMPlayerAudioProcessorEditor::resized()
{
    // Top bar SR badge
    srBadgeLbl.setBounds (466, 16, 76, 22);

    // ---- Left Panel: Browser ----
    folderBox.setBounds (24, 90, 304, 26);
    importBtn.setBounds (334, 90, 86, 26);

    searchBox.setBounds (24, 124, 294, 26);
    favBtn.setBounds    (324, 124, 46, 26);
    delBtn.setBounds    (374, 124, 46, 26);

    namList.setBounds     (24, 158, 396, 452);
    libCountLbl.setBounds (24, 614, 396, 18);

    // ---- Right Panel ----
    activeNamLbl.setBounds (458, 88, 356, 26);
    btnA.setBounds         (820, 88, 40,  26);
    btnB.setBounds         (864, 88, 40,  26);
    btnCopyAB.setBounds    (908, 88, 46,  26);
    statusLbl.setBounds    (458, 120, 496, 22);

    auto row = [] (juce::Slider& s, juce::Label& l, int x, int y, int w)
    {
        l.setBounds (x, y, w, 14);
        s.setBounds (x, y + 14, w, 24);
    };

    row (inputSlider, inputLbl, 458, 188, 240);
    row (ngSlider,    ngLbl,    714, 188, 240);
    autoNormBtn.setBounds (458, 236, 160, 22);

    eqOnBtn.setBounds (880, 285, 76, 20);
    row (bassSlider, bassLbl, 458, 306, 496);
    row (midSlider,  midLbl,  458, 344, 496);
    row (trebSlider, trebLbl, 458, 382, 496);
    row (hpfSlider,  hpfLbl,  458, 424, 240);
    row (lpfSlider,  lpfLbl,  714, 424, 240);

    stereoBox.setBounds      (458, 506, 94,  24);
    doublerBtn.setBounds     (560, 506, 82,  24);
    row (dblDelaySlider, dblDelayLbl, 652, 498, 302);
    row (panSlider,      panLbl,      458, 534, 240);
    row (outputSlider,   outputLbl,   714, 534, 240);

    loadIrBtn.setBounds   (458, 608, 118, 22);
    clearIrBtn.setBounds  (582, 608, 54,  22);
    irStatusLbl.setBounds (644, 608, 312, 22);
}
