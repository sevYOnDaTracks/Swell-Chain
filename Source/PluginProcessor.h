#pragma once
#include "ChainPresets.h"
#include "Licence/SwellLicence.h"
#include "dsp/Analysis.h"
#include "VoiceStats.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

namespace ids
{
inline juce::String type (int s) { return "s" + juce::String (s) + "type"; }
inline juce::String on (int s) { return "s" + juce::String (s) + "on"; }
inline juce::String preset (int s) { return "s" + juce::String (s) + "preset"; }
inline juce::String knob (int s, int k) { return "s" + juce::String (s) + "k" + juce::String (k); }
inline juce::String sendOn (int s) { return juce::String (s == 0 ? "space" : "time") + "On"; }
inline juce::String sendPreset (int s) { return juce::String (s == 0 ? "space" : "time") + "Preset"; }
inline juce::String sendKnob (int s, int k) { return juce::String (s == 0 ? "space" : "time") + "K" + juce::String (k); }
inline const juce::String input = "input", mix = "mix", output = "output", autoGain = "autoGain", bypass = "bypass", voiceType = "voiceType", solo = "solo";
}

class ChainProcessor final : public juce::AudioProcessor
{
public:
    // Licence Swell : partagée par toutes les instances ; silence tant que le plugin n'est pas activé.
    juce::SharedResourcePointer<swell::Licence> licence;

public:
    ChainProcessor();
    ~ChainProcessor() override;

    static juce::AudioProcessorValueTreeState::ParameterLayout layout();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter (ids::bypass); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Swell Chain"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8; }
    int getNumPrograms() override { return (int) chain::chainPresets().size(); }
    int getCurrentProgram() override { return currentChain; }
    void setCurrentProgram (int index) override { loadChain (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Reading the chain (any thread).
    chain::SlotState slot (int s) const;
    chain::SendState send (int s) const;
    int currentChainIndex() const { return currentChain; }
    /** The name shown in the preset bar: the chain preset, the user chain, or « Nouvelle chaîne ». */
    juce::String chainName() const;
    juce::String chainStyle() const;
    bool isUserChain() const { return userName.isNotEmpty(); }   // its name is the user's own: never translated

    // Editing the chain (message thread).
    void loadChain (int index);
    void setSlotType (int s, chain::Type type);
    void setModulePreset (int s, int preset);
    void setKnob (int s, int k, float realValue);
    void moveSlot (int from, int to);
    void removeSlot (int s);
    void setSolo (int s);   // -1: none
    int soloSlot() const;
    void setSlotOn (int s, bool on);
    void newChain();        // every slot empty, sends off

    // EQ slots: the bands (as in Swell EQ).
    void setEqBand (int s, int band, const swelleq::BandSettings&, bool used);
    int addEqBand (int s, const swelleq::BandSettings&);   // returns the band index, -1 if full
    void removeEqBand (int s, int band);

    // Parallel sends (0 Space, 1 Time).
    void setSendOn (int s, bool on);
    void setSendPreset (int s, int preset);
    void setSendKnob (int s, int k, float realValue);

    // Undo: whole-chain snapshots, taken by the interface at the end of each edit.
    void pushUndo();
    bool undo();
    bool canUndo() const { return undoStack.size() > 1; }

    // The user's own chains: the current chain as data, and loading one back.
    juce::ValueTree captureChain() const;
    void loadUserChain (const juce::ValueTree&);
    juce::String userChainName() const { return userName; }

    /** Reads up to n of the newest mono samples before (processed = false) or after the chain. */
    int readScope (bool processed, float* dest, int n);

    // A/B: two complete chains.
    int activeSlotAB() const { return ab; }
    void switchAB (int which);

    // Analysis: records the dry voice at the chain input, analysed on a background thread.
    void startAnalysis();
    bool isRecording() const { return captureState.load() == 1; }
    bool isAnalysing() const { return captureState.load() == 1 || captureState.load() == 2; }
    float analysisProgress() const;
    void pollAnalysis();     // message thread
    bool isAnalysed() const { return analyzed.load(); }
    vm::AnalysisResult analysisResult() const;
    chain::VoiceStats voiceStats() const;
    chain::VoiceSettings voiceSettings() const { return chain::suggest (voiceStats()); }
    /** What the last « Adapter à ma voix » changed, as « Module · Réglage » / « avant → après » pairs. */
    const juce::StringPairArray& lastAdaptChanges() const { return adaptChanges; }
    juce::String lastAdaptSummary() const { return adaptSummary; }
    int adaptCount() const { return adaptSerial; }
    void undoAdapt();

    float takeInputPeak() { return engine.inputPeak.exchange (0); }
    float takeOutputPeak() { return engine.outputPeak.exchange (0); }
    float takeReduction() { return engine.reduction.exchange (0); }
    float takeMatchBand (int b) { return engine.matchBands[(size_t) juce::jlimit (0, 2, b)].exchange (0); }
    float autoGainDb() const { return engine.autoGainDb(); }
    int latencySamples() const { return engine.latency(); }
    double currentRate() const { return rate.load(); }

    juce::AudioProcessorValueTreeState state;

private:
    void render (juce::AudioBuffer<float>&, bool forceBypass);
    chain::ChainSettings currentSettings() const;
    void writeSlot (int s, const chain::SlotState&);
    void writeSend (int s, const chain::SendState&);
    void writeEq (int s, const chain::EqBands&);
    chain::EqBands readEq (int s) const;
    void recordChange (const juce::String& what, float before, float after, const juce::String& unit);
    void setParam (const juce::String& id, float value);
    void applyChain (const juce::ValueTree&);
    void applyResult (const vm::AnalysisResult&, const chain::VoiceStats&);
    void applyVoice (bool record = false);   // the analysis settings, on the modules of the current chain
    static void migrate (juce::ValueTree& stateTree);

    chain::Engine engine;
    std::vector<float> monoRight = std::vector<float> (512, 0.0f);
    std::atomic<double> rate { 48000 };
    int currentChain = -1;
    juce::String userName;
    juce::AbstractFifo scopeFifo[2] { juce::AbstractFifo (16384), juce::AbstractFifo (16384) };
    std::vector<float> scopeData[2] { std::vector<float> (16384), std::vector<float> (16384) };
    void pushScope (int which, const float* l, const float* r, int n);

    std::vector<float> capture;
    std::atomic<int> captureState { 0 };   // 0 idle, 1 recording, 2 analysing, 3 done
    std::atomic<int> capturePosition { 0 };
    std::atomic<int> captureVoiceType { 1 };
    juce::ThreadPool pool { 1 };
    juce::SpinLock resultLock;
    vm::AnalysisResult pendingResult;
    chain::VoiceStats pendingStats;

    std::atomic<bool> analyzed { false };
    std::array<std::atomic<float>, vm::numBands> analysisEq {};
    std::array<std::atomic<float>, vm::maxMarkers> markerHz {}, markerDepth {};
    std::atomic<int> markerCount { 0 };
    std::atomic<bool> voiceValid { false };
    std::atomic<float> voiceLevel { -18 }, voiceDynamics { 12 }, voiceSibilance { -20 };

    juce::ValueTree slotsAB[2];
    int ab = 0;

    // EQ bands of each slot: used, on, type, slope, frequency, gain, Q (7 values per band), read by the audio thread.
    static constexpr int eqValues = 7;
    std::array<std::array<std::atomic<float>, swelleq::maxBands * eqValues>, chain::slotCount> eqStore {};

    std::vector<juce::ValueTree> undoStack;
    juce::ValueTree beforeAdapt;
    juce::StringPairArray adaptChanges;
    juce::String adaptSummary;
    int adaptSerial = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChainProcessor)
};
