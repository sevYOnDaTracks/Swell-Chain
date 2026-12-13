#pragma once
// The modules of Swell Chain: the signal processing of the Swell plugins behind one interface.
// Each module reads its knobs in real units (see the KnobSpec tables) and processes stereo in place.
// Inserts run in series in the slots; Space (reverb) and Time (delay) are parallel sends (see Chain.h).
#include <juce_dsp/juce_dsp.h>
#include "dsp/DSP.h"
#include "dsp/VoxDSP.h"
#include "dsp/LiftDSP.h"
#include "dsp/EqDsp.h"
#include "dsp/LeadDSP.h"
#include "dsp/AdLibEngine.h"
#include "dsp/SpaceEngine.h"

namespace chain
{
// Saved in sessions: never reorder, only append.
enum class Type { empty = 0, match, vox, lift, eq, lead, knock, pitch, color, mod, gate };
constexpr int typeCount = 11;
constexpr int maxKnobs = 7;

struct KnobSpec
{
    const char* label;
    float min, max, def;
    const char* unit;   // "%", "dB", "st", "ct", "Hz", "ms", "gate" or "" (toggle)
    bool toggle = false;
    bool hidden = false;   // set by presets and the analysis, not shown in the module panel
};

struct ModuleInfo
{
    const char* name;      // full name, in the module panel
    const char* shortName; // in the chain tiles
    const char* role;      // what it does, in plain words
    std::vector<KnobSpec> knobs;
    std::vector<std::string> presets;
    const char* group = "";   // where it sits in the list of modules
};

/** The bands of an EQ slot (as in Swell EQ): up to 8, each used or not, on or off. */
struct EqBands
{
    std::array<swelleq::BandSettings, swelleq::maxBands> bands {};
    std::array<bool, swelleq::maxBands> used {};
    int count() const { int n = 0; for (bool u : used) n += u ? 1 : 0; return n; }
};

/** EQ presets for the voice, taken from Swell EQ: type, frequency, gain, Q, slope. */
struct EqPresetBand { swelleq::BandType type; float freq, gain, q; int slope; };
struct EqPreset { const char* name; std::vector<EqPresetBand> bands; };
inline const std::vector<EqPreset>& eqPresets()
{
    using T = swelleq::BandType;
    constexpr auto LC = T::lowCut, B = T::bell, HS = T::highShelf, HC = T::highCut;
    static const std::vector<EqPreset> list {
        { "Neutre", {} },
        { "Rap · présence", { { LC, 90, 0, 0.71f, 1 }, { B, 240, -2.5f, 1.2f, 1 }, { B, 3200, 2.5f, 0.9f, 1 }, { B, 6800, -1.5f, 5.0f, 1 }, { HS, 11000, 2.5f, 0.71f, 1 } } },
        { "Rap · chaud", { { LC, 70, 0, 0.71f, 1 }, { B, 160, 1.5f, 0.9f, 1 }, { B, 450, -2.0f, 1.4f, 1 }, { B, 2500, 1.5f, 0.8f, 1 }, { HS, 9000, -1.5f, 0.71f, 1 } } },
        { "Chant · air", { { LC, 100, 0, 0.71f, 1 }, { B, 300, -2.0f, 1.0f, 1 }, { B, 1100, -1.0f, 1.5f, 1 }, { B, 4500, 1.5f, 1.0f, 1 }, { HS, 12000, 3.5f, 0.6f, 1 } } },
        { "Chant · clarté", { { LC, 110, 0, 0.71f, 1 }, { B, 350, -3.0f, 1.1f, 1 }, { B, 2800, 2.0f, 1.0f, 1 }, { B, 5500, 1.0f, 2.0f, 1 }, { HS, 10000, 2.0f, 0.71f, 1 } } },
        { "Voix · anti-boue", { { LC, 120, 0, 0.71f, 2 }, { B, 220, -3.0f, 1.5f, 1 }, { B, 500, -2.5f, 1.8f, 1 }, { B, 900, -1.5f, 2.0f, 1 } } },
        { "Voix · douce", { { LC, 80, 0, 0.71f, 1 }, { B, 3500, -1.5f, 1.2f, 1 }, { B, 7000, -3.0f, 4.0f, 1 }, { HS, 12000, -2.0f, 0.71f, 1 } } },
        { "Ad-libs · radio", { { LC, 450, 0, 0.9f, 2 }, { B, 1500, 4.0f, 1.0f, 1 }, { HC, 5000, 0, 0.9f, 2 } } },
        { "Chœurs · derrière", { { LC, 180, 0, 0.71f, 1 }, { B, 2500, -2.5f, 0.8f, 1 }, { HS, 9000, 1.5f, 0.71f, 1 }, { HC, 15000, 0, 0.71f, 0 } } },
    };
    return list;
}

inline EqBands eqBandsFor (int preset)
{
    EqBands e;
    const auto& list = eqPresets();
    const auto& p = list[(size_t) juce::jlimit (0, (int) list.size() - 1, preset)];
    for (size_t i = 0; i < p.bands.size() && i < (size_t) swelleq::maxBands; ++i)
    {
        auto& b = e.bands[i];
        b.on = true; b.type = p.bands[i].type; b.freq = p.bands[i].freq; b.gain = p.bands[i].gain; b.q = p.bands[i].q; b.slope = p.bands[i].slope;
        e.used[i] = true;
    }
    return e;
}

// Module presets of the modules made from Ad-lib FX, Lead, Lift and Knock: knob values in real units.
struct KnobPreset { const char* name; std::array<float, maxKnobs> knobs; int mode = 0; };
inline const std::vector<KnobPreset>& leadPresets()
{
    static const std::vector<KnobPreset> l { { "Rap", { 45, -60, 0 } }, { "Chant", { 30, -60, 0 } }, { "Serré", { 70, -45, 0 } }, { "Doux", { 18, -60, 0 } }, { "Gate studio", { 35, -38, 0 } } };
    return l;
}
inline const std::vector<KnobPreset>& liftPresets()
{
    static const std::vector<KnobPreset> l { { "Présence", { 40 } }, { "Doux", { 22 } }, { "Brillance", { 65 } }, { "Devant tout", { 85 } } };
    return l;
}
inline const std::vector<KnobPreset>& knockPresets()
{
    static const std::vector<KnobPreset> l { { "Voix", { 30, 15, 100 } }, { "Grain", { 50, 8, 100 } }, { "Crunch", { 78, 25, 100 } }, { "Punch", { 18, 60, 100 } }, { "Saturé parallèle", { 85, 20, 40 } } };
    return l;
}
// Pitch: semitones, fine (cents), mix. mode unused.
inline const std::vector<KnobPreset>& pitchPresets()
{
    static const std::vector<KnobPreset> l { { "Doubleur", { 0, 9, 45 } }, { "Octave bas", { -12, 0, 100 } }, { "Démon", { -12, 0, 55 } },
                                             { "Quinte", { 7, 0, 40 } }, { "Octave haut", { 12, 0, 45 } }, { "Chipmunk", { 12, 0, 100 } } };
    return l;
}
// Gate: threshold (dB), reduction when closed (dB, negative), hold (ms), release (ms).
inline const std::vector<KnobPreset>& gatePresets()
{
    static const std::vector<KnobPreset> l { { "Voix", { -45, -30, 60, 120 } }, { "Home studio", { -40, -24, 80, 150 } }, { "Serré", { -36, -40, 30, 70 } },
                                             { "Doux", { -50, -12, 100, 220 } }, { "Pièce bruyante", { -32, -36, 50, 100 } } };
    return l;
}
// Color: dirt, tone, mix. mode = colour model (Tape, Warm, Fuzz, Crush, Phone, Radio, Megaphone).
inline const std::vector<KnobPreset>& colorPresets()
{
    static const std::vector<KnobPreset> l { { "Tape", { 30, 60, 100 }, 0 }, { "Chaud", { 25, 45, 100 }, 1 }, { "Fuzz", { 55, 55, 70 }, 2 }, { "Crush", { 45, 60, 60 }, 3 },
                                             { "Téléphone", { 35, 50, 100 }, 4 }, { "Radio", { 30, 55, 100 }, 5 }, { "Mégaphone", { 50, 60, 100 }, 6 } };
    return l;
}
// Mod: rate, depth, width, mix. mode 0..2 = Doubler / Chorus / Wide, 3 = Flanger, 4 = Jet.
inline const std::vector<KnobPreset>& modPresets()
{
    static const std::vector<KnobPreset> l { { "Doubleur", { 30, 45, 120, 50 }, 0 }, { "Chorus large", { 40, 55, 130, 45 }, 1 }, { "Wide", { 25, 50, 150, 55 }, 2 },
                                             { "Flanger", { 35, 55, 110, 50 }, 3 }, { "Jet", { 18, 75, 120, 60 }, 4 } };
    return l;
}

inline const ModuleInfo& info (Type t)
{
    static const std::array<ModuleInfo, typeCount> table = []
    {
        auto names = [] (const std::vector<KnobPreset>& l) { std::vector<std::string> n; for (auto& p : l) n.push_back (p.name); return n; };
        std::array<ModuleInfo, typeCount> m;
        m[0] = { "Vide", "Vide", "", {}, {} };
        // The de-esser of Match is not shown: Vox has the one the user turns; Match's follows the presets and the analysis.
        m[1] = { "Vocal match", "Match", "Égalise et compresse ta voix automatiquement",
                 { { "Intensité", 0, 100, 50, "%" }, { "Anti-résonance", 0, 100, 50, "%" }, { "Sifflantes", 0, 100, 30, "%", false, true } }, {}, "Corriger" };
        for (const auto& p : vm::profiles()) m[1].presets.push_back (p.name);
        m[2] = { "Vox", "Vox", "Nettoie, compresse et adoucit les sifflantes",
                 { { "Nettoyage", 0, 100, 35, "%" }, { "Compression", 0, 100, 25, "%" }, { "Sifflantes", 0, 100, 25, "%" },
                   { "Air", 0, 100, 25, "%" }, { "Chaleur", 0, 100, 25, "%" }, { "Sortie", -12, 12, 0, "dB" } },
                 { "Natural voice", "Upfront lead", "Soft & warm" }, "Compresser" };
        m[3] = { "Vocal lift", "Lift", "Fait ressortir la voix dans le mix", { { "Présence", 0, 100, 40, "%" } }, names (liftPresets()), "Faire ressortir" };
        m[4] = { "EQ", "EQ", "Égaliseur 8 bandes, à régler sur la courbe", { { "Sortie", -12, 12, 0, "dB" } }, {}, "Corriger" };
        for (const auto& p : eqPresets()) m[4].presets.push_back (p.name);
        m[5] = { "Lead", "Lead", "Rend la voix forte et régulière, coupe le bruit",
                 { { "Compression", 0, 100, 40, "%" }, { "Anti-bruit", -60, -20, -60, "gate" }, { "Gain", -12, 12, 0, "dB" } }, names (leadPresets()), "Compresser" };
        m[6] = { "Knock", "Knock", "Ajoute du grain et du mordant",
                 { { "Saturation", 0, 100, 30, "%" }, { "Attaque", 0, 100, 15, "%" }, { "Mix", 0, 100, 100, "%" } }, names (knockPresets()), "Faire ressortir" };
        m[7] = { "Pitch", "Pitch", "Doublure, octave, voix aiguë ou grave",
                 { { "Hauteur", -12, 12, 0, "st" }, { "Désaccord", -50, 50, 9, "ct" }, { "Mix", 0, 100, 45, "%" } }, names (pitchPresets()), "Effets" };
        m[8] = { "Color", "Color", "Effet cassette, radio, téléphone",
                 { { "Grain", 0, 100, 30, "%" }, { "Brillance", 0, 100, 60, "%" }, { "Mix", 0, 100, 100, "%" } }, names (colorPresets()), "Effets" };
        m[9] = { "Mod", "Mod", "Élargit et fait bouger la voix (chorus, flanger)",
                 { { "Vitesse", 0, 100, 30, "%" }, { "Profondeur", 0, 100, 45, "%" }, { "Largeur", 0, 150, 120, "%" }, { "Mix", 0, 100, 50, "%" } }, names (modPresets()), "Effets" };
        m[10] = { "Gate", "Gate", "Coupe le bruit de fond dès que tu t'arrêtes de chanter",
                  { { "Seuil", -70, -20, -45, "dB" }, { "Réduction", -60, 0, -30, "dB" }, { "Maintien", 0, 300, 60, "ms" }, { "Relâchement", 20, 400, 120, "ms" } },
                  names (gatePresets()), "Corriger" };
        return m;
    }();
    return table[(size_t) juce::jlimit (0, typeCount - 1, (int) t)];
}

/** Knob values (real units) a module preset sets. */
inline std::array<float, maxKnobs> presetKnobs (Type t, int preset)
{
    std::array<float, maxKnobs> k {};
    const auto& specs = info (t).knobs;
    for (size_t i = 0; i < specs.size(); ++i) k[i] = specs[i].def;
    auto from = [&] (const std::vector<KnobPreset>& l) { const auto& p = l[(size_t) juce::jlimit (0, (int) l.size() - 1, preset)]; for (size_t i = 0; i < specs.size(); ++i) k[i] = p.knobs[i]; };
    switch (t)
    {
        case Type::vox:
        {
            const float v[3][6] { { 35, 25, 25, 25, 25, 50 }, { 45, 60, 50, 35, 30, 45 }, { 25, 40, 35, 10, 55, 50 } };
            const auto& p = v[juce::jlimit (0, 2, preset)];
            for (int i = 0; i < 5; ++i) k[(size_t) i] = p[i];
            k[5] = (p[5] - 50) * 24 / 100;   // VOX Output: 50 = 0 dB, range -12..+12 dB
            break;
        }
        case Type::lift:  from (liftPresets()); break;
        case Type::lead:  from (leadPresets()); break;
        case Type::knock: from (knockPresets()); break;
        case Type::pitch: from (pitchPresets()); break;
        case Type::color: from (colorPresets()); break;
        case Type::mod:   from (modPresets()); break;
        case Type::gate:  from (gatePresets()); break;
        default: break;
    }
    return k;
}

/** What a module needs to know besides its own knobs. */
struct Context
{
    int preset = 0;
    std::array<float, maxKnobs> knobs {};   // real units
    double bpm = 120;
    int voiceType = 1;
    const vm::Settings* analysis = nullptr; // analysis fields only (analyzed, analysis, markers)
    const EqBands* eq = nullptr;            // the bands of an EQ slot
};

class Module
{
public:
    virtual ~Module() = default;
    virtual void prepare (double rate, int maxBlock) = 0;
    virtual void reset() = 0;
    virtual int latency() const { return 0; }
    /** Share of the processed signal in the slot's output (a Mix knob); 1 for most modules. */
    virtual float wetAmount (const Context&) const { return 1.0f; }
    virtual void process (float* left, float* right, int n, const Context&) = 0;
    /** Current gain reduction of the module's compressor, in dB (positive), for the meters. */
    virtual float gainReductionDb() const { return 0.0f; }
};

class MatchModule final : public Module
{
public:
    void prepare (double rate, int) override { engine.setSettings (settings ({})); engine.prepare (rate); }
    void reset() override { engine.reset(); }
    void process (float* left, float* right, int n, const Context& c) override
    {
        engine.setSettings (settings (c));
        float* ch[2] { left, right };
        engine.process (ch, 2, n);
        float gr = 0;
        for (int b = 0; b < vm::numCompBands; ++b) { bandGr[(size_t) b] = engine.gainReductionDb (b); gr = std::max (gr, bandGr[(size_t) b]); }
        lastGr = gr;
    }
    float gainReductionDb() const override { return lastGr; }
    /** Compression of one band (Corps, Présence, Air), in dB, for the display. */
    float bandReductionDb (int b) const { return bandGr[(size_t) juce::jlimit (0, 2, b)]; }

private:
    static vm::Settings settings (const Context& c)
    {
        vm::Settings s;
        if (c.analysis != nullptr)
        {
            s.analyzed = c.analysis->analyzed;
            s.analysis = c.analysis->analysis;
            s.markerCount = c.analysis->markerCount;
            s.markerHz = c.analysis->markerHz;
            s.markerDepth = c.analysis->markerDepth;
            s.markerOn = c.analysis->markerOn;
        }
        s.voiceType = c.voiceType;
        s.profile = juce::jlimit (0, 3, c.preset);
        s.intensity = c.knobs[0] / 100;
        s.resonance = c.knobs[1] / 100;
        s.deEss = c.knobs[2] / 100;
        s.autoGain = false;   // the chain has its own Volume auto
        return s;
    }
    vm::Engine engine;
    std::array<float, 3> bandGr {};
    float lastGr = 0;
};

//==============================================================================
/** Base of the modules that run 4x oversampled, like the original plugins (VOX, Vocal Lift, Knock, Glue). */
class OversampledModule : public Module
{
public:
    void prepare (double rate, int maxBlock) override
    {
        oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
            2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversampling->initProcessing ((size_t) maxBlock);
        prepareAt (rate * 4);
    }
    void reset() override { if (oversampling) oversampling->reset(); resetDsp(); }
    int latency() const override { return oversampling ? (int) oversampling->getLatencyInSamples() : 0; }
    void process (float* left, float* right, int n, const Context& c) override
    {
        float* ch[2] { left, right };
        juce::dsp::AudioBlock<float> block (ch, 2, (size_t) n);
        auto up = oversampling->processSamplesUp (block);
        begin (c);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            float frame[2] { up.getSample (0, (int) i), up.getSample (1, (int) i) };
            tick (frame);
            up.setSample (0, (int) i, frame[0]);
            up.setSample (1, (int) i, frame[1]);
        }
        oversampling->processSamplesDown (block);
        end (left, right, n);
    }

protected:
    virtual void prepareAt (double rate) = 0;
    virtual void resetDsp() = 0;
    virtual void begin (const Context&) = 0;     // reads the knobs once per block
    virtual void tick (float* frame) = 0;        // one 4x sample, stereo
    virtual void end (float*, float*, int) {}    // at the host rate, after downsampling
    static void smoothTo (juce::SmoothedValue<float>& s, float v, bool& primed)
    { if (primed) s.setTargetValue (v); else s.setCurrentAndTargetValue (v); }
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
};

class VoxModule final : public OversampledModule
{
    void prepareAt (double rate) override { dsp.prepare (rate); for (auto& s : v) s.reset (rate, 0.03); primed = false; }
    void resetDsp() override { dsp.prepare (rate4()); primed = false; }
    void begin (const Context& c) override
    {
        const float targets[6] { c.knobs[0] / 100, c.knobs[1] / 100, c.knobs[2] / 100, c.knobs[3] / 100, c.knobs[4] / 100,
                                 juce::jlimit (0.f, 1.f, c.knobs[5] / 24 + 0.5f) };
        for (int i = 0; i < 6; ++i) smoothTo (v[(size_t) i], targets[i], primed);
        primed = true;
    }
    void tick (float* frame) override
    {
        const float clean = v[0].getNextValue();
        float rest[5];
        for (int i = 0; i < 5; ++i) rest[i] = v[(size_t) i + 1].getNextValue();
        dsp.tick (frame, 2, clean, rest);
    }
    double rate4() const { return storedRate; }
public:
    float gainReductionDb() const override { return dsp.reductionDb(); }
    void prepare (double rate, int maxBlock) override { storedRate = rate * 4; OversampledModule::prepare (rate, maxBlock); }
private:
    VoxDSP dsp;
    std::array<juce::SmoothedValue<float>, 6> v;
    double storedRate = 192000;
    bool primed = false;
};

class LiftModule final : public OversampledModule
{
    void prepareAt (double rate) override { dsp.prepare (rate); amount.reset (rate, 0.03); primed = false; }
    void resetDsp() override { dsp.reset(); primed = false; }
    void begin (const Context& c) override { smoothTo (amount, c.knobs[0] / 100, primed); primed = true; }
    void tick (float* frame) override { dsp.tick (frame, 2, amount.getNextValue()); }
    LiftDSP dsp;
    juce::SmoothedValue<float> amount;
    bool primed = false;
};

/** Knock for the voice: the saturation and the attack of Swell Knock as two separate controls; no low boost. */
class KnockModule final : public OversampledModule
{
    void prepareAt (double r) override
    {
        auto coeff = [r] (double ms) { return float (std::exp (-1.0 / (ms * 0.001 * r))); };
        fa = coeff (0.3); fr = coeff (18); sa = coeff (25); sr = coeff (100);
        saturation.reset (r, 0.03); attack.reset (r, 0.03);
        resetDsp();
    }
    void resetDsp() override { fast = slow = 0; primed = false; }
    void begin (const Context& c) override
    {
        smoothTo (saturation, c.knobs[0] / 100, primed);
        smoothTo (attack, c.knobs[1] / 100, primed);
        primed = true;
    }
    void tick (float* x) override
    {
        const float sat = saturation.getNextValue(), att = attack.getNextValue();
        const float peak = std::max (std::abs (x[0]), std::abs (x[1]));
        const float f = peak > fast ? fa : fr, s = peak > slow ? sa : sr;
        fast = f * fast + (1 - f) * peak;
        slow = s * slow + (1 - s) * peak;
        const float transient = std::clamp ((fast - slow) / (slow + 0.025f), 0.f, 1.f);
        const float gain = 1 + 1.4f * att * transient;
        const float drive = 1 + 2.6f * sat * sat;
        const float compensation = 1 / std::sqrt (drive);
        for (int c = 0; c < 2; ++c)
        {
            const float shaped = x[c] * gain;
            const float wet = std::tanh (shaped * drive) * compensation;
            x[c] = shaped + (wet - shaped) * sat;
        }
    }
    float fast = 0, slow = 0, fa = 0, fr = 0, sa = 0, sr = 0;
    juce::SmoothedValue<float> saturation, attack;
    bool primed = false;
};


//==============================================================================
/** The parametric EQ of Swell EQ, with the bands stored in the slot. */
class EqModule final : public Module
{
public:
    void prepare (double rate, int) override { eq.prepare (rate, 2); }
    void reset() override { eq.reset(); }
    void process (float* left, float* right, int n, const Context& c) override
    {
        if (c.eq != nullptr)
            for (int b = 0; b < swelleq::maxBands; ++b)
            {
                auto s = c.eq->bands[(size_t) b];
                s.on = s.on && c.eq->used[(size_t) b];
                eq.setBand (b, s);
            }
        eq.setOutputDb (c.knobs[0]);
        float* ch[2] { left, right };
        eq.process (ch, 2, n);
    }
private:
    swelleq::Engine eq;
};

/** Swell Lead: gate, one-knob compression with automatic make-up, gain. */
class LeadModule final : public Module
{
public:
    void prepare (double rate, int) override { dsp.prepare (rate, 0, 6); }
    void reset() override { dsp.reset(); }
    int latency() const override { return dsp.latency(); }
    float gainReductionDb() const override { return gr; }
    void process (float* left, float* right, int n, const Context& c) override
    {
        const float comp = c.knobs[0] / 100, gate = c.knobs[1] <= -59.5f ? LeadDSP::gateOffDb : c.knobs[1], out = c.knobs[2];
        for (int i = 0; i < n; ++i)
        {
            float x[2] { left[i], right[i] };
            dsp.tick (x, 2, comp, gate, out);
            left[i] = x[0]; right[i] = x[1];
        }
        gr = -dsp.takeCompReductionDb();
    }
private:
    LeadDSP dsp;
    float gr = 0;
};

/** The pitch stage of Ad-lib FX: octaves, fifths and a detuned doubler. */
class PitchModule final : public Module
{
public:
    void prepare (double rate, int) override { sr = rate; pitch.prepare (rate); }
    void reset() override { pitch.prepare (sr); }
    void process (float* left, float* right, int n, const Context& c) override
    {
        AdLib::Settings s;
        s.semitones = c.knobs[0]; s.fineCents = c.knobs[1]; s.pitchMix = c.knobs[2] / 100;
        for (int start = 0; start < n; start += AdLib::maxBlock)
            pitch.process (left + start, right + start, std::min (AdLib::maxBlock, n - start), s);
    }
private:
    double sr = 48000;
    AdLib::Pitch pitch;
};

/** The colour stage of Ad-lib FX: tape, warm, fuzz, crush, phone, radio, megaphone. */
class ColorModule final : public Module
{
public:
    void prepare (double rate, int) override { sr = rate; color.prepare (rate); }
    void reset() override { color.prepare (sr); }
    void process (float* left, float* right, int n, const Context& c) override
    {
        AdLib::Settings s;
        s.colorOn = true;
        s.colorMode = colorPresets()[(size_t) juce::jlimit (0, (int) colorPresets().size() - 1, c.preset)].mode;
        s.dirt = c.knobs[0] / 100; s.colorTone = c.knobs[1] / 100; s.colorMix = c.knobs[2] / 100;
        for (int start = 0; start < n; start += AdLib::maxBlock)
            color.process (left + start, right + start, std::min (AdLib::maxBlock, n - start), s);
    }
private:
    double sr = 48000;
    AdLib::Color color;
};

/** The modulation stages of Ad-lib FX (doubler, chorus, wide, flanger) and a width control. */
class ModModule final : public Module
{
public:
    void prepare (double rate, int) override { sr = rate; mod.prepare (rate); flange.prepare (rate); }
    void reset() override { mod.prepare (sr); flange.prepare (sr); }
    void process (float* left, float* right, int n, const Context& c) override
    {
        const int mode = modPresets()[(size_t) juce::jlimit (0, (int) modPresets().size() - 1, c.preset)].mode;
        AdLib::Settings s;
        const float rate = c.knobs[0] / 100, depth = c.knobs[1] / 100, mix = c.knobs[3] / 100;
        s.modOn = mode < 3; s.modMode = juce::jlimit (0, 2, mode); s.modRate = rate; s.modDepth = depth; s.modMix = mix;
        s.flangeOn = mode >= 3; s.flangeMode = mode == 4 ? 1 : 0; s.flangeRate = rate; s.flangeDepth = depth; s.flangeMix = mix;
        const float side = c.knobs[2] / 100;
        for (int start = 0; start < n; start += AdLib::maxBlock)
        {
            const int m = std::min (AdLib::maxBlock, n - start);
            float* l = left + start; float* r = right + start;
            if (s.modOn) mod.process (l, r, m, s);
            flange.process (l, r, m, s);
            for (int i = 0; i < m; ++i)
            {
                const float mid = (l[i] + r[i]) * 0.5f, sd = (l[i] - r[i]) * 0.5f * side;
                l[i] = mid + sd; r[i] = mid - sd;
            }
        }
    }
private:
    double sr = 48000;
    AdLib::Mod mod;
    AdLib::Flange flange;
};

/**
 * Noise gate for the voice: closes as soon as the singer stops, so the room noise, the headphones' bleed
 * and the breaths between phrases go away. The detector listens through a high-pass filter (rumble and
 * handling noise don't open it), opens fast, holds a moment after the last syllable, then closes over
 * the release time. Hysteresis (opens at the threshold, closes 4 dB below) avoids chatter. No look-ahead:
 * the chain's latency stays the same.
 */
class GateModule final : public Module
{
public:
    void prepare (double rate, int) override
    {
        sr = rate;
        hpCoef = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 100.0 / rate);
        detAttack = coeff (0.2); detRelease = coeff (25); openCoef = coeff (0.25);
        reset();
    }
    void reset() override { hpL = hpR = prevL = prevR = 0; env = 0; gain = 1; holdLeft = 0; open = true; reduction = 0; }
    float gainReductionDb() const override { return reduction; }
    void process (float* left, float* right, int n, const Context& c) override
    {
        const float threshold = c.knobs[0], rangeDb = std::min (0.0f, c.knobs[1]);
        const int hold = (int) (c.knobs[2] * 0.001f * (float) sr);
        const float closeCoef = coeff (std::max (5.0f, c.knobs[3]));
        const float floorGain = juce::Decibels::decibelsToGain (rangeDb);
        for (int i = 0; i < n; ++i)
        {
            // One-pole high-pass on the detector only.
            hpL = hpCoef * (hpL + left[i] - prevL); prevL = left[i];
            hpR = hpCoef * (hpR + right[i] - prevR); prevR = right[i];
            const float peak = std::max (std::abs (hpL), std::abs (hpR));
            const float a = peak > env ? detAttack : detRelease;
            env = a * env + (1 - a) * peak;
            const float envDb = juce::Decibels::gainToDecibels (env, -120.0f);
            if (envDb > threshold) { open = true; holdLeft = hold; }
            else if (envDb < threshold - 4.0f) { if (holdLeft > 0) --holdLeft; else open = false; }
            const float target = open ? 1.0f : floorGain;
            const float k = target > gain ? openCoef : closeCoef;
            gain = k * gain + (1 - k) * target;
            left[i] *= gain; right[i] *= gain;
        }
        reduction = -juce::Decibels::gainToDecibels (gain, -60.0f);
    }
private:
    float coeff (float ms) const { return (float) std::exp (-1.0 / (ms * 0.001 * sr)); }
    double sr = 48000;
    float hpCoef = 0, hpL = 0, hpR = 0, prevL = 0, prevR = 0;
    float env = 0, gain = 1, detAttack = 0, detRelease = 0, openCoef = 0, reduction = 0;
    int holdLeft = 0;
    bool open = true;
};

inline std::unique_ptr<Module> create (Type t)
{
    switch (t)
    {
        case Type::match: return std::make_unique<MatchModule>();
        case Type::vox:   return std::make_unique<VoxModule>();
        case Type::lift:  return std::make_unique<LiftModule>();
        case Type::eq:    return std::make_unique<EqModule>();
        case Type::lead:  return std::make_unique<LeadModule>();
        case Type::knock: return std::make_unique<KnockModule>();
        case Type::pitch: return std::make_unique<PitchModule>();
        case Type::color: return std::make_unique<ColorModule>();
        case Type::mod:   return std::make_unique<ModModule>();
        case Type::gate:  return std::make_unique<GateModule>();
        default: return nullptr;
    }
}

//==============================================================================
// Parallel sends: Space (reverb) and Time (delay), both from the Space & Time engine.
enum class Send { space = 0, time };
constexpr int sendCount = 2;
constexpr int sendKnobs = 6;

struct SendInfo { const char* name; const char* role; std::vector<KnobSpec> knobs; std::vector<std::string> presets; std::vector<int> source; };
inline const SendInfo& sendInfo (Send s)
{
    static const std::array<SendInfo, sendCount> table {{
        { "Space", "Reverb en parallèle de la chaîne",
          { { "Envoi", 0, 100, 22, "%" }, { "Taille", 0, 100, 38, "%" }, { "Pré-délai", 0, 150, 35, "ms" }, { "Largeur", 0, 150, 100, "%" }, { "Voix devant", 0, 100, 65, "%" } },
          { "Vocal plate", "Petite pièce", "Wide", "Dreamy", "Hall chaud", "Nuages" }, { 0, 9, 3, 4, 10, 19 } },
        { "Time", "Écho en parallèle de la chaîne",
          { { "Envoi", 0, 100, 25, "%" }, { "Répétitions", 0, 90, 30, "%" }, { "Brillance", 0, 100, 60, "%" }, { "Largeur", 0, 150, 100, "%" }, { "Voix devant", 0, 100, 70, "%" }, { "Ping-pong", 0, 1, 0, "", true } },
          { "Rap throw", "Slap", "Écho clair", "Pointé", "Écho piano", "Dérive" }, { 2, 1, 6, 7, 11, 18 } },
    }};
    return table[(size_t) s];
}

inline std::array<float, maxKnobs> sendPresetKnobs (Send which, int preset)
{
    const auto& inf = sendInfo (which);
    const auto& v = space::presets[(size_t) inf.source[(size_t) juce::jlimit (0, (int) inf.source.size() - 1, preset)]].values;
    std::array<float, maxKnobs> k {};
    if (which == Send::space) { k[0] = std::max (12.0f, v[7]); k[1] = v[6]; k[2] = v[15]; k[3] = v[12]; k[4] = v[8]; }
    else { k[0] = std::max (15.0f, v[5]); k[1] = v[4]; k[2] = juce::jlimit (0.0f, 100.0f, (v[11] - 2000.0f) / 100.0f); k[3] = v[9]; k[4] = v[8]; k[5] = 0; }
    return k;
}

/** One send: the whole Space & Time engine with only its reverb (Space) or only its delay (Time). Returns the wet signal. */
class SendEngine
{
public:
    explicit SendEngine (Send w) : which (w) {}
    void prepare (double rate, int maxBlock) { engine.prepare (rate); wetL.assign ((size_t) maxBlock, 0); wetR.assign ((size_t) maxBlock, 0); }
    void reset() { engine.reset(); }
    /** Adds the return of this send to out (l, r), from the signal in (inL, inR). */
    void process (const float* inL, const float* inR, float* l, float* r, int n, int preset, const std::array<float, maxKnobs>& k, double bpm)
    {
        const auto& inf = sendInfo (which);
        auto v = space::presets[(size_t) inf.source[(size_t) juce::jlimit (0, (int) inf.source.size() - 1, preset)]].values;
        float ping = 0;
        if (which == Send::space) { v[0] = 0; v[1] = 1; v[7] = k[0]; v[6] = k[1]; v[15] = k[2]; v[12] = k[3]; v[8] = k[4]; }
        else { v[0] = 1; v[1] = 0; v[5] = k[0]; v[4] = k[1]; v[11] = 2000.0f + k[2] * 100.0f; v[9] = k[3]; v[8] = k[4]; ping = k[5] > 0.5f ? 1.0f : 0.0f; }
        std::copy (inL, inL + n, wetL.begin());
        std::copy (inR, inR + n, wetR.begin());
        engine.process (wetL.data(), wetR.data(), n, v, ping, bpm);
        for (int i = 0; i < n; ++i) { l[i] += wetL[(size_t) i] - inL[i]; r[i] += wetR[(size_t) i] - inR[i]; }
    }
private:
    Send which;
    space::Engine engine;
    std::vector<float> wetL, wetR;
};
} // namespace chain
