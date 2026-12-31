// The Volume (parameter 0, in its own units) of every program, measured on the finished plugin so that this
// plugin matches the other GreasyCratez instruments. Applied last: it replaces the Volume the bank gives, so after a
// sound change measure again and write this file again; the bank's own level step no longer decides the Volume.
// Saved projects keep their own Volume. Programs that are not listed keep the bank's. MIT, (c) 2026 GreasyCratez.
#pragma once
#include <cstring>
#include <vector>

namespace gclev
{
struct Level { const char* name; float volume; };
static const Level kLevels[] = {
    {"First Light", -10.2f},
    {"Slow Organ", -6.0f},
    {"Dawn Strings", -5.1f},
    {"Reed Room", -7.9f},
    {"Crank Wheel", -8.7f},
    {"War Pipes", -9.3f},
    {"Sine Temple", -10.6f},
    {"Tape Breath", -9.2f},
    {"Undertow", -9.0f},
    {"Sub Monolith", -7.6f},
    {"Cave Mouth", -4.6f},
    {"Tar Pit", -11.2f},
    {"Deep Keel", -6.0f},
    {"Frost Bowl", -8.9f},
    {"Glass Harmonics", -9.5f},
    {"Window Wind", -5.8f},
    {"Whistling Pass", -3.1f},
    {"Chapel Bells", -11.9f},
    {"Harbour Bell", -5.1f},
    {"Swarm Hive", -10.8f},
    {"Choir Fog", -8.2f},
    {"Low Monks", -2.3f},
    {"Northern Lights", -8.7f},
    {"Living Circuit", -7.4f},
    {"Iron Ring", -9.8f},
    {"Storm Front", -14.5f},
    {"No Input", 2.1f},
    {"Radio Ghost", -0.8f},
    {"Bit Weather", -8.6f},
    {"Howling Wire", -5.3f},
    {"Folded Sky", -14.6f},
    {"Endless Stair", -11.5f},
    {"Endless Fall", -15.2f},
    {"Two Tides", -9.3f},
    {"Study Lamp", -4.2f},
    {"Night Shift", -4.7f},
    {"Long Exhale", -4.6f},
    {"Rain on Tin", -3.4f},
    {"Warm Floor", -8.8f},
    {"Temple Lute", -5.7f},
    {"Box of Bellows", -7.8f},
    {"Fiddle Cart", -7.4f},
    {"Bronze Gate", -7.8f},
    {"Empty Station", -2.2f},
    {"Deep Space Mail", -5.0f},
    {"Red Desert", -3.1f},
    {"Reactor Idle", -1.3f},
    {"Submarine", -4.5f},
    {"Chord Cloud", -11.3f},
    {"Four Lamps", -3.1f},
    {"Pipe Choir", -7.8f},
    {"Lead Weather", -8.0f},
    {"Slow Glide", -6.5f},
    {"Chaos Garden", -5.2f},
    {"Seven Limit", -6.7f},
    {"Slendro Rain", -9.0f},
    {"Overtone Field", -7.2f},
    {"Frozen Lake", -5.0f},
    {"Morning Window", -8.6f},
    {"Mains Hum", -7.7f},
    {"Stone Circle", -6.1f},
    {"Last Light", -5.9f},
};

inline std::vector<float> level(const char* name, std::vector<float> v)
{
    for (const Level& l : kLevels)
        if (!v.empty() && std::strcmp(l.name, name) == 0) { v[0] = l.volume; break; }
    return v;
}
}
