#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

class AetherAIProcessor : public juce::AudioProcessor,
                          private juce::Thread
{
public:
    static constexpr int kNumSlots = 4;

    struct PluginSlot
    {
        std::unique_ptr<juce::AudioPluginInstance> instance;
        juce::PluginDescription description;
        juce::String pluginPath;
        bool bypassed = false;
    };

    struct MidiBridgeMapping
    {
        int ccNumber = 14;
        int currentValue = 64;
        juce::String label;
    };

    AetherAIProcessor();
    ~AetherAIProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==============================================================================
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //==============================================================================
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // VST3 Sub-Host Management (Per-Channel Isolated)
    void scanDefaultVst3Folders();
    const juce::Array<juce::PluginDescription>& getScannedPlugins() const { return scannedPlugins; }

    bool loadPluginIntoSlot (int slotIndex, const juce::PluginDescription& desc, juce::String& errorOut);
    bool loadPluginFileIntoSlot (int slotIndex, const juce::File& vst3File, juce::String& errorOut);
    void unloadSlot (int slotIndex);
    void setSlotBypassed (int slotIndex, bool shouldBypass);
    bool isSlotBypassed (int slotIndex) const;

    juce::AudioPluginInstance* getSlotInstance (int slotIndex) const;
    juce::String getSlotPluginName (int slotIndex) const;
    int getSlotParameterCount (int slotIndex) const;

    //==============================================================================
    // AI Control Engine
    void triggerAIPrompt (const juce::String& userPrompt);
    bool isAIProcessing() const { return aiBusy.load(); }

    void setAIConfig (bool useLocalLlm, const juce::String& apiKey, const juce::String& endpoint, const juce::String& model);
    bool getUseLocalLLM() const { return useLocalLLM; }
    juce::String getApiKey() const { return geminiApiKey; }
    juce::String getEndpointUrl() const { return customEndpoint; }
    juce::String getModelName() const { return modelName; }

    juce::String getLastPrompt() const { return lastPromptText; }
    juce::String getLastAIReasoning() const { return lastAIReasoning; }
    juce::String getLastRawJSON() const { return lastRawJson; }
    juce::String getLastStatusMessage() const { return lastStatusMessage; }

    // Metering
    float getInputRmsDb() const { return inputRmsDb.load(); }
    float getInputPeakDb() const { return inputPeakDb.load(); }

    // Listener callback for UI updates
    std::function<void()> onStateChanged;

private:
    void run() override;
    juce::String buildSystemAndChainContext (const juce::String& prompt) const;
    void applyAIJsonResponse (const juce::String& jsonText);
    void notifyUI();

    juce::AudioPluginFormatManager formatManager;
    juce::Array<juce::PluginDescription> scannedPlugins;

    std::array<PluginSlot, kNumSlots> slots;
    mutable juce::SpinLock slotLock;

    // MIDI CC Bridge for Native DAW Effects
    std::array<MidiBridgeMapping, 6> midiBridge;
    juce::MidiBuffer pendingMidiBridgeMessages;
    juce::SpinLock midiLock;

    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;

    // AI Configuration & State
    bool useLocalLLM = false;
    juce::String geminiApiKey;
    juce::String customEndpoint = "http://localhost:1234/v1/chat/completions";
    juce::String modelName = "gemini-2.5-flash";

    juce::String pendingPrompt;
    juce::String lastPromptText;
    juce::String lastAIReasoning = "Siap menerima perintah AI untuk seluruh rantai VST3 di channel ini.";
    juce::String lastRawJson = "{}";
    juce::String lastStatusMessage = "Idle - Channel Terisolasi";

    std::atomic<bool> aiBusy { false };
    juce::CriticalSection aiConfigLock;

    // Audio Metering
    std::atomic<float> inputRmsDb { -60.0f };
    std::atomic<float> inputPeakDb { -60.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AetherAIProcessor)
};
