#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <mutex>
#include <cmath>

//==============================================================================
static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> v;
    auto make = [&] (const char* id, const char* name, float mn, float mx, float df, int kind)
    {
        const juce::ParameterID pid { id, 1 };
        if (kind == 2)      v.push_back (std::make_unique<juce::AudioParameterBool> (pid, name, df > 0.5f));
        else if (kind == 1) v.push_back (std::make_unique<juce::AudioParameterInt> (pid, name, (int) mn, (int) mx, (int) df));
        else                v.push_back (std::make_unique<juce::AudioParameterFloat> (pid, name, juce::NormalisableRange<float> (mn, mx), df));
    };
   #define VN_MAKE(e, id, name, mn, mx, df, kind) make (id, name, (float) (mn), (float) (mx), (float) (df), kind);
    VN_PARAM_LIST (VN_MAKE)
   #undef VN_MAKE
    return { v.begin(), v.end() };
}

static const char* paramIdAt (int i)
{
    static const char* ids[] = {
       #define VN_ID(e, id, name, mn, mx, df, kind) id,
        VN_PARAM_LIST (VN_ID)
       #undef VN_ID
    };
    return ids[i];
}

static std::once_flag tablesOnce;

//==============================================================================
VirtualNeonProcessor::VirtualNeonProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VirtualNeon", createLayout())
{
    std::call_once (tablesOnce, [] { vn::initTables(); });
    for (int i = 0; i < vn::NUM_PARAMS; ++i)
        params[i] = apvts.getParameter (paramIdAt (i));
    for (auto& c : ccMap) c.store (-1);
    engine = std::make_unique<vn::Engine>();
    engine->init (44100.0f);
}

void VirtualNeonProcessor::prepareToPlay (double sampleRate, int)
{
    engine->init ((float) sampleRate);
    pushParams (true);
}

bool VirtualNeonProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void VirtualNeonProcessor::pushParams (bool force)
{
    for (int i = 0; i < vn::NUM_PARAMS; ++i)
    {
        const float v = params[i]->convertFrom0to1 (params[i]->getValue());
        if (force || v != lastPushed[i]) { lastPushed[i] = v; engine->setParam (i, v); }
    }
}

// Called on the message thread by the editor (wrapped in gestures by the editor).
void VirtualNeonProcessor::setParamFromUi (int index, float value)
{
    if (index < 0 || index >= vn::NUM_PARAMS) return;
    auto* p = params[index];
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void VirtualNeonProcessor::setParamFromAudio (int index, float value)
{
    auto* p = params[index];
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void VirtualNeonProcessor::handleUiEvents()
{
    UiEvent e;
    while (uiEvents.pop (e))
    {
        switch (e.type)
        {
            case UI_NOTE_ON:  engine->noteOn (e.a, e.b); break;
            case UI_NOTE_OFF: engine->noteOff (e.a); break;
            case UI_BEND:     engine->pitchBend (e.b); break;
            case UI_WHEEL:    engine->modWheel (e.b); break;
            case UI_SUSTAIN:  engine->sustainPedal (e.a); break;
            case UI_PANIC:    engine->allNotesOff(); break;
            default: break;
        }
    }
}

void VirtualNeonProcessor::handleMidi (const juce::MidiMessage& m)
{
    midiActivity = true;
    if (m.isNoteOn())
    {
        engine->noteOn (m.getNoteNumber(), m.getFloatVelocity());
        noteVis.push (m.getNoteNumber());
    }
    else if (m.isNoteOff())
    {
        engine->noteOff (m.getNoteNumber());
        noteVis.push (-m.getNoteNumber());
    }
    else if (m.isPitchWheel())
        engine->pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), val = m.getControllerValue();
        const int learn = learnTarget.load();
        if (learn >= 0)
        {
            for (auto& c : ccMap) if (c.load() == learn) c.store (-1);
            ccMap[cc].store (learn);
            learnedCC = cc; learnedParam = learn; learnTarget = -1;
            return;
        }
        const int mapped = ccMap[cc].load();
        if (mapped >= 0)
        {
            auto* p = params[mapped];
            const auto range = p->getNormalisableRange();
            setParamFromAudio (mapped, range.start + (range.end - range.start) * (float) val / 127.0f);
            return;
        }
        if (cc == 1)        engine->modWheel ((float) val / 127.0f);
        else if (cc == 64)  engine->sustainPedal (val >= 64);
        else if (cc == 120 || cc == 123) engine->allNotesOff();
    }
    else if (m.isProgramChange())
        pendingProgram = m.getProgramChangeNumber();
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        engine->allNotesOff();
}

void VirtualNeonProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    // transport (arp + tempo-synced LFO / delay follow the host)
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            const double bpm = pos->getBpm().orFallback (120.0);
            const double ppq = pos->getPpqPosition().orFallback (0.0);
            engine->setTransport ((float) bpm, pos->getIsPlaying() ? 1 : 0, ppq);
        }

    pushParams (false);
    handleUiEvents();

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    float tmpR[512];

    int pos = 0;
    auto render = [&] (int upTo)
    {
        while (pos < upTo)
        {
            const int n = juce::jmin (upTo - pos, 512);
            engine->process (L + pos, R ? R + pos : tmpR, n);
            if (! R) for (int i = 0; i < n; ++i) L[pos + i] = 0.5f * (L[pos + i] + tmpR[i]);
            pos += n;
        }
    };
    for (const auto meta : midi)
    {
        render (juce::jlimit (0, numSamples, meta.samplePosition));
        handleMidi (meta.getMessage());
    }
    render (numSamples);
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, numSamples);

    // scope tap
    int w = scopeWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i)
    {
        scope[w] = R ? 0.5f * (L[i] + R[i]) : L[i];
        w = (w + 1) & (scopeSize - 1);
    }
    scopeWrite.store (w, std::memory_order_release);
    arpLed = engine->arpLed;
    activeVoices = engine->activeVoices();
}

//==============================================================================
void VirtualNeonProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presetName, nullptr);
    juce::String cc;
    for (int i = 0; i < 128; ++i) if (ccMap[i].load() >= 0) cc << i << ":" << ccMap[i].load() << ";";
    state.setProperty ("ccMap", cc, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void VirtualNeonProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            presetName = tree.getProperty ("presetName", "Init Neon").toString();
            for (auto& c : ccMap) c.store (-1);
            for (auto& pair : juce::StringArray::fromTokens (tree.getProperty ("ccMap").toString(), ";", ""))
                if (pair.contains (":"))
                {
                    const int cc = pair.upToFirstOccurrenceOf (":", false, false).getIntValue();
                    const int pi = pair.fromFirstOccurrenceOf (":", false, false).getIntValue();
                    if (cc >= 0 && cc < 128 && pi >= 0 && pi < vn::NUM_PARAMS) ccMap[cc].store (pi);
                }
            apvts.replaceState (tree);
            stateReloaded = true;
        }
}

juce::AudioProcessorEditor* VirtualNeonProcessor::createEditor() { return new VirtualNeonEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VirtualNeonProcessor(); }
