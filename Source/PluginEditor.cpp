#include "PluginEditor.h"

AetherAIEditor::AetherAIEditor (AetherAIProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setSize (780, 620);

    titleLabel.setText ("AETHER AI // UNIVERSAL VST3 SUB-HOST", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, juce::Colour (0xff38bdf8));
    addAndMakeVisible (titleLabel);

    isolationBadge.setText ("ISOLATED CHANNEL SANDBOX", juce::dontSendNotification);
    isolationBadge.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    isolationBadge.setColour (juce::Label::textColourId, juce::Colour (0xff34d399));
    isolationBadge.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (isolationBadge);

    meterLabel.setText ("IN: -60.0 dB", juce::dontSendNotification);
    meterLabel.setFont (juce::FontOptions (12.0f, juce::Font::plain));
    meterLabel.setColour (juce::Label::textColourId, juce::Colour (0xff94a3b8));
    addAndMakeVisible (meterLabel);

    rescanButton.onClick = [this]()
    {
        processorRef.scanDefaultVst3Folders();
        refreshUIState();
    };
    addAndMakeVisible (rescanButton);

    settingsToggleButton.onClick = [this]()
    {
        showSettings = ! showSettings;
        resized();
    };
    addAndMakeVisible (settingsToggleButton);

    localLlmToggle.setToggleState (processorRef.getUseLocalLLM(), juce::dontSendNotification);
    addChildComponent (localLlmToggle);

    apiKeyEditor.setTextToShowWhenEmpty ("Masukkan Gemini API Key (AIza...)", juce::Colours::grey);
    apiKeyEditor.setPasswordCharacter ('*');
    apiKeyEditor.setText (processorRef.getApiKey(), juce::dontSendNotification);
    addChildComponent (apiKeyEditor);

    endpointEditor.setTextToShowWhenEmpty ("Local LLM URL (http://localhost:1234/v1/chat/completions)", juce::Colours::grey);
    endpointEditor.setText (processorRef.getEndpointUrl(), juce::dontSendNotification);
    addChildComponent (endpointEditor);

    modelEditor.setTextToShowWhenEmpty ("Model (contoh: gemini-2.5-flash)", juce::Colours::grey);
    modelEditor.setText (processorRef.getModelName(), juce::dontSendNotification);
    addChildComponent (modelEditor);

    saveConfigButton.onClick = [this]()
    {
        processorRef.setAIConfig (localLlmToggle.getToggleState(),
                                  apiKeyEditor.getText(),
                                  endpointEditor.getText(),
                                  modelEditor.getText());
        showSettings = false;
        resized();
    };
    addChildComponent (saveConfigButton);

    for (int i = 0; i < AetherAIProcessor::kNumSlots; ++i)
    {
        auto& row = slotUIs[static_cast<size_t>(i)];

        row.slotBadge.setText ("SLOT " + juce::String (i + 1), juce::dontSendNotification);
        row.slotBadge.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        row.slotBadge.setColour (juce::Label::textColourId, juce::Colour (0xffe2e8f0));
        addAndMakeVisible (row.slotBadge);

        row.pluginSelector.setTextWhenNothingSelected ("-- Pilih VST3 Pihak Ketiga atau Klik '...' --");
        row.pluginSelector.onChange = [this, i]()
        {
            int selectedId = slotUIs[static_cast<size_t>(i)].pluginSelector.getSelectedId();
            if (selectedId > 0)
            {
                const auto& list = processorRef.getScannedPlugins();
                int idx = selectedId - 1;
                if (idx >= 0 && idx < list.size())
                {
                    closePluginUIForSlot (i);
                    juce::String err;
                    processorRef.loadPluginIntoSlot (i, list[idx], err);
                }
            }
        };
        addAndMakeVisible (row.pluginSelector);

        row.browseBtn.setTooltip ("Browse file .vst3 manual");
        row.browseBtn.onClick = [this, i]() { browseVst3ForSlot (i); };
        addAndMakeVisible (row.browseBtn);

        row.openGuiBtn.setTooltip ("Buka tampilan asli VST3 ini");
        row.openGuiBtn.onClick = [this, i]() { openPluginUIForSlot (i); };
        addAndMakeVisible (row.openGuiBtn);

        row.bypassBtn.onClick = [this, i]()
        {
            bool nextState = ! processorRef.isSlotBypassed (i);
            processorRef.setSlotBypassed (i, nextState);
            refreshUIState();
        };
        addAndMakeVisible (row.bypassBtn);

        row.clearBtn.setTooltip ("Hapus VST3 dari slot ini");
        row.clearBtn.onClick = [this, i]()
        {
            closePluginUIForSlot (i);
            processorRef.unloadSlot (i);
        };
        addAndMakeVisible (row.clearBtn);
    }

    promptEditor.setMultiLine (true);
    promptEditor.setReturnKeyStartsNewLine (false);
    promptEditor.setTextToShowWhenEmpty ("Ketik perintah suara untuk mengatur SEMUA VST3 di channel ini sekaligus...\nContoh: 'Buat vokal hangat, cut bass 90Hz, kompres halus 3:1, tambah reverb tipis'",
                                         juce::Colour (0xff64748b));
    promptEditor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0f172a));
    promptEditor.setColour (juce::TextEditor::textColourId, juce::Colours::white);
    promptEditor.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff334155));
    promptEditor.setFont (juce::FontOptions (14.0f));
    promptEditor.setText (processorRef.getLastPrompt(), juce::dontSendNotification);
    promptEditor.onReturnKey = [this]()
    {
        processorRef.triggerAIPrompt (promptEditor.getText());
    };
    addAndMakeVisible (promptEditor);

    applyAllButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff0284c7));
    applyAllButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    applyAllButton.onClick = [this]()
    {
        processorRef.triggerAIPrompt (promptEditor.getText());
    };
    addAndMakeVisible (applyAllButton);

    presetVocalBtn.onClick = [this]()
    {
        promptEditor.setText ("Vokal lead hangat dan intim, potong low rumble di bawah 95Hz, kompresi halus 3:1, dan ruang ambience tipis");
        processorRef.triggerAIPrompt (promptEditor.getText());
    };
    addAndMakeVisible (presetVocalBtn);

    presetPunchBtn.onClick = [this]()
    {
        promptEditor.setText ("Buat punchy di 60Hz dan 3kHz, kurangi frekuensi muddy 300Hz, kompresi cepat untuk transient tegas");
        processorRef.triggerAIPrompt (promptEditor.getText());
    };
    addAndMakeVisible (presetPunchBtn);

    presetMasterBtn.onClick = [this]()
    {
        promptEditor.setText ("Bus glue kompresi ringan 2:1, tambah airiness halus di 12kHz, jaga dinamika tetap terbuka");
        processorRef.triggerAIPrompt (promptEditor.getText());
    };
    addAndMakeVisible (presetMasterBtn);

    statusLabel.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff38bdf8));
    addAndMakeVisible (statusLabel);

    reasoningDisplay.setMultiLine (true);
    reasoningDisplay.setReadOnly (true);
    reasoningDisplay.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b1120));
    reasoningDisplay.setColour (juce::TextEditor::textColourId, juce::Colour (0xffcbd5e1));
    reasoningDisplay.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff1e293b));
    reasoningDisplay.setFont (juce::FontOptions (12.5f));
    addAndMakeVisible (reasoningDisplay);

    processorRef.onStateChanged = [this]() { refreshUIState(); };

    refreshUIState();
    startTimerHz (15);
}

AetherAIEditor::~AetherAIEditor()
{
    stopTimer();
    processorRef.onStateChanged = nullptr;
    for (int i = 0; i < AetherAIProcessor::kNumSlots; ++i)
        closePluginUIForSlot (i);
}

void AetherAIEditor::openPluginUIForSlot (int slotIndex)
{
    auto* inst = processorRef.getSlotInstance (slotIndex);
    if (inst == nullptr)
        return;

    auto& win = pluginWindows[static_cast<size_t>(slotIndex)];
    if (win != nullptr)
    {
        win->setVisible (true);
        win->toFront (true);
        return;
    }

    if (auto* ed = inst->createEditorIfNeeded())
    {
        win = std::make_unique<HostedPluginWindow> ("Slot " + juce::String (slotIndex + 1) + " - " + inst->getName(), ed);
    }
}

void AetherAIEditor::closePluginUIForSlot (int slotIndex)
{
    if (slotIndex >= 0 && slotIndex < AetherAIProcessor::kNumSlots)
        pluginWindows[static_cast<size_t>(slotIndex)].reset();
}

void AetherAIEditor::browseVst3ForSlot (int slotIndex)
{
#if JUCE_WINDOWS
    juce::File defaultDir ("C:\\Program Files\\Common Files\\VST3");
#elif JUCE_MAC
    juce::File defaultDir ("/Library/Audio/Plug-Ins/VST3");
#else
    juce::File defaultDir (juce::File::getSpecialLocation (juce::File::userHomeDirectory));
#endif

    activeFileChooser = std::make_shared<juce::FileChooser> (
        "Pilih Plugin VST3 (.vst3)",
        defaultDir,
        "*.vst3");

    auto flags = juce::FileBrowserComponent::openMode
               | juce::FileBrowserComponent::canSelectFiles
               | juce::FileBrowserComponent::canSelectDirectories;

    activeFileChooser->launchAsync (flags, [this, slotIndex] (const juce::FileChooser& chooser)
    {
        auto result = chooser.getResult();
        if (result.exists())
        {
            closePluginUIForSlot (slotIndex);
            juce::String err;
            processorRef.loadPluginFileIntoSlot (slotIndex, result, err);
            refreshUIState();
        }
    });
}

void AetherAIEditor::refreshUIState()
{
    const auto& plugins = processorRef.getScannedPlugins();

    for (int i = 0; i < AetherAIProcessor::kNumSlots; ++i)
    {
        auto& row = slotUIs[static_cast<size_t>(i)];
        row.pluginSelector.clear (juce::dontSendNotification);

        for (int p = 0; p < plugins.size(); ++p)
            row.pluginSelector.addItem (plugins[p].name + " (" + plugins[p].manufacturerName + ")", p + 1);

        auto activeName = processorRef.getSlotPluginName (i);
        if (processorRef.getSlotInstance (i) != nullptr)
        {
            row.pluginSelector.setText (activeName + " [" + juce::String (processorRef.getSlotParameterCount (i)) + " params]",
                                        juce::dontSendNotification);
            row.openGuiBtn.setEnabled (true);
            row.clearBtn.setEnabled (true);
        }
        else
        {
            row.pluginSelector.setText ("", juce::dontSendNotification);
            row.openGuiBtn.setEnabled (false);
            row.clearBtn.setEnabled (false);
        }

        bool bypassed = processorRef.isSlotBypassed (i);
        row.bypassBtn.setButtonText (bypassed ? "BYP" : "ON");
        row.bypassBtn.setColour (juce::TextButton::buttonColourId,
                                 bypassed ? juce::Colour (0xff475569) : juce::Colour (0xff059669));
    }

    bool busy = processorRef.isAIProcessing();
    applyAllButton.setEnabled (! busy);
    applyAllButton.setButtonText (busy ? "AI SEDANG MENGATUR SEMUA VST3..." : "TERAPKAN KE SEMUA VST3 (CHANNEL INI)");

    statusLabel.setText ("Status: " + processorRef.getLastStatusMessage(), juce::dontSendNotification);
    reasoningDisplay.setText ("AI Engineer Log:\n" + processorRef.getLastAIReasoning()
                              + "\n\nLast JSON Output:\n" + processorRef.getLastRawJSON(),
                              juce::dontSendNotification);
}

void AetherAIEditor::timerCallback()
{
    float rms = processorRef.getInputRmsDb();
    float peak = processorRef.getInputPeakDb();
    meterLabel.setText ("IN RMS: " + juce::String (rms, 1) + " dB | PK: " + juce::String (peak, 1) + " dB",
                        juce::dontSendNotification);
}

void AetherAIEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff090d16));

    g.setColour (juce::Colour (0xff111827));
    g.fillRect (0, 0, getWidth(), 52);

    g.setColour (juce::Colour (0xff1e293b));
    g.drawLine (0.0f, 52.0f, static_cast<float> (getWidth()), 52.0f, 1.0f);
}

void AetherAIEditor::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (52).reduced (14, 10);
    titleLabel.setBounds (header.removeFromLeft (310));
    isolationBadge.setBounds (header.removeFromLeft (185));
    settingsToggleButton.setBounds (header.removeFromRight (95));
    header.removeFromRight (8);
    rescanButton.setBounds (header.removeFromRight (82));

    auto body = area.reduced (14, 10);

    localLlmToggle.setVisible (showSettings);
    apiKeyEditor.setVisible (showSettings);
    endpointEditor.setVisible (showSettings);
    modelEditor.setVisible (showSettings);
    saveConfigButton.setVisible (showSettings);

    if (showSettings)
    {
        auto settingsBox = body.removeFromTop (110);
        localLlmToggle.setBounds (settingsBox.removeFromTop (26));
        auto row1 = settingsBox.removeFromTop (30).reduced (0, 2);
        apiKeyEditor.setBounds (row1.removeFromLeft (row1.getWidth() / 2 - 4));
        row1.removeFromLeft (8);
        modelEditor.setBounds (row1);

        auto row2 = settingsBox.removeFromTop (30).reduced (0, 2);
        endpointEditor.setBounds (row2.removeFromLeft (row2.getWidth() - 150));
        row2.removeFromLeft (8);
        saveConfigButton.setBounds (row2);
        body.removeFromTop (8);
    }

    for (int i = 0; i < AetherAIProcessor::kNumSlots; ++i)
    {
        auto slotRow = body.removeFromTop (34);
        auto& row = slotUIs[static_cast<size_t>(i)];

        row.slotBadge.setBounds (slotRow.removeFromLeft (58));
        row.clearBtn.setBounds (slotRow.removeFromRight (30));
        slotRow.removeFromRight (4);
        row.bypassBtn.setBounds (slotRow.removeFromRight (44));
        slotRow.removeFromRight (4);
        row.openGuiBtn.setBounds (slotRow.removeFromRight (42));
        slotRow.removeFromRight (4);
        row.browseBtn.setBounds (slotRow.removeFromRight (34));
        slotRow.removeFromRight (6);
        row.pluginSelector.setBounds (slotRow);

        body.removeFromTop (6);
    }

    body.removeFromTop (6);

    auto presetsRow = body.removeFromTop (28);
    int thirdW = (presetsRow.getWidth() - 12) / 3;
    presetVocalBtn.setBounds (presetsRow.removeFromLeft (thirdW));
    presetsRow.removeFromLeft (6);
    presetPunchBtn.setBounds (presetsRow.removeFromLeft (thirdW));
    presetsRow.removeFromLeft (6);
    presetMasterBtn.setBounds (presetsRow);

    body.removeFromTop (8);

    promptEditor.setBounds (body.removeFromTop (78));
    body.removeFromTop (8);

    auto actionRow = body.removeFromTop (36);
    meterLabel.setBounds (actionRow.removeFromRight (185));
    actionRow.removeFromRight (10);
    applyAllButton.setBounds (actionRow);

    body.removeFromTop (8);
    statusLabel.setBounds (body.removeFromTop (22));
    body.removeFromTop (4);

    reasoningDisplay.setBounds (body);
}
