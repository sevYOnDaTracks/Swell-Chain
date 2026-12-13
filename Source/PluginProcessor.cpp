#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ResizableEditor.h"
#include "ChainText.h"

namespace
{
constexpr double captureSeconds = 12.0;

float specNormal (const std::vector<chain::KnobSpec>& specs, int k, float real)
{
    if ((size_t) k >= specs.size()) return 0;
    const auto& s = specs[(size_t) k];
    return juce::jlimit (0.0f, 1.0f, (real - s.min) / (s.max - s.min));
}

float specReal (const std::vector<chain::KnobSpec>& specs, int k, float normal)
{
    if ((size_t) k >= specs.size()) return 0;
    const auto& s = specs[(size_t) k];
    return s.min + normal * (s.max - s.min);
}

float toNormal (chain::Type t, int k, float real)
{
    const auto& specs = chain::info (t).knobs;
    if ((size_t) k >= specs.size()) return 0;
    const auto& s = specs[(size_t) k];
    return juce::jlimit (0.0f, 1.0f, (real - s.min) / (s.max - s.min));
}

float toReal (chain::Type t, int k, float normal)
{
    const auto& specs = chain::info (t).knobs;
    if ((size_t) k >= specs.size()) return 0;
    const auto& s = specs[(size_t) k];
    return s.min + normal * (s.max - s.min);
}
}

ChainProcessor::ChainProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "SwellChain", layout())
{
    for (auto& v : analysisEq) v = 0;
    for (auto& v : markerHz) v = 1000;
    for (auto& v : markerDepth) v = 0;
    for (auto& slotEq : eqStore) for (auto& v : slotEq) v = 0;
    // A new instance starts empty: the voice passes untouched until a preset or a module is chosen.
    newChain();
    slotsAB[0] = captureChain();
    slotsAB[1] = captureChain();
    undoStack.clear();
    pushUndo();
}

ChainProcessor::~ChainProcessor() { pool.removeAllJobs (true, 4000); }

juce::AudioProcessorValueTreeState::ParameterLayout ChainProcessor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    StringArray types;
    for (int t = 0; t < chain::typeCount; ++t) types.add (chain::tx (chain::info ((chain::Type) t).name));
    for (int s = 0; s < chain::slotCount; ++s)
    {
        const String n = "Slot " + String (s + 1) + " ";
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::type (s), 1 }, n + "Module", types, 0));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::on (s), 1 }, n + "On", true));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { ids::preset (s), 1 }, n + "Preset", 0, 31, 0));
        for (int k = 0; k < chain::maxKnobs; ++k)
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::knob (s, k), 1 }, n + "Knob " + String (k + 1),
                                                          NormalisableRange<float> (0, 1), 0.5f));
    }
    for (int s = 0; s < chain::sendCount; ++s)
    {
        const String n = String (chain::sendInfo ((chain::Send) s).name) + " ";
        l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::sendOn (s), 1 }, n + "On", false));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { ids::sendPreset (s), 1 }, n + "Preset", 0, 15, 0));
        for (int k = 0; k < chain::sendKnobs; ++k)
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::sendKnob (s, k), 1 }, n + "Knob " + String (k + 1),
                                                          NormalisableRange<float> (0, 1), 0.3f));
    }
    StringArray voices;
    for (const auto& v : vm::voiceTypes()) voices.add (chain::tx (v.name));
    StringArray solos { chain::tx ("Aucun") };
    for (int s = 0; s < chain::slotCount; ++s) solos.add (String (s + 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::input, 1 }, chain::tx ("Entrée"), NormalisableRange<float> (-12, 12, 0.5f), 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::mix, 1 }, swell::tr ("Mix", "Mix", "Mezcla"), NormalisableRange<float> (0, 100, 1), 100.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::output, 1 }, swell::tr ("Gain", "Gain", "Ganancia"), NormalisableRange<float> (-12, 12, 0.1f), 0.0f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::autoGain, 1 }, swell::tr ("Auto volume", "Volume auto", "Volumen auto"), true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::voiceType, 1 }, swell::tr ("Voice type", "Type de voix", "Tipo de voz"), voices, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::solo, 1 }, "Solo", solos, 0));
    return l;
}

bool ChainProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()) && out == l.getMainInputChannelSet();
}

void ChainProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    rate = sampleRate;
    engine.prepare (sampleRate, samplesPerBlock);
    monoRight.assign ((size_t) std::max (512, samplesPerBlock), 0.0f);
    setLatencySamples (engine.latency());
    // Allocated here, never on the audio thread, and never while the analysis reads it.
    if (captureState.load() == 1) captureState = 0;
    if (captureState.load() == 0 && capture.size() != size_t (sampleRate * captureSeconds))
        capture.assign (size_t (sampleRate * captureSeconds), 0.0f);
}

chain::SlotState ChainProcessor::slot (int s) const
{
    chain::SlotState st;
    auto raw = [this] (const juce::String& id) { return state.getRawParameterValue (id)->load(); };
    st.type = (chain::Type) juce::jlimit (0, chain::typeCount - 1, juce::roundToInt (raw (ids::type (s))));
    st.on = raw (ids::on (s)) > 0.5f;
    st.preset = juce::roundToInt (raw (ids::preset (s)));
    for (int k = 0; k < chain::maxKnobs; ++k) st.knobs[(size_t) k] = toReal (st.type, k, raw (ids::knob (s, k)));
    if (st.type == chain::Type::eq) st.eq = readEq (s);
    return st;
}

chain::SendState ChainProcessor::send (int s) const
{
    chain::SendState st;
    auto raw = [this] (const juce::String& id) { return state.getRawParameterValue (id)->load(); };
    const auto& specs = chain::sendInfo ((chain::Send) s).knobs;
    st.on = raw (ids::sendOn (s)) > 0.5f;
    st.preset = juce::roundToInt (raw (ids::sendPreset (s)));
    for (int k = 0; k < chain::sendKnobs; ++k) st.knobs[(size_t) k] = specReal (specs, k, raw (ids::sendKnob (s, k)));
    return st;
}

chain::EqBands ChainProcessor::readEq (int s) const
{
    chain::EqBands e;
    const auto& store = eqStore[(size_t) s];
    for (int b = 0; b < swelleq::maxBands; ++b)
    {
        const int o = b * eqValues;
        e.used[(size_t) b] = store[(size_t) o].load() > 0.5f;
        auto& band = e.bands[(size_t) b];
        band.on = store[(size_t) o + 1].load() > 0.5f;
        band.type = (swelleq::BandType) juce::jlimit (0, swelleq::numBandTypes - 1, (int) store[(size_t) o + 2].load());
        band.slope = juce::jlimit (0, 3, (int) store[(size_t) o + 3].load());
        band.freq = std::max (10.0f, store[(size_t) o + 4].load());
        band.gain = store[(size_t) o + 5].load();
        band.q = std::max (0.1f, store[(size_t) o + 6].load());
    }
    return e;
}

void ChainProcessor::writeEq (int s, const chain::EqBands& e)
{
    auto& store = eqStore[(size_t) s];
    for (int b = 0; b < swelleq::maxBands; ++b)
    {
        const int o = b * eqValues;
        const auto& band = e.bands[(size_t) b];
        store[(size_t) o] = e.used[(size_t) b] ? 1.0f : 0.0f;
        store[(size_t) o + 1] = band.on ? 1.0f : 0.0f;
        store[(size_t) o + 2] = (float) (int) band.type;
        store[(size_t) o + 3] = (float) band.slope;
        store[(size_t) o + 4] = band.freq;
        store[(size_t) o + 5] = band.gain;
        store[(size_t) o + 6] = band.q;
    }
}

void ChainProcessor::setEqBand (int s, int band, const swelleq::BandSettings& b, bool used)
{
    if (band < 0 || band >= swelleq::maxBands) return;
    auto e = readEq (s);
    e.bands[(size_t) band] = b;
    e.used[(size_t) band] = used;
    writeEq (s, e);
}

int ChainProcessor::addEqBand (int s, const swelleq::BandSettings& b)
{
    auto e = readEq (s);
    for (int i = 0; i < swelleq::maxBands; ++i)
        if (! e.used[(size_t) i]) { e.bands[(size_t) i] = b; e.bands[(size_t) i].on = true; e.used[(size_t) i] = true; writeEq (s, e); return i; }
    return -1;
}

void ChainProcessor::removeEqBand (int s, int band)
{
    auto e = readEq (s);
    if (band < 0 || band >= swelleq::maxBands) return;
    // Keep the bands packed, so their numbers stay 1, 2, 3...
    for (int i = band; i < swelleq::maxBands - 1; ++i) { e.bands[(size_t) i] = e.bands[(size_t) i + 1]; e.used[(size_t) i] = e.used[(size_t) i + 1]; }
    e.used[swelleq::maxBands - 1] = false;
    writeEq (s, e);
}

juce::String ChainProcessor::chainName() const
{
    if (userName.isNotEmpty()) return userName;
    const auto& list = chain::chainPresets();
    if (currentChain >= 0 && currentChain < (int) list.size()) return juce::String::fromUTF8 (list[(size_t) currentChain].name);
    return juce::String::fromUTF8 ("Nouvelle chaîne");
}

juce::String ChainProcessor::chainStyle() const
{
    const auto& list = chain::chainPresets();
    if (userName.isEmpty() && currentChain >= 0 && currentChain < (int) list.size()) return juce::String::fromUTF8 (list[(size_t) currentChain].style);
    return {};
}

chain::ChainSettings ChainProcessor::currentSettings() const
{
    chain::ChainSettings c;
    auto raw = [this] (const juce::String& id) { return state.getRawParameterValue (id)->load(); };
    for (int s = 0; s < chain::slotCount; ++s) c.slots[(size_t) s] = slot (s);
    for (int s = 0; s < chain::sendCount; ++s) c.sends[(size_t) s] = send (s);
    c.solo = juce::roundToInt (raw (ids::solo)) - 1;
    c.mix = raw (ids::mix) / 100;
    c.outputDb = raw (ids::output);
    c.inputDb = raw (ids::input);
    c.autoGain = raw (ids::autoGain) > 0.5f;
    c.bypass = raw (ids::bypass) > 0.5f;
    c.voiceType = juce::roundToInt (raw (ids::voiceType));
    c.analysis.analyzed = analyzed.load();
    c.analysis.markerCount = c.analysis.analyzed ? markerCount.load() : 0;
    for (int b = 0; b < vm::numBands; ++b) c.analysis.analysis[(size_t) b] = analysisEq[(size_t) b].load();
    for (int m = 0; m < vm::maxMarkers; ++m)
    {
        c.analysis.markerHz[(size_t) m] = markerHz[(size_t) m].load();
        c.analysis.markerDepth[(size_t) m] = markerDepth[(size_t) m].load();
        c.analysis.markerOn[(size_t) m] = true;
    }
    return c;
}

void ChainProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) { if (! licence->isUnlocked()) { buffer.clear(); return; }  render (buffer, false); }
void ChainProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) { render (buffer, true); }

void ChainProcessor::render (juce::AudioBuffer<float>& buffer, bool forceBypass)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() == 0) return;
    const bool mono = getTotalNumInputChannels() == 1 || buffer.getNumChannels() == 1;
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (mono && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    auto settings = currentSettings();
    settings.bypass = settings.bypass || forceBypass;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
            if (auto bpm = pos->getBpm())
                if (std::isfinite (*bpm) && *bpm > 0) settings.bpm = *bpm;

    // The dry voice for the analysis, before the chain.
    if (captureState.load() == 1 && ! capture.empty())
    {
        float energy = 0;
        const float* l = buffer.getReadPointer (0);
        const float* r = buffer.getReadPointer (buffer.getNumChannels() > 1 ? 1 : 0);
        for (int i = 0; i < n; ++i) { const float m = 0.5f * (l[i] + r[i]); energy += m * m; }
        if (energy / float (n) > 1.0e-7f)
        {
            int pos = capturePosition.load();
            for (int i = 0; i < n && pos < int (capture.size()); ++i, ++pos) capture[(size_t) pos] = 0.5f * (l[i] + r[i]);
            capturePosition = pos;
            if (pos >= int (capture.size()))
            {
                captureState = 2;
                const int voice = captureVoiceType.load();
                pool.addJob ([this, voice]
                {
                    const auto result = vm::analyse (capture, rate.load(), voice);
                    const auto stats = chain::measureVoice (capture, rate.load());
                    {
                        const juce::SpinLock::ScopedLockType lock (resultLock);
                        pendingResult = result;
                        pendingStats = stats;
                    }
                    captureState = 3;
                });
            }
        }
    }

    pushScope (0, buffer.getReadPointer (0), buffer.getReadPointer (buffer.getNumChannels() > 1 ? 1 : 0), n);
    if (buffer.getNumChannels() > 1)
        engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n, settings);
    else
    {
        // A mono bus: process a stereo copy and fold it back.
        for (int start = 0; start < n; start += (int) monoRight.size())
        {
            const int count = std::min ((int) monoRight.size(), n - start);
            float* left = buffer.getWritePointer (0, start);
            std::copy (left, left + count, monoRight.begin());
            engine.process (left, monoRight.data(), count, settings);
            for (int i = 0; i < count; ++i) left[i] = 0.5f * (left[i] + monoRight[(size_t) i]);
        }
    }
    pushScope (1, buffer.getReadPointer (0), buffer.getReadPointer (buffer.getNumChannels() > 1 ? 1 : 0), n);
}

void ChainProcessor::pushScope (int which, const float* l, const float* r, int n)
{
    auto& fifo = scopeFifo[which];
    auto& data = scopeData[which];
    int pre1, size1, pre2, size2;
    fifo.prepareToWrite (n, pre1, size1, pre2, size2);
    for (int i = 0; i < size1; ++i) data[(size_t) (pre1 + i)] = 0.5f * (l[i] + r[i]);
    for (int i = 0; i < size2; ++i) data[(size_t) (pre2 + i)] = 0.5f * (l[size1 + i] + r[size1 + i]);
    fifo.finishedWrite (size1 + size2);
}

int ChainProcessor::readScope (bool processed, float* dest, int n)
{
    auto& fifo = scopeFifo[processed ? 1 : 0];
    auto& data = scopeData[processed ? 1 : 0];
    const int ready = fifo.getNumReady();
    if (ready > n)
    {
        int a, b, c, d;
        fifo.prepareToRead (ready - n, a, b, c, d);
        fifo.finishedRead (b + d);
    }
    int pre1, size1, pre2, size2;
    fifo.prepareToRead (std::min (n, fifo.getNumReady()), pre1, size1, pre2, size2);
    for (int i = 0; i < size1; ++i) dest[i] = data[(size_t) (pre1 + i)];
    for (int i = 0; i < size2; ++i) dest[size1 + i] = data[(size_t) (pre2 + i)];
    fifo.finishedRead (size1 + size2);
    return size1 + size2;
}

void ChainProcessor::loadUserChain (const juce::ValueTree& t)
{
    applyChain (t);
    userName = t.getProperty ("name").toString();
    setSolo (-1);
    applyVoice();
    engine.requestFastAdapt();
}

//==============================================================================
void ChainProcessor::setParam (const juce::String& id, float value)
{
    if (auto* p = state.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void ChainProcessor::writeSlot (int s, const chain::SlotState& st)
{
    setParam (ids::type (s), (float) (int) st.type);
    setParam (ids::on (s), st.on ? 1.0f : 0.0f);
    setParam (ids::preset (s), (float) st.preset);
    for (int k = 0; k < chain::maxKnobs; ++k)
    {
        auto* p = state.getParameter (ids::knob (s, k));
        p->beginChangeGesture();
        p->setValueNotifyingHost (toNormal (st.type, k, st.knobs[(size_t) k]));
        p->endChangeGesture();
    }
    writeEq (s, st.type == chain::Type::eq ? st.eq : chain::EqBands {});
}

void ChainProcessor::writeSend (int s, const chain::SendState& st)
{
    const auto& specs = chain::sendInfo ((chain::Send) s).knobs;
    setParam (ids::sendOn (s), st.on ? 1.0f : 0.0f);
    setParam (ids::sendPreset (s), (float) st.preset);
    for (int k = 0; k < chain::sendKnobs; ++k)
    {
        auto* p = state.getParameter (ids::sendKnob (s, k));
        p->beginChangeGesture();
        p->setValueNotifyingHost (specNormal (specs, k, st.knobs[(size_t) k]));
        p->endChangeGesture();
    }
}

void ChainProcessor::setSendOn (int s, bool on) { setParam (ids::sendOn (s), on ? 1.0f : 0.0f); }

void ChainProcessor::setSendPreset (int s, int preset)
{
    auto st = send (s);
    const float level = st.knobs[0];
    st.preset = preset;
    st.knobs = chain::sendPresetKnobs ((chain::Send) s, preset);
    st.knobs[0] = level;   // the send level stays where the user put it
    writeSend (s, st);
}

void ChainProcessor::setSendKnob (int s, int k, float realValue)
{
    auto* p = state.getParameter (ids::sendKnob (s, k));
    p->beginChangeGesture();
    p->setValueNotifyingHost (specNormal (chain::sendInfo ((chain::Send) s).knobs, k, realValue));
    p->endChangeGesture();
}

void ChainProcessor::setSlotOn (int s, bool on) { setParam (ids::on (s), on ? 1.0f : 0.0f); }

void ChainProcessor::newChain()
{
    currentChain = -1;
    userName.clear();
    for (int s = 0; s < chain::slotCount; ++s) writeSlot (s, {});
    for (int s = 0; s < chain::sendCount; ++s)
    {
        chain::SendState st;
        st.on = false;
        st.knobs = chain::sendPresetKnobs ((chain::Send) s, 0);
        writeSend (s, st);
    }
    setSolo (-1);
    engine.requestFastAdapt();
}

void ChainProcessor::pushUndo()
{
    auto t = captureChain();
    if (! undoStack.empty() && undoStack.back().isEquivalentTo (t)) return;
    undoStack.push_back (t);
    if (undoStack.size() > 60) undoStack.erase (undoStack.begin());
}

bool ChainProcessor::undo()
{
    if (undoStack.size() < 2) return false;
    undoStack.pop_back();
    applyChain (undoStack.back());
    engine.requestFastAdapt();
    return true;
}

void ChainProcessor::loadChain (int index)
{
    const auto& list = chain::chainPresets();
    currentChain = juce::jlimit (0, (int) list.size() - 1, index);
    userName.clear();
    const auto slots = chain::slotsFor (list[(size_t) currentChain]);
    for (int s = 0; s < chain::slotCount; ++s) writeSlot (s, slots[(size_t) s]);
    const auto sends = chain::sendsFor (list[(size_t) currentChain]);
    for (int s = 0; s < chain::sendCount; ++s) writeSend (s, sends[(size_t) s]);
    setSolo (-1);
    applyVoice();
    engine.requestFastAdapt();
}

const juce::String ChainProcessor::getProgramName (int index)
{
    const auto& list = chain::chainPresets();
    return chain::tx (list[(size_t) juce::jlimit (0, (int) list.size() - 1, index)].name);
}

void ChainProcessor::setSlotType (int s, chain::Type type)
{
    chain::SlotState st;
    st.type = type;
    st.on = true;
    st.preset = 0;
    st.knobs = chain::presetKnobs (type, 0);
    if (type == chain::Type::eq) st.eq = chain::eqBandsFor (0);   // Neutre: double-click the curve to add bands
    writeSlot (s, st);
    if (voiceValid.load() && (type == chain::Type::vox || type == chain::Type::match))
    {
        const auto v = voiceSettings();
        if (type == chain::Type::vox) { setKnob (s, 1, v.compress); setKnob (s, 2, v.deEss); }
        else setKnob (s, 2, v.deEss);
    }
}

void ChainProcessor::setModulePreset (int s, int preset)
{
    auto st = slot (s);
    st.preset = preset;
    st.knobs = chain::presetKnobs (st.type, preset);
    if (st.type == chain::Type::eq) st.eq = chain::eqBandsFor (preset);
    writeSlot (s, st);
    engine.requestFastAdapt();
}

void ChainProcessor::setKnob (int s, int k, float realValue)
{
    const auto st = slot (s);
    auto* p = state.getParameter (ids::knob (s, k));
    p->beginChangeGesture();
    p->setValueNotifyingHost (toNormal (st.type, k, realValue));
    p->endChangeGesture();
}

void ChainProcessor::moveSlot (int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= chain::slotCount || to >= chain::slotCount) return;
    std::array<chain::SlotState, chain::slotCount> slots;
    for (int s = 0; s < chain::slotCount; ++s) slots[(size_t) s] = slot (s);
    const auto moved = slots[(size_t) from];
    if (from < to) std::rotate (slots.begin() + from, slots.begin() + from + 1, slots.begin() + to + 1);
    else std::rotate (slots.begin() + to, slots.begin() + from, slots.begin() + from + 1);
    slots[(size_t) to] = moved;
    for (int s = 0; s < chain::slotCount; ++s) writeSlot (s, slots[(size_t) s]);
    setSolo (-1);
}

void ChainProcessor::removeSlot (int s)
{
    if (s < 0 || s >= chain::slotCount) return;
    // The modules after it move up one place: the chain never has holes.
    std::array<chain::SlotState, chain::slotCount> slots;
    for (int i = 0; i < chain::slotCount; ++i) slots[(size_t) i] = slot (i);
    for (int i = s; i < chain::slotCount - 1; ++i) slots[(size_t) i] = slots[(size_t) i + 1];
    slots[chain::slotCount - 1] = {};
    for (int i = s; i < chain::slotCount; ++i) writeSlot (i, slots[(size_t) i]);
    setSolo (-1);
}

void ChainProcessor::setSolo (int s) { setParam (ids::solo, (float) (s + 1)); }
int ChainProcessor::soloSlot() const { return juce::roundToInt (state.getRawParameterValue (ids::solo)->load()) - 1; }

juce::ValueTree ChainProcessor::captureChain() const
{
    juce::ValueTree t ("Chain");
    t.setProperty ("preset", currentChain, nullptr);
    for (int s = 0; s < chain::slotCount; ++s)
    {
        const auto st = slot (s);
        juce::ValueTree c ("Slot");
        c.setProperty ("type", (int) st.type, nullptr);
        c.setProperty ("on", st.on, nullptr);
        c.setProperty ("preset", st.preset, nullptr);
        for (int k = 0; k < chain::maxKnobs; ++k) c.setProperty ("k" + juce::String (k), st.knobs[(size_t) k], nullptr);
        if (st.type == chain::Type::eq)
            for (int b = 0; b < swelleq::maxBands; ++b)
                if (st.eq.used[(size_t) b])
                {
                    const auto& band = st.eq.bands[(size_t) b];
                    juce::ValueTree e ("Band");
                    e.setProperty ("on", band.on, nullptr); e.setProperty ("type", (int) band.type, nullptr); e.setProperty ("slope", band.slope, nullptr);
                    e.setProperty ("freq", band.freq, nullptr); e.setProperty ("gain", band.gain, nullptr); e.setProperty ("q", band.q, nullptr);
                    c.appendChild (e, nullptr);
                }
        t.appendChild (c, nullptr);
    }
    for (int s = 0; s < chain::sendCount; ++s)
    {
        const auto st = send (s);
        juce::ValueTree c ("Send");
        c.setProperty ("which", s, nullptr);
        c.setProperty ("on", st.on, nullptr);
        c.setProperty ("preset", st.preset, nullptr);
        for (int k = 0; k < chain::sendKnobs; ++k) c.setProperty ("k" + juce::String (k), st.knobs[(size_t) k], nullptr);
        t.appendChild (c, nullptr);
    }
    t.setProperty ("version", 3, nullptr);
    return t;
}

void ChainProcessor::applyChain (const juce::ValueTree& t)
{
    if (! t.isValid()) return;
    const bool old = (int) t.getProperty ("version", 0) < 3;
    currentChain = old ? -1 : (int) t.getProperty ("preset", currentChain);
    bool hadSpace = false;
    int s = 0;
    for (int i = 0; i < t.getNumChildren(); ++i)
    {
        const auto c = t.getChild (i);
        if (c.hasType ("Send"))
        {
            const int w = juce::jlimit (0, chain::sendCount - 1, (int) c.getProperty ("which", 0));
            chain::SendState st;
            st.on = (bool) c.getProperty ("on", false);
            st.preset = (int) c.getProperty ("preset", 0);
            for (int k = 0; k < chain::sendKnobs; ++k) st.knobs[(size_t) k] = (float) c.getProperty ("k" + juce::String (k), 0.0f);
            writeSend (w, st);
            continue;
        }
        if (! c.hasType ("Slot") || s >= chain::slotCount) continue;
        chain::SlotState st;
        int type = (int) c.getProperty ("type", 0);
        if (old)
        {
            // Swell Chain 0.2: 4 Ad-lib FX, 5 Space & Time, 6 Knock, 7 Glue. Space & Time becomes the sends.
            if (type == 5) hadSpace = true;
            if (type == 4 || type == 5 || type == 7) type = 0;
        }
        st.type = (chain::Type) juce::jlimit (0, chain::typeCount - 1, type);
        st.on = (bool) c.getProperty ("on", true);
        st.preset = (int) c.getProperty ("preset", 0);
        for (int k = 0; k < chain::maxKnobs; ++k) st.knobs[(size_t) k] = (float) c.getProperty ("k" + juce::String (k), 0.0f);
        if (old && st.type == chain::Type::knock) st.knobs[2] = 100;
        if (st.type == chain::Type::eq)
        {
            int b = 0;
            for (const auto& e : c)
                if (e.hasType ("Band") && b < swelleq::maxBands)
                {
                    auto& band = st.eq.bands[(size_t) b];
                    band.on = (bool) e.getProperty ("on", true); band.type = (swelleq::BandType) (int) e.getProperty ("type", 0);
                    band.slope = (int) e.getProperty ("slope", 1); band.freq = (float) e.getProperty ("freq", 1000.0f);
                    band.gain = (float) e.getProperty ("gain", 0.0f); band.q = (float) e.getProperty ("q", 0.71f);
                    st.eq.used[(size_t) b++] = true;
                }
        }
        writeSlot (s++, st);
    }
    for (; s < chain::slotCount; ++s) writeSlot (s, {});
    if (old)
        for (int w = 0; w < chain::sendCount; ++w)
        {
            chain::SendState st;
            st.on = hadSpace;
            st.knobs = chain::sendPresetKnobs ((chain::Send) w, 0);
            writeSend (w, st);
        }
}

void ChainProcessor::switchAB (int which)
{
    if (which == ab) return;
    slotsAB[ab] = captureChain();
    ab = which;
    applyChain (slotsAB[ab]);
    engine.requestFastAdapt();
}

//==============================================================================
void ChainProcessor::startAnalysis()
{
    if (isAnalysing() || capture.empty()) return;
    captureVoiceType = juce::roundToInt (state.getRawParameterValue (ids::voiceType)->load());
    capturePosition = 0;
    captureState = 1;
}

float ChainProcessor::analysisProgress() const
{
    if (capture.empty()) return 0;
    return captureState.load() >= 2 ? 1.0f : float (capturePosition.load()) / float (capture.size());
}

void ChainProcessor::pollAnalysis()
{
    if (captureState.load() != 3) return;
    vm::AnalysisResult result;
    chain::VoiceStats stats;
    {
        const juce::SpinLock::ScopedLockType lock (resultLock);
        result = pendingResult;
        stats = pendingStats;
    }
    captureState = 0;
    if (result.valid) applyResult (result, stats);
}

void ChainProcessor::applyResult (const vm::AnalysisResult& r, const chain::VoiceStats& v)
{
    voiceValid = v.valid;
    voiceLevel = v.levelDb; voiceDynamics = v.dynamicsDb; voiceSibilance = v.sibilanceDb;
    for (int b = 0; b < vm::numBands; ++b) analysisEq[(size_t) b] = r.eq[(size_t) b];
    for (int m = 0; m < vm::maxMarkers; ++m)
    {
        markerHz[(size_t) m] = m < r.markerCount ? r.markerHz[(size_t) m] : 1000.0f;
        markerDepth[(size_t) m] = m < r.markerCount ? r.markerDepth[(size_t) m] : 0.0f;
    }
    markerCount = r.markerCount;
    analyzed = true;
    beforeAdapt = captureChain();
    adaptChanges.clear();
    applyVoice (true);
    const auto suggested = voiceSettings();
    juce::StringArray tags;
    for (const auto& t : chain::describe (voiceStats(), suggested)) tags.add (juce::String::fromUTF8 (t.c_str()));
    tags.removeString (tags[0]);   // « Entrée … » is already in the list of changes
    for (auto& t : tags) t = chain::tx (t);
    const auto dot = juce::String::fromUTF8 (" · ");
    adaptSummary = chain::tx (vm::voiceTypes()[(size_t) juce::jlimit (0, 2, captureVoiceType.load())].name) + (tags.isEmpty() ? juce::String() : dot + tags.joinIntoString (dot));
    ++adaptSerial;
    pushUndo();
}

void ChainProcessor::undoAdapt()
{
    if (! beforeAdapt.isValid()) return;
    applyChain (beforeAdapt);
    adaptChanges.clear();
    pushUndo();
}

void ChainProcessor::recordChange (const juce::String& what, float before, float after, const juce::String& unit)
{
    if (std::abs (before - after) < 0.05f) return;
    auto f = [&unit] (float v)
    {
        juce::String t = unit == "Hz" ? juce::String (juce::roundToInt (v)) : unit == "%" ? juce::String (juce::roundToInt (v)) : juce::String (v, 1);
        if (unit == "dB" && v > 0) t = "+" + t;
        return chain::decimal (t) + " " + unit;
    };
    adaptChanges.set (chain::txParts (what), f (before) + juce::String::fromUTF8 (" → ") + f (after));
}

chain::VoiceStats ChainProcessor::voiceStats() const
{
    chain::VoiceStats v;
    v.valid = voiceValid.load();
    v.levelDb = voiceLevel.load(); v.dynamicsDb = voiceDynamics.load(); v.sibilanceDb = voiceSibilance.load();
    return v;
}

void ChainProcessor::applyVoice (bool record)
{
    if (! voiceValid.load()) return;
    const auto v = voiceSettings();
    const int voice = juce::roundToInt (state.getRawParameterValue (ids::voiceType)->load());
    auto change = [&] (int s, int k, const char* whatUtf8, float value, const juce::String& unit)
    {
        const float before = slot (s).knobs[(size_t) k];
        setKnob (s, k, value);
        if (record) recordChange (juce::String::fromUTF8 (whatUtf8), before, value, unit);
    };
    if (record) recordChange (juce::String::fromUTF8 ("Entrée"), state.getRawParameterValue (ids::input)->load(), v.inputDb, "dB");
    setParam (ids::input, v.inputDb);
    // The analysis EQ offsets (Corps, Bas-médium, Présence, Air), ±4 dB: they steer the EQ and the Clean of Vox.
    const float corps = analysisEq[0].load(), mud = analysisEq[1].load(), presence = analysisEq[2].load();
    for (int s = 0; s < chain::slotCount; ++s)
    {
        const auto st = slot (s);
        if (st.type == chain::Type::vox)
        {
            change (s, 1, "Vox · Compression", v.compress, "%");
            change (s, 2, "Vox · Sifflantes", v.deEss, "%");
            // Clean follows the low end of the voice, around the preset's own value (never more than 20 points away).
            if (record) change (s, 0, "Vox · Nettoyage", juce::jlimit (std::max (10.0f, st.knobs[0] - 20), std::min (80.0f, st.knobs[0] + 20), st.knobs[0] - corps * 5.0f - mud * 3.0f), "%");
        }
        if (st.type == chain::Type::match) change (s, 2, "Vocal match · Sifflantes (auto)", v.deEss, "%");
        if (st.type == chain::Type::eq && record)
        {
            auto e = st.eq;
            auto nearest = [&e] (swelleq::BandType type, float hz, float lo, float hi)
            {
                int best = -1; float dist = 1.0e9f;
                for (int b = 0; b < swelleq::maxBands; ++b)
                    if (e.used[(size_t) b] && e.bands[(size_t) b].type == type && e.bands[(size_t) b].freq >= lo && e.bands[(size_t) b].freq <= hi)
                    {
                        const float d = std::abs (std::log (e.bands[(size_t) b].freq / hz));
                        if (d < dist) { dist = d; best = b; }
                    }
                return best;
            };
            const int lc = nearest (swelleq::BandType::lowCut, 100, 20, 300);
            if (lc >= 0)
            {
                auto& b = e.bands[(size_t) lc];
                const float f = std::array<float, 3> { 70, 95, 125 }[(size_t) juce::jlimit (0, 2, voice)];
                recordChange (juce::String::fromUTF8 ("EQ · Coupe-bas"), b.freq, f, "Hz"); b.freq = f;
            }
            const int m = nearest (swelleq::BandType::bell, 300, 120, 700);
            if (m >= 0)
            {
                auto& b = e.bands[(size_t) m];
                const float g = juce::jlimit (-6.0f, 2.0f, b.gain + mud * 0.6f);
                recordChange (juce::String::fromUTF8 ("EQ · Bas-médium"), b.gain, g, "dB"); b.gain = g;
            }
            const int pr = nearest (swelleq::BandType::bell, 3000, 1500, 6000);
            if (pr >= 0)
            {
                auto& b = e.bands[(size_t) pr];
                const float g = juce::jlimit (-3.0f, 6.0f, b.gain + presence * 0.6f);
                recordChange (juce::String::fromUTF8 ("EQ · Présence"), b.gain, g, "dB"); b.gain = g;
            }
            writeEq (s, e);
        }
    }
}

vm::AnalysisResult ChainProcessor::analysisResult() const
{
    vm::AnalysisResult r;
    r.valid = analyzed.load();
    for (int b = 0; b < vm::numBands; ++b) r.eq[(size_t) b] = analysisEq[(size_t) b].load();
    r.markerCount = markerCount.load();
    for (int m = 0; m < vm::maxMarkers; ++m)
    {
        r.markerHz[(size_t) m] = markerHz[(size_t) m].load();
        r.markerDepth[(size_t) m] = markerDepth[(size_t) m].load();
    }
    return r;
}

//==============================================================================
void ChainProcessor::getStateInformation (juce::MemoryBlock& out)
{
    auto t = state.copyState();
    t.setProperty ("chainPreset", currentChain, nullptr);
    t.setProperty ("chainVersion", 3, nullptr);
    t.setProperty ("userChain", userName, nullptr);
    t.setProperty ("ab", ab, nullptr);
    t.setProperty ("analyzed", analyzed.load(), nullptr);
    juce::String eq, markers;
    for (int b = 0; b < vm::numBands; ++b) eq << analysisEq[(size_t) b].load() << " ";
    for (int m = 0; m < markerCount.load(); ++m) markers << markerHz[(size_t) m].load() << ":" << markerDepth[(size_t) m].load() << " ";
    t.setProperty ("analysisEq", eq.trim(), nullptr);
    t.setProperty ("markers", markers.trim(), nullptr);
    t.setProperty ("voice", voiceValid.load() ? juce::String (voiceLevel.load()) + " " + juce::String (voiceDynamics.load()) + " " + juce::String (voiceSibilance.load()) : juce::String(), nullptr);
    for (auto* old : { "SlotA", "SlotB" }) t.removeChild (t.getChildWithName (old), nullptr);
    slotsAB[ab] = captureChain();
    auto a = slotsAB[0].createCopy(); a.setProperty ("name", "A", nullptr);
    auto b = slotsAB[1].createCopy(); b.setProperty ("name", "B", nullptr);
    juce::ValueTree holderA ("SlotA"); holderA.appendChild (a, nullptr);
    juce::ValueTree holderB ("SlotB"); holderB.appendChild (b, nullptr);
    t.appendChild (holderA, nullptr);
    t.appendChild (holderB, nullptr);
    if (auto xml = t.createXml()) copyXmlToBinary (*xml, out);
}

void ChainProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (state.state.getType())) return;
    auto t = juce::ValueTree::fromXml (*xml);
    const bool old = (int) t.getProperty ("chainVersion", 0) < 3;
    if (old) migrate (t);
    const auto holderA = t.getChildWithName ("SlotA"), holderB = t.getChildWithName ("SlotB");
    if (holderA.isValid() && holderA.getNumChildren() > 0) slotsAB[0] = holderA.getChild (0).createCopy();
    if (holderB.isValid() && holderB.getNumChildren() > 0) slotsAB[1] = holderB.getChild (0).createCopy();
    currentChain = old ? -1 : (int) t.getProperty ("chainPreset", -1);
    userName = t.getProperty ("userChain").toString();
    ab = juce::jlimit (0, 1, (int) t.getProperty ("ab", 0));
    analyzed = (bool) t.getProperty ("analyzed", false);
    auto eq = juce::StringArray::fromTokens (t.getProperty ("analysisEq").toString(), " ", "");
    for (int b = 0; b < vm::numBands && b < eq.size(); ++b) analysisEq[(size_t) b] = eq[b].getFloatValue();
    auto markers = juce::StringArray::fromTokens (t.getProperty ("markers").toString(), " ", "");
    markerCount = std::min (markers.size(), vm::maxMarkers);
    for (int m = 0; m < markerCount.load(); ++m)
    {
        markerHz[(size_t) m] = markers[m].upToFirstOccurrenceOf (":", false, false).getFloatValue();
        markerDepth[(size_t) m] = markers[m].fromFirstOccurrenceOf (":", false, false).getFloatValue();
    }
    auto voice = juce::StringArray::fromTokens (t.getProperty ("voice").toString(), " ", "");
    voiceValid = voice.size() == 3;
    if (voice.size() == 3) { voiceLevel = voice[0].getFloatValue(); voiceDynamics = voice[1].getFloatValue(); voiceSibilance = voice[2].getFloatValue(); }
    t.removeChild (holderA, nullptr);
    t.removeChild (holderB, nullptr);
    state.replaceState (t);
    // The EQ bands are not parameters: they come back with the chain of the active A/B side.
    if (slotsAB[ab].isValid()) applyChain (slotsAB[ab]);
    undoStack.clear();
    pushUndo();
}

void ChainProcessor::migrate (juce::ValueTree& t)
{
    // Swell Chain 0.2 (6 slots): Ad-lib FX, Space & Time and Glue have no slot module any more; Space & Time
    // becomes the two sends. The slot trees of A/B are migrated by applyChain (version < 3).
    bool hadSpace = false;
    for (auto p : t)
    {
        if (! p.hasType ("PARAM")) continue;
        const auto id = p.getProperty ("id").toString();
        if (id.startsWith ("s") && id.endsWith ("type"))
        {
            const int v = (int) p.getProperty ("value", 0);
            if (v == 5) hadSpace = true;
            if (v == 4 || v == 5 || v == 7) p.setProperty ("value", 0, nullptr);
        }
    }
    if (hadSpace)
        for (auto* id : { "spaceOn", "timeOn" })
        {
            juce::ValueTree p ("PARAM"); p.setProperty ("id", id, nullptr); p.setProperty ("value", 1.0f, nullptr); t.appendChild (p, nullptr);
        }
}

juce::AudioProcessorEditor* ChainProcessor::createEditor() { return swell::LicenceGuard::attach (new ResizableEditor (*this, new ChainEditor (*this))); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChainProcessor(); }
