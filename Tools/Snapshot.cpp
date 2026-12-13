// Rendu hors ligne de l'interface en PNG : ChainSnapshot <sortie.png> [échelle] [emplacement] [locked|spectre|presets|modules|vide] [preset]
// « locked » montre l'écran d'activation au lieu de débloquer la licence ; « spectre » montre l'écran Spectre ;
// « presets » ouvre le navigateur, « modules » la liste des modules sur le 5e emplacement, « vide » la chaîne vide.
// Le processeur reçoit d'abord une voix synthétique pour que les aiguilles indiquent une vraie mesure.
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1 && juce::String (argv[1]) == "etat")
    {
        // Session round trip (EQ bands, sends, user edits) and migration of a Swell Chain 0.2 session.
        swell::Licence::unlockForTesting();
        int fails = 0;
        auto check = [&fails] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };
        ChainProcessor a;
        check (a.slot (0).type == chain::Type::empty && ! a.send (0).on, "nouvelle instance : chaîne vide, envois éteints");
        a.loadChain (8);
        a.setSlotType (4, chain::Type::eq);
        swelleq::BandSettings band; band.on = true; band.type = swelleq::BandType::bell; band.freq = 777; band.gain = -4.5f; band.q = 3;
        const int bi = a.addEqBand (4, band);
        a.setSendKnob (1, 0, 41);
        juce::MemoryBlock mb; a.getStateInformation (mb);
        ChainProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize());
        const auto e = b.slot (4).eq;
        check (bi == 0 && b.slot (4).type == chain::Type::eq && e.used[0] && std::abs (e.bands[0].freq - 777) < 0.5f && std::abs (e.bands[0].gain + 4.5f) < 0.01f, "session : bandes de l'EQ relues");
        check (std::abs (b.send (1).knobs[0] - 41) < 0.5f && b.send (1).on, "session : envoi Time relu");
        check (b.chainName() == "Trap lead" && b.slot (0).type == chain::Type::match, "session : nom et modules relus");
        check (b.undo() == false, "session : historique d'annulation repart de zéro");
        b.removeSlot (1); b.pushUndo();
        check (b.slot (1).type == chain::Type::eq && b.slot (2).type == chain::Type::lift && b.slot (4).type == chain::Type::empty, "retirer : les modules suivants se resserrent");
        check (b.undo() && b.slot (1).type == chain::Type::vox, "annuler : le module revient");
        {
            ChainProcessor l; l.loadChain (8);
            for (int s2 = 4; s2 < chain::slotCount; ++s2) l.setSlotType (s2, chain::Type::knock);
            juce::MemoryBlock lb; l.getStateInformation (lb);
            ChainProcessor l2; l2.setStateInformation (lb.getData(), (int) lb.getSize());
            check (l2.slot (chain::slotCount - 1).type == chain::Type::knock && l2.slot (0).type == chain::Type::match, "chaîne de 16 modules : relue en entier");
        }
        // A 0.2 session: slot 0 Vox (2), slot 1 Ad-lib FX (4), slot 2 Space & Time (5), slot 3 Glue (7), slot 4 Knock (6).
        juce::ValueTree old ("SwellChain");
        const int types[] { 2, 4, 5, 7, 6, 3 };
        for (int s2 = 0; s2 < 6; ++s2) { juce::ValueTree prm ("PARAM"); prm.setProperty ("id", "s" + juce::String (s2) + "type", nullptr); prm.setProperty ("value", types[s2], nullptr); old.appendChild (prm, nullptr); }
        juce::ValueTree chainA ("Chain"); chainA.setProperty ("preset", 3, nullptr);
        for (int s2 = 0; s2 < 6; ++s2) { juce::ValueTree sl ("Slot"); sl.setProperty ("type", types[s2], nullptr); sl.setProperty ("on", true, nullptr); sl.setProperty ("k0", 30.0f, nullptr); sl.setProperty ("k1", 20.0f, nullptr); chainA.appendChild (sl, nullptr); }
        juce::ValueTree ha ("SlotA"); ha.appendChild (chainA, nullptr); old.appendChild (ha, nullptr);
        juce::ValueTree hb ("SlotB"); hb.appendChild (chainA.createCopy(), nullptr); old.appendChild (hb, nullptr);
        juce::MemoryBlock ob; if (auto xml = old.createXml()) juce::AudioProcessor::copyXmlToBinary (*xml, ob);
        ChainProcessor c; c.setStateInformation (ob.getData(), (int) ob.getSize());
        check (c.slot (0).type == chain::Type::vox && c.slot (1).type == chain::Type::empty && c.slot (2).type == chain::Type::empty
               && c.slot (3).type == chain::Type::empty && c.slot (4).type == chain::Type::knock, "session 0.2 : modules repris (Ad-lib, Space, Glue retirés)");
        check (c.send (0).on && c.send (1).on, "session 0.2 : Space & Time devient les deux envois");
        check (std::abs (c.slot (4).knobs[2] - 100) < 0.5f && c.chainName() == juce::String::fromUTF8 ("Nouvelle chaîne"), "session 0.2 : Knock mix 100 %, pas de faux nom de preset");
        {
            // « Adapter à ma voix » : 12 s of sung voice (the silences are not recorded), then the list of changes and Annuler.
            ChainProcessor d; d.loadChain (0); d.prepareToPlay (48000, 512);
            const auto before = d.captureChain();
            juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi; double ph = 0;
            d.startAnalysis();
            for (int blk = 0; blk < 48000 * 30 / 512; ++blk)
            {
                for (int n = 0; n < 512; ++n)
                {
                    const double t = (blk * 512 + n) / 48000.0;
                    ph += 2 * juce::MathConstants<double>::pi * 210 / 48000.0;
                    double v = 0; for (int h = 1; h <= 10; ++h) v += std::sin (ph * h) / h;
                    v *= 0.2 * std::max (0.0, std::sin (2 * juce::MathConstants<double>::pi * 2.0 * t));
                    buf.setSample (0, n, (float) v); buf.setSample (1, n, (float) v);
                }
                d.processBlock (buf, midi);
            }
            for (int w = 0; w < 400 && d.adaptCount() == 0; ++w) { d.pollAnalysis(); juce::Thread::sleep (10); }
            check (d.adaptCount() == 1 && d.lastAdaptChanges().size() > 0, "adapter à ma voix : réglages changés et listés");
            for (int i = 0; i < d.lastAdaptChanges().size(); ++i) std::printf ("      %s : %s\n", d.lastAdaptChanges().getAllKeys()[i].toRawUTF8(), d.lastAdaptChanges().getAllValues()[i].toRawUTF8());
            d.undoAdapt();
            const auto after = d.captureChain();
            bool same = true;
            for (int s2 = 0; s2 < chain::slotCount; ++s2)
                for (int k = 0; k < chain::maxKnobs; ++k)
                    same = same && std::abs ((float) before.getChild (s2).getProperty ("k" + juce::String (k)) - (float) after.getChild (s2).getProperty ("k" + juce::String (k))) < 0.01f;
            check (same, "adapter à ma voix : Annuler remet les réglages du preset");
        }
        std::printf (fails ? "%d échec(s)\n" : "Tout passe\n", fails);
        return fails ? 1 : 0;
    }
    const bool locked = argc > 4 && juce::String (argv[4]) == "locked";
    if (! locked) swell::Licence::unlockForTesting();   // rendu hors ligne, sans fichier de licence
    ChainProcessor p;
    const juce::String mode = argc > 4 ? juce::String (argv[4]) : juce::String();
    if (mode != "vide") p.setCurrentProgram (argc > 5 ? juce::String (argv[5]).getIntValue() : 8);   // « Trap lead »
    p.prepareToPlay (48000, 256);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> b (2, 256);
    juce::Random rng (3);
    double phase = 0;
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditorIfNeeded());
    ChainEditor* chainEditor = nullptr;
    std::function<void (juce::Component&)> find = [&] (juce::Component& c)
    {
        if (auto* ce = dynamic_cast<ChainEditor*> (&c)) chainEditor = ce;
        for (auto* child : c.getChildren()) find (*child);
    };
    find (*e);
    if (chainEditor != nullptr && argc > 3) chainEditor->select (juce::String (argv[3]).getIntValue());
    if (chainEditor != nullptr && argc > 4 && juce::String (argv[4]) == "spectre") chainEditor->showBeforeAfter (true);
    if (chainEditor != nullptr && argc > 4 && juce::String (argv[4]) == "presets") chainEditor->openPresets();
    if (chainEditor != nullptr && mode == "eqvide") { p.setSlotType (4, chain::Type::eq); chainEditor->select (4); }
    if (chainEditor != nullptr && mode == "longue")
    {
        // A long chain: eight modules, the row scrolls; the last one is chosen.
        const chain::Type more[] { chain::Type::lead, chain::Type::knock, chain::Type::pitch, chain::Type::mod };
        for (int i = 0; i < 4; ++i) p.setSlotType (4 + i, more[i]);
        chainEditor->refreshAll();
        chainEditor->select (7);
    }
    if (chainEditor != nullptr && argc > 4 && juce::String (argv[4]) == "modules") chainEditor->openModuleMenu (4, { 20 + 4 * 172, 408, 164, 52 });
    if (chainEditor != nullptr && mode == "adapter")
    {
        // Sing for the analysis (the silences are not recorded), then let the editor show the result card.
        p.startAnalysis();
        double ph = 0;
        for (int blk = 0; blk < 48000 * 30 / 256; ++blk)
        {
            for (int n = 0; n < 256; ++n)
            {
                const double t = (blk * 256 + n) / 48000.0;
                ph += 2 * juce::MathConstants<double>::pi * 210 / 48000.0;
                double v = 0; for (int h = 1; h <= 10; ++h) v += std::sin (ph * h) / h;
                v *= 0.2 * std::max (0.0, std::sin (2 * juce::MathConstants<double>::pi * 2.0 * t));
                b.setSample (0, n, (float) v); b.setSample (1, n, (float) v);
            }
            p.processBlock (b, midi);
        }
        for (int w = 0; w < 400 && p.adaptCount() == 0; ++w) { p.pollAnalysis(); juce::Thread::sleep (10); }
        chainEditor->tick();
    }
    for (int blockIndex = 0; blockIndex < 600; ++blockIndex)
    {
        for (int n = 0; n < 256; ++n)
        {
            const double t = (blockIndex * 256 + n) / 48000.0;
            phase += 2 * juce::MathConstants<double>::pi * (190 + 25 * std::sin (t * 4.0)) / 48000.0;
            double s = 0;
            for (int h = 1; h <= 8; ++h) s += std::sin (phase * h) / h;
            const double syllable = std::max (0.0, std::sin (2 * juce::MathConstants<double>::pi * 2.5 * t));
            const float v = (float) (0.22 * s * syllable) + 0.01f * (rng.nextFloat() - 0.5f);
            b.setSample (0, n, v);
            b.setSample (1, n, v);
        }
        p.processBlock (b, midi);
        // Read the meters in the middle of a syllable (the test voice has gaps between syllables).
        const double phrase = std::fmod ((blockIndex + 1) * 256 / 48000.0, 0.4);
        if (chainEditor != nullptr && blockIndex % 3 == 0) chainEditor->tick();
        juce::ignoreUnused (phrase);
    }
    // Capture propre : sans le badge de licence (vide hors ligne) ni le coin de redimensionnement.
    std::function<void (juce::Component&)> tidy = [&] (juce::Component& c)
    {
        for (auto* child : c.getChildren())
        {
            if (! locked && (dynamic_cast<swell::LicenceBadge*> (child) != nullptr || dynamic_cast<juce::ResizableCornerComponent*> (child) != nullptr))
                child->setVisible (false);
            tidy (*child);
        }
    };
    tidy (*e);
    const float scale = argc > 2 ? juce::String (argv[2]).getFloatValue() : 1.0f;
    auto image = e->createComponentSnapshot (e->getLocalBounds(), true, scale);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "snapshot.png"));
    out.deleteFile();
    juce::FileOutputStream s (out);
    juce::PNGImageFormat().writeImageToStream (image, s);
    std::printf ("%s\n", out.getFullPathName().toRawUTF8());
    p.editorBeingDeleted (e.get());
    e.reset();
    return 0;
}
