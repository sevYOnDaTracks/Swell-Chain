#pragma once
// Chain presets: which insert modules, in which order, with which module preset, plus a few knob changes,
// and the two parallel sends (Space, Time). Starting points to validate by ear in real sessions.
#include "Chain.h"

namespace chain
{
struct Step
{
    Type type;
    int preset = 0;
    std::vector<std::pair<int, float>> knobs {};   // knob index, value in real units
};

struct SendStep
{
    bool on = false;
    int preset = 0;
    float level = -1;   // Envoi, % (-1: the preset's own)
};

struct ChainPreset
{
    const char* name;
    const char* style;
    std::vector<Step> steps;
    SendStep space {}, time {};
};

// Module preset indices, for readability.
namespace mp
{
enum Match { lateNight = 0, neonAuto, divaPower, sharpFlow };
enum Vox { natural = 0, upfront, softWarm };
enum Eq { neutral = 0, rapPresence, rapWarm, singAir, singClarity, antiMud, soft, radio, choirs };
enum Lead { rap = 0, sing, tight, gentle, gated };
enum Lift { presence = 0, liftSoft, bright, upFront };
enum Knock { voice = 0, grain, crunch, punch, parallel };
enum Pitch { doubler = 0, octaveDown, demon, fifth, octaveUp, chipmunk };
enum Color { tape = 0, warm, fuzz, crush, phone, radioColor, megaphone };
enum Mod { modDoubler = 0, chorus, wide, flanger, jet };
enum Space { plate = 0, room, wideSpace, dreamy, hall, clouds };
enum Time { rapThrow = 0, slap, cleanEcho, dotted, pianoEcho, drift };
}

inline Step M (int profile) { return { Type::match, profile }; }
inline Step V (int preset) { return { Type::vox, preset }; }
inline Step E (int preset) { return { Type::eq, preset }; }
inline Step Ld (int preset) { return { Type::lead, preset }; }
inline Step L (int preset) { return { Type::lift, preset }; }
inline Step K (int preset) { return { Type::knock, preset }; }
inline Step P (int preset) { return { Type::pitch, preset }; }
inline Step C (int preset) { return { Type::color, preset }; }
inline Step Mo (int preset) { return { Type::mod, preset }; }
inline SendStep Sp (int preset, float level = -1) { return { true, preset, level }; }
inline SendStep Tm (int preset, float level = -1) { return { true, preset, level }; }
inline SendStep Off() { return {}; }

inline const std::vector<ChainPreset>& chainPresets()
{
    using namespace mp;
    static const std::vector<ChainPreset> list {
        { "Pop lead", "Voix femme", { M (divaPower), V (upfront), E (singAir), L (presence) }, Sp (plate, 20), Tm (cleanEcho, 14) },
        { "R&B silk", "Voix femme", { M (lateNight), V (softWarm), E (singAir), Mo (chorus) }, Sp (dreamy, 24), Tm (dotted, 16) },
        { "Airy topline", "Voix femme", { V (natural), E (singClarity), L (liftSoft) }, Sp (plate, 18), Off() },
        { "Afro sweet", "Voix femme", { M (sharpFlow), V (upfront), E (singAir), K (voice) }, Sp (room, 16), Tm (dotted, 14) },
        { "Rap front", "Voix homme", { Ld (rap), E (rapPresence), V (natural), K (voice) }, Off(), Tm (rapThrow, 18) },
        { "Deep warm", "Voix homme", { M (lateNight), V (softWarm), E (rapWarm) }, Sp (room, 14), Off() },
        { "Storytelling", "Voix homme", { V (natural), E (rapPresence), L (presence) }, Sp (room, 10), Off() },
        { "Drill dark", "Voix homme", { M (lateNight), V (upfront), E (rapWarm), C (tape) }, Off(), Tm (slap, 16) },
        { "Trap lead", "Trap", { M (sharpFlow), V (upfront), E (rapPresence), L (presence) }, Sp (plate, 14), Tm (rapThrow, 20) },
        { "Auto lead", "Trap", { M (neonAuto), V (natural), P (doubler), E (singClarity) }, Sp (wideSpace, 20), Tm (dotted, 16) },
        { "Rage scream", "Trap", { Ld (tight), K (crunch), C (fuzz), E (rapPresence) }, Sp (room, 12), Tm (slap, 18) },
        { "Silk lead", "R&B", { M (divaPower), V (softWarm), E (singAir), Mo (modDoubler) }, Sp (dreamy, 26), Tm (dotted, 14) },
        { "Velvet doubles", "R&B", { V (softWarm), P (doubler), Mo (chorus) }, Sp (hall, 22), Off() },
        { "Dry front", "Rap", { Ld (rap), M (sharpFlow), E (rapPresence) }, Off(), Off() },
        { "Radio verse", "Rap", { V (natural), C (radioColor), E (radio) }, Off(), Tm (slap, 12) },
        { "Warm lead", "Afro", { M (divaPower), V (upfront), E (singAir), L (presence) }, Sp (room, 18), Tm (dotted, 18) },
        { "Dark slide", "Drill", { M (lateNight), V (upfront), C (tape) }, Off(), Tm (slap, 20) },
        { "Démon", "Ad-libs", { V (natural), P (demon), C (warm) }, Sp (room, 14), Tm (rapThrow, 22) },
        { "Chipmunk", "Ad-libs", { V (natural), P (chipmunk), Mo (wide) }, Sp (plate, 16), Off() },
        { "Téléphone", "Ad-libs", { V (natural), C (phone), E (radio) }, Off(), Tm (slap, 18) },
        { "Throw", "Ad-libs", { V (upfront), E (rapPresence) }, Sp (dreamy, 22), Tm (rapThrow, 34) },
        { "Demo vocal", "Topline", { V (natural), E (singClarity) }, Sp (plate, 14), Off() },
    };
    return list;
}

/** The slots a chain preset sets: its modules in order, then empty slots. */
inline std::array<SlotState, slotCount> slotsFor (const ChainPreset& p)
{
    std::array<SlotState, slotCount> slots;
    for (size_t i = 0; i < slots.size() && i < p.steps.size(); ++i)
    {
        const auto& step = p.steps[i];
        slots[i].type = step.type;
        slots[i].on = true;
        slots[i].preset = step.preset;
        slots[i].knobs = presetKnobs (step.type, step.preset);
        if (step.type == Type::eq) slots[i].eq = eqBandsFor (step.preset);
        for (auto [k, v] : step.knobs) slots[i].knobs[(size_t) k] = v;
    }
    return slots;
}

/** The sends a chain preset sets. */
inline std::array<SendState, sendCount> sendsFor (const ChainPreset& p)
{
    std::array<SendState, sendCount> sends;
    const SendStep steps[sendCount] { p.space, p.time };
    for (int s = 0; s < sendCount; ++s)
    {
        auto& st = sends[(size_t) s];
        st.on = steps[s].on;
        st.preset = steps[s].preset;
        st.knobs = sendPresetKnobs ((Send) s, st.preset);
        if (steps[s].level >= 0) st.knobs[0] = steps[s].level;
    }
    return sends;
}
} // namespace chain
