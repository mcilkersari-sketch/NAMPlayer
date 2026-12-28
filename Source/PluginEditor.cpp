#include "PluginProcessor.h"
#include "PluginEditor.h"

NAMPlayerContent::NAMPlayerContent (NAMPlayerAudioProcessor& p)
    : processor (p)
{
    setLookAndFeel (&metalLnf);
    setSize (980, 762);

    // ---- NAM Library Controls ----
    addAndMakeVisible (folderBox);
    folderBox.onChange = [this] { refreshList(); };

    addAndMakeVisible (searchBox);
    searchBox.setTextToShowWhenEmpty ("Search NAM...", juce::Colour (0xff78808a));
    searchBox.onTextChange = [this] { refreshList(); };

    addAndMakeVisible (importBtn);
    importBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Select NAM files", juce::File(), "*.nam");
        fileChooser->launchAsync (
            juce::FileBrowserComponent::openMode
                | juce::FileBrowserComponent::canSelectFiles
                | juce::FileBrowserComponent::canSelectMultipleItems,
            [this] (const juce::FileChooser& fc)
            {
                juce::StringArray paths;
                for (const auto& r : fc.getResults())
                    paths.add (r.getFullPathName());
                if (paths.size() > 0)
                {
                    const int added = processor.getLibrary().importPaths (paths);
                    refreshFolders();
                    refreshList();
                    statusLabel.setText (juce::String (added) + " NAM imported", juce::dontSendNotification);
                }
            });
    };

    addAndMakeVisible (favBtn);
    favBtn.onClick = [this]
    {
        const int row = namList.getSelectedRow();
        if (row >= 0 && row < static_cast<int> (filteredItems.size()))
        {
            processor.getLibrary().toggleFavoriteByPath (filteredItems[static_cast<size_t> (row)].filePath);
            refreshList();
        }
    };

    addAndMakeVisible (loadRBtn);
    loadRBtn.onClick = [this]
    {
        const int row = namList.getSelectedRow();
        if (row >= 0 && row < static_cast<int> (filteredItems.size()))
        {
            const auto& item = filteredItems[static_cast<size_t> (row)];
            processor.loadNamFileR (juce::File (item.filePath));
            updateActiveLabels();
        }
    };

    addAndMakeVisible (delBtn);
    delBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff4d181e));
    delBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffffb3ba));
    delBtn.onClick = [this]
    {
        const int row = namList.getSelectedRow();
        if (row >= 0 && row < static_cast<int> (filteredItems.size()))
        {
            const auto path = filteredItems[static_cast<size_t> (row)].filePath;
            if (path == processor.getActiveNamPath())
                processor.clearNam();
            if (path == processor.getActiveNamPathR())
                processor.clearNamR();
            processor.getLibrary().deleteByPath (path);
            refreshFolders();
            refreshList();
            updateActiveLabels();
        }
    };

    addAndMakeVisible (namList);
    namList.setModel (this);
    namList.setRowHeight (24);
    namList.setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff0e1013));
    namList.setColour (juce::ListBox::outlineColourId, juce::Colour (0xff2b3038));

    addAndMakeVisible (libCountLabel);
    libCountLabel.setFont (juce::FontOptions (11.5f));
    libCountLabel.setColour (juce::Label::textColourId, juce::Colour (0xff9098a3));

    // ---- Foldered IR Library Controls ----
    addAndMakeVisible (irFolderBox);
    irFolderBox.onChange = [this] { refreshIrList(); };

    addAndMakeVisible (importIrBtn);
    importIrBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Select Cabinet IR (.wav) files", juce::File(), "*.wav");
        fileChooser->launchAsync (
            juce::FileBrowserComponent::openMode
                | juce::FileBrowserComponent::canSelectFiles
                | juce::FileBrowserComponent::canSelectMultipleItems,
            [this] (const juce::FileChooser& fc)
            {
                juce::StringArray paths;
                for (const auto& r : fc.getResults())
                    paths.add (r.getFullPathName());
                if (paths.size() > 0)
                {
                    const int added = processor.getIrLibrary().importPaths (paths);
                    refreshIrFolders();
                    refreshIrList();
                    statusLabel.setText (juce::String (added) + " IR imported", juce::dontSendNotification);
                }
            });
    };

    addAndMakeVisible (delIrBtn);
    delIrBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff4d181e));
    delIrBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffffb3ba));
    delIrBtn.onClick = [this]
    {
        const int row = irList.getSelectedRow();
        if (row >= 0 && row < static_cast<int> (filteredIrItems.size()))
        {
            const auto path = filteredIrItems[static_cast<size_t> (row)].filePath;
            if (path == processor.getIrPath())
                processor.clearIr (true);
            processor.getIrLibrary().deleteByPath (path);
            refreshIrFolders();
            refreshIrList();
            updateActiveLabels();
        }
    };

    addAndMakeVisible (clearIrBtn);
    clearIrBtn.onClick = [this]
    {
        processor.clearIr (true);
        updateActiveLabels();
    };

    addAndMakeVisible (irList);
    irList.setModel (&irListModel);
    irList.setRowHeight (22);
    irList.setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff0e1013));
    irList.setColour (juce::ListBox::outlineColourId, juce::Colour (0xff2b3038));

    addAndMakeVisible (irCountLabel);
    irCountLabel.setFont (juce::FontOptions (11.5f));
    irCountLabel.setColour (juce::Label::textColourId, juce::Colour (0xff9098a3));

    // ---- Active Profile + Head/Full Badge + A/B + Snapshots ----
    addAndMakeVisible (activeNamLabel);
    activeNamLabel.setFont (juce::FontOptions (15.5f, juce::Font::bold));
    activeNamLabel.setColour (juce::Label::textColourId, juce::Colour (0xfff0f2f5));

    addAndMakeVisible (activeNamRLabel);
    activeNamRLabel.setFont (juce::FontOptions (11.5f));
    activeNamRLabel.setColour (juce::Label::textColourId, juce::Colour (0xff9aa3ad));

    addAndMakeVisible (headBadgeBtn);
    headBadgeBtn.onClick = [this]
    {
        processor.toggleActiveNamHeadOnly();
        refreshList();
        updateActiveLabels();
    };

    addAndMakeVisible (clearRBtn);
    clearRBtn.onClick = [this]
    {
        processor.clearNamR();
        updateActiveLabels();
    };

    addAndMakeVisible (btnA);
    addAndMakeVisible (btnB);
    addAndMakeVisible (btnCopyAB);
    btnA.onClick = [this] { processor.switchAB (false); updateABButtons(); refreshList(); updateActiveLabels(); };
    btnB.onClick = [this] { processor.switchAB (true);  updateABButtons(); refreshList(); updateActiveLabels(); };
    btnCopyAB.onClick = [this] { processor.copyActiveToOtherAB(); };

    addAndMakeVisible (snapBox);
    snapBox.setEditableText (true);
    snapBox.setTextWhenNothingSelected ("Snapshot name...");
    snapBox.onChange = [this]
    {
        const int id = snapBox.getSelectedId();
        if (id > 0)
        {
            processor.loadSnapshot (snapBox.getText());
            updateActiveLabels();
        }
    };

    addAndMakeVisible (snapSaveBtn);
    snapSaveBtn.onClick = [this]
    {
        const juce::String name = snapBox.getText().trim();
        if (name.isNotEmpty())
        {
            processor.saveSnapshot (name);
            refreshSnapshots();
            snapBox.setText (name, juce::dontSendNotification);
        }
    };

    addAndMakeVisible (snapDelBtn);
    snapDelBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff4d181e));
    snapDelBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffffb3ba));
    snapDelBtn.onClick = [this]
    {
        const juce::String name = snapBox.getText().trim();
        if (name.isNotEmpty() && processor.deleteSnapshot (name))
        {
            refreshSnapshots();
            snapBox.setText ({}, juce::dontSendNotification);
        }
    };

    addAndMakeVisible (statusLabel);
    statusLabel.setFont (juce::FontOptions (11.5f));
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff9aa3ad));

    // ---- Input / Boss NS-2 Noise Suppressor / Limiter ----
    inputKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    inputKnob.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 18);
    inputKnob.setTextValueSuffix (" dB");
    inputKnob.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffe6e9ed));
    inputKnob.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    inputKnob.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0e1013));
    addAndMakeVisible (inputKnob);
    inputLbl.setText ("IN LVL", juce::dontSendNotification);
    inputLbl.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    inputLbl.setColour (juce::Label::textColourId, juce::Colour (0xffb8c0ca));
    addAndMakeVisible (inputLbl);
    addAndMakeVisible (autoNormBtn);
    addAndMakeVisible (limiterBtn);

    setupKnob (ngThreshKnob, ngThreshLbl, "THRESH", "");
    ngThreshKnob.textFromValueFunction = [] (double v)
    {
        return v <= -99.5 ? juce::String ("OFF") : juce::String (v, 1) + " dB";
    };
    ngThreshKnob.updateText();

    setupKnob (ngDecayKnob, ngDecayLbl, "DECAY", " ms");

    ngModeLbl.setText ("MODE", juce::dontSendNotification);
    ngModeLbl.setJustificationType (juce::Justification::centred);
    ngModeLbl.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    ngModeLbl.setColour (juce::Label::textColourId, juce::Colour (0xffb8c0ca));
    addAndMakeVisible (ngModeLbl);

    ngModeBox.addItem ("REDUCTION", 1);
    ngModeBox.addItem ("MUTE", 2);
    addAndMakeVisible (ngModeBox);

    // ---- Tone Stack: 5 Metal Rotary Knobs ----
    addAndMakeVisible (eqOnBtn);
    setupKnob (bassKnob, bassLbl, "BASS",   " dB");
    setupKnob (midKnob,  midLbl,  "MID",    " dB");
    setupKnob (trebKnob, trebLbl, "TREBLE", " dB");
    setupKnob (hpfKnob,  hpfLbl,  "HPF",    " Hz");
    setupKnob (lpfKnob,  lpfLbl,  "LPF",    " Hz");

    // ---- Stereo / Doubler / Dual-NAM / Pan / Output ----
    stereoBox.addItem ("MONO", 1);
    stereoBox.addItem ("STEREO", 2);
    addAndMakeVisible (stereoBox);
    addAndMakeVisible (doublerBtn);
    addAndMakeVisible (dualNamBtn);

    doublerBtn.onClick = [this]
    {
        if (doublerBtn.getToggleState())
            stereoBox.setSelectedId (2, juce::sendNotificationSync);
        else if (! dualNamBtn.getToggleState())
            stereoBox.setSelectedId (1, juce::sendNotificationSync);
    };
    dualNamBtn.onClick = [this]
    {
        if (dualNamBtn.getToggleState())
            stereoBox.setSelectedId (2, juce::sendNotificationSync);
        else if (! doublerBtn.getToggleState())
            stereoBox.setSelectedId (1, juce::sendNotificationSync);
    };

    setupSlider (dblDelaySlider, dblDelayLbl, "DBL DELAY", " ms");
    setupSlider (panSlider,      panLbl,      "PAN",       " %");
    outKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    outKnob.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 18);
    outKnob.setTextValueSuffix (" dB");
    outKnob.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffe6e9ed));
    outKnob.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    outKnob.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0e1013));
    addAndMakeVisible (outKnob);
    outLbl.setText ("OUT LVL", juce::dontSendNotification);
    outLbl.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    outLbl.setColour (juce::Label::textColourId, juce::Colour (0xffb8c0ca));
    addAndMakeVisible (outLbl);

    // ---- IR Toggle & Status ----
    addAndMakeVisible (irOnBtn);
    irOnBtn.onClick = [this]
    {
        processor.setActiveNamIrEnabled (irOnBtn.getToggleState());
        updateActiveLabels();
    };
    addAndMakeVisible (irStatusLabel);
    irStatusLabel.setFont (juce::FontOptions (12.0f));
    irStatusLabel.setColour (juce::Label::textColourId, juce::Colour (0xffc4cbd4));

    // ---- APVTS Attachments ----
    auto& a = processor.apvts;
    inputAtt    = std::make_unique<SliderAtt> (a, "input",     inputKnob);
    ngAtt       = std::make_unique<SliderAtt> (a, "ng",        ngThreshKnob);
    ngDecayAtt  = std::make_unique<SliderAtt> (a, "ngDecay",   ngDecayKnob);
    ngModeAtt   = std::make_unique<ComboAtt>  (a, "ngMode",    ngModeBox);
    autoNormAtt = std::make_unique<ButtonAtt> (a, "autoNorm",  autoNormBtn);
    limiterAtt  = std::make_unique<ButtonAtt> (a, "limiterOn", limiterBtn);
    eqOnAtt     = std::make_unique<ButtonAtt> (a, "eqOn",      eqOnBtn);
    bassAtt     = std::make_unique<SliderAtt> (a, "bass",      bassKnob);
    midAtt      = std::make_unique<SliderAtt> (a, "mid",       midKnob);
    trebAtt     = std::make_unique<SliderAtt> (a, "treble",    trebKnob);
    hpfAtt      = std::make_unique<SliderAtt> (a, "hpf",       hpfKnob);
    lpfAtt      = std::make_unique<SliderAtt> (a, "lpf",       lpfKnob);
    stereoAtt   = std::make_unique<ComboAtt>  (a, "stereo",    stereoBox);
    doublerAtt  = std::make_unique<ButtonAtt> (a, "doubler",   doublerBtn);
    dualNamAtt  = std::make_unique<ButtonAtt> (a, "dualNam",   dualNamBtn);
    irOnAtt     = std::make_unique<ButtonAtt> (a, "irOn",      irOnBtn);
    dblDelayAtt = std::make_unique<SliderAtt> (a, "dblDelay",  dblDelaySlider);
    panAtt      = std::make_unique<SliderAtt> (a, "pan",       panSlider);
    outAtt      = std::make_unique<SliderAtt> (a, "output",    outKnob);

    // Double-click defaults
    inputKnob.setDoubleClickReturnValue (true, 0.0);
    ngThreshKnob.setDoubleClickReturnValue (true, -100.0);
    ngDecayKnob.setDoubleClickReturnValue  (true, 180.0);
    bassKnob.setDoubleClickReturnValue    (true, 0.0);
    midKnob.setDoubleClickReturnValue     (true, 0.0);
    trebKnob.setDoubleClickReturnValue    (true, 0.0);
    hpfKnob.setDoubleClickReturnValue     (true, 40.0);
    lpfKnob.setDoubleClickReturnValue     (true, 14000.0);
    panSlider.setDoubleClickReturnValue   (true, 0.0);
    outKnob.setDoubleClickReturnValue   (true, 0.0);

    refreshFolders();
    refreshList();
    refreshIrFolders();
    refreshIrList();
    refreshSnapshots();
    updateActiveLabels();
    updateABButtons();
    startTimerHz (24);
}

NAMPlayerContent::~NAMPlayerAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void NAMPlayerContent::setupSlider (juce::Slider& s, juce::Label& l,
                                                 const juce::String& text, const juce::String& suffix)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 68, 20);
    s.setTextValueSuffix (suffix);
    s.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffe8eaed));
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (s);

    l.setText (text, juce::dontSendNotification);
    l.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    l.setColour (juce::Label::textColourId, juce::Colour (0xff9fa8b3));
    addAndMakeVisible (l);
}

void NAMPlayerContent::setupKnob (juce::Slider& s, juce::Label& l,
                                               const juce::String& text, const juce::String& suffix)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    s.setTextValueSuffix (suffix);
    s.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffe6e9ed));
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0e1013));
    addAndMakeVisible (s);

    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    l.setColour (juce::Label::textColourId, juce::Colour (0xffb8c0ca));
    addAndMakeVisible (l);
}

// ---- Drag & Drop (Auto-routes .nam to NAM Library, .wav to IR Library) ----
bool NAMPlayerContent::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        juce::File file (f);
        if (file.isDirectory() || file.hasFileExtension (".nam") || file.hasFileExtension (".wav"))
            return true;
    }
    return false;
}

void NAMPlayerContent::filesDropped (const juce::StringArray& files, int, int)
{
    const int namsAdded = processor.getLibrary().importPaths (files);
    const int irsAdded  = processor.getIrLibrary().importPaths (files);

    if (namsAdded > 0)
    {
        refreshFolders();
        refreshList();
    }
    if (irsAdded > 0)
    {
        refreshIrFolders();
        refreshIrList();
    }

    if (namsAdded > 0 && irsAdded > 0)
        statusLabel.setText (juce::String (namsAdded) + " NAM, " + juce::String (irsAdded) + " IR added", juce::dontSendNotification);
    else if (namsAdded > 0)
        statusLabel.setText (juce::String (namsAdded) + " NAM added", juce::dontSendNotification);
    else if (irsAdded > 0)
        statusLabel.setText (juce::String (irsAdded) + " IR added", juce::dontSendNotification);
}

// ---- NAM Library List ----
void NAMPlayerContent::refreshFolders()
{
    const int prevId = folderBox.getSelectedId();
    folderBox.clear (juce::dontSendNotification);
    folderBox.addItem ("All Folders", 1);
    folderBox.addItem ("* Favorites", 2);
    folderBox.addItem ("[HEAD] Amp Only", 3);
    folderBox.addItem ("[FULL] Full Rig", 4);

    const auto folders = processor.getLibrary().getFolders();
    int id = 10;
    for (const auto& f : folders)
        folderBox.addItem (f, id++);

    if (prevId >= 1 && prevId < id)
        folderBox.setSelectedId (prevId, juce::dontSendNotification);
    else
        folderBox.setSelectedId (1, juce::dontSendNotification);
}

void NAMPlayerContent::refreshList()
{
    juce::String filter;
    const int id = folderBox.getSelectedId();
    if (id == 2)      filter = "__FAV__";
    else if (id == 3) filter = "__HEAD__";
    else if (id == 4) filter = "__FULL__";
    else if (id >= 10) filter = folderBox.getText();

    filteredItems = processor.getLibrary().getFiltered (filter, searchBox.getText());
    namList.updateContent();
    namList.repaint();

    libCountLabel.setText (juce::String (filteredItems.size()) + " / "
                               + juce::String (processor.getLibrary().getTotalCount()) + " NAMs",
                           juce::dontSendNotification);
}

int NAMPlayerContent::getNumRows()
{
    return static_cast<int> (filteredItems.size());
}

void NAMPlayerContent::paintListBoxItem (int row, juce::Graphics& g,
                                                      int width, int height, bool selected)
{
    if (row < 0 || row >= static_cast<int> (filteredItems.size())) return;
    const auto& it = filteredItems[static_cast<size_t> (row)];
    const bool isActiveL = (it.filePath == processor.getActiveNamPath());
    const bool isActiveR = (it.filePath == processor.getActiveNamPathR());

    if (selected)
        g.fillAll (juce::Colour (0xff2b171b));
    else if (isActiveL)
        g.fillAll (juce::Colour (0xff1d2129));
    else if (row % 2 == 1)
        g.fillAll (juce::Colour (0xff12151a));

    if (isActiveL)
    {
        g.setColour (juce::Colour (0xffd62839));
        g.fillRect (0, 0, 3, height);
    }
    else if (isActiveR)
    {
        g.setColour (juce::Colour (0xff4ea1ff));
        g.fillRect (0, 0, 3, height);
    }

    const juce::String prefix = it.favorite ? "* " : "";
    g.setFont (juce::FontOptions (12.5f, isActiveL ? juce::Font::bold : juce::Font::plain));
    g.setColour (isActiveL ? juce::Colour (0xffff5c6c) : juce::Colour (0xffe0e4ea));
    g.drawText (prefix + it.name, 10, 0, width - 140, height, juce::Justification::centredLeft, true);

    // Subtle HEAD / FULL badge
    const juce::String tag = it.isHeadOnly ? "HEAD" : "FULL";
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    g.setColour (it.isHeadOnly ? juce::Colour (0xffff5c6c) : juce::Colour (0xff67707c));
    g.drawText (tag, width - 128, 0, 36, height, juce::Justification::centredRight);

    g.setFont (juce::FontOptions (10.5f));
    g.setColour (juce::Colour (0xff6d7682));
    g.drawText (it.folder, width - 88, 0, 82, height, juce::Justification::centredRight, true);
}

void NAMPlayerContent::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row < 0 || row >= static_cast<int> (filteredItems.size())) return;
    const auto& it = filteredItems[static_cast<size_t> (row)];
    if (processor.loadNamFile (juce::File (it.filePath), true))
    {
        updateActiveLabels();
        namList.repaint();
    }
}

// ---- IR Library List ----
void NAMPlayerContent::refreshIrFolders()
{
    const int prevId = irFolderBox.getSelectedId();
    irFolderBox.clear (juce::dontSendNotification);
    irFolderBox.addItem ("All IRs", 1);

    const auto folders = processor.getIrLibrary().getFolders();
    int id = 10;
    for (const auto& f : folders)
        irFolderBox.addItem (f, id++);

    if (prevId >= 1 && prevId < id)
        irFolderBox.setSelectedId (prevId, juce::dontSendNotification);
    else
        irFolderBox.setSelectedId (1, juce::dontSendNotification);
}

void NAMPlayerContent::refreshIrList()
{
    juce::String filter;
    if (irFolderBox.getSelectedId() >= 10)
        filter = irFolderBox.getText();

    filteredIrItems = processor.getIrLibrary().getFiltered (filter);
    irList.updateContent();
    irList.repaint();

    irCountLabel.setText (juce::String (filteredIrItems.size()) + " / "
                              + juce::String (processor.getIrLibrary().getTotalCount()) + " IRs",
                          juce::dontSendNotification);
}

void NAMPlayerContent::IrListModel::paintListBoxItem (int row, juce::Graphics& g,
                                                                   int width, int height, bool selected)
{
    if (row < 0 || row >= static_cast<int> (owner.filteredIrItems.size())) return;
    const auto& it = owner.filteredIrItems[static_cast<size_t> (row)];
    const bool isActive = (it.filePath == owner.processor.getIrPath());

    if (selected)
        g.fillAll (juce::Colour (0xff2b171b));
    else if (isActive)
        g.fillAll (juce::Colour (0xff1d2129));
    else if (row % 2 == 1)
        g.fillAll (juce::Colour (0xff12151a));

    if (isActive)
    {
        g.setColour (juce::Colour (0xffd62839));
        g.fillRect (0, 0, 3, height);
    }

    g.setFont (juce::FontOptions (11.5f, isActive ? juce::Font::bold : juce::Font::plain));
    g.setColour (isActive ? juce::Colour (0xffff5c6c) : juce::Colour (0xffd4dae2));
    g.drawText (it.name, 10, 0, width - 92, height, juce::Justification::centredLeft, true);

    g.setFont (juce::FontOptions (10.0f));
    g.setColour (juce::Colour (0xff6d7682));
    g.drawText (it.folder, width - 82, 0, 76, height, juce::Justification::centredRight, true);
}

void NAMPlayerContent::IrListModel::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row < 0 || row >= static_cast<int> (owner.filteredIrItems.size())) return;
    const auto& it = owner.filteredIrItems[static_cast<size_t> (row)];
    owner.processor.loadIrFile (juce::File (it.filePath), true);
    owner.updateActiveLabels();
    owner.irList.repaint();
}

// ---- Snapshots ----
void NAMPlayerContent::refreshSnapshots()
{
    snapBox.clear (juce::dontSendNotification);
    int id = 1;
    for (const auto& s : processor.getSnapshots().getAll())
        snapBox.addItem (s.name, id++);
}

void NAMPlayerContent::updateActiveLabels()
{
    activeNamLabel.setText ("L: " + processor.getActiveNamName(), juce::dontSendNotification);
    activeNamRLabel.setText ("R: " + processor.getActiveNamNameR(), juce::dontSendNotification);

    const bool head = processor.isActiveNamHeadOnly();
    headBadgeBtn.setButtonText (head ? "HEAD" : "FULL");
    headBadgeBtn.setColour (juce::TextButton::buttonColourId,
                            head ? juce::Colour (0xff8c1925) : juce::Colour (0xff23272e));
    headBadgeBtn.setColour (juce::TextButton::textColourOffId,
                            head ? juce::Colours::white : juce::Colour (0xffa8b0ba));

    const bool irEnabled = processor.apvts.getRawParameterValue ("irOn")->load() > 0.5f;
    if (irEnabled && processor.isIrLoaded())
    {
        irStatusLabel.setText ("Active IR: " + processor.getIrName(), juce::dontSendNotification);
        irStatusLabel.setColour (juce::Label::textColourId, juce::Colour (0xffff6b78));
    }
    else if (irEnabled)
    {
        irStatusLabel.setText ("IR On (pick a .wav from IR list)", juce::dontSendNotification);
        irStatusLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe0b052));
    }
    else
    {
        irStatusLabel.setText ("Off (Full-Rig Amp+Cab Mode)", juce::dontSendNotification);
        irStatusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff78818c));
    }
}

void NAMPlayerContent::updateABButtons()
{
    const bool isB = processor.isSlotB();
    btnA.setColour (juce::TextButton::buttonColourId, isB ? juce::Colour (0xff23272e) : juce::Colour (0xffb01e2b));
    btnA.setColour (juce::TextButton::textColourOffId, isB ? juce::Colour (0xffd8dce0) : juce::Colours::white);
    btnB.setColour (juce::TextButton::buttonColourId, isB ? juce::Colour (0xffb01e2b) : juce::Colour (0xff23272e));
    btnB.setColour (juce::TextButton::textColourOffId, isB ? juce::Colours::white : juce::Colour (0xffd8dce0));
}

void NAMPlayerContent::timerCallback()
{
    auto smooth = [] (float cur, float target) { return target > cur ? target : cur * 0.84f; };
    dispIn   = smooth (dispIn,   processor.meterIn.load());
    dispOutL = smooth (dispOutL, processor.meterOutL.load());
    dispOutR = smooth (dispOutR, processor.meterOutR.load());
    dispGateOpen     = processor.meterGateOpen.load();
    dispGateReducing = processor.meterGateReducing.load();
    dispGateMuted    = processor.meterGateMuted.load();
    dispLimGrDb      = processor.meterLimGrDb.load();

    statusLabel.setText (processor.getStatusText(), juce::dontSendNotification);
    updateActiveLabels();
    repaint (440, 0, 540, 52);
    repaint (696, 266, 270, 140);
}

void NAMPlayerContent::paint (juce::Graphics& g)
{
    // Obsidian metal background gradient
    juce::ColourGradient bgGrad (juce::Colour (0xff16191e), 0.0f, 0.0f,
                                 juce::Colour (0xff0b0c0f), 0.0f, static_cast<float> (getHeight()), false);
    g.setGradientFill (bgGrad);
    g.fillAll();

    // Top metal header bar (with IN / OUT Level knobs right under meters)
    juce::ColourGradient hdrGrad (juce::Colour (0xff23272e), 0.0f, 0.0f,
                                  juce::Colour (0xff111317), 0.0f, 108.0f, false);
    g.setGradientFill (hdrGrad);
    g.fillRect (0, 0, getWidth(), 108);
    g.setColour (juce::Colour (0xffb01e2b));
    g.fillRect (0, 106, getWidth(), 2);

    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.setColour (juce::Colour (0xfff2f4f7));
    g.drawText ("NAM", 18, 34, 52, 30, juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xffd62839));
    g.drawText ("PLAYER", 70, 34, 110, 30, juce::Justification::centredLeft);

    // Sample rate badge
    const double sr = processor.getCurrentSampleRate();
    const bool srOk = std::fabs (sr - 48000.0) < 10.0;
    g.setColour (srOk ? juce::Colour (0xff153020) : juce::Colour (0xff42181c));
    g.fillRoundedRectangle (444.0f, 38.0f, 86.0f, 24.0f, 4.0f);
    g.setColour (srOk ? juce::Colour (0xff31c475) : juce::Colour (0xffff5c6c));
    g.drawRoundedRectangle (444.0f, 38.0f, 86.0f, 24.0f, 4.0f, 1.0f);
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText (juce::String (sr / 1000.0, 1) + " kHz", 444, 38, 86, 24, juce::Justification::centred);

    // Meters
    auto drawMeter = [&] (const juce::String& name, float level, int x)
    {
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (juce::Colour (0xff8a939e));
        g.drawText (name, x, 9, 92, 12, juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xff0a0b0d));
        g.fillRoundedRectangle (static_cast<float> (x), 24.0f, 92.0f, 11.0f, 2.0f);

        const float db = juce::Decibels::gainToDecibels (level, -60.0f);
        const float norm = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (norm > 0.92f ? juce::Colour (0xffff3344)
                                   : (norm > 0.72f ? juce::Colour (0xffd62839) : juce::Colour (0xff586575)));
        g.fillRoundedRectangle (static_cast<float> (x), 24.0f, 92.0f * norm, 11.0f, 2.0f);
    };
    drawMeter ("IN",    dispIn,   548);
    drawMeter ("OUT L", dispOutL, 650);
    drawMeter ("OUT R", dispOutR, 752);

    // Gate LED
    g.setColour (dispGateOpen ? juce::Colour (0xff2bd97c) : juce::Colour (0xff482024));
    g.fillEllipse (868.0f, 17.0f, 14.0f, 14.0f);
    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
    g.setColour (juce::Colour (0xff8a939e));
    g.drawText ("GATE", 856, 33, 38, 12, juce::Justification::centred);

    // Limiter LED (lights crimson when compressing)
    const bool limActive = (dispLimGrDb < -0.3f);
    g.setColour (limActive ? juce::Colour (0xffff3344) : juce::Colour (0xff262a31));
    g.fillEllipse (918.0f, 17.0f, 14.0f, 14.0f);
    g.setColour (juce::Colour (0xff8a939e));
    g.drawText ("LIM", 906, 33, 38, 12, juce::Justification::centred);

    // Brushed steel panels
    auto drawPanel = [&] (int x, int y, int w, int h, const juce::String& title)
    {
        juce::ColourGradient pGrad (juce::Colour (0xff1a1d23), static_cast<float> (x), static_cast<float> (y),
                                    juce::Colour (0xff121418), static_cast<float> (x), static_cast<float> (y + h), false);
        g.setGradientFill (pGrad);
        g.fillRoundedRectangle (static_cast<float> (x), static_cast<float> (y),
                                static_cast<float> (w), static_cast<float> (h), 6.0f);
        g.setColour (juce::Colour (0xff313640));
        g.drawRoundedRectangle (static_cast<float> (x), static_cast<float> (y),
                                static_cast<float> (w), static_cast<float> (h), 6.0f, 1.0f);
        g.setColour (juce::Colour (0xffb01e2b));
        g.fillRect (x + 12, y + 26, 26, 2);

        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.setColour (juce::Colour (0xffcfd5dc));
        g.drawText (title, x + 12, y + 7, w - 24, 18, juce::Justification::centredLeft);
    };

    // Left column
    drawPanel (14, 120, 412, 404, "NAM LIBRARY");
    drawPanel (14, 536, 412, 212, "CABINET IR LIBRARY");

    // Right column
    drawPanel (440, 120, 526, 134, "ACTIVE PROFILES  /  A-B  /  SNAPSHOTS");
    drawPanel (440, 266, 246, 138, "UTILITY  /  LIMITER");
    drawPanel (696, 266, 270, 138, "BOSS NS-2  NOISE SUPPRESSOR");

    // Boss NS-2 LED (Reduction / Mute)
    g.setColour (dispGateMuted ? juce::Colour (0xffff1e30)
                               : (dispGateReducing ? juce::Colour (0xffe85d22) : juce::Colour (0xff232830)));
    g.fillEllipse (936.0f, 278.0f, 12.0f, 12.0f);
    g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
    g.setColour (juce::Colour (0xff9aa3ad));
    g.drawText (dispGateMuted ? "MUTE" : "RED", 896, 277, 36, 14, juce::Justification::centredRight);

    drawPanel (440, 416, 526, 152, "TONE STACK");
    drawPanel (440, 580, 526, 104, "STEREO  /  DUAL-NAM  /  DOUBLER  /  PAN");
    drawPanel (440, 696, 526,  52, "CABINET IR");
}

void NAMPlayerContent::resized()
{
    // ---- Top Header IN / OUT Level Knobs (directly beneath IN / OUT meters) ----
    inputLbl.setBounds  (548, 42, 48, 12);
    inputKnob.setBounds (546, 54, 100, 46);

    outLbl.setBounds    (668, 42, 54, 12);
    outKnob.setBounds   (666, 54, 100, 46);

    // ---- Left Top: NAM Library ----
    folderBox.setBounds (26, 154, 294, 26);
    importBtn.setBounds (326, 154, 86, 26);

    searchBox.setBounds (26, 188, 224, 24);
    favBtn.setBounds    (256, 188, 48, 24);
    loadRBtn.setBounds  (310, 188, 50, 24);
    delBtn.setBounds    (366, 188, 46, 24);

    namList.setBounds       (26, 220, 386, 270);
    libCountLabel.setBounds (26, 496, 220, 18);

    // ---- Left Bottom: Foldered IR Library ----
    irFolderBox.setBounds (26, 570, 194, 24);
    importIrBtn.setBounds (226, 570, 62, 24);
    delIrBtn.setBounds    (294, 570, 54, 24);
    clearIrBtn.setBounds  (354, 570, 58, 24);

    irList.setBounds       (26, 602, 386, 114);
    irCountLabel.setBounds (26, 722, 220, 18);

    // ---- Right 1: Active Profiles + A/B + Snapshots ----
    activeNamLabel.setBounds  (454, 152, 296, 24);
    headBadgeBtn.setBounds    (754, 153, 56, 22);
    btnA.setBounds            (822, 152, 40, 24);
    btnB.setBounds            (866, 152, 40, 24);
    btnCopyAB.setBounds       (910, 152, 44, 24);

    activeNamRLabel.setBounds (454, 180, 296, 20);
    clearRBtn.setBounds       (754, 180, 32, 20);

    snapBox.setBounds     (454, 208, 342, 24);
    snapSaveBtn.setBounds (804, 208, 72, 24);
    snapDelBtn.setBounds  (882, 208, 72, 24);
    statusLabel.setBounds (454, 234, 500, 16);

    // ---- Right 2A: Utility / Auto-Norm / Limiter ----
    autoNormBtn.setBounds (454, 314, 180, 26);
    limiterBtn.setBounds  (454, 348, 200, 26);

    // ---- Right 2B: Boss NS-2 Noise Suppressor (Knobs + Mode) ----
    ngThreshLbl.setBounds  (706, 298, 74, 15);
    ngThreshKnob.setBounds (706, 314, 74, 78);

    ngDecayLbl.setBounds   (788, 298, 74, 15);
    ngDecayKnob.setBounds  (788, 314, 74, 78);

    ngModeLbl.setBounds    (870, 320, 84, 15);
    ngModeBox.setBounds    (870, 338, 84, 26);

    // ---- Right 3: Tone Stack (5 Metal Rotary Knobs) ----
    eqOnBtn.setBounds (884, 422, 70, 20);

    const int knobY = 450;
    const int knobW = 86;
    const int knobH = 88;
    const int gap   = 15;
    int kx = 458;

    auto placeKnob = [&] (juce::Slider& s, juce::Label& l)
    {
        l.setBounds (kx, knobY - 2, knobW, 16);
        s.setBounds (kx, knobY + 14, knobW, knobH);
        kx += knobW + gap;
    };
    placeKnob (bassKnob, bassLbl);
    placeKnob (midKnob,  midLbl);
    placeKnob (trebKnob, trebLbl);
    placeKnob (hpfKnob,  hpfLbl);
    placeKnob (lpfKnob,  lpfLbl);

    // ---- Right 4: Stereo / Doubler / Dual-NAM / Pan ----
    stereoBox.setBounds      (454, 614, 92, 24);
    doublerBtn.setBounds     (554, 614, 82, 24);
    dualNamBtn.setBounds     (640, 614, 88, 24);
    dblDelayLbl.setBounds    (734, 604, 120, 14);
    dblDelaySlider.setBounds (734, 620, 220, 20);

    panLbl.setBounds    (454, 643, 80, 14);
    panSlider.setBounds (454, 659, 500, 20);

    // ---- Right 5: Cabinet IR Bar ----
    irOnBtn.setBounds       (548, 709, 72, 24);
    irStatusLabel.setBounds (624, 709, 328, 24);
}


// =========================================================================
// Resizable + Scrollable Editor Wrapper (fits laptop screens cleanly)
// =========================================================================
NAMPlayerAudioProcessorEditor::NAMPlayerAudioProcessorEditor (NAMPlayerAudioProcessor& p)
    : AudioProcessorEditor (&p),
      content (std::make_unique<NAMPlayerContent> (p))
{
    viewport.setScrollBarsShown (true, true);
    viewport.setScrollBarThickness (10);
    viewport.setViewedComponent (content.get(), false);
    addAndMakeVisible (viewport);

    setResizable (true, true);
    setResizeLimits (560, 420, 1280, 1000);
    setSize (992, 610);
}

NAMPlayerAudioProcessorEditor::~NAMPlayerAudioProcessorEditor()
{
    viewport.setViewedComponent (nullptr, false);
}

void NAMPlayerAudioProcessorEditor::resized()
{
    viewport.setBounds (getLocalBounds());
}
