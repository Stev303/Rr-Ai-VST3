#pragma once

#include "PluginProcessor.h"
#include <array>
#include <memory>

class HostedPluginWindow : public juce::DocumentWindow
{
public:
    HostedPluginWindow (const juce::String& title, juce::AudioProcessorEditor* editorToOwn)
        : DocumentWindow (title,
                          juce::Colour (0xff12161f),
                          DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (editorToOwn, true);
        setResizable (editorToOwn->isResizable(), false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    void closeButtonPressed() override
    {
        setVisible (false);
    }
};

class AetherAIEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit AetherAIEditor (AetherAIProcessor&);
    ~AetherAIEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshUIState();
    void openPluginUIForSlot (int slotIndex);
    void closePluginUIForSlot (int slotIndex);
    void browseVst3ForSlot (int slotIndex);

    AetherAIProcessor& processorRef;

    juce::Label titleLabel;
    juce::Label isolationBadge;
    juce::Label meterLabel;
    juce::TextButton settingsToggleButton { "API Settings" };
    juce::TextButton rescanButton { "Scan VST3" };

    bool showSettings = false;
    juce::ToggleButton localLlmToggle { "Offline Local LLM (LM Studio / Ollama)" };
    juce::TextEditor apiKeyEditor;
    juce::TextEditor endpointEditor;
    juce::TextEditor modelEditor;
    juce::TextButton saveConfigButton { "Simpan Konfigurasi" };

    struct SlotRowUI
    {
        juce::Label slotBadge;
        juce::ComboBox pluginSelector;
        juce::TextButton browseBtn { "..." };
        juce::TextButton openGuiBtn { "UI" };
        juce::TextButton bypassBtn { "ON" };
        juce::TextButton clearBtn { "X" };
    };
    std::array<SlotRowUI, AetherAIProcessor::kNumSlots> slotUIs;
    std::array<std::unique_ptr<HostedPluginWindow>, AetherAIProcessor::kNumSlots> pluginWindows;
    std::shared_ptr<juce::FileChooser> activeFileChooser;

    juce::TextEditor promptEditor;
    juce::TextButton applyAllButton { "TERAPKAN KE SEMUA VST3 (CHANNEL INI)" };
    juce::TextButton presetVocalBtn { "Vokal Hangat & Jernih" };
    juce::TextButton presetPunchBtn { "Kick & Bass Nendang" };
    juce::TextButton presetMasterBtn { "Master Glue & Air" };

    juce::Label statusLabel;
    juce::TextEditor reasoningDisplay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AetherAIEditor)
};
