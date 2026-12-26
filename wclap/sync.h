// What the plugin (module.wasm) tells its editor (ui.wasm) beside parameters and states, as frames of the kit's protocol.
#pragma once

#include <wclap_juce/protocol.h>

namespace midi_strummer_sync
{
/** f64 tempo, i32 numerator, i32 denominator: what the host has told the processor last. */
constexpr std::uint8_t kTempo = juce::webclap::protocol::firstPluginType;

struct Tempo
{
    double bpm = 0.0;
    std::int32_t numerator = 4, denominator = 4;

    bool operator== (const Tempo&) const = default;
};
} // namespace midi_strummer_sync
