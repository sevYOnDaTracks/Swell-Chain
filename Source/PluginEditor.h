#pragma once
#include "PluginProcessor.h"
#include "UserLibrary.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>

// Interface de Swell Chain 0.3 : sombre et plate, une seule couleur d'accent (orange Swell), des icônes au trait.
//  - En haut : le preset de chaîne (navigateur), Annuler, A/B, Bypass.
//  - L'écran : « Signal » (la vraie forme d'onde entrée / sortie et la réduction de gain) ou « Spectre »
//    (avant / après, la courbe de l'EQ à éditer à la souris, ce que fait Match).
//  - La chaîne : 5 emplacements en série puis 2 envois parallèles (Space, Time).
//  - En bas : les réglages du module choisi, et la sortie (mètres, Entrée, Mix, Gain, Volume auto).
namespace ui
{
class Knob;
class SlotTile;
class Scope;
class ModulePanel;
class OutputPanel;
class PresetBrowser;
class ModuleMenu;
class TopBar;
}

class ChainEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ChainEditor (ChainProcessor&);
    ~ChainEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Used by the panels.
    ChainProcessor& processor;
    UserLibrary library;
    int selected = 0;   // 0..15: insert slots, 16: Space, 17: Time
    int eqBand = 0;     // the band chosen in the EQ panel / on the curve
    int hoveredKnob = -1;
    ui::Scope* scopeView = nullptr;
    bool isSend() const { return selected >= chain::slotCount; }
    int sendIndex() const { return selected - chain::slotCount; }
    void select (int index);
    void edited();                    // an edit ended: undo point, refresh
    void refreshAll();
    void openModuleMenu (int slot, juce::Rectangle<int> anchor);
    void openPresets();
    void closeOverlays();
    void setSpectrum (bool spectrum);
    void highlight (int knob) { hoveredKnob = knob; }
    void moveSlot (int from, int to);
    int firstEmpty() const;      // where « + Module » adds: right after the last module
    int visibleSlots() const;    // the tiles shown: every module, one « + Module », at least five

    // For the offline tools (snapshot, film).
    void showBeforeAfter (bool spectrum) { setSpectrum (spectrum); }
    void settleMeters();
    void tick() { timerCallback(); }

private:
    void timerCallback() override;
    juce::String signature() const;

    std::unique_ptr<ui::TopBar> top;
    std::unique_ptr<ui::Scope> scope;
    juce::OwnedArray<ui::SlotTile> tiles;
    struct ChainView : juce::Viewport
    {
        std::function<void()> onMove;
        void visibleAreaChanged (const juce::Rectangle<int>&) override { if (onMove) onMove(); }
    } chainView;
    juce::Component chainContent;
    int shownSlots = 0;
    void layoutChain();
    std::unique_ptr<ui::ModulePanel> module;
    std::unique_ptr<ui::OutputPanel> output;
    std::unique_ptr<ui::PresetBrowser> browser;
    std::unique_ptr<ui::ModuleMenu> menu;
    juce::String lastSignature;
    juce::TooltipWindow tips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChainEditor)
};
