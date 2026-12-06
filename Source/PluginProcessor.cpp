#include "PluginProcessor.h"
#include "PluginEditor.h"

AetherAIProcessor::AetherAIProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("AetherAIWorkerThread")
{
    formatManager.addDefaultFormats();

    const char* bridgeLabels[6] = {
        "DAW EQ Low", "DAW EQ Mid", "DAW EQ High",
        "DAW Comp Thresh", "DAW Sat Drive", "DAW Reverb Mix"
    };

    for (int i = 0; i < 6; ++i)
    {
        midiBridge[static_cast<size_t>(i)].ccNumber = 14 + i;
        midiBridge[static_cast<size_t>(i)].currentValue = 64;
        midiBridge[static_cast<size_t>(i)].label = bridgeLabels[i];
    }

    scanDefaultVst3Folders();
}

AetherAIProcessor::~AetherAIProcessor()
{
    stopThread (4000);

    const juce::SpinLock::ScopedLockType lock (slotLock);
    for (int i = 0; i < kNumSlots; ++i)
    {
        if (slots[static_cast<size_t>(i)].instance != nullptr)
        {
            slots[static_cast<size_t>(i)].instance->releaseResources();
            slots[static_cast<size_t>(i)].instance.reset();
        }
    }
}

void AetherAIProcessor::scanDefaultVst3Folders()
{
    scannedPlugins.clear();

    juce::VST3PluginFormat vst3Format;
    auto defaultPaths = vst3Format.getDefaultLocationsToSearch();
    auto foundFiles = vst3Format.searchPathsForPlugins (defaultPaths, true, false);

    for (const auto& filePath : foundFiles)
    {
        if (filePath.containsIgnoreCase ("Aether AI Host"))
            continue;

        juce::OwnedArray<juce::PluginDescription> descs;
        vst3Format.findAllTypesForFile (descs, filePath);
        for (auto* d : descs)
        {
            if (! d->isInstrument)
                scannedPlugins.add (*d);
        }
    }
}

bool AetherAIProcessor::loadPluginIntoSlot (int slotIndex, const juce::PluginDescription& desc, juce::String& errorOut)
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
    {
        errorOut = "Slot index tidak valid.";
        return false;
    }

    if (desc.fileOrIdentifier.containsIgnoreCase ("Aether AI Host"))
    {
        errorOut = "Tidak dapat memuat Aether AI Host di dalam dirinya sendiri.";
        return false;
    }

    auto instance = formatManager.createPluginInstance (desc, currentSampleRate, currentBlockSize, errorOut);
    if (instance == nullptr)
    {
        if (errorOut.isEmpty())
            errorOut = "Gagal membuat instansi VST3.";
        return false;
    }

    instance->setBusesLayout (getBusesLayout());
    instance->setRateAndBufferSizeDetails (currentSampleRate, currentBlockSize);
    instance->prepareToPlay (currentSampleRate, currentBlockSize);

    {
        const juce::SpinLock::ScopedLockType lock (slotLock);
        auto& slot = slots[static_cast<size_t>(slotIndex)];
        if (slot.instance != nullptr)
            slot.instance->releaseResources();

        slot.instance = std::move (instance);
        slot.description = desc;
        slot.pluginPath = desc.fileOrIdentifier;
        slot.bypassed = false;
    }

    lastStatusMessage = "Loaded " + desc.name + " ke Slot " + juce::String (slotIndex + 1);
    notifyUI();
    return true;
}

bool AetherAIProcessor::loadPluginFileIntoSlot (int slotIndex, const juce::File& vst3File, juce::String& errorOut)
{
    if (! vst3File.exists())
    {
        errorOut = "File VST3 tidak ditemukan.";
        return false;
    }

    juce::VST3PluginFormat vst3Format;
    juce::OwnedArray<juce::PluginDescription> descs;
    vst3Format.findAllTypesForFile (descs, vst3File.getFullPathName());

    if (descs.isEmpty())
    {
        errorOut = "File bukan bundle VST3 efek yang valid.";
        return false;
    }

    return loadPluginIntoSlot (slotIndex, *descs[0], errorOut);
}

void AetherAIProcessor::unloadSlot (int slotIndex)
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return;

    {
        const juce::SpinLock::ScopedLockType lock (slotLock);
        auto& slot = slots[static_cast<size_t>(slotIndex)];
        if (slot.instance != nullptr)
        {
            slot.instance->releaseResources();
            slot.instance.reset();
        }
        slot.pluginPath.clear();
        slot.description = juce::PluginDescription();
        slot.bypassed = false;
    }

    lastStatusMessage = "Slot " + juce::String (slotIndex + 1) + " dikosongkan.";
    notifyUI();
}

void AetherAIProcessor::setSlotBypassed (int slotIndex, bool shouldBypass)
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return;

    const juce::SpinLock::ScopedLockType lock (slotLock);
    slots[static_cast<size_t>(slotIndex)].bypassed = shouldBypass;
}

bool AetherAIProcessor::isSlotBypassed (int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return false;

    const juce::SpinLock::ScopedLockType lock (slotLock);
    return slots[static_cast<size_t>(slotIndex)].bypassed;
}

juce::AudioPluginInstance* AetherAIProcessor::getSlotInstance (int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return nullptr;

    const juce::SpinLock::ScopedLockType lock (slotLock);
    return slots[static_cast<size_t>(slotIndex)].instance.get();
}

juce::String AetherAIProcessor::getSlotPluginName (int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return "Empty";

    const juce::SpinLock::ScopedLockType lock (slotLock);
    const auto& slot = slots[static_cast<size_t>(slotIndex)];
    if (slot.instance != nullptr)
        return slot.description.name;
    return "Empty Slot";
}

int AetherAIProcessor::getSlotParameterCount (int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return 0;

    const juce::SpinLock::ScopedLockType lock (slotLock);
    const auto& slot = slots[static_cast<size_t>(slotIndex)];
    if (slot.instance != nullptr)
        return slot.instance->getParameters().size();
    return 0;
}

void AetherAIProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlock;

    const juce::SpinLock::ScopedLockType lock (slotLock);
    for (int i = 0; i < kNumSlots; ++i)
    {
        auto& slot = slots[static_cast<size_t>(i)];
        if (slot.instance != nullptr)
        {
            slot.instance->setBusesLayout (getBusesLayout());
            slot.instance->setRateAndBufferSizeDetails (sampleRate, samplesPerBlock);
            slot.instance->prepareToPlay (sampleRate, samplesPerBlock);
        }
    }
}

void AetherAIProcessor::releaseResources()
{
    const juce::SpinLock::ScopedLockType lock (slotLock);
    for (int i = 0; i < kNumSlots; ++i)
    {
        if (slots[static_cast<size_t>(i)].instance != nullptr)
            slots[static_cast<size_t>(i)].instance->releaseResources();
    }
}

bool AetherAIProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;

    return true;
}

void AetherAIProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels  = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();

    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    if (totalNumInputChannels > 0 && buffer.getNumSamples() > 0)
    {
        float rms = buffer.getRMSLevel (0, 0, buffer.getNumSamples());
        float peak = buffer.getMagnitude (0, 0, buffer.getNumSamples());
        if (totalNumInputChannels > 1)
        {
            rms = 0.5f * (rms + buffer.getRMSLevel (1, 0, buffer.getNumSamples()));
            peak = juce::jmax (peak, buffer.getMagnitude (1, 0, buffer.getNumSamples()));
        }

        inputRmsDb.store (juce::Decibels::gainToDecibels (rms, -60.0f));
        inputPeakDb.store (juce::Decibels::gainToDecibels (peak, -60.0f));
    }

    {
        const juce::SpinLock::ScopedTryLockType mLock (midiLock);
        if (mLock.isLocked() && ! pendingMidiBridgeMessages.isEmpty())
        {
            midiMessages.addEvents (pendingMidiBridgeMessages, 0, buffer.getNumSamples(), 0);
            pendingMidiBridgeMessages.clear();
        }
    }

    // Series VST3 Processing (Strictly isolated to this single DAW mixer channel)
    const juce::SpinLock::ScopedTryLockType lock (slotLock);
    if (lock.isLocked())
    {
        for (int i = 0; i < kNumSlots; ++i)
        {
            auto& slot = slots[static_cast<size_t>(i)];
            if (slot.instance != nullptr && ! slot.bypassed)
            {
                slot.instance->processBlock (buffer, midiMessages);
            }
        }
    }
}

void AetherAIProcessor::setAIConfig (bool useLocal, const juce::String& apiKey, const juce::String& endpoint, const juce::String& model)
{
    const juce::ScopedLock sl (aiConfigLock);
    useLocalLLM = useLocal;
    geminiApiKey = apiKey.trim();
    if (endpoint.trim().isNotEmpty())
        customEndpoint = endpoint.trim();
    if (model.trim().isNotEmpty())
        modelName = model.trim();
}

void AetherAIProcessor::triggerAIPrompt (const juce::String& userPrompt)
{
    if (userPrompt.trim().isEmpty())
        return;

    if (aiBusy.load())
        return;

    {
        const juce::ScopedLock sl (aiConfigLock);
        pendingPrompt = userPrompt.trim();
        lastPromptText = pendingPrompt;
    }

    aiBusy.store (true);
    lastStatusMessage = "AI menganalisis rantai VST3 di channel ini...";
    notifyUI();

    if (! isThreadRunning())
        startThread();
    else
        notify();
}

juce::String AetherAIProcessor::buildSystemAndChainContext (const juce::String& prompt) const
{
    juce::String chainSpec;
    chainSpec << "Incoming Audio Level -> RMS: " << juce::String (inputRmsDb.load(), 1)
              << " dB, Peak: " << juce::String (inputPeakDb.load(), 1) << " dB.\n";
    chainSpec << "Loaded VST3 Chain in this single DAW channel (process order Slot 0 -> Slot 3):\n";

    const juce::SpinLock::ScopedLockType lock (slotLock);
    int activePluginCount = 0;

    for (int s = 0; s < kNumSlots; ++s)
    {
        const auto& slot = slots[static_cast<size_t>(s)];
        if (slot.instance != nullptr && ! slot.bypassed)
        {
            activePluginCount++;
            chainSpec << "Slot " << s << ": Plugin '" << slot.description.name
                      << "' by " << slot.description.manufacturerName << "\n";

            const auto& params = slot.instance->getParameters();
            int maxParams = juce::jmin (params.size(), 48);
            for (int p = 0; p < maxParams; ++p)
            {
                auto* param = params[p];
                if (param != nullptr && param->isAutomatable())
                {
                    chainSpec << "  - param_index " << p
                              << " | name: \"" << param->getName (48) << "\""
                              << " | current_norm: " << juce::String (param->getValue(), 3)
                              << " (" << param->getCurrentValueAsText() << " " << param->getLabel() << ")\n";
                }
            }
        }
        else
        {
            chainSpec << "Slot " << s << ": [EMPTY / BYPASSED]\n";
        }
    }

    if (activePluginCount == 0)
        chainSpec << "(No 3rd-party VST3 loaded yet; output MIDI CC bridge values CC 14-19 for native DAW plugins.)\n";

    juce::String fullInstruction;
    fullInstruction
        << "You are an expert Grammy-winning mixing and mastering engineer controlling a VST3 plugin chain inside a single DAW channel.\n"
        << "Adjust ALL loaded VST3 plugins simultaneously in harmony to fulfill the user's sonic goal.\n"
        << "All parameter values MUST be normalized floats strictly between 0.0 and 1.0.\n"
        << "Respond ONLY with valid raw JSON (no markdown fences, no extra text) matching this exact schema:\n"
        << "{\n"
        << "  \"reasoning\": \"Brief Indonesian explanation of what was adjusted across the chain\",\n"
        << "  \"slots\": [\n"
        << "    {\n"
        << "      \"slot\": 0,\n"
        << "      \"parameters\": [ { \"index\": 0, \"value\": 0.50 } ]\n"
        << "    }\n"
        << "  ],\n"
        << "  \"midi_cc\": [\n"
        << "    { \"cc\": 14, \"value\": 64 }\n"
        << "  ]\n"
        << "}\n\n"
        << "CHANNEL & PLUGIN STATE:\n" << chainSpec << "\n"
        << "USER PROMPT:\n" << prompt;

    return fullInstruction;
}

void AetherAIProcessor::run()
{
    while (! threadShouldExit())
    {
        if (! aiBusy.load())
        {
            wait (250);
            continue;
        }

        juce::String promptCopy;
        bool localMode = false;
        juce::String keyCopy;
        juce::String endpointCopy;
        juce::String modelCopy;

        {
            const juce::ScopedLock sl (aiConfigLock);
            promptCopy = pendingPrompt;
            localMode = useLocalLLM;
            keyCopy = geminiApiKey;
            endpointCopy = customEndpoint;
            modelCopy = modelName;
        }

        juce::String combinedPrompt = buildSystemAndChainContext (promptCopy);
        juce::String responseBody;

        if (localMode)
        {
            juce::DynamicObject::Ptr rootObj = new juce::DynamicObject();
            rootObj->setProperty ("model", modelCopy.isEmpty() ? "local-model" : modelCopy);
            rootObj->setProperty ("temperature", 0.2);

            juce::Array<juce::var> messages;
            juce::DynamicObject::Ptr msgObj = new juce::DynamicObject();
            msgObj->setProperty ("role", "user");
            msgObj->setProperty ("content", combinedPrompt);
            messages.add (juce::var (msgObj.get()));
            rootObj->setProperty ("messages", messages);

            juce::String jsonPayload = juce::JSON::toString (juce::var (rootObj.get()), true);

            juce::URL url (endpointCopy);
            url = url.withPOSTData (jsonPayload);

            auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                               .withExtraHeaders ("Content-Type: application/json\r\n")
                               .withConnectionTimeoutMs (25000);

            if (auto stream = url.createInputStream (options))
            {
                auto raw = stream->readEntireStreamAsString();
                auto parsed = juce::JSON::parse (raw);
                if (auto* choices = parsed.getProperty ("choices", juce::var()).getArray())
                {
                    if (! choices->isEmpty())
                    {
                        responseBody = (*choices)[0]
                                           .getProperty ("message", juce::var())
                                           .getProperty ("content", juce::var())
                                           .toString();
                    }
                }
            }
            else
            {
                lastStatusMessage = "Gagal terhubung ke Local LLM (" + endpointCopy + ")";
            }
        }
        else
        {
            if (keyCopy.isEmpty())
            {
                lastStatusMessage = "Error: Gemini API Key belum diisi (klik API Settings).";
            }
            else
            {
                juce::String targetModel = modelCopy.isEmpty() ? "gemini-2.5-flash" : modelCopy;
                juce::String urlStr = "https://generativelanguage.googleapis.com/v1beta/models/"
                                      + targetModel + ":generateContent?key=" + keyCopy;

                juce::DynamicObject::Ptr textPart = new juce::DynamicObject();
                textPart->setProperty ("text", combinedPrompt);

                juce::Array<juce::var> partsArray;
                partsArray.add (juce::var (textPart.get()));

                juce::DynamicObject::Ptr contentObj = new juce::DynamicObject();
                contentObj->setProperty ("parts", partsArray);

                juce::Array<juce::var> contentsArray;
                contentsArray.add (juce::var (contentObj.get()));

                juce::DynamicObject::Ptr genCfg = new juce::DynamicObject();
                genCfg->setProperty ("responseMimeType", "application/json");
                genCfg->setProperty ("temperature", 0.2);

                juce::DynamicObject::Ptr payloadObj = new juce::DynamicObject();
                payloadObj->setProperty ("contents", contentsArray);
                payloadObj->setProperty ("generationConfig", juce::var (genCfg.get()));

                juce::String jsonPayload = juce::JSON::toString (juce::var (payloadObj.get()), true);

                juce::URL url (urlStr);
                url = url.withPOSTData (jsonPayload);

                auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                                   .withExtraHeaders ("Content-Type: application/json\r\n")
                                   .withConnectionTimeoutMs (25000);

                if (auto stream = url.createInputStream (options))
                {
                    auto raw = stream->readEntireStreamAsString();
                    auto parsed = juce::JSON::parse (raw);
                    if (auto* candidates = parsed.getProperty ("candidates", juce::var()).getArray())
                    {
                        if (! candidates->isEmpty())
                        {
                            auto parts = (*candidates)[0]
                                             .getProperty ("content", juce::var())
                                             .getProperty ("parts", juce::var());
                            if (auto* pArr = parts.getArray())
                            {
                                if (! pArr->isEmpty())
                                    responseBody = (*pArr)[0].getProperty ("text", juce::var()).toString();
                            }
                        }
                    }

                    if (responseBody.isEmpty())
                    {
                        auto errMsg = parsed.getProperty ("error", juce::var())
                                            .getProperty ("message", juce::var())
                                            .toString();
                        lastStatusMessage = errMsg.isNotEmpty() ? ("API Error: " + errMsg) : "Respons AI kosong.";
                    }
                }
                else
                {
                    lastStatusMessage = "Koneksi ke Gemini API gagal. Periksa internet / API Key.";
                }
            }
        }

        if (responseBody.isNotEmpty())
        {
            applyAIJsonResponse (responseBody);
        }

        aiBusy.store (false);
        notifyUI();
    }
}

void AetherAIProcessor::applyAIJsonResponse (const juce::String& jsonText)
{
    juce::String cleaned = jsonText.trim();
    if (cleaned.startsWith ("```"))
    {
        int firstNewline = cleaned.indexOf ("\n");
        if (firstNewline > 0)
            cleaned = cleaned.substring (firstNewline + 1);
        if (cleaned.endsWith ("```"))
            cleaned = cleaned.dropLastCharacters (3).trim();
    }

    auto parsed = juce::JSON::parse (cleaned);
    if (! parsed.isObject())
    {
        lastStatusMessage = "Format JSON dari AI tidak valid.";
        return;
    }

    lastRawJson = cleaned;
    auto reasoningVar = parsed.getProperty ("reasoning", juce::var());
    if (reasoningVar.isString())
        lastAIReasoning = reasoningVar.toString();

    juce::MessageManager::callAsync ([this, parsed]()
    {
        int updatedParamsTotal = 0;
        int updatedSlotsTotal = 0;

        if (auto* slotsArray = parsed.getProperty ("slots", juce::var()).getArray())
        {
            const juce::SpinLock::ScopedLockType lock (slotLock);
            for (const auto& slotEntry : *slotsArray)
            {
                int slotIdx = static_cast<int> (slotEntry.getProperty ("slot", -1));
                if (slotIdx < 0 || slotIdx >= kNumSlots)
                    continue;

                auto& slot = slots[static_cast<size_t>(slotIdx)];
                if (slot.instance == nullptr || slot.bypassed)
                    continue;

                auto& pluginParams = slot.instance->getParameters();
                if (auto* paramsArr = slotEntry.getProperty ("parameters", juce::var()).getArray())
                {
                    bool slotModified = false;
                    for (const auto& pItem : *paramsArr)
                    {
                        int pIdx = static_cast<int> (pItem.getProperty ("index", -1));
                        float pVal = static_cast<float> (pItem.getProperty ("value", -1.0));

                        if (pIdx >= 0 && pIdx < pluginParams.size() && pVal >= 0.0f)
                        {
                            float clamped = juce::jlimit (0.0f, 1.0f, pVal);
                            if (auto* param = pluginParams[pIdx])
                            {
                                param->beginChangeGesture();
                                param->setValueNotifyingHost (clamped);
                                param->endChangeGesture();
                                updatedParamsTotal++;
                                slotModified = true;
                            }
                        }
                    }
                    if (slotModified)
                        updatedSlotsTotal++;
                }
            }
        }

        if (auto* ccArray = parsed.getProperty ("midi_cc", juce::var()).getArray())
        {
            const juce::SpinLock::ScopedLockType mLock (midiLock);
            for (const auto& ccItem : *ccArray)
            {
                int ccNum = static_cast<int> (ccItem.getProperty ("cc", -1));
                int ccVal = juce::jlimit (0, 127, static_cast<int> (ccItem.getProperty ("value", 64)));
                if (ccNum >= 14 && ccNum <= 19)
                {
                    midiBridge[static_cast<size_t>(ccNum - 14)].currentValue = ccVal;
                    pendingMidiBridgeMessages.addEvent (juce::MidiMessage::controllerEvent (1, ccNum, ccVal), 0);
                }
            }
        }

        lastStatusMessage = "Sukses! " + juce::String (updatedParamsTotal)
                            + " parameter diatur di " + juce::String (updatedSlotsTotal) + " VST3 (Channel Ini).";
        notifyUI();
    });
}

void AetherAIProcessor::notifyUI()
{
    if (onStateChanged != nullptr)
    {
        juce::MessageManager::callAsync ([this]()
        {
            if (onStateChanged != nullptr)
                onStateChanged();
        });
    }
}

void AetherAIProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("AetherAIHostState");
    root.setProperty ("useLocalLLM", useLocalLLM, nullptr);
    root.setProperty ("geminiApiKey", geminiApiKey, nullptr);
    root.setProperty ("customEndpoint", customEndpoint, nullptr);
    root.setProperty ("modelName", modelName, nullptr);
    root.setProperty ("lastPrompt", lastPromptText, nullptr);

    const juce::SpinLock::ScopedLockType lock (slotLock);
    for (int i = 0; i < kNumSlots; ++i)
    {
        const auto& slot = slots[static_cast<size_t>(i)];
        juce::ValueTree slotNode ("Slot");
        slotNode.setProperty ("index", i, nullptr);
        slotNode.setProperty ("bypassed", slot.bypassed, nullptr);

        if (slot.instance != nullptr)
        {
            slotNode.setProperty ("pluginIdentifier", slot.description.createIdentifierString(), nullptr);
            slotNode.setProperty ("pluginPath", slot.pluginPath, nullptr);

            juce::MemoryBlock pluginBlob;
            slot.instance->getStateInformation (pluginBlob);
            slotNode.setProperty ("pluginStateBase64", pluginBlob.toBase64Encoding(), nullptr);
        }

        root.appendChild (slotNode, nullptr);
    }

    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void AetherAIProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState == nullptr)
        return;

    auto root = juce::ValueTree::fromXml (*xmlState);
    if (! root.isValid())
        return;

    useLocalLLM = root.getProperty ("useLocalLLM", false);
    geminiApiKey = root.getProperty ("geminiApiKey", "").toString();
    customEndpoint = root.getProperty ("customEndpoint", "http://localhost:1234/v1/chat/completions").toString();
    modelName = root.getProperty ("modelName", "gemini-2.5-flash").toString();
    lastPromptText = root.getProperty ("lastPrompt", "").toString();

    for (int c = 0; c < root.getNumChildren(); ++c)
    {
        auto slotNode = root.getChild (c);
        int idx = slotNode.getProperty ("index", -1);
        if (idx < 0 || idx >= kNumSlots)
            continue;

        bool bypassed = slotNode.getProperty ("bypassed", false);
        juce::String path = slotNode.getProperty ("pluginPath", "").toString();
        juce::String stateB64 = slotNode.getProperty ("pluginStateBase64", "").toString();

        if (path.isNotEmpty())
        {
            juce::String err;
            if (loadPluginFileIntoSlot (idx, juce::File (path), err))
            {
                setSlotBypassed (idx, bypassed);
                if (stateB64.isNotEmpty())
                {
                    juce::MemoryBlock blob;
                    if (blob.fromBase64Encoding (stateB64))
                    {
                        if (auto* inst = getSlotInstance (idx))
                            inst->setStateInformation (blob.getData(), static_cast<int> (blob.getSize()));
                    }
                }
            }
        }
    }

    notifyUI();
}

juce::AudioProcessorEditor* AetherAIProcessor::createEditor()
{
    return new AetherAIEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AetherAIProcessor();
}
