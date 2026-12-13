// Engine checks for Swell Chain: neutrality, constant latency, stability of every module and chain preset.
#include <JuceHeader.h>
#include "../Source/ChainPresets.h"
#include <cstdio>
#include <random>

using namespace chain;

static int failures = 0;
static void check (bool ok, const char* what, double value = 0)
{
    std::printf ("%s  %s (%.3f)\n", ok ? "PASS" : "FAIL", what, value);
    if (! ok) ++failures;
}

/** A voice-like test signal: a pitched tone with harmonics, syllables and some noise. */
static std::vector<float> voice (double rate, double seconds, unsigned seed = 3)
{
    std::mt19937 gen (seed);
    std::normal_distribution<float> noise (0, 0.02f);
    std::vector<float> x ((size_t) (rate * seconds));
    double phase = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / rate;
        const double f0 = 180 + 30 * std::sin (2 * juce::MathConstants<double>::pi * 0.7 * t);
        phase += 2 * juce::MathConstants<double>::pi * f0 / rate;
        double s = 0;
        for (int h = 1; h <= 8; ++h) s += std::sin (phase * h) / h;
        const double syllable = std::max (0.0, std::sin (2 * juce::MathConstants<double>::pi * 2.5 * t));
        x[i] = (float) (0.12 * s * syllable) + noise (gen) * (float) syllable;
    }
    return x;
}

struct Out { std::vector<float> left, right; };

static Out run (Engine& e, const std::vector<float>& in, const ChainSettings& c, int block = 512)
{
    Out r { in, in };
    for (size_t start = 0; start < in.size(); start += (size_t) block)
    {
        const int n = (int) std::min<size_t> ((size_t) block, in.size() - start);
        e.process (r.left.data() + start, r.right.data() + start, n, c);
    }
    return r;
}

static double rmsDb (const std::vector<float>& x, size_t from, size_t to)
{
    double e = 0;
    for (size_t i = from; i < to; ++i) e += (double) x[i] * x[i];
    return 10 * std::log10 (e / (double) std::max<size_t> (1, to - from) + 1e-30);
}

static bool finite (const Out& r)
{
    for (size_t i = 0; i < r.left.size(); ++i)
        if (! std::isfinite (r.left[i]) || ! std::isfinite (r.right[i])) return false;
    return true;
}

static float peak (const Out& r)
{
    float p = 0;
    for (size_t i = 0; i < r.left.size(); ++i) p = std::max ({ p, std::abs (r.left[i]), std::abs (r.right[i]) });
    return p;
}

int main()
{

    // 1. An empty chain is a pure delay of exactly its reported latency.
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        Engine e; e.prepare (rate, 512);
        ChainSettings c; c.autoGain = false;
        std::vector<float> impulse ((size_t) rate / 10, 0.0f); impulse[100] = 0.5f;
        auto r = run (e, impulse, c);
        size_t at = 0; for (size_t i = 0; i < r.left.size(); ++i) if (std::abs (r.left[i]) > 0.25f) at = i;
        char label[96]; std::snprintf (label, sizeof label, "chaîne vide = retard de %d échantillons à %.0f Hz", e.latency(), rate);
        check ((int) at - 100 == e.latency() && std::abs (r.left[at] - 0.5f) < 1e-6f, label, (double) at - 100);
    }

    // 2. Each module alone, at its defaults: finite, stable, not silent, and the latency does not move.
    for (int t = 1; t < typeCount; ++t)
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            Engine e; e.prepare (rate, 480);
            const int latency = e.latency();
            ChainSettings c; c.autoGain = false;
            c.slots[2].type = (Type) t;
            c.slots[2].knobs = presetKnobs ((Type) t, 0);
            if ((Type) t == Type::eq) c.slots[2].eq = eqBandsFor (1);
            auto in = voice (rate, 3.0);
            auto r = run (e, in, c, 480);
            const double level = rmsDb (r.left, in.size() / 2, in.size());
            const double growth = rmsDb (r.left, in.size() * 3 / 4, in.size()) - rmsDb (r.left, in.size() / 2, in.size() * 3 / 4);
            char label[128]; std::snprintf (label, sizeof label, "%s seul à %.0f Hz (niveau dB)", info ((Type) t).name, rate);
            check (finite (r) && level > -40 && std::abs (growth) < 3 && peak (r) < 4 && e.latency() == latency, label, level);
        }

    // 2b. Gate: the voice goes through untouched, the background noise drops as soon as it stops.
    {
        const double rate = 48000;
        Engine e; e.prepare (rate, 512);
        ChainSettings c; c.autoGain = false;
        c.slots[0].type = Type::gate;
        c.slots[0].knobs = presetKnobs (Type::gate, 0);
        juce::Random rnd (7);
        std::vector<float> in ((size_t) rate * 2);
        for (size_t i = 0; i < in.size(); ++i)
        {
            const float noise = (rnd.nextFloat() * 2 - 1) * 0.001f;   // about -63 dB RMS
            const float voice = i < (size_t) rate ? 0.25f * std::sin (2 * juce::MathConstants<float>::pi * 220.0f * (float) i / (float) rate) : 0.0f;
            in[i] = voice + noise;
        }
        auto r = run (e, in, c);
        const size_t lat = (size_t) e.latency();
        const double voiceIn = rmsDb (in, (size_t) rate / 4, (size_t) rate * 3 / 4);
        const double voiceOut = rmsDb (r.left, (size_t) rate / 4 + lat, (size_t) rate * 3 / 4 + lat);
        const double noiseIn = rmsDb (in, (size_t) (rate * 1.5), in.size() - lat);
        const double noiseOut = rmsDb (r.left, (size_t) (rate * 1.5) + lat, in.size());
        check (std::abs (voiceOut - voiceIn) < 0.5, "Gate : la voix passe sans changer de niveau (écart dB)", voiceOut - voiceIn);
        check (noiseIn - noiseOut > 20, "Gate : le bruit baisse quand la voix s'arrête (dB)", noiseIn - noiseOut);
    }

    // 3. Every chain preset: finite, bounded, no runaway, Volume auto close to the input level.
    for (const auto& p : chainPresets())
    {
        Engine e; e.prepare (48000, 512);
        ChainSettings c; c.autoGain = true;
        c.slots = slotsFor (p);
        c.sends = sendsFor (p);
        auto in = voice (48000, 8.0, 11);
        auto r = run (e, in, c);
        const double gap = rmsDb (r.left, in.size() * 5 / 8, in.size()) - rmsDb (in, in.size() * 5 / 8, in.size());
        char label[128]; std::snprintf (label, sizeof label, "preset %s : stable, écart de niveau (dB)", p.name);
        check (finite (r) && peak (r) < 4 && std::abs (gap) < 3, label, gap);
    }

    // 4. Silence stays silent through the fullest chains.
    for (const auto& p : chainPresets())
    {
        Engine e; e.prepare (48000, 512);
        ChainSettings c; c.slots = slotsFor (p); c.sends = sendsFor (p);
        auto r = run (e, std::vector<float> (48000, 0.0f), c);
        if (peak (r) > 1e-5f) { check (false, p.name, peak (r)); }
    }
    check (true, "silence : tous les presets restent silencieux (sinon listé au-dessus)");

    // 5. Switching every slot off brings back the dry signal, delayed.
    {
        Engine e; e.prepare (48000, 512);
        ChainSettings c; c.autoGain = false;
        c.slots = slotsFor (chainPresets()[0]);
        auto in = voice (48000, 2.0);
        run (e, in, c);
        for (auto& s : c.slots) s.on = false;
        run (e, std::vector<float> (48000 * 2, 0.0f), c);   // let the module fades finish
        auto r = run (e, in, c);
        double err = 0;
        const size_t d = (size_t) e.latency();
        for (size_t i = 24000; i < in.size(); ++i) err = std::max (err, (double) std::abs (r.left[i] - in[i - d]));
        check (err < 1e-5, "tout coupé : signal d'origine retardé (écart max)", err);
    }

    // 6. Bypass returns the dry signal, delayed.
    {
        Engine e; e.prepare (48000, 512);
        ChainSettings c; c.slots = slotsFor (chainPresets()[6]); c.bypass = true;
        auto in = voice (48000, 1.0);
        auto r = run (e, in, c);
        double err = 0;
        const size_t d = (size_t) e.latency();
        for (size_t i = 4800; i < in.size(); ++i) err = std::max (err, (double) std::abs (r.left[i] - in[i - d]));
        check (err < 1e-5, "bypass : signal d'origine retardé (écart max)", err);
    }

    // 7. Changing presets and moving modules while audio runs stays finite.
    {
        Engine e; e.prepare (44100, 256);
        ChainSettings c;
        auto in = voice (44100, 0.5, 5);
        bool ok = true;
        for (size_t i = 0; i < chainPresets().size(); ++i)
        {
            c.slots = slotsFor (chainPresets()[i]);
            if (i % 3 == 0) std::rotate (c.slots.begin(), c.slots.begin() + 1, c.slots.end());
            ok = ok && finite (run (e, in, c, 256));
        }
        check (ok, "changements de presets et de place en cours de lecture");
    }

    // 8. After a chain change, Volume auto catches up within a second: no level jump.
    {
        Engine e; e.prepare (48000, 512);
        ChainSettings c; c.autoGain = true;
        c.slots = slotsFor (chainPresets()[0]);
        auto in = voice (48000, 4.0, 13);
        run (e, in, c);
        double worst = 0;
        for (int target : { 10, 15, 1, 20 })   // Rage scream, Warm lead, R&B silk, Throw
        {
            c.slots = slotsFor (chainPresets()[(size_t) target]);
            c.sends = sendsFor (chainPresets()[(size_t) target]);
            e.requestFastAdapt();
            auto r = run (e, voice (48000, 2.0, 17 + (unsigned) target), c);
            const size_t from = 48000 / 2, to = r.left.size();
            const auto reference = voice (48000, 2.0, 17 + (unsigned) target);
            worst = std::max (worst, std::abs (rmsDb (r.left, from, to) - rmsDb (reference, from, to)));
        }
        check (worst < 4, "changement de chaîne : écart de niveau max après 0,5 s (dB)", worst);
    }

    // 9. An EQ with no band (Neutre) is transparent: the dry signal, delayed.
    {
        Engine e; e.prepare (48000, 512);
        ChainSettings c; c.autoGain = false;
        c.slots[0].type = Type::eq; c.slots[0].knobs = presetKnobs (Type::eq, 0); c.slots[0].eq = eqBandsFor (0);
        auto in = voice (48000, 1.0);
        auto r = run (e, in, c);
        double err = 0;
        const size_t d = (size_t) e.latency();
        for (size_t i = 4800; i < in.size(); ++i) err = std::max (err, (double) std::abs (r.left[i] - in[i - d]));
        check (err < 1e-5, "EQ neutre : transparent (écart max)", err);
    }

    // 10. The sends are parallel: with only Space and Time on, the output is the dry voice plus their returns,
    //     and their tails die out after the voice stops.
    for (int w = 0; w < sendCount; ++w)
    {
        Engine e; e.prepare (48000, 512);
        ChainSettings c; c.autoGain = false;
        c.sends[(size_t) w].on = true; c.sends[(size_t) w].knobs = sendPresetKnobs ((Send) w, 0);
        auto in = voice (48000, 2.0);
        in.resize (48000 * 14, 0.0f);
        auto r = run (e, in, c);
        double diff = 0;
        const size_t d = (size_t) e.latency();
        for (size_t i = 24000; i < 48000 * 2; ++i) diff = std::max (diff, (double) std::abs (r.left[i] - in[i - d]));
        const double tail = rmsDb (r.left, 48000 * 13, 48000 * 14);
        char label[128]; std::snprintf (label, sizeof label, "envoi %s : retour ajouté, queue éteinte après 11 s (dB)", sendInfo ((Send) w).name);
        check (finite (r) && diff > 1e-3 && peak (r) < 4 && tail < -70, label, tail);
    }

    std::printf (failures ? "\n%d test(s) en échec\n" : "\nTous les tests passent\n", failures);
    return failures ? 1 : 0;
}
