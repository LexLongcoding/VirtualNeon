#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

// The editor hosts the exact same HTML/JS front-end as the browser version
// (embedded as binary data) inside a WebView2 (Windows) / WKWebView (macOS).
class VirtualNeonEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VirtualNeonEditor (VirtualNeonProcessor&);
    ~VirtualNeonEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void handleCall (const juce::Array<juce::var>& args);
    void sendFullState();
    std::optional<juce::WebBrowserComponent::Resource> getResource (const juce::String& url);

    VirtualNeonProcessor& proc;
    float lastSent[vn::NUM_PARAMS] {};
    bool uiReady = false;
    int frameCounter = 0;
    juce::WebBrowserComponent web;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VirtualNeonEditor)
};
