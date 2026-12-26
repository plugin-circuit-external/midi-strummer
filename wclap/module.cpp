/*
    MidiStrummer as module.wasm: the original's processor, wrapped by the kit's plugin.cpp. MIDISTRUMMER_HEADLESS leaves out the
    editor, which is ui.wasm (editor.cpp). It shows the host's tempo and time signature, which it gets from here.
*/

#include "PluginProcessor.h"
#include "sync.h"

#include <wclap_juce/plugin.h>

#include <clap/plugin-features.h>

namespace
{
using namespace midi_strummer_sync;

/** Runs on the main thread, while the audio thread may be processing. */
struct Page final : wclap_juce::PageExtension
{
    void receive (juce::AudioProcessor&, std::uint8_t, const void*, std::size_t) override {}
    void opened() override { justOpened = true; }

    void update (juce::AudioProcessor& processor, const Sender& send) override
    {
        auto& strummer = static_cast<MidiStrummerAudioProcessor&> (processor);
        const auto signature = strummer.hostTimeSig.load();
        const Tempo tempo { strummer.bpm, signature.numerator, signature.denominator };
        if (! std::exchange (justOpened, false) && tempo == sent)
            return;

        sent = tempo;
        send (kTempo, &tempo, sizeof (tempo));
    }

private:
    Tempo sent;
    bool justOpened = false;
};
} // namespace

std::unique_ptr<wclap_juce::PageExtension> wclap_juce::createPageExtension() { return std::make_unique<Page>(); }

const wclap_juce::PluginInfo& wclap_juce::getPluginInfo()
{
    static const char* const features[] = { CLAP_PLUGIN_FEATURE_NOTE_EFFECT, nullptr };

    static const PluginInfo info {
        "com.mrmatch246.midistrummer", // the original has no CLAP id
        "MidiStrummer",
        "MrMatch246",
        "https://github.com/MrMatch246/MidiStrummer",
        JucePlugin_VersionString,
        "Strums MIDI chords, freely or in time with the song",
        features,
        "/ui/index.html",
        400,
        200
    };

    return info;
}
