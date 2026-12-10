#include "PluginEditor.h"
#include "BinaryData.h"

static juce::WebBrowserComponent::Options makeOptions (VirtualNeonEditor& ed,
                                                       std::function<std::optional<juce::WebBrowserComponent::Resource> (const juce::String&)> provider,
                                                       juce::WebBrowserComponent::NativeFunction call)
{
    juce::ignoreUnused (ed);
    using Opt = juce::WebBrowserComponent::Options;
    return Opt{}
        .withBackend (Opt::Backend::webview2)
        .withWinWebView2Options (Opt::WinWebView2{}
                                     .withUserDataFolder (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                                              .getChildFile ("Virtual Neon").getChildFile ("WebView2")))
        .withNativeIntegrationEnabled()
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withResourceProvider (std::move (provider))
        .withNativeFunction ("vnCall", std::move (call));
}

VirtualNeonEditor::VirtualNeonEditor (VirtualNeonProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      web (makeOptions (*this,
                        [this] (const juce::String& url) { return getResource (url); },
                        [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
                        {
                            handleCall (args);
                            done (juce::var());
                        }))
{
    for (auto& v : lastSent) v = std::numeric_limits<float>::quiet_NaN();
    addAndMakeVisible (web);
    web.goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
    setResizable (true, true);
    setResizeLimits (960, 600, 2560, 1600);
    setSize (1312, 800);
    startTimerHz (30);
}

VirtualNeonEditor::~VirtualNeonEditor() { stopTimer(); }

void VirtualNeonEditor::paint (juce::Graphics& g) { g.fillAll (juce::Colour (0xff050507)); }
void VirtualNeonEditor::resized() { web.setBounds (getLocalBounds()); }

std::optional<juce::WebBrowserComponent::Resource> VirtualNeonEditor::getResource (const juce::String& url)
{
    const auto path = url.upToFirstOccurrenceOf ("?", false, false);
    if (path == "/" || path == "/index.html" || path.isEmpty())
    {
        const auto* bytes = reinterpret_cast<const std::byte*> (BinaryData::VirtualNeon_html);
        return juce::WebBrowserComponent::Resource { std::vector<std::byte> (bytes, bytes + BinaryData::VirtualNeon_htmlSize), "text/html" };
    }
    return std::nullopt;
}

void VirtualNeonEditor::sendFullState()
{
    juce::Array<juce::var> values;
    for (int i = 0; i < vn::NUM_PARAMS; ++i)
    {
        const float v = proc.params[i]->convertFrom0to1 (proc.params[i]->getValue());
        values.add (v); lastSent[i] = v;
    }
    auto* obj = new juce::DynamicObject();
    obj->setProperty ("v", values);
    auto* cc = new juce::DynamicObject();
    for (int i = 0; i < 128; ++i) if (proc.ccMap[i].load() >= 0) cc->setProperty (juce::String (i), proc.ccMap[i].load());
    obj->setProperty ("cc", juce::var (cc));
    obj->setProperty ("name", proc.presetName);
    web.emitEventIfBrowserIsVisible ("vnState", juce::var (obj));
}

void VirtualNeonEditor::handleCall (const juce::Array<juce::var>& args)
{
    if (args.isEmpty()) return;
    const auto cmd = args[0].toString();
    const auto a = args.size() > 1 ? args[1] : juce::var();
    const auto b = args.size() > 2 ? args[2] : juce::var();
    const int ia = (int) a;
    auto push = [this] (int type, int i, float f) { proc.uiEvents.push ({ type, i, f }); };

    if (cmd == "ready") { uiReady = true; sendFullState(); }
    else if (cmd == "p")
    {
        if (ia < 0 || ia >= vn::NUM_PARAMS) return;
        lastSent[ia] = (float) b;   // don't echo our own change back
        proc.setParamFromUi (ia, (float) b);
        lastSent[ia] = proc.params[ia]->convertFrom0to1 (proc.params[ia]->getValue());
    }
    else if (cmd == "gb") { if (ia >= 0 && ia < vn::NUM_PARAMS) proc.params[ia]->beginChangeGesture(); }
    else if (cmd == "ge") { if (ia >= 0 && ia < vn::NUM_PARAMS) proc.params[ia]->endChangeGesture(); }
    else if (cmd == "on")    push (UI_NOTE_ON, ia, (float) b);
    else if (cmd == "off")   push (UI_NOTE_OFF, ia, 0.0f);
    else if (cmd == "pb")    push (UI_BEND, 0, (float) a);
    else if (cmd == "mw")    push (UI_WHEEL, 0, (float) a);
    else if (cmd == "sus")   push (UI_SUSTAIN, ia, 0.0f);
    else if (cmd == "panic") push (UI_PANIC, 0, 0.0f);
    else if (cmd == "learn") proc.learnTarget = ia;
    else if (cmd == "unlearn") { for (auto& c : proc.ccMap) if (c.load() == ia) c.store (-1); }
    else if (cmd == "name")  proc.presetName = a.toString();
}

void VirtualNeonEditor::timerCallback()
{
    if (! uiReady) return;

    if (proc.stateReloaded.exchange (false)) sendFullState();

    // host automation / MIDI-CC changes -> UI
    for (int i = 0; i < vn::NUM_PARAMS; ++i)
    {
        const float v = proc.params[i]->convertFrom0to1 (proc.params[i]->getValue());
        if (v != lastSent[i])
        {
            lastSent[i] = v;
            auto* o = new juce::DynamicObject();
            o->setProperty ("i", i); o->setProperty ("v", v);
            web.emitEventIfBrowserIsVisible ("vnParam", juce::var (o));
        }
    }

    // MIDI learn result
    const int cc = proc.learnedCC.exchange (-1);
    if (cc >= 0)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("i", proc.learnedParam.load()); o->setProperty ("cc", cc);
        web.emitEventIfBrowserIsVisible ("vnLearn", juce::var (o));
    }
    const int prog = proc.pendingProgram.exchange (-1);
    if (prog >= 0)
    {
        auto* o = new juce::DynamicObject(); o->setProperty ("p", prog);
        web.emitEventIfBrowserIsVisible ("vnProgram", juce::var (o));
    }

    // oscilloscope: latest 1024 samples
    {
        juce::Array<juce::var> d;
        d.ensureStorageAllocated (1024);
        const int w = proc.scopeWrite.load (std::memory_order_acquire);
        for (int i = 0; i < 1024; ++i)
        {
            const float s = proc.scope[(w - 1024 + i) & (VirtualNeonProcessor::scopeSize - 1)];
            d.add (std::round (s * 2000.0f) / 2000.0f);
        }
        auto* o = new juce::DynamicObject(); o->setProperty ("d", d);
        web.emitEventIfBrowserIsVisible ("vnScope", juce::var (o));
    }

    // status: arp LED, voice count, MIDI activity, notes for the on-screen keyboard
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("led", proc.arpLed.load());
        o->setProperty ("voices", proc.activeVoices.load());
        o->setProperty ("midi", proc.midiActivity.exchange (false));
        juce::Array<juce::var> notes; int n;
        while (proc.noteVis.pop (n)) notes.add (n);
        if (! notes.isEmpty()) o->setProperty ("notes", notes);
        web.emitEventIfBrowserIsVisible ("vnStatus", juce::var (o));
    }
}
