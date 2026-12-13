#include "PluginEditor.h"
#include "BinaryData.h"
#include "ChainText.h"
#include <map>

namespace ui
{
//==============================================================================
// Couleurs et texte
namespace col
{
const juce::Colour bg { 0xff0f1114 }, panel { 0xff161920 }, panel2 { 0xff1b1f27 }, sel { 0xff22262f }, line { 0xff262b35 },
    line2 { 0xff323845 }, txt { 0xffe9eaee }, mut { 0xff7c8391 }, dim { 0xff4b515d }, acc { 0xffff9a4a }, yellow { 0xfff2d15c },
    red { 0xffff6b5a }, green { 0xff7fd18b }, knobFace { 0xff1c2028 };
}

static juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

static juce::String fromUtf8 (const char* s) { return juce::String::fromUTF8 (s); }
using chain::tx;
using swell::tr;

/** A value in its unit (decimal comma in French and Spanish, kHz, Off for the gate). */
static juce::String formatValue (float v, const juce::String& unit)
{
    if (unit == "Hz") return v >= 1000 ? chain::decimal (juce::String (v / 1000.0f, v >= 10000 ? 1 : 2)) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
    if (unit == "q") return chain::decimal (juce::String (v, 2));
    if (unit == "gate") return v <= -59.5f ? juce::String ("Off") : juce::String (juce::roundToInt (v)) + " dB";
    if (unit == "dB" || unit == "st")
    {
        juce::String t = std::abs (v) < 10 ? juce::String (v, 1) : juce::String (juce::roundToInt (v));
        if (v > 0.05f) t = "+" + t;
        if (t == "-0,0" || t == "-0.0") t = "0.0";
        return chain::decimal (t) + " " + unit;
    }
    if (unit.isEmpty()) return {};
    return juce::String (juce::roundToInt (v)) + " " + unit;
}

//==============================================================================
// Icônes au trait, sur une grille de 24 x 24 (comme la maquette).
enum IconKey { iconSpace = 100, iconTime = 101, iconUndo = 200, iconPower = 201, iconClose = 202 };

static juce::Path iconPath (int key, juce::Path* filled = nullptr)
{
    using P = juce::Path;
    P p;
    const float pi = juce::MathConstants<float>::pi;
    auto line = [&p] (std::initializer_list<float> pts)
    {
        auto it = pts.begin();
        p.startNewSubPath (it[0], it[1]);
        for (size_t i = 2; i + 1 < pts.size(); i += 2) p.lineTo (it[i], it[i + 1]);
    };
    auto wave = [&p] (float y, float amp)
    {
        p.startNewSubPath (3, y);
        p.cubicTo (6, y - amp, 9, y - amp, 12, y);
        p.cubicTo (15, y + amp, 18, y + amp, 21, y);
    };
    switch (key)
    {
        case (int) chain::Type::match:
            p.startNewSubPath (3, 12);
            p.cubicTo (4.5f, 7, 6, 7, 7.5f, 12); p.cubicTo (9, 17, 10.5f, 17, 12, 12);
            p.cubicTo (13.5f, 7, 15, 7, 16.5f, 12); p.cubicTo (18, 17, 19.5f, 17, 21, 12);
            line ({ 3, 19, 21, 19 });
            break;
        case (int) chain::Type::vox:
            p.addRoundedRectangle (9, 3, 6, 11, 3);
            p.addCentredArc (12, 11, 6.5f, 6.5f, 0, 1.5f * pi, 0.5f * pi, true);
            line ({ 12, 17.5f, 12, 21 }); line ({ 8.5f, 21, 15.5f, 21 });
            break;
        case (int) chain::Type::lift: line ({ 12, 19, 12, 5 }); line ({ 6.5f, 10.5f, 12, 5, 17.5f, 10.5f }); line ({ 5, 21, 19, 21 }); break;
        case (int) chain::Type::eq:
            line ({ 6, 4, 6, 12 }); line ({ 6, 16, 6, 20 }); line ({ 12, 4, 12, 6 }); line ({ 12, 10, 12, 20 }); line ({ 18, 4, 18, 10 }); line ({ 18, 14, 18, 20 });
            p.addEllipse (4, 12, 4, 4); p.addEllipse (10, 6, 4, 4); p.addEllipse (16, 10, 4, 4);
            break;
        case (int) chain::Type::lead:
            line ({ 4, 12, 20, 12 }); line ({ 12, 3, 12, 9 }); line ({ 9, 6.5f, 12, 9, 15, 6.5f }); line ({ 12, 21, 12, 15 }); line ({ 9, 17.5f, 12, 15, 15, 17.5f });
            break;
        case (int) chain::Type::knock: line ({ 13, 3, 5, 13.5f, 11, 13.5f, 10, 21, 18, 10.5f, 12, 10.5f, 13, 3 }); break;
        case (int) chain::Type::pitch:
            line ({ 9, 18, 9, 5, 20, 3, 20, 16 }); p.addEllipse (4, 15.5f, 5, 5); p.addEllipse (15, 13.5f, 5, 5);
            break;
        case (int) chain::Type::color:
            p.addRoundedRectangle (3, 7, 18, 12, 2); line ({ 7, 7, 12, 3, 17, 7 }); p.addEllipse (13, 10.5f, 5, 5);
            line ({ 6.5f, 11, 9.5f, 11 }); line ({ 6.5f, 14, 9.5f, 14 });
            break;
        case (int) chain::Type::mod: wave (9, 4); wave (15, 4); break;
        case (int) chain::Type::gate: line ({ 3, 17, 7, 17, 7, 7, 17, 7, 17, 17, 21, 17 }); line ({ 3, 21, 21, 21 }); break;
        case iconSpace:
            p.addEllipse (4.4f, 10.4f, 3.2f, 3.2f);
            for (float r : { 5.0f, 8.5f, 12.0f }) p.addCentredArc (6, 12, r, r, 0, 0.25f * pi, 0.75f * pi, true);
            break;
        case iconTime: p.addEllipse (3.5f, 3.5f, 17, 17); line ({ 12, 7.5f, 12, 12, 15, 14 }); break;
        case iconUndo: line ({ 9, 14, 4, 9, 9, 4 }); p.startNewSubPath (4, 9); p.lineTo (14, 9); p.addCentredArc (14, 15, 6, 6, 0, 0, pi, false); p.lineTo (11, 21); break;
        case iconPower: line ({ 12, 3, 12, 11 }); p.addCentredArc (12, 13, 8, 8, 0, 0.22f * pi, 1.78f * pi, true); break;
        case iconClose: line ({ 6, 6, 18, 18 }); line ({ 18, 6, 6, 18 }); break;
        default: break;
    }
    juce::ignoreUnused (filled);
    return p;
}

static void drawIcon (juce::Graphics& g, int key, juce::Rectangle<float> r, juce::Colour c, float stroke = 1.7f)
{
    auto p = iconPath (key);
    const float s = std::min (r.getWidth(), r.getHeight()) / 24.0f;
    const auto t = juce::AffineTransform::scale (s).translated (r.getCentreX() - 12 * s, r.getCentreY() - 12 * s);
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (stroke * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
}

static int iconFor (ChainEditor& ed, int index)
{
    if (index >= chain::slotCount) return index == chain::slotCount ? iconSpace : iconTime;
    return (int) ed.processor.slot (index).type;
}

//==============================================================================
/** What a control does, in plain words (tooltips). module: the module's name, or "" for the output panel.
    The keys are the French names of the tables (Modules.h): only the text shown is translated. */
static juce::String helpFor (const juce::String& module, const juce::String& label)
{
    struct Help { const char* en; const char* fr; const char* es; };
    static const std::map<std::string, Help> help {
        { "Vocal match/Intensité", { "Amount of automatic correction (EQ and compression). 50 % = the chosen profile.",
                                 "Dose de la correction automatique (EQ et compression). 50 % = le profil choisi.",
                                 "Cantidad de corrección automática (EQ y compresión). 50 % = el perfil elegido." } },
        { "Vocal match/Anti-résonance", { "Softens the frequencies that sound harsh in your voice. Works after “Fit to my voice”.",
                                      "Atténue les fréquences qui sonnent dur dans ta voix. Agit après « Adapter à ma voix ».",
                                      "Atenúa las frecuencias que suenan duras en tu voz. Actúa después de «Adaptar a mi voz»." } },
        { "Vox/Nettoyage", { "Cuts useless lows and low-mid mud.",
                         "Coupe le grave inutile et la boue du bas-médium.",
                         "Corta los graves inútiles y el barro de los medios graves." } },
        { "Vox/Compression", { "Makes the voice level more even.",
                           "Rend le volume de la voix plus régulier.",
                           "Hace más regular el volumen de la voz." } },
        { "Vox/Sifflantes", { "Softens harsh “s” and “sh” sounds.",
                          "Adoucit les « s » et les « ch » trop forts.",
                          "Suaviza las «s» y «ch» demasiado fuertes." } },
        { "Vox/Air", { "Adds air and sparkle in the highs.",
                   "Ajoute de l'air et de la brillance dans les aigus.",
                   "Añade aire y brillo en los agudos." } },
        { "Vox/Chaleur", { "Adds gentle saturation: more body.",
                       "Ajoute une saturation douce : plus de corps.",
                       "Añade una saturación suave: más cuerpo." } },
        { "Vocal lift/Présence", { "Brings the voice forward in the mix without making it louder.",
                               "Fait avancer la voix dans le mix sans la rendre plus forte.",
                               "Adelanta la voz en la mezcla sin subir su volumen." } },
        { "Lead/Compression", { "One knob: the higher, the more controlled and upfront the voice.",
                            "Un seul bouton : plus tu montes, plus la voix est tenue et devant.",
                            "Un solo mando: cuanto más subes, más controlada y al frente está la voz." } },
        { "Lead/Anti-bruit", { "Cuts the noise between phrases. Fully left: off.",
                           "Coupe le bruit entre les phrases. Tout à gauche : désactivé.",
                           "Corta el ruido entre frases. Todo a la izquierda: desactivado." } },
        { "Lead/Gain", { "Level after the compression.",
                     "Volume après la compression.",
                     "Volumen después de la compresión." } },
        { "Knock/Saturation", { "Adds grit and warmth.",
                            "Ajoute du grain et de la chaleur.",
                            "Añade grano y calidez." } },
        { "Knock/Attaque", { "Strengthens the start of words.",
                         "Renforce le début des mots.",
                         "Refuerza el inicio de las palabras." } },
        { "Pitch/Hauteur", { "Shifts the voice in semitones (-12 = one octave down).",
                         "Décale la voix en demi-tons (-12 = une octave plus bas).",
                         "Desplaza la voz en semitonos (-12 = una octava más baja)." } },
        { "Pitch/Désaccord", { "Slight shift in cents, for a doubling effect.",
                           "Léger décalage en centièmes, pour un effet de doublure.",
                           "Ligero desplazamiento en cents, para un efecto de doblaje." } },
        { "Color/Grain", { "Amount of the effect (tape, radio, phone…).",
                       "Intensité de l'effet (cassette, radio, téléphone…).",
                       "Intensidad del efecto (casete, radio, teléfono…)." } },
        { "Color/Brillance", { "Darker or brighter effect.",
                           "Effet plus sombre ou plus brillant.",
                           "Efecto más oscuro o más brillante." } },
        { "Mod/Vitesse", { "Speed of the movement.",
                       "Vitesse du mouvement.",
                       "Velocidad del movimiento." } },
        { "Mod/Profondeur", { "Amount of the movement.",
                          "Ampleur du mouvement.",
                          "Amplitud del movimiento." } },
        { "Gate/Seuil", { "Level below which the gate closes. Raise it if noise still gets through, lower it if it cuts word endings.",
                      "Niveau sous lequel le gate se ferme. Monte-le si le bruit passe encore, baisse-le s'il coupe des fins de mots.",
                      "Nivel por debajo del cual se cierra el gate. Súbelo si el ruido aún pasa, bájalo si corta finales de palabras." } },
        { "Gate/Réduction", { "How much the noise drops when you're not singing. -60 dB = total silence, -12 dB = subtle.",
                          "De combien le bruit baisse quand tu ne chantes pas. -60 dB = silence total, -12 dB = discret.",
                          "Cuánto baja el ruido cuando no cantas. -60 dB = silencio total, -12 dB = discreto." } },
        { "Gate/Maintien", { "How long the gate stays open after your last syllable.",
                         "Temps pendant lequel le gate reste ouvert après ta dernière syllabe.",
                         "Tiempo que el gate permanece abierto tras tu última sílaba." } },
        { "Gate/Relâchement", { "Closing speed: short = clean cut, long = natural fade.",
                            "Vitesse de fermeture : court = coupe net, long = fondu naturel.",
                            "Velocidad de cierre: corto = corte seco, largo = fundido natural." } },
        { "Space/Taille", { "Size of the room.",
                        "Taille de la pièce.",
                        "Tamaño de la sala." } },
        { "Space/Pré-délai", { "Short gap before the reverb: the voice stays clear.",
                           "Petit temps avant la reverb : la voix reste nette.",
                           "Breve espacio antes de la reverb: la voz sigue nítida." } },
        { "Time/Répétitions", { "Number of echoes.",
                            "Nombre d'échos.",
                            "Número de ecos." } },
        { "Time/Brillance", { "Darker or brighter echoes.",
                          "Échos plus sombres ou plus brillants.",
                          "Ecos más oscuros o más brillantes." } },
        { "EQ/Fréquence", { "Frequency of the selected band.",
                        "Fréquence de la bande choisie.",
                        "Frecuencia de la banda elegida." } },
        { "EQ/Gain", { "Boosts or cuts the selected band.",
                   "Monte ou baisse la bande choisie.",
                   "Sube o baja la banda elegida." } },
        { "EQ/Q", { "Band width: low = wide, high = narrow. Also with the mouse wheel on the curve.",
                "Largeur de la bande : petit = large, grand = étroit. Aussi à la molette sur la courbe.",
                "Anchura de la banda: bajo = ancha, alto = estrecha. También con la rueda del ratón en la curva." } },
        { "/Entrée", { "Level before the chain (set by “Fit to my voice”).",
                   "Volume avant la chaîne (réglé par « Adapter à ma voix »).",
                   "Volumen antes de la cadena (lo ajusta «Adaptar a mi voz»)." } },
        { "/Mix", { "Balance between the original voice and the whole chain.",
                "Dosage entre la voix d'origine et toute la chaîne.",
                "Balance entre la voz original y toda la cadena." } },
        { "/Gain", { "Final level, after the chain.",
                 "Volume final, après la chaîne.",
                 "Volumen final, después de la cadena." } },
        { "Largeur", { "Stereo width: 0 % = mono, 100 % = original, 150 % = wider.",
                   "Largeur stéréo : 0 % = mono, 100 % = d'origine, 150 % = plus large.",
                   "Anchura estéreo: 0 % = mono, 100 % = original, 150 % = más ancha." } },
        { "Envoi", { "How much voice is sent into the effect.",
                 "Quantité de voix envoyée dans l'effet.",
                 "Cantidad de voz enviada al efecto." } },
        { "Voix devant", { "Lowers the effect while you sing and lets it come back in the gaps.",
                       "Baisse l'effet quand tu chantes et le laisse revenir dans les silences.",
                       "Baja el efecto mientras cantas y lo deja volver en los silencios." } },
        { "Ping-pong", { "Echoes alternate between left and right.",
                     "Les échos alternent entre la gauche et la droite.",
                     "Los ecos alternan entre izquierda y derecha." } },
        { "Mix", { "Balance between the original voice and the effect.",
               "Dosage entre la voix d'origine et l'effet.",
               "Balance entre la voz original y el efecto." } },
        { "Sortie", { "Output level of the module.",
                  "Volume en sortie du module.",
                  "Volumen de salida del módulo." } },
    };
    for (const auto& key : { module + "/" + label, label })
        if (auto it = help.find (key.toStdString()); it != help.end()) return tr (it->second.en, it->second.fr, it->second.es);
    return {};
}

//==============================================================================
/** A flat rotary knob: an arc that fills in orange, a line pointer, the value and the label under it. */
class Knob final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Knob (juce::String l, float mn, float mx, float d, juce::String u, bool logScale = false)
        : label (std::move (l)), unit (std::move (u)), min (mn), max (mx), def (d), log (logScale), value (d)
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }
    std::function<void (float)> onChange;
    std::function<void()> onStart, onCommit;
    std::function<void (bool)> onHover;
    juce::String label, unit;
    float min, max, def;
    bool log;
    float value;
    int dial = 84;
    bool disabled = false;

    void setValueQuiet (float v) { if (! dragging && std::abs (v - value) > 1.0e-4f * (max - min)) { value = v; repaint(); } }

    float toT (float v) const { return log ? std::log (v / min) / std::log (max / min) : (v - min) / (max - min); }
    float fromT (float t) const { return log ? min * std::pow (max / min, t) : min + t * (max - min); }

    void paint (juce::Graphics& g) override
    {
        const float a0 = -0.75f * juce::MathConstants<float>::pi, a1 = 0.75f * juce::MathConstants<float>::pi;
        auto r = juce::Rectangle<float> ((float) (getWidth() - dial) / 2, 0, (float) dial, (float) dial);
        const float cx = r.getCentreX(), cy = r.getCentreY(), rad = dial * 0.42f;
        const float t = juce::jlimit (0.0f, 1.0f, toT (value)), a = a0 + t * (a1 - a0);
        const float from = min < 0 && max > 0 && ! log ? 0.0f : a0;
        g.setOpacity (1);
        const float w = dial * 0.06f;
        juce::Path track; track.addCentredArc (cx, cy, rad, rad, 0, a0, a1, true);
        g.setColour (disabled ? col::line.withAlpha (0.4f) : col::line);
        g.strokePath (track, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (! disabled && std::abs (a - from) > 0.01f)
        {
            juce::Path arc; arc.addCentredArc (cx, cy, rad, rad, 0, std::min (from, a), std::max (from, a), true);
            g.setColour (col::acc);
            g.strokePath (arc, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const float face = dial * 0.31f;
        g.setColour (col::knobFace); g.fillEllipse (cx - face, cy - face, face * 2, face * 2);
        g.setColour (juce::Colour (0xff2b303b)); g.drawEllipse (cx - face, cy - face, face * 2, face * 2, 1);
        g.setColour (disabled ? col::dim : col::txt);
        const float pl = dial * 0.24f;
        g.drawLine (cx, cy, cx + pl * std::sin (a), cy - pl * std::cos (a), dial * 0.036f);
        g.setColour (disabled ? col::dim : col::txt);
        g.setFont (font (dial < 70 ? 12.0f : 13.0f, true));
        g.drawText (disabled ? fromUtf8 ("–") : formatValue (value, unit), 0, dial + 4, getWidth(), 16, juce::Justification::centred);
        g.setColour (col::mut); g.setFont (font (11));
        g.drawText (tx (label), 0, dial + 22, getWidth(), 14, juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (disabled) return;
        dragging = true; startT = toT (value); startY = e.position.y;
        if (onStart) onStart();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const float t = juce::jlimit (0.0f, 1.0f, startT + (startY - e.position.y) / 180.0f * (e.mods.isShiftDown() ? 0.25f : 1.0f));
        value = fromT (t);
        if (onChange) onChange (value);
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) { dragging = false; if (onCommit) onCommit(); } }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (disabled) return;
        if (onStart) onStart();
        value = def; if (onChange) onChange (value);
        if (onCommit) onCommit();
        repaint();
    }
    void mouseEnter (const juce::MouseEvent&) override { if (onHover) onHover (true); }
    void mouseExit (const juce::MouseEvent&) override { if (onHover) onHover (false); }

private:
    bool dragging = false;
    float startT = 0, startY = 0;
};

/** An on/off switch with its label under it (Ping-pong). */
class Toggle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Toggle (juce::String l) : label (std::move (l)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    std::function<void (bool)> onChange;
    juce::String label;
    bool on = false;
    void paint (juce::Graphics& g) override
    {
        auto sw = juce::Rectangle<float> ((float) getWidth() / 2 - 23, 30, 46, 24);
        g.setColour (on ? col::acc : col::line2); g.fillRoundedRectangle (sw, 12);
        g.setColour (on ? juce::Colours::white : juce::Colour (0xffcfd2d8));
        g.fillEllipse (on ? sw.getRight() - 21 : sw.getX() + 3, sw.getY() + 3, 18, 18);
        g.setColour (col::mut); g.setFont (font (11));
        g.drawText (tx (label), 0, 66, getWidth(), 14, juce::Justification::centred);
    }
    void mouseUp (const juce::MouseEvent&) override { on = ! on; repaint(); if (onChange) onChange (on); }
};

/** A flat text button. style: 0 outline, 1 orange, 2 yellow when on (Solo). */
class FlatButton final : public juce::Button
{
public:
    FlatButton (const juce::String& text, int s = 0) : juce::Button (text), style (s) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    int style;
    bool lit = false;
    int icon = 0;
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        juce::Colour fill = col::panel, border = col::line, text = over ? col::txt : col::mut;
        if (style == 1) { fill = col::acc; border = col::acc; text = juce::Colour (0xff111111); }
        if (style == 2 && lit) { fill = col::yellow; border = col::yellow; text = juce::Colour (0xff111111); }
        if (style == 3 && lit) { text = col::txt; }
        if (style == 4) { fill = juce::Colours::transparentBlack; border = juce::Colours::transparentBlack; }
        if (down) fill = fill.brighter (0.08f);
        g.setColour (fill); g.fillRoundedRectangle (r, 6);
        g.setColour (border); g.drawRoundedRectangle (r, 6, 1);
        if (icon != 0) { drawIcon (g, icon, r.withSizeKeepingCentre (16, 16), lit && style == 3 ? col::red : text, 1.8f); return; }
        g.setColour (text); g.setFont (font (style == 4 ? 17.0f : 12.0f, style == 1));
        g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred);
    }
};

/** Segmented buttons (A / B, Avant / Après, Signal / Spectre, Grave / Médium / Aiguë). pill: rounded HUD look. */
class Segmented final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Segmented (juce::StringArray items, bool pillStyle = false) : options (std::move (items)), pill (pillStyle) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    std::function<void (int)> onChange;
    juce::StringArray options;
    int index = 0;
    bool pill;
    void setIndexQuiet (int i) { if (i != index) { index = i; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        const float w = r.getWidth() / options.size();
        if (pill)
        {
            g.setColour (juce::Colours::white.withAlpha (0.03f)); g.fillRoundedRectangle (r, r.getHeight() / 2);
            for (int i = 0; i < options.size(); ++i)
            {
                auto c = juce::Rectangle<float> (r.getX() + i * w, r.getY(), w, r.getHeight()).reduced (3);
                if (i == index) { g.setColour (juce::Colours::white.withAlpha (0.09f)); g.fillRoundedRectangle (c, c.getHeight() / 2); }
                g.setColour (i == index ? col::txt : col::mut); g.setFont (font (12, i == index));
                g.drawText (options[i], c, juce::Justification::centred);
            }
            return;
        }
        g.setColour (col::panel); g.fillRoundedRectangle (r, 6);
        for (int i = 0; i < options.size(); ++i)
        {
            auto c = juce::Rectangle<float> (r.getX() + i * w, r.getY(), w, r.getHeight());
            if (i == index) { g.setColour (col::line2); g.fillRoundedRectangle (c.reduced (1), 5); }
            g.setColour (i == index ? col::txt : col::mut); g.setFont (font (11, true));
            g.drawText (options[i], c, juce::Justification::centred);
        }
        g.setColour (col::line); g.drawRoundedRectangle (r.reduced (0.5f), 6, 1);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = juce::jlimit (0, options.size() - 1, (int) (e.position.x / ((float) getWidth() / options.size())));
        if (i != index) { index = i; repaint(); if (onChange) onChange (i); }
    }
};

/** Dark ComboBox and popup menus. */
class Look final : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1c2028));
        setColour (juce::PopupMenu::textColourId, col::txt);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colours::white.withAlpha (0.06f));
        setColour (juce::PopupMenu::highlightedTextColourId, col::txt);
        setColour (juce::ComboBox::backgroundColourId, col::panel);
        setColour (juce::ComboBox::textColourId, col::txt);
        setColour (juce::ComboBox::outlineColourId, col::line);
        setColour (juce::ComboBox::arrowColourId, col::mut);
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff12141a));
        setColour (juce::TextEditor::textColourId, col::txt);
        setColour (juce::TextEditor::outlineColourId, col::line2);
        setColour (juce::TextEditor::focusedOutlineColourId, col::line2);
        setColour (juce::CaretComponent::caretColourId, col::acc);
        setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff1a1d24));
        setColour (juce::AlertWindow::textColourId, col::txt);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (12); }
    juce::Font getPopupMenuFont() override { return font (13); }
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (col::panel); g.fillRoundedRectangle (r, 6);
        g.setColour (col::line); g.drawRoundedRectangle (r, 6, 1);
        juce::Path arrow; const float ax = (float) w - 14, ay = (float) h / 2;
        arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (box.isEnabled() ? col::mut : col::dim); g.fillPath (arrow);
    }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& l) override
    {
        l.setBounds (8, 0, box.getWidth() - 26, box.getHeight());
        l.setFont (font (12));
    }
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        juce::TextLayout l; l.createLayout (attributed (text), 260.0f);
        const int w = (int) std::ceil (l.getWidth()) + 20, h = (int) std::ceil (l.getHeight()) + 14;
        return juce::Rectangle<int> (pos.x - w / 2, pos.y + 18, w, h).constrainedWithin (parent);
    }
    void drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h) override
    {
        g.fillAll (juce::Colour (0xff1c2028));
        g.setColour (col::line2); g.drawRect (0, 0, w, h);
        juce::TextLayout l; l.createLayout (attributed (text), (float) w - 20);
        l.draw (g, juce::Rectangle<float> (10, 7, (float) w - 20, (float) h - 14));
    }
    static juce::AttributedString attributed (const juce::String& text)
    {
        juce::AttributedString s; s.append (text, font (12), col::txt); s.setWordWrap (juce::AttributedString::byWord); return s;
    }
    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (juce::Colour (0xff1c2028));
        g.setColour (col::line2); g.drawRect (0, 0, w, h);
    }
};

//==============================================================================
/** The top bar: logo, chain preset (navigator), Annuler, A / B, Bypass. */
class TopBar final : public juce::Component
{
public:
    explicit TopBar (ChainEditor& e) : ed (e), ab ({ "A", "B" })
    {
        logo = juce::ImageCache::getFromMemory (BinaryData::swellmark_png, BinaryData::swellmark_pngSize);
        for (auto* b : { &prev, &next }) { addAndMakeVisible (*b); b->style = 4; }
        prev.onClick = [this] { step (-1); };
        next.onClick = [this] { step (1); };
        addAndMakeVisible (undo); undo.icon = iconUndo; undo.setTooltip (tr ("Undo", "Annuler", "Deshacer"));
        undo.onClick = [this] { if (ed.processor.undo()) ed.refreshAll(); };
        addAndMakeVisible (ab);
        ab.onChange = [this] (int i) { ed.processor.switchAB (i); ed.refreshAll(); };
        addAndMakeVisible (bypass); bypass.icon = iconPower; bypass.style = 3; bypass.setTooltip ("Bypass");
        bypass.onClick = [this]
        {
            auto* p = ed.processor.state.getParameter (ids::bypass);
            p->beginChangeGesture(); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); p->endChangeGesture();
        };
    }
    void step (int d)
    {
        const int count = (int) chain::chainPresets().size();
        int i = ed.processor.currentChainIndex();
        i = i < 0 ? (d > 0 ? 0 : count - 1) : (i + d + count) % count;
        ed.processor.loadChain (i);
        ed.edited();
        ed.select (0);
    }
    void refresh()
    {
        ab.setIndexQuiet (ed.processor.activeSlotAB());
        const bool b = ed.processor.state.getRawParameterValue (ids::bypass)->load() > 0.5f;
        if (b != bypass.lit) { bypass.lit = b; bypass.repaint(); }
        repaint (presetBox);
    }
    void resized() override
    {
        presetBox = juce::Rectangle<int> (420, 11, 440, 34).withCentre ({ getWidth() / 2, 28 });
        prev.setBounds (presetBox.withWidth (34));
        next.setBounds (presetBox.withLeft (presetBox.getRight() - 34));
        bypass.setBounds (getWidth() - 52, 12, 32, 32);
        ab.setBounds (bypass.getX() - 72, 12, 66, 32);
        undo.setBounds (ab.getX() - 38, 12, 32, 32);
    }
    void paint (juce::Graphics& g) override
    {
        if (logo.isValid()) g.drawImageWithin (logo, 20, 17, 28, 22, juce::RectanglePlacement::centred);
        g.setColour (col::txt); g.setFont (font (16, true)); g.drawText ("Swell", 54, 0, 60, 56, juce::Justification::centredLeft);
        g.setColour (col::acc); g.drawText ("Chain", 104, 0, 70, 56, juce::Justification::centredLeft);
        auto r = presetBox.toFloat();
        g.setColour (over ? col::panel2 : col::panel); g.fillRoundedRectangle (r, 7);
        g.setColour (col::line); g.drawRoundedRectangle (r.reduced (0.5f), 7, 1);
        g.drawVerticalLine (presetBox.getX() + 34, r.getY(), r.getBottom());
        g.drawVerticalLine (presetBox.getRight() - 34, r.getY(), r.getBottom());
        const auto style = tx (ed.processor.chainStyle());
        const auto name = ed.processor.isUserChain() ? ed.processor.chainName() : tx (ed.processor.chainName());
        auto f = font (13, true);
        const float nameW = juce::GlyphArrangement::getStringWidth (f, name);
        const float tagW = style.isEmpty() ? 0 : juce::GlyphArrangement::getStringWidth (font (10), style) + 12;
        const float total = tagW + (tagW > 0 ? 8 : 0) + nameW + 16;
        float x = r.getCentreX() - total / 2;
        if (tagW > 0)
        {
            auto tag = juce::Rectangle<float> (x, r.getCentreY() - 9, tagW, 18);
            g.setColour (col::line2); g.drawRoundedRectangle (tag, 3, 1);
            g.setColour (col::mut); g.setFont (font (10)); g.drawText (style, tag, juce::Justification::centred);
            x += tagW + 8;
        }
        g.setColour (col::txt); g.setFont (f); g.drawText (name, juce::Rectangle<float> (x, r.getY(), nameW + 2, r.getHeight()), juce::Justification::centredLeft);
        juce::Path caret; const float cx = x + nameW + 10, cy = r.getCentreY();
        caret.addTriangle (cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
        g.setColour (col::mut); g.fillPath (caret);
        g.setColour (col::line); g.drawHorizontalLine (getHeight() - 1, 0, (float) getWidth());
    }
    void mouseMove (const juce::MouseEvent& e) override { const bool o = nameArea().contains (e.getPosition()); if (o != over) { over = o; repaint (presetBox); } setMouseCursor (o ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint (presetBox); }
    void mouseUp (const juce::MouseEvent& e) override { if (nameArea().contains (e.getPosition())) ed.openPresets(); }
private:
    juce::Rectangle<int> nameArea() const { return presetBox.reduced (34, 0); }
    ChainEditor& ed;
    juce::Image logo;
    FlatButton prev { fromUtf8 ("‹") }, next { fromUtf8 ("›") }, undo { "" }, bypass { "" };
    Segmented ab;
    juce::Rectangle<int> presetBox;
    bool over = false;
};

//==============================================================================
/** One tile of the chain: an insert slot (icon, name, preset, on/off, remove) or a send (Space, Time). */
class SlotTile final : public juce::Component, public juce::TooltipClient
{
public:
    SlotTile (ChainEditor& e, int i) : ed (e), index (i) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    juce::String getTooltip() override
    {
        if (isSend()) return tx (chain::sendInfo ((chain::Send) (index - chain::slotCount)).role);
        if (isEmpty()) return tr ("Add a module at the end of the chain", "Ajouter un module à la suite de la chaîne", "Añadir un módulo al final de la cadena");
        return tx (chain::info (ed.processor.slot (index).type).role);
    }
    bool isSend() const { return index >= chain::slotCount; }
    bool isEmpty() const { return ! isSend() && ed.processor.slot (index).type == chain::Type::empty; }
    bool dropTarget = false;

    juce::Rectangle<float> powerArea() const { return { (float) getWidth() - 30, isSend() ? (float) getHeight() / 2 - 10 : 8.0f, 20, 20 }; }
    juce::Rectangle<float> removeArea() const { return { (float) getWidth() - 29, 31, 18, 16 }; }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool sel = ed.selected == index && ! isEmpty();
        if (isEmpty())
        {
            g.setColour (hover ? col::line2 : col::line);
            juce::Path p; p.addRoundedRectangle (r, 8);
            juce::Path dashed; const float d[] { 4, 3 };
            juce::PathStrokeType (1).createDashedStroke (dashed, p, d, 2);
            g.fillPath (dashed);
            if (dropTarget) { g.setColour (col::mut); g.drawRoundedRectangle (r.expanded (2), 9, 1); }
            g.setColour (hover ? col::mut : col::dim); g.setFont (font (12));
            g.drawText (tr ("+ Module", "+ Module", "+ Módulo"), getLocalBounds(), juce::Justification::centred);
            return;
        }
        const bool on = isSend() ? ed.processor.send (ed.selected == index ? index - chain::slotCount : index - chain::slotCount).on
                                 : ed.processor.slot (index).on;
        g.setColour (sel ? col::sel : isSend() ? juce::Colour (0xff13161b) : (hover ? col::panel2 : col::panel));
        g.fillRoundedRectangle (r, 8);
        g.setColour (sel ? juce::Colours::white.withAlpha (0.25f) : col::line);
        g.drawRoundedRectangle (r, 8, 1);
        if (dropTarget) { g.setColour (col::mut); g.drawRoundedRectangle (r.expanded (2), 9, 1); }

        auto box = juce::Rectangle<float> (9, (float) getHeight() / 2 - 14, 28, 28);
        g.setColour (sel ? col::acc : juce::Colours::white.withAlpha (0.03f)); g.fillRoundedRectangle (box, 8);
        g.setColour (sel ? col::acc : col::line2); g.drawRoundedRectangle (box, 8, 1);
        drawIcon (g, iconFor (ed, index), box.reduced (6), (sel ? juce::Colour (0xff111111) : juce::Colour (0xffcfd2d8)).withMultipliedAlpha (on ? 1.0f : 0.35f));

        juce::String name, sub;
        if (isSend())
        {
            const auto st = ed.processor.send (index - chain::slotCount);
            name = tx (chain::sendInfo ((chain::Send) (index - chain::slotCount)).name);
            sub = tx ("Envoi") + " " + juce::String (juce::roundToInt (st.knobs[0])) + " %";
        }
        else
        {
            const auto st = ed.processor.slot (index);
            const auto& inf = chain::info (st.type);
            name = tx (inf.shortName);
            sub = inf.presets.empty() ? juce::String() : tx (inf.presets[(size_t) juce::jlimit (0, (int) inf.presets.size() - 1, st.preset)].c_str());
            if (ed.processor.soloSlot() == index) { g.setColour (col::yellow); g.fillEllipse ((float) getWidth() - 44, (float) getHeight() / 2 - 3, 6, 6); }
        }
        const float textX = 45, textW = (float) getWidth() - textX - (isSend() ? 36 : 50);
        g.setColour (col::txt.withMultipliedAlpha (on ? 1.0f : 0.35f)); g.setFont (font (13, true));
        g.drawText (name, juce::Rectangle<float> (textX, (float) getHeight() / 2 - 16, textW, 16), juce::Justification::centredLeft, true);
        g.setColour ((isSend() ? col::dim : col::mut).withMultipliedAlpha (on ? 1.0f : 0.35f)); g.setFont (font (11));
        g.drawText (sub, juce::Rectangle<float> (textX, (float) getHeight() / 2 + 2, textW, 14), juce::Justification::centredLeft, true);

        auto pw = powerArea();
        g.setColour (col::line2); g.drawEllipse (pw.reduced (0.5f), 1);
        g.setColour (col::txt.withMultipliedAlpha (on ? 1.0f : 0.3f)); g.fillEllipse (pw.withSizeKeepingCentre (7, 7));
        if (! isSend() && hover)
        {
            auto x = removeArea();
            if (overRemove) { g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillEllipse (x); }
            drawIcon (g, iconClose, x.withSizeKeepingCentre (12, 12), overRemove ? col::txt : col::mut, 2.0f);
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = overRemove = false; repaint(); }
    void mouseMove (const juce::MouseEvent& e) override { const bool o = removeArea().contains (e.position); if (o != overRemove) { overRemove = o; repaint(); } }
    void mouseDown (const juce::MouseEvent& e) override { dragged = false; downPos = e.position; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (isSend() || isEmpty()) return;
        if (e.getDistanceFromDragStart() > 6) dragged = true;
        if (! dragged) return;
        auto* parent = getParentComponent();
        const auto p = e.getEventRelativeTo (parent).getPosition();
        for (auto* c : parent->getChildren())
            if (auto* t = dynamic_cast<SlotTile*> (c))
            {
                const bool target = t != this && ! t->isSend() && t->getBounds().contains (p);
                if (target != t->dropTarget) { t->dropTarget = target; t->repaint(); }
            }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (dragged)
        {
            auto* parent = getParentComponent();
            for (auto* c : parent->getChildren())
                if (auto* t = dynamic_cast<SlotTile*> (c))
                    if (t->dropTarget) { t->dropTarget = false; t->repaint(); ed.moveSlot (index, t->index); return; }
            return;
        }
        if (isEmpty()) { ed.openModuleMenu (ed.firstEmpty(), ed.getLocalArea (this, getLocalBounds())); return; }
        if (powerArea().expanded (3).contains (e.position))
        {
            if (isSend()) ed.processor.setSendOn (index - chain::slotCount, ! ed.processor.send (index - chain::slotCount).on);
            else ed.processor.setSlotOn (index, ! ed.processor.slot (index).on);
            ed.edited();
            return;
        }
        if (! isSend() && removeArea().contains (e.position)) { ed.processor.removeSlot (index); ed.edited(); return; }
        ed.select (index);
    }
private:
    ChainEditor& ed;
    int index;
    bool hover = false, overRemove = false, dragged = false;
    juce::Point<float> downPos;
};

//==============================================================================
/** The screen: « Signal » (waveform in / out and gain reduction) or « Spectre » (before / after, EQ curve, Match). */
class Scope final : public juce::Component
{
public:
    static constexpr int columns = 420, points = 220, fftOrder = 11, fftSize = 1 << fftOrder;

    explicit Scope (ChainEditor& e) : ed (e), view (tr ({ { "Signal", "Signal", "Señal" }, { "Spectrum", "Spectre", "Espectro" } }), true), voice ({ tx ("Grave"), tx ("Médium"), tx ("Aiguë") }, true),
                                      fft (fftOrder), window ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false)
    {
        addAndMakeVisible (view);
        view.onChange = [this] (int i) { spectrum = i == 1; repaint(); };
        addAndMakeVisible (adapt);
        adapt.onClick = [this] { if (! ed.processor.isAnalysing()) { card = false; ed.processor.startAnalysis(); } };
        adapt.setTooltip (tr ("Sing for 12 seconds: the chain sets itself to your voice (level, compression, sibilance, EQ).",
                              "Chante 12 secondes : la chaîne se règle sur ta voix (volume, compression, sifflantes, EQ).",
                              "Canta 12 segundos: la cadena se ajusta a tu voz (volumen, compresión, sibilantes, EQ)."));
        view.setTooltip (tr ("Signal: the waveform and the compression. Spectrum: the frequencies and the EQ curve.",
                             "Signal : la forme d'onde et la compression. Spectre : les fréquences et la courbe de l'EQ.",
                             "Señal: la forma de onda y la compresión. Espectro: las frecuencias y la curva del EQ."));
        addAndMakeVisible (voice);
        voice.onChange = [this] (int i)
        {
            auto* p = ed.processor.state.getParameter (ids::voiceType);
            p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) i)); p->endChangeGesture();
        };
        for (auto* b : { &keep, &cancel }) addChildComponent (*b);
        keep.onClick = [this] { card = false; updateCard(); };
        cancel.onClick = [this] { ed.processor.undoAdapt(); card = false; updateCard(); ed.refreshAll(); };
        inHist.fill (0); outHist.fill (0); grHist.fill (0);
        before.fill (-120); after.fill (-120); longAvg.fill (-120);
        for (int i = 0; i < points; ++i) freqs[(size_t) i] = 20.0f * std::pow (1000.0f, (float) i / (points - 1));
        preRing.assign (fftSize, 0); postRing.assign (fftSize, 0);
        fftData.assign (2 * fftSize, 0);
        statsOut.assign (48000 * 3 / 512 + 1, -120);
    }

    bool spectrum = false;
    void setSpectrum (bool s) { spectrum = s; view.setIndexQuiet (s ? 1 : 0); repaint(); }

    // Resonance finder of the EQ panel.
    int resState = 0;   // 0 idle, 1 listening, 2 found
    double resStart = 0;
    struct Resonance { float hz, depth; };
    std::vector<Resonance> resonances;
    void findResonances() { resState = 1; resStart = juce::Time::getMillisecondCounterHiRes(); resonances.clear(); setSpectrum (true); }

    // Readouts for the output panel.
    float peakDb = -120, lufs = -120, reductionDb = 0, dynamics = 0;

    void showCard() { card = true; updateCard(); }

    void resized() override
    {
        view.setBounds (20, 15, 150, 32);
        adapt.setBounds (180, 15, 170, 32);
        voice.setBounds (356, 15, 190, 32);
        updateCard();
    }

    void update (float gr, const std::array<float, 3>& match)
    {
        auto& p = ed.processor;
        float pre[8192], post[8192];
        const int a = p.readScope (false, pre, 8192), b = p.readScope (true, post, 8192);
        const int n = std::min (a, b);
        // Two columns per frame (about 15 ms each at 30 frames per second).
        for (int half = 0; half < 2; ++half)
        {
            const int from = n * half / 2, to = n * (half + 1) / 2;
            float pi = 0, po = 0;
            for (int i = from; i < to; ++i) { pi = std::max (pi, std::abs (pre[i])); po = std::max (po, std::abs (post[i])); }
            std::rotate (inHist.begin(), inHist.begin() + 1, inHist.end()); inHist.back() = pi;
            std::rotate (outHist.begin(), outHist.begin() + 1, outHist.end()); outHist.back() = po;
            std::rotate (grHist.begin(), grHist.begin() + 1, grHist.end()); grHist.back() = gr;
        }
        for (int i = 0; i < n; ++i) { preRing[(size_t) ringPos] = pre[i]; postRing[(size_t) ringPos] = post[i]; ringPos = (ringPos + 1) % fftSize; }
        for (int b2 = 0; b2 < 3; ++b2) matchGr[(size_t) b2] += (match[(size_t) b2] - matchGr[(size_t) b2]) * (match[(size_t) b2] > matchGr[(size_t) b2] ? 0.5f : 0.12f);

        // Output readouts: K-weighted level over 3 s (« LUFS court »), peak, compression, dynamics.
        double e = 0;
        for (int i = 0; i < n; ++i) { const float k = kWeight (post[i]); e += (double) k * k; }
        if (n > 0)
        {
            std::rotate (statsOut.begin(), statsOut.begin() + 1, statsOut.end());
            statsOut.back() = (float) (10 * std::log10 (e / n + 1e-12));
        }
        double sum = 0; int count = 0;
        for (float v : statsOut) if (v > -70) { sum += std::pow (10.0, v / 10); ++count; }
        lufs = count > 0 ? (float) (-0.691 + 10 * std::log10 (sum / count)) : -120.0f;
        float pk = 0; for (int i = columns - 120; i < columns; ++i) pk = std::max (pk, outHist[(size_t) i]);
        peakDb = juce::Decibels::gainToDecibels (pk, -120.0f);
        float g = 0; for (int i = columns - 120; i < columns; ++i) g += grHist[(size_t) i];
        reductionDb = g / 120;
        dynamics = count > 0 ? std::max (0.0f, peakDb - lufs) : 0.0f;

        if (spectrum) computeSpectrum();
        else accumulateLongAverage();
        if (resState == 1 && juce::Time::getMillisecondCounterHiRes() - resStart > 2600) { detectResonances(); resState = 2; }

        if (ed.processor.adaptCount() != lastAdapt) { lastAdapt = ed.processor.adaptCount(); showCard(); }
        const bool rec = ed.processor.isAnalysing();
        adapt.setButtonText (rec ? tr ("Sing… ", "Chante… ", "Canta… ") + juce::String (juce::jmax (1, juce::roundToInt (12 * (1 - ed.processor.analysisProgress())))) + " s"
                                 : tr ("Fit to my voice", "Adapter à ma voix", "Adaptar a mi voz"));
        voice.setIndexQuiet (juce::roundToInt (ed.processor.state.getRawParameterValue (ids::voiceType)->load()));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff12151a), 0, 0, juce::Colour (0xff0d0f12), 0, (float) getHeight(), false));
        g.fillAll();
        g.setFont (font (10));
        if (spectrum) paintSpectrum (g); else paintSignal (g);
        if (ed.processor.isAnalysing())
        {
            const float p = ed.processor.analysisProgress(), x0 = left(), x1 = right();
            g.setColour (col::acc.withAlpha (0.08f)); g.fillRect (x0, top() - 8, (x1 - x0) * p, bottom() - top() + 8);
            g.setColour (col::acc); g.fillRect (x0 + (x1 - x0) * p - 1, top() - 8, 2.0f, bottom() - top() + 8);
        }
        paintLegend (g);
        if (card) paintCard (g);
    }

    // EQ editing on the curve.
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = pickBand (e.position), r = pickResonance (e.position);
        if (h != hover || r != hoverRes) { hover = h; hoverRes = r; repaint(); }
        setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : r >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { hover = hoverRes = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int r = pickResonance (e.position);
        if (r >= 0) { applyResonance (r); return; }
        dragBand = pickBand (e.position);
        if (dragBand >= 0) { focusEq(); ed.eqBand = dragBand; ed.refreshAll(); }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int s = eqSlot();
        if (dragBand < 0 || s < 0) return;
        auto eq = ed.processor.slot (s).eq;
        auto b = eq.bands[(size_t) dragBand];
        b.freq = juce::jlimit (20.0f, 20000.0f, xToHz (e.position.x));
        if (swelleq::hasGain (b.type)) b.gain = juce::jlimit (-18.0f, 18.0f, yToGain (e.position.y));
        ed.processor.setEqBand (s, dragBand, b, true);
        ed.refreshAll();
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragBand >= 0) { dragBand = -1; ed.edited(); } }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int s = eqSlot();
        if (! spectrum || s < 0 || ! plotArea().contains (e.position)) return;
        focusEq();
        const int band = pickBand (e.position);
        if (band >= 0) { ed.processor.removeEqBand (s, band); ed.eqBand = std::max (0, band - 1); }
        else
        {
            swelleq::BandSettings b;
            b.freq = xToHz (e.position.x);
            b.type = b.freq < 35 ? swelleq::BandType::lowCut : b.freq > 15000 ? swelleq::BandType::highCut : swelleq::BandType::bell;
            b.gain = b.type == swelleq::BandType::bell ? juce::jlimit (-18.0f, 18.0f, yToGain (e.position.y)) : 0.0f;
            b.q = b.type == swelleq::BandType::bell ? 1.0f : (float) swelleq::butterworthQ;
            b.slope = 1;
            const int i = ed.processor.addEqBand (s, b);
            if (i >= 0) ed.eqBand = i;
        }
        ed.edited();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const int s = eqSlot();
        if (! spectrum || s < 0) return;
        int band = pickBand (e.position);
        if (band < 0 && ed.selected == s) band = ed.eqBand;
        auto eq = ed.processor.slot (s).eq;
        if (band < 0 || ! eq.used[(size_t) band]) return;
        auto b = eq.bands[(size_t) band];
        b.q = juce::jlimit (0.1f, 18.0f, b.q * std::exp (-w.deltaY * 1.2f));
        ed.processor.setEqBand (s, band, b, true);
        ed.eqBand = band; focusEq(); ed.refreshAll();
        wheelCommit.startTimer();
    }

private:
    // Plot geometry.
    float left() const { return 20; }
    float right() const { return (float) getWidth() - 52; }
    float top() const { return 62; }
    float bottom() const { return (float) getHeight() - 22; }
    juce::Rectangle<float> plotArea() const { return { left(), top() - 8, right() - left(), bottom() - top() + 8 }; }
    float hzToX (float f) const { return left() + std::log10 (f / 20.0f) / 3.0f * (right() - left()); }
    float xToHz (float x) const { return 20.0f * std::pow (10.0f, (x - left()) / (right() - left()) * 3.0f); }
    static constexpr float eqRange = 18;
    float gainToY (float g) const { return top() + (bottom() - top()) / 2 - g / eqRange * (bottom() - top()) / 2; }
    float yToGain (float y) const { return -(y - top() - (bottom() - top()) / 2) / ((bottom() - top()) / 2) * eqRange; }
    float dbToY (float db) const { return top() + (0.0f - db) / 90.0f * (bottom() - top()); }

    int eqSlot() const
    {
        if (! ed.isSend() && ed.processor.slot (ed.selected).type == chain::Type::eq) return ed.selected;
        for (int s = 0; s < chain::slotCount; ++s) if (ed.processor.slot (s).type == chain::Type::eq && ed.processor.slot (s).on) return s;
        return -1;
    }
    bool matchShown() const { return ! ed.isSend() && ed.processor.slot (ed.selected).type == chain::Type::match; }
    void focusEq() { const int s = eqSlot(); if (s >= 0 && ed.selected != s) ed.select (s); }

    int pickBand (juce::Point<float> p) const
    {
        const int s = eqSlot();
        if (! spectrum || s < 0 || matchShown()) return -1;
        const auto eq = ed.processor.slot (s).eq;
        for (int b = 0; b < swelleq::maxBands; ++b)
            if (eq.used[(size_t) b] && p.getDistanceFrom (nodePos (eq.bands[(size_t) b])) < 11) return b;
        return -1;
    }
    juce::Point<float> nodePos (const swelleq::BandSettings& b) const { return { hzToX (b.freq), gainToY (swelleq::hasGain (b.type) ? b.gain : 0.0f) }; }
    int pickResonance (juce::Point<float> p) const
    {
        if (! spectrum || resState != 2) return -1;
        for (size_t i = 0; i < resonances.size(); ++i) if (p.getDistanceFrom (resPos (resonances[i])) < 9) return (int) i;
        return -1;
    }
    juce::Point<float> resPos (const Resonance& r) const
    {
        const int i = juce::jlimit (0, points - 1, juce::roundToInt (std::log (r.hz / 20.0f) / std::log (1000.0f) * (points - 1)));
        return { hzToX (r.hz), std::max (top(), dbToY (after[(size_t) i]) - 10) };
    }
    void applyResonance (int i)
    {
        const int s = eqSlot();
        if (s < 0) return;
        swelleq::BandSettings b;
        b.type = swelleq::BandType::bell; b.freq = resonances[(size_t) i].hz; b.gain = -resonances[(size_t) i].depth; b.q = 6; b.slope = 1;
        const int band = ed.processor.addEqBand (s, b);
        if (band >= 0) ed.eqBand = band;
        resonances.erase (resonances.begin() + i);
        focusEq();
        ed.edited();
    }

    float kWeight (float x)
    {
        // Pre-filter of ITU-R BS.1770 at 48 kHz (shelf + high-pass), close enough at 44.1 kHz for a readout.
        const float y1 = 1.53512485958697f * x - 2.69169618940638f * k1[0] + 1.19839281085285f * k1[1] + 1.69065929318241f * k1[2] - 0.73248077421585f * k1[3];
        k1 = { x, k1[0], y1, k1[2] };
        const float y2 = y1 - 2.0f * k2[0] + k2[1] + 1.99004745483398f * k2[2] - 0.99007225036621f * k2[3];
        k2 = { y1, k2[0], y2, k2[2] };
        return y2;
    }

    void spectrumOf (const std::vector<float>& ring, std::array<float, points>& outDb)
    {
        for (int i = 0; i < fftSize; ++i) fftData[(size_t) i] = ring[(size_t) ((ringPos + i) % fftSize)];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data());
        const double rate = std::max (8000.0, ed.processor.currentRate());
        for (int i = 0; i < points; ++i)
        {
            const float bin = freqs[(size_t) i] / (float) rate * fftSize;
            const int b0 = juce::jlimit (1, fftSize / 2 - 2, (int) bin);
            const float frac = juce::jlimit (0.0f, 1.0f, bin - (float) b0);
            const float mag = fftData[(size_t) b0] * (1 - frac) + fftData[(size_t) b0 + 1] * frac;
            const float db = juce::Decibels::gainToDecibels (mag * 4.0f / fftSize, -140.0f);
            outDb[(size_t) i] = db + 3.0f * std::log2 (freqs[(size_t) i] / 1000.0f);   // +3 dB/oct, as in Swell EQ
        }
    }
    void computeSpectrum()
    {
        std::array<float, points> b {}, a {};
        spectrumOf (preRing, b);
        spectrumOf (postRing, a);
        for (int i = 0; i < points; ++i)
        {
            auto& x = before[(size_t) i]; x += (b[(size_t) i] - x) * (b[(size_t) i] > x ? 0.5f : 0.15f);
            auto& y = after[(size_t) i];  y += (a[(size_t) i] - y) * (a[(size_t) i] > y ? 0.5f : 0.15f);
            auto& l = longAvg[(size_t) i]; l += (b[(size_t) i] - l) * (l < -110 ? 1.0f : 0.02f);
        }
    }
    void accumulateLongAverage()
    {
        if (resState != 1) return;
        std::array<float, points> b {};
        spectrumOf (preRing, b);
        for (int i = 0; i < points; ++i) { auto& l = longAvg[(size_t) i]; l += (b[(size_t) i] - l) * (l < -110 ? 1.0f : 0.02f); }
    }
    void detectResonances()
    {
        // Narrow peaks of the long average that stand out from their third-octave neighbourhood (150 Hz – 8 kHz).
        struct Peak { int i; float prominence; };
        std::vector<Peak> found;
        for (int i = 8; i < points - 8; ++i)
        {
            const float f = freqs[(size_t) i];
            if (f < 150 || f > 8000 || longAvg[(size_t) i] < -100) continue;
            bool top3 = true;
            for (int k = -3; k <= 3; ++k) if (k != 0 && longAvg[(size_t) (i + k)] > longAvg[(size_t) i]) top3 = false;
            if (! top3) continue;
            float around = 0; int c = 0;
            for (int k = -8; k <= 8; ++k) if (std::abs (k) > 2) { around += longAvg[(size_t) (i + k)]; ++c; }
            const float prom = longAvg[(size_t) i] - around / (float) c;
            if (prom > 3.5f) found.push_back ({ i, prom });
        }
        std::sort (found.begin(), found.end(), [] (const Peak& a, const Peak& b) { return a.prominence > b.prominence; });
        resonances.clear();
        for (const auto& p : found)
        {
            bool far = true;
            for (const auto& r : resonances) if (std::abs (std::log2 (r.hz / freqs[(size_t) p.i])) < 0.5f) far = false;
            if (far) resonances.push_back ({ freqs[(size_t) p.i], juce::jlimit (2.0f, 6.0f, p.prominence) });
            if (resonances.size() >= 3) break;
        }
    }

    void paintSignal (juce::Graphics& g)
    {
        const float laneT = top() - 4, laneH = 34, wT = laneT + laneH + 14, wB = bottom(), cy = (wT + wB) / 2, half = (wB - wT) / 2;
        const float x0 = left(), x1 = right(), dx = (x1 - x0) / (columns - 1);
        auto amp = [half] (float lin) { return std::min (1.0f, lin) * half; };
        for (float db : { 0.0f, -6.0f, -12.0f })
        {
            const float a = amp (juce::Decibels::decibelsToGain (db));
            g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.06f : 0.03f));
            g.drawHorizontalLine ((int) (cy - a), x0, x1); g.drawHorizontalLine ((int) (cy + a), x0, x1);
            g.setColour (col::dim); g.drawText (juce::String ((int) db) + " dB", (int) x1 + 8, (int) (cy - a) - 6, 44, 12, juce::Justification::centredLeft);
        }
        g.setColour (col::dim); g.drawText (fromUtf8 ("-∞"), (int) x1 + 8, (int) cy - 6, 44, 12, juce::Justification::centredLeft);
        const float ceiling = amp (juce::Decibels::decibelsToGain (-1.0f));
        const float dash[] { 3, 4 };
        g.setColour (col::red.withAlpha (0.35f));
        g.drawDashedLine ({ x0, cy - ceiling, x1, cy - ceiling }, dash, 2, 1);
        g.drawDashedLine ({ x0, cy + ceiling, x1, cy + ceiling }, dash, 2, 1);

        auto wave = [&] (const std::array<float, columns>& h, bool outline, juce::Colour fill)
        {
            juce::Path p;
            p.startNewSubPath (x0, cy);
            for (int i = 0; i < columns; ++i) p.lineTo (x0 + i * dx, cy - amp (h[(size_t) i]));
            for (int i = columns - 1; i >= 0; --i) p.lineTo (x0 + i * dx, cy + amp (h[(size_t) i]));
            p.closeSubPath();
            if (outline)
            {
                g.setGradientFill (juce::ColourGradient::vertical (col::acc.withAlpha (0.8f), wT, col::acc.withAlpha (0.8f), wB));
                auto grad = juce::ColourGradient (col::acc.withAlpha (0.8f), 0, wT, col::acc.withAlpha (0.8f), 0, wB, false);
                grad.addColour (0.5, col::acc.withAlpha (0.33f));
                g.setGradientFill (grad);
            }
            else g.setColour (fill);
            g.fillPath (p);
            if (outline)
            {
                juce::Path top2, bot;
                for (int i = 0; i < columns; ++i)
                {
                    const float x = x0 + i * dx;
                    if (i == 0) { top2.startNewSubPath (x, cy - amp (h[0])); bot.startNewSubPath (x, cy + amp (h[0])); }
                    else { top2.lineTo (x, cy - amp (h[(size_t) i])); bot.lineTo (x, cy + amp (h[(size_t) i])); }
                }
                g.setColour (col::acc);
                g.strokePath (top2, juce::PathStrokeType (1.2f)); g.strokePath (bot, juce::PathStrokeType (1.2f));
            }
        };
        wave (inHist, false, juce::Colours::white.withAlpha (0.07f));
        wave (outHist, true, col::acc);

        // Gain reduction lane.
        g.setColour (juce::Colours::white.withAlpha (0.024f)); g.fillRect (x0, laneT, x1 - x0, laneH);
        juce::Path gp, gl;
        gp.startNewSubPath (x0, laneT);
        for (int i = 0; i < columns; ++i)
        {
            const float y = laneT + std::min (1.0f, grHist[(size_t) i] / 12.0f) * laneH;
            gp.lineTo (x0 + i * dx, y);
            if (i == 0) gl.startNewSubPath (x0, y); else gl.lineTo (x0 + i * dx, y);
        }
        gp.lineTo (x1, laneT); gp.closeSubPath();
        g.setColour (col::txt.withAlpha (0.33f)); g.fillPath (gp);
        g.setColour (col::txt); g.strokePath (gl, juce::PathStrokeType (1.2f));
        g.setColour (col::dim);
        g.drawText ("0", (int) x1 + 8, (int) laneT, 44, 12, juce::Justification::centredLeft);
        g.drawText ("-12 dB", (int) x1 + 8, (int) (laneT + laneH) - 10, 44, 12, juce::Justification::centredLeft);
        g.setColour (col::mut); g.drawText (tx ("Réduction"), (int) x0 + 6, (int) (laneT + laneH) - 16, 100, 12, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.19f)); g.fillRect (x1 - 1, wT, 1.0f, wB - wT);
    }

    void paintSpectrum (juce::Graphics& g)
    {
        const float x0 = left(), x1 = right();
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = hzToX (f);
            g.setColour (juce::Colours::white.withAlpha (0.035f)); g.drawVerticalLine ((int) x, top() - 8, bottom());
            g.setColour (col::dim);
            g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), (int) x - 20, (int) bottom() + 4, 40, 12, juce::Justification::centred);
        }
        for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
        {
            const float y = gainToY (db);
            g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.08f : 0.03f)); g.drawHorizontalLine ((int) y, x0, x1);
            g.setColour (col::dim); g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db) + " dB", (int) x1 + 8, (int) y - 6, 44, 12, juce::Justification::centredLeft);
        }
        auto area = [&] (const std::array<float, points>& d, juce::Path& fill, juce::Path& outline)
        {
            fill.startNewSubPath (hzToX (freqs[0]), bottom());
            for (int i = 0; i < points; ++i)
            {
                const float x = hzToX (freqs[(size_t) i]), y = juce::jlimit (top() - 8, bottom(), dbToY (d[(size_t) i]));
                fill.lineTo (x, y);
                if (i == 0) outline.startNewSubPath (x, y); else outline.lineTo (x, y);
            }
            fill.lineTo (hzToX (freqs[points - 1]), bottom()); fill.closeSubPath();
        };
        juce::Path bf, bl, af, al;
        area (before, bf, bl); area (after, af, al);
        g.setColour (juce::Colours::white.withAlpha (0.045f)); g.fillPath (bf);
        g.setColour (juce::Colours::white.withAlpha (0.16f)); g.strokePath (bl, juce::PathStrokeType (1));
        g.setGradientFill (juce::ColourGradient (col::acc.withAlpha (0.53f), 0, top(), col::acc.withAlpha (0.03f), 0, bottom(), false));
        g.fillPath (af);
        g.setColour (col::acc); g.strokePath (al, juce::PathStrokeType (1.5f));

        const bool bypassed = ed.processor.state.getRawParameterValue (ids::bypass)->load() > 0.5f;
        if (bypassed) return;
        if (matchShown()) { paintMatch (g); return; }
        const int s = eqSlot();
        if (s < 0)
        {
            g.setColour (col::mut); g.setFont (font (11));
            g.drawText (tr ("Add an EQ to the chain to edit the curve here", "Ajoute EQ à la chaîne pour régler la courbe ici", "Añade un EQ a la cadena para ajustar la curva aquí"), plotArea().withHeight (20).translated (0, 8).toNearestInt(), juce::Justification::centred);
            return;
        }
        const auto eq = ed.processor.slot (s).eq;
        const double rate = std::max (8000.0, ed.processor.currentRate());
        juce::Path c;
        for (float x = x0; x <= x1; x += 2)
        {
            const float f = xToHz (x);
            double db = ed.processor.slot (s).knobs[0];
            for (int b = 0; b < swelleq::maxBands; ++b)
                if (eq.used[(size_t) b] && eq.bands[(size_t) b].on) db += swelleq::bandResponseDb (eq.bands[(size_t) b], f, rate);
            const float y = gainToY ((float) juce::jlimit (-(double) eqRange, (double) eqRange, db));
            if (x == x0) c.startNewSubPath (x, y); else c.lineTo (x, y);
        }
        g.setColour (juce::Colours::white.withAlpha (0.87f)); g.strokePath (c, juce::PathStrokeType (2));
        int number = 0;
        for (int b = 0; b < swelleq::maxBands; ++b)
        {
            if (! eq.used[(size_t) b]) continue;
            ++number;
            const auto& band = eq.bands[(size_t) b];
            const auto p = nodePos (band);
            const bool act = ed.selected == s && ed.eqBand == b;
            const float r = (hover == b || dragBand == b || act) ? 8.0f : 6.5f;
            g.setColour (act ? col::acc : col::bg); g.fillEllipse (p.x - r, p.y - r, 2 * r, 2 * r);
            g.setColour (band.on ? juce::Colours::white : col::dim); g.drawEllipse (p.x - r, p.y - r, 2 * r, 2 * r, 2);
            g.setColour (act ? juce::Colour (0xff111111) : band.on ? juce::Colours::white : col::dim); g.setFont (font (9, true));
            g.drawText (juce::String (number), juce::Rectangle<float> (p.x - r, p.y - r, 2 * r, 2 * r), juce::Justification::centred);
        }
        if (resState == 1) { g.setColour (col::txt); g.setFont (font (11)); g.drawText (tr ("Listening to the voice…", "Écoute de la voix…", "Escuchando la voz…"), plotArea().withHeight (20).translated (0, 8).toNearestInt(), juce::Justification::centred); }
        if (resState == 2)
            for (size_t i = 0; i < resonances.size(); ++i)
            {
                const auto p = resPos (resonances[i]);
                g.setColour (col::acc); g.fillEllipse (p.x - 5, p.y - 5, 10, 10);
                g.setColour (col::bg); g.drawEllipse (p.x - 5, p.y - 5, 10, 10, 2);
            }
        // Tooltip of the band under the mouse.
        const int t = dragBand >= 0 ? dragBand : hover;
        if (t >= 0 && eq.used[(size_t) t])
        {
            const auto& b = eq.bands[(size_t) t];
            static const char* names[] { "Cloche", "Plateau grave", "Plateau aigu", "Coupe-bas", "Coupe-haut", "Coupe-bande" };
            juce::String text = tx (names[(int) b.type]) + fromUtf8 (" · ") + formatValue (b.freq, "Hz");
            if (swelleq::hasGain (b.type)) text << fromUtf8 (" · ") << formatValue (b.gain, "dB");
            text << fromUtf8 (" · Q ") << formatValue (b.q, "q");
            tooltip (g, nodePos (b), text);
        }
        else if (hoverRes >= 0 && hoverRes < (int) resonances.size())
            tooltip (g, resPos (resonances[(size_t) hoverRes]), tr ("Resonance ", "Résonance ", "Resonancia ") + formatValue (resonances[(size_t) hoverRes].hz, "Hz")
                                                                + tr (" · click to reduce it", " · clic pour l'atténuer", " · clic para atenuarla"));
    }

    void tooltip (juce::Graphics& g, juce::Point<float> at, const juce::String& text)
    {
        auto f = font (11);
        const float w = juce::GlyphArrangement::getStringWidth (f, text) + 14;
        auto r = juce::Rectangle<float> (at.x + 12, at.y - 32, w, 20);
        if (r.getRight() > (float) getWidth() - 4) r.setX (at.x - 12 - w);
        g.setColour (juce::Colours::black.withAlpha (0.8f)); g.fillRoundedRectangle (r, 4);
        g.setColour (col::txt); g.setFont (f); g.drawText (text, r, juce::Justification::centred);
    }

    void paintMatch (juce::Graphics& g)
    {
        const auto st = ed.processor.slot (ed.selected);
        const auto& prof = vm::profiles()[(size_t) juce::jlimit (0, 3, st.preset)];
        const int voiceType = juce::roundToInt (ed.processor.state.getRawParameterValue (ids::voiceType)->load());
        const auto& vt = vm::voiceTypes()[(size_t) juce::jlimit (0, 2, voiceType)];
        const float k = st.knobs[0] / 50.0f;
        const int focus = ed.hoveredKnob;
        auto alpha = [focus] (int j) { return focus < 0 || focus == j ? 1.0f : 0.25f; };
        const double rate = std::max (8000.0, ed.processor.currentRate());

        // Three compression bands and their live reduction.
        const float splits[] { 20, vm::crossoverLow, vm::crossoverHigh, 20000 };
        const juce::String labels[] { tx ("Corps"), tx ("Présence"), tx ("Air") };
        for (int b = 0; b < 3; ++b)
        {
            const float xa = hzToX (splits[b]), xb = hzToX (splits[b + 1]), cx = (xa + xb) / 2;
            g.setOpacity (alpha (0));
            if (b == 1) { g.setColour (juce::Colours::white.withAlpha (0.02f * alpha (0))); g.fillRect (xa, top() - 8, xb - xa, bottom() - top() + 8); }
            if (b < 2)
            {
                const float dash[] { 2, 4 };
                g.setColour (juce::Colours::white.withAlpha (0.1f * alpha (0)));
                g.drawDashedLine ({ xb, top() - 8, xb, bottom() }, dash, 2, 1);
            }
            g.setColour (juce::Colour (0xffcfd2d8).withAlpha (alpha (0))); g.setFont (font (10));
            g.drawText (labels[b] + fromUtf8 (" · ") + formatValue (-matchGr[(size_t) b], "dB"), juce::Rectangle<float> (cx - 60, top() - 12, 120, 12), juce::Justification::centred);
            g.setColour (juce::Colours::white.withAlpha (0.08f * alpha (0))); g.fillRect (cx - 35, top() + 4, 70.0f, 3.0f);
            g.setColour (col::txt.withAlpha (alpha (0))); g.fillRect (cx - 35, top() + 4, 70.0f * std::min (1.0f, matchGr[(size_t) b] / 8.0f), 3.0f);
        }
        // Tonal EQ of Match.
        auto bandDb = [&] (swelleq::BandType t, float hz, float gain, float q, float f)
        {
            swelleq::BandSettings bs; bs.on = true; bs.type = t; bs.freq = hz; bs.gain = gain; bs.q = q; bs.slope = 0;
            return swelleq::bandResponseDb (bs, f, rate);
        };
        auto octQ = [] (float n) { return std::sqrt (std::pow (2.0f, n)) / (std::pow (2.0f, n) - 1); };
        juce::Path c;
        for (float x = left(); x <= right(); x += 2)
        {
            const float f = xToHz (x);
            double db = bandDb (swelleq::BandType::lowCut, vt.highPass, 0, (float) swelleq::butterworthQ, f);
            for (int b = 0; b < 3; ++b) db += bandDb (swelleq::BandType::bell, vm::bandFrequency[(size_t) b] * vt.shift, prof.eq[(size_t) b] * k, octQ (vm::bandOctaves[(size_t) b]), f);
            db += bandDb (swelleq::BandType::highShelf, vm::bandFrequency[3] * vt.shift, prof.eq[3] * k, 0.71f, f);
            const float y = gainToY ((float) juce::jlimit (-(double) eqRange, (double) eqRange, db));
            if (x == left()) c.startNewSubPath (x, y); else c.lineTo (x, y);
        }
        g.setColour (juce::Colours::white.withAlpha (0.87f * alpha (0))); g.strokePath (c, juce::PathStrokeType (2));

        // Anti-résonance: cuts on the resonances found by the analysis.
        if (ed.processor.isAnalysed())
        {
            const auto r = ed.processor.analysisResult();
            for (int m = 0; m < r.markerCount; ++m)
            {
                const float dep = std::abs (r.markerDepth[(size_t) m]) * st.knobs[1] / 100.0f * 2.0f;
                const float x = hzToX (r.markerHz[(size_t) m]), y = gainToY (-std::min (6.0f, dep));
                g.setColour (col::acc.withAlpha (alpha (1)));
                g.drawLine (x, gainToY (0), x, y, 2);
                juce::Path tri; tri.addTriangle (x - 5, y - 6, x + 5, y - 6, x, y); g.fillPath (tri);
                g.setFont (font (10)); g.drawText (formatValue (r.markerHz[(size_t) m], "Hz"), juce::Rectangle<float> (x - 40, y + 4, 80, 12), juce::Justification::centred);
            }
        }
        else if (focus == 1)
        {
            g.setColour (col::txt); g.setFont (font (11));
            g.drawText (tr ("Anti-resonance works on the resonances found by “Fit to my voice”: run the analysis first",
                            "Anti-résonance agit sur les résonances trouvées par « Adapter à ma voix » : lance l'analyse d'abord",
                            "Antirresonancia actúa sobre las resonancias halladas por «Adaptar a mi voz»: lanza el análisis primero"),
                        juce::Rectangle<float> (left(), gainToY (-9) - 8, right() - left(), 16), juce::Justification::centred);
        }
        // De-esser on the air band.
        if (focus == 2)
        {
            const float xa = hzToX (5500), xb = hzToX (9500), dep = 10.0f * st.knobs[2] / 100.0f;
            g.setColour (col::acc.withAlpha (0.15f)); g.fillRect (xa, gainToY (0), xb - xa, gainToY (-dep) - gainToY (0));
            g.setColour (col::acc); g.setFont (font (10));
            g.drawText ("De-esser max " + formatValue (-dep, "dB"), juce::Rectangle<float> (xa - 30, gainToY (-dep) + 4, xb - xa + 60, 12), juce::Justification::centred);
        }
    }

    void paintLegend (juce::Graphics& g)
    {
        juce::StringArray names;
        juce::Array<juce::Colour> colours;
        if (spectrum)
        {
            names = { tr ("Before", "Avant", "Antes"), tr ("After", "Après", "Después"),
                      matchShown() ? tr ("Match curve", "Courbe Match", "Curva Match") : tr ("EQ curve", "Courbe EQ", "Curva EQ") };
            colours = { juce::Colour (0xff5b6170), col::acc, juce::Colours::white };
        }
        else { names = { tx ("Entrée"), tx ("Sortie"), tx ("Réduction") }; colours = { juce::Colour (0xff5b6170), col::acc, col::txt }; }
        float x = (float) getWidth() - 20;
        g.setFont (font (11));
        for (int i = names.size(); --i >= 0;)
        {
            const float w = juce::GlyphArrangement::getStringWidth (font (11), names[i]);
            x -= w;
            g.setColour (col::mut); g.drawText (names[i], juce::Rectangle<float> (x, 24, w + 2, 14), juce::Justification::centredLeft);
            x -= 20;
            g.setColour (colours[i]); g.fillRoundedRectangle (x, 30, 14, 3, 1.5f);
            x -= 14;
        }
    }

    juce::Rectangle<float> cardArea() const
    {
        const int rows = std::max (1, ed.processor.lastAdaptChanges().size());
        return { (float) getWidth() - 350, 52, 330, std::min (284.0f, 116.0f + 24.0f * (float) rows) };
    }
    void updateCard()
    {
        const auto r = cardArea().toNearestInt();
        keep.setBounds (r.getRight() - 16 - 145, r.getBottom() - 46, 145, 32);
        cancel.setBounds (r.getX() + 16, r.getBottom() - 46, 145, 32);
        keep.setVisible (card); cancel.setVisible (card);
        repaint();
    }
    void paintCard (juce::Graphics& g)
    {
        auto r = cardArea();
        g.setColour (juce::Colour (0xf21a1d24)); g.fillRoundedRectangle (r, 10);
        g.setColour (col::line2); g.drawRoundedRectangle (r, 10, 1);
        g.setColour (col::txt); g.setFont (font (14, true));
        g.drawText (tr ("Chain fitted to your voice", "Chaîne adaptée à ta voix", "Cadena adaptada a tu voz"), r.reduced (16, 0).withY (r.getY() + 14).withHeight (18).toNearestInt(), juce::Justification::centredLeft);
        g.setColour (col::mut); g.setFont (font (12));
        g.drawText (tr ("Voice: ", "Voix ", "Voz ") + ed.processor.lastAdaptSummary().toLowerCase(), r.reduced (16, 0).withY (r.getY() + 36).withHeight (16).toNearestInt(), juce::Justification::centredLeft, true);
        const auto& ch = ed.processor.lastAdaptChanges();
        float y = r.getY() + 62;
        if (ch.size() == 0) { g.drawText (tr ("No module to adapt in this chain", "Aucun module à adapter dans cette chaîne", "Ningún módulo que adaptar en esta cadena"), (int) r.getX() + 16, (int) y, (int) r.getWidth() - 32, 20, juce::Justification::centredLeft); }
        for (int i = 0; i < ch.size(); ++i, y += 24)
        {
            g.setColour (col::line); g.drawHorizontalLine ((int) y, r.getX() + 16, r.getRight() - 16);
            g.setColour (col::mut); g.setFont (font (12));
            g.drawText (ch.getAllKeys()[i], (int) r.getX() + 16, (int) y + 2, 170, 20, juce::Justification::centredLeft, true);
            g.setColour (col::txt); g.setFont (font (12, true));
            g.drawText (ch.getAllValues()[i], (int) r.getX() + 150, (int) y + 2, (int) r.getWidth() - 166, 20, juce::Justification::centredRight, true);
        }
    }

    ChainEditor& ed;
    Segmented view, voice;
    FlatButton adapt { tr ("Fit to my voice", "Adapter à ma voix", "Adaptar a mi voz") }, keep { tr ("Keep", "Garder", "Conservar"), 1 },
               cancel { tr ("Undo", "Annuler", "Deshacer") };
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::array<float, columns> inHist {}, outHist {}, grHist {};
    std::array<float, points> before {}, after {}, longAvg {}, freqs {};
    std::array<float, 3> matchGr {};
    std::vector<float> preRing, postRing, fftData, statsOut;
    std::array<float, 4> k1 {}, k2 {};
    int ringPos = 0, hover = -1, hoverRes = -1, dragBand = -1, lastAdapt = 0;
    bool card = false;
    struct Commit : juce::Timer { std::function<void()> f; void timerCallback() override { stopTimer(); f(); } void startTimer() { juce::Timer::startTimer (400); } } wheelCommit;
public:
    void init() { wheelCommit.f = [this] { ed.edited(); }; lastAdapt = ed.processor.adaptCount(); }
};

//==============================================================================
/** The settings of the chosen module: header (icon, name, preset, Solo, Avant / Après, Retirer), knobs or the EQ panel. */
class ModulePanel final : public juce::Component
{
public:
    explicit ModulePanel (ChainEditor& e) : ed (e), cmp (tr ({ { "Before", "Avant", "Antes" }, { "After", "Après", "Después" } }))
    {
        for (auto* b : { &prev, &next }) { addAndMakeVisible (*b); b->style = 4; }
        prev.onClick = [this] { stepPreset (-1); };
        next.onClick = [this] { stepPreset (1); };
        addAndMakeVisible (presetName);
        presetName.onClick = [this] { presetMenu(); };
        addAndMakeVisible (solo);
        solo.onClick = [this] { ed.processor.setSolo (ed.processor.soloSlot() == ed.selected ? -1 : ed.selected); ed.edited(); };
        addAndMakeVisible (cmp);
        cmp.onChange = [this] (int i)
        {
            if (ed.isSend()) ed.processor.setSendOn (ed.sendIndex(), i == 1); else ed.processor.setSlotOn (ed.selected, i == 1);
            ed.edited();
        };
        addAndMakeVisible (remove);
        remove.onClick = [this] { ed.processor.removeSlot (ed.selected); ed.edited(); };
        // EQ panel controls.
        for (int i = 0; i < swelleq::maxBands; ++i)
        {
            auto* c = chips.add (new FlatButton (juce::String (i + 1)));
            addChildComponent (c);
            c->onClick = [this, i] { ed.eqBand = i; rebuild(); };
        }
        addChildComponent (type); addChildComponent (slope);
        static const char* typeNames[] { "Cloche", "Plateau grave", "Plateau aigu", "Coupe-bas", "Coupe-haut", "Coupe-bande" };
        for (int i = 0; i < swelleq::numBandTypes; ++i) type.addItem (tx (typeNames[i]), i + 1);
        for (int i = 0; i < 4; ++i) slope.addItem (juce::String (12 * (i + 1)) + " dB/oct", i + 1);
        type.onChange = [this] { editBand ([this] (swelleq::BandSettings& b) { b.type = (swelleq::BandType) (type.getSelectedId() - 1); if (swelleq::isCut (b.type)) { b.gain = 0; b.q = (float) swelleq::butterworthQ; } if (b.type == swelleq::BandType::notch) b.q = std::max (b.q, 4.0f); }); };
        slope.onChange = [this] { editBand ([this] (swelleq::BandSettings& b) { b.slope = slope.getSelectedId() - 1; }); };
        addChildComponent (bandOn); addChildComponent (bandDelete);
        bandOn.onClick = [this] { editBand ([] (swelleq::BandSettings& b) { b.on = ! b.on; }); };
        bandDelete.onClick = [this] { ed.processor.removeEqBand (ed.selected, ed.eqBand); ed.eqBand = std::max (0, ed.eqBand - 1); ed.edited(); };
        addChildComponent (resSearch); addChildComponent (resFix);
        addChildComponent (startPreset); addChildComponent (startModule);
        startPreset.onClick = [this] { ed.openPresets(); };
        startModule.onClick = [this] { ed.openModuleMenu (ed.firstEmpty(), ed.getLocalArea (&startModule, startModule.getLocalBounds())); };
        resSearch.onClick = [this] { if (ed.scopeView != nullptr) { findResonances(); } };
        resFix.onClick = [this] { fixAllResonances(); };
    }

    void stepPreset (int d)
    {
        if (ed.isSend())
        {
            const int n = (int) chain::sendInfo ((chain::Send) ed.sendIndex()).presets.size();
            ed.processor.setSendPreset (ed.sendIndex(), (ed.processor.send (ed.sendIndex()).preset + d + n) % n);
        }
        else
        {
            const auto st = ed.processor.slot (ed.selected);
            const int n = (int) chain::info (st.type).presets.size();
            if (n == 0) return;
            ed.processor.setModulePreset (ed.selected, (st.preset + d + n) % n);
            ed.eqBand = 0;
        }
        ed.edited();
    }
    void presetMenu()
    {
        juce::PopupMenu m;
        const auto names = ed.isSend() ? chain::sendInfo ((chain::Send) ed.sendIndex()).presets : chain::info (ed.processor.slot (ed.selected).type).presets;
        const int current = ed.isSend() ? ed.processor.send (ed.sendIndex()).preset : ed.processor.slot (ed.selected).preset;
        for (size_t i = 0; i < names.size(); ++i) m.addItem ((int) i + 1, tx (names[i].c_str()), true, (int) i == current);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetName), [this] (int r)
        {
            if (r <= 0) return;
            if (ed.isSend()) ed.processor.setSendPreset (ed.sendIndex(), r - 1); else { ed.processor.setModulePreset (ed.selected, r - 1); ed.eqBand = 0; }
            ed.edited();
        });
    }

    /** Rebuilds the knobs for the chosen module (or send). */
    void rebuild()
    {
        knobs.clear(); toggles.clear();
        const bool send = ed.isSend();
        const auto st = send ? chain::SlotState {} : ed.processor.slot (ed.selected);
        empty = ! send && st.type == chain::Type::empty;
        isEq = ! send && st.type == chain::Type::eq;
        for (auto* c : getChildren()) c->setVisible (false);
        if (empty) { startPreset.setVisible (true); startModule.setVisible (true); resized(); repaint(); return; }
        for (auto* c : { (juce::Component*) &prev, (juce::Component*) &next, (juce::Component*) &presetName, (juce::Component*) &cmp }) c->setVisible (true);
        solo.setVisible (! send); remove.setVisible (! send);
        cmp.options = send ? juce::StringArray { "Off", "On" } : tr ({ { "Before", "Avant", "Antes" }, { "After", "Après", "Después" } });
        cmp.repaint();

        if (isEq) { buildEq (st); resized(); refresh(); repaint(); return; }

        const auto& specs = send ? chain::sendInfo ((chain::Send) ed.sendIndex()).knobs : chain::info (st.type).knobs;
        const auto moduleName = fromUtf8 (send ? chain::sendInfo ((chain::Send) ed.sendIndex()).name : chain::info (st.type).name);
        for (size_t k = 0; k < specs.size(); ++k)
        {
            const auto& sp = specs[k];
            if (sp.hidden) continue;
            if (sp.toggle)
            {
                auto* t = toggles.add (new Toggle (fromUtf8 (sp.label)));
                t->onChange = [this, k, send] (bool on)
                {
                    if (send) ed.processor.setSendKnob (ed.sendIndex(), (int) k, on ? 1.0f : 0.0f); else ed.processor.setKnob (ed.selected, (int) k, on ? 1.0f : 0.0f);
                    ed.edited();
                };
                t->setComponentID (juce::String ((int) k));
                t->setTooltip (helpFor (moduleName, t->label));
                addAndMakeVisible (t);
                continue;
            }
            auto* kn = knobs.add (new Knob (fromUtf8 (sp.label), sp.min, sp.max, sp.def, fromUtf8 (sp.unit)));
            kn->setComponentID (juce::String ((int) k));
            kn->setTooltip (helpFor (moduleName, kn->label));
            kn->onChange = [this, k, send] (float v) { if (send) ed.processor.setSendKnob (ed.sendIndex(), (int) k, v); else ed.processor.setKnob (ed.selected, (int) k, v); };
            kn->onCommit = [this] { ed.edited(); };
            if (! send && st.type == chain::Type::match) kn->onHover = [this, k] (bool in) { ed.highlight (in ? (int) k : -1); };
            addAndMakeVisible (kn);
        }
        resized(); refresh(); repaint();
    }

    void buildEq (const chain::SlotState& st)
    {
        const auto& e = st.eq;
        const int used = e.count();
        if (ed.eqBand >= used) ed.eqBand = used - 1;
        if (ed.eqBand < 0 && used > 0) ed.eqBand = 0;
        for (int i = 0; i < swelleq::maxBands; ++i) chips[i]->setVisible (i < used);
        const bool has = used > 0 && ed.eqBand >= 0;
        for (auto* c : { (juce::Component*) &type, (juce::Component*) &slope, (juce::Component*) &bandOn, (juce::Component*) &bandDelete }) c->setVisible (has);
        resSearch.setVisible (true);
        if (has)
        {
            const auto& b = e.bands[(size_t) ed.eqBand];
            auto* f = knobs.add (new Knob (fromUtf8 ("Fréquence"), 20, 20000, 1000, "Hz", true));
            f->onChange = [this] (float v) { editBandQuiet ([v] (swelleq::BandSettings& x) { x.freq = v; }); };
            auto* gk = knobs.add (new Knob ("Gain", -18, 18, 0, "dB"));
            gk->onChange = [this] (float v) { editBandQuiet ([v] (swelleq::BandSettings& x) { x.gain = v; }); };
            gk->disabled = ! swelleq::hasGain (b.type);
            auto* qk = knobs.add (new Knob ("Q", 0.1f, 18, 0.71f, "q", true));
            qk->onChange = [this] (float v) { editBandQuiet ([v] (swelleq::BandSettings& x) { x.q = v; }); };
            for (auto* k : { f, gk, qk }) { k->onCommit = [this] { ed.edited(); }; k->dial = 74; k->setTooltip (helpFor ("EQ", k->label)); addAndMakeVisible (k); }
        }
        auto* out = knobs.add (new Knob ("Sortie", -12, 12, 0, "dB"));
        out->setComponentID ("0");
        out->dial = 74;
        out->setTooltip (helpFor ("EQ", "Sortie"));
        out->onChange = [this] (float v) { ed.processor.setKnob (ed.selected, 0, v); };
        out->onCommit = [this] { ed.edited(); };
        addAndMakeVisible (out);
    }

    template <typename F> void editBand (F change)
    {
        auto e = ed.processor.slot (ed.selected).eq;
        if (ed.eqBand < 0 || ! e.used[(size_t) ed.eqBand]) return;
        auto b = e.bands[(size_t) ed.eqBand];
        change (b);
        ed.processor.setEqBand (ed.selected, ed.eqBand, b, true);
        ed.edited();
    }
    template <typename F> void editBandQuiet (F change)
    {
        auto e = ed.processor.slot (ed.selected).eq;
        if (ed.eqBand < 0 || ! e.used[(size_t) ed.eqBand]) return;
        auto b = e.bands[(size_t) ed.eqBand];
        change (b);
        ed.processor.setEqBand (ed.selected, ed.eqBand, b, true);
    }

    void findResonances();
    void fixAllResonances();

    /** Reads the values from the processor (automation, undo, curve edits). */
    void refresh()
    {
        if (empty) return;
        const bool send = ed.isSend();
        if (send)
        {
            const auto st = ed.processor.send (ed.sendIndex());
            for (auto* k : knobs) k->setValueQuiet (st.knobs[(size_t) k->getComponentID().getIntValue()]);
            for (auto* t : toggles) { const bool on = st.knobs[(size_t) t->getComponentID().getIntValue()] > 0.5f; if (on != t->on) { t->on = on; t->repaint(); } }
            cmp.setIndexQuiet (st.on ? 1 : 0);
            presetText = tx (chain::sendInfo ((chain::Send) ed.sendIndex()).presets[(size_t) juce::jlimit (0, 5, st.preset)].c_str());
        }
        else
        {
            const auto st = ed.processor.slot (ed.selected);
            const auto& inf = chain::info (st.type);
            if (isEq)
            {
                const auto& e = st.eq;
                const int used = e.count();
                for (int i = 0; i < swelleq::maxBands; ++i)
                {
                    auto* c = chips[i];
                    c->style = i == ed.eqBand ? 1 : 0;
                    c->setVisible (i < used);
                    c->setAlpha (i < used && ! e.bands[(size_t) i].on ? 0.5f : 1.0f);
                    c->setButtonText (juce::String (i + 1));
                    c->repaint();
                }
                if (ed.eqBand >= 0 && ed.eqBand < used)
                {
                    const auto& b = e.bands[(size_t) ed.eqBand];
                    type.setSelectedId ((int) b.type + 1, juce::dontSendNotification);
                    slope.setSelectedId (b.slope + 1, juce::dontSendNotification);
                    slope.setEnabled (swelleq::isCut (b.type));
                    bandOn.setButtonText (b.on ? tr ("Band on", "Bande active", "Banda activa") : tr ("Band off", "Bande coupée", "Banda apagada"));
                    if (knobs.size() >= 4) { knobs[0]->setValueQuiet (b.freq); knobs[1]->setValueQuiet (b.gain); knobs[2]->setValueQuiet (b.q); }
                }
                knobs.getLast()->setValueQuiet (st.knobs[0]);
                if (auto* sc = ed.scopeView) juce::ignoreUnused (sc);
            }
            else
            {
                for (auto* k : knobs) k->setValueQuiet (st.knobs[(size_t) k->getComponentID().getIntValue()]);
                for (auto* t : toggles) { const bool on = st.knobs[(size_t) t->getComponentID().getIntValue()] > 0.5f; if (on != t->on) { t->on = on; t->repaint(); } }
            }
            cmp.setIndexQuiet (st.on ? 1 : 0);
            solo.lit = ed.processor.soloSlot() == ed.selected; solo.repaint();
            presetText = inf.presets.empty() ? juce::String() : tx (inf.presets[(size_t) juce::jlimit (0, (int) inf.presets.size() - 1, st.preset)].c_str());
        }
        presetName.setButtonText (presetText);
        updateResonanceButtons();
        repaint (0, 0, getWidth(), 60);
    }
    void updateResonanceButtons();

    void resized() override
    {
        const int right = getWidth() - 24;
        remove.setBounds (right - 70, 16, 70, 32);
        cmp.setBounds (remove.getX() - 128, 16, 120, 32);
        solo.setBounds (cmp.getX() - 64, 16, 56, 32);
        const int pr = ed.isSend() ? right : solo.getX() - 8;
        next.setBounds (pr - 28, 16, 28, 32);
        presetName.setBounds (next.getX() - 168, 16, 168, 32);
        prev.setBounds (presetName.getX() - 28, 16, 28, 32);
        if (ed.isSend()) { cmp.setBounds (right - 120, 16, 120, 32); next.setBounds (cmp.getX() - 36, 16, 28, 32); presetName.setBounds (next.getX() - 168, 16, 168, 32); prev.setBounds (presetName.getX() - 28, 16, 28, 32); }

        startPreset.setBounds (getWidth() / 2 - 206, getHeight() / 2 + 6, 200, 42);
        startModule.setBounds (getWidth() / 2 + 6, getHeight() / 2 + 6, 200, 42);
        auto area = getLocalBounds().withTrimmedTop (60).reduced (24, 10);
        if (isEq)
        {
            int x = area.getX() + 8;
            const int y = area.getCentreY() - 52;
            for (int i = 0; i < swelleq::maxBands; ++i) chips[i]->setBounds (x + i * 31, y, 26, 26);
            type.setBounds (x, y + 36, 124, 30); slope.setBounds (x + 130, y + 36, 118, 30);
            bandOn.setBounds (x, y + 74, 124, 30); bandDelete.setBounds (x + 130, y + 74, 118, 30);
            emptyArea = juce::Rectangle<int> (x, area.getCentreY() - 64, 554, 128);
            x += knobs.size() == 1 ? 574 : 274;   // no band: the empty state takes the place of the band controls
            const int kw = 92, ky = area.getCentreY() - 56;
            for (int i = 0; i < knobs.size(); ++i)
            {
                if (i == knobs.size() - 1) x += 26;   // separator before Sortie
                knobs[i]->setBounds (x, ky, kw, 112); x += kw + 8;
            }
            sepX = knobs.size() > 0 ? knobs.getLast()->getX() - 17 : -1;
            resSearch.setBounds (x + 14, y + 2, 176, 30);
            resFix.setBounds (x + 14, y + 84, 176, 30);
            resHint = juce::Rectangle<int> (x + 14, y + 36, 176, 44);
            return;
        }
        const int count = knobs.size() + toggles.size();
        const int kw = 100, gap = 30, total = count * kw + (count - 1) * gap;
        int x = area.getCentreX() - total / 2;
        std::vector<juce::Component*> order;
        for (auto* c : getChildren()) if (dynamic_cast<Knob*> (c) || dynamic_cast<Toggle*> (c)) order.push_back (c);
        std::sort (order.begin(), order.end(), [] (juce::Component* a, juce::Component* b) { return a->getComponentID().getIntValue() < b->getComponentID().getIntValue(); });
        for (auto* c : order) { c->setBounds (x, area.getCentreY() - 62, kw, 124); x += kw + gap; }
    }

    void paint (juce::Graphics& g) override
    {
        if (empty)
        {
            g.setColour (col::txt); g.setFont (font (17, true));
            g.drawText (tr ("Your chain is empty", "Ta chaîne est vide", "Tu cadena está vacía"), 0, getHeight() / 2 - 56, getWidth(), 22, juce::Justification::centred);
            g.setColour (col::mut); g.setFont (font (13));
            g.drawText (tr ("Start from a preset made for your voice, or build your chain module by module.",
                            "Pars d'un preset pensé pour ta voix, ou construis ta chaîne module par module.",
                            "Parte de un preset pensado para tu voz o construye tu cadena módulo a módulo."), 0, getHeight() / 2 - 28, getWidth(), 18, juce::Justification::centred);
            return;
        }
        auto box = juce::Rectangle<float> (24, 16, 32, 32);
        g.setColour (juce::Colours::white.withAlpha (0.03f)); g.fillRoundedRectangle (box, 8);
        g.setColour (col::line2); g.drawRoundedRectangle (box, 8, 1);
        drawIcon (g, iconFor (ed, ed.selected), box.reduced (7), juce::Colour (0xffcfd2d8));
        juce::String name, role;
        if (ed.isSend()) { const auto& s = chain::sendInfo ((chain::Send) ed.sendIndex()); name = tx (s.name); role = tx (s.role); }
        else { const auto& i = chain::info (ed.processor.slot (ed.selected).type); name = tx (i.name); role = tx (i.role); }
        g.setColour (col::txt); g.setFont (font (17, true));
        const float nw = juce::GlyphArrangement::getStringWidth (font (17, true), name);
        g.drawText (name, 68, 16, (int) nw + 4, 32, juce::Justification::centredLeft);
        g.setColour (col::mut); g.setFont (font (12));
        g.drawText (role, 68 + (int) nw + 12, 16, std::max (0, prev.getX() - 80 - (int) nw), 32, juce::Justification::centredLeft, true);
        if (isEq)
        {
            if (sepX > 0) { g.setColour (col::line); g.drawVerticalLine (sepX, 80, (float) getHeight() - 24); }
            if (ed.processor.slot (ed.selected).eq.count() == 0)
            {
                auto box = emptyArea.toFloat();
                juce::Path p; p.addRoundedRectangle (box, 10);
                juce::Path dashed; const float d[] { 4, 4 };
                juce::PathStrokeType (1).createDashedStroke (dashed, p, d, 2);
                g.setColour (col::line2); g.fillPath (dashed);
                drawIcon (g, (int) chain::Type::eq, juce::Rectangle<float> (box.getCentreX() - 11, box.getY() + 26, 22, 22), col::dim);
                g.setColour (col::txt); g.setFont (font (13, true));
                g.drawText (tr ("No bands", "Aucune bande", "Ninguna banda"), box.withY (box.getY() + 58).withHeight (18), juce::Justification::centred);
                g.setColour (col::mut); g.setFont (font (12));
                g.drawText (tr ("Double-click the curve to add one", "Double-clic sur la courbe pour en ajouter une", "Doble clic en la curva para añadir una"), box.withY (box.getY() + 80).withHeight (16), juce::Justification::centred);
            }
            g.setColour (col::mut); g.setFont (font (11));
            g.drawFittedText (resHintText, resHint, juce::Justification::topLeft, 3);
        }
    }

    ChainEditor& ed;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Toggle> toggles;
    juce::OwnedArray<FlatButton> chips;
    FlatButton prev { fromUtf8 ("‹") }, next { fromUtf8 ("›") }, presetName { "" }, solo { "Solo", 2 }, remove { tr ("Remove", "Retirer", "Quitar") };
    FlatButton startPreset { tr ("Choose a preset", "Choisir un preset", "Elegir un preset"), 1 }, startModule { tr ("Add a module", "Ajouter un module", "Añadir un módulo") };
    FlatButton bandOn { tr ("Band on", "Bande active", "Banda activa") }, bandDelete { tr ("Delete", "Supprimer", "Eliminar") },
               resSearch { tr ("Find resonances", "Chercher les résonances", "Buscar resonancias") }, resFix { "", 1 };
    juce::ComboBox type, slope;
    Segmented cmp;
    juce::String presetText, resHintText;
    juce::Rectangle<int> resHint, emptyArea;
    int sepX = -1;
    bool empty = true, isEq = false;
};

//==============================================================================
/** Output: meters (input, reduction, output), readouts, Entrée / Mix / Gain, Volume auto. */
class OutputPanel final : public juce::Component
{
public:
    explicit OutputPanel (ChainEditor& e) : ed (e)
    {
        struct P { const char* label; juce::String id; float mn, mx, def; const char* unit; };
        const P params[] { { "Entrée", ids::input, -12, 12, 0, "dB" }, { "Mix", ids::mix, 0, 100, 100, "%" }, { "Gain", ids::output, -12, 12, 0, "dB" } };
        for (const auto& p : params)
        {
            auto* k = knobs.add (new Knob (fromUtf8 (p.label), p.mn, p.mx, p.def, p.unit));   // label: French key, shown translated
            k->dial = 56;
            k->setTooltip (helpFor ({}, k->label));
            const auto id = p.id;
            k->onStart = [this, id] { ed.processor.state.getParameter (id)->beginChangeGesture(); };
            k->onChange = [this, id] (float v) { auto* q = ed.processor.state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
            k->onCommit = [this, id] { ed.processor.state.getParameter (id)->endChangeGesture(); };
            ids_.add (id);
            addAndMakeVisible (k);
        }
        addAndMakeVisible (autoToggle);
        autoToggle.onClick = [this]
        {
            auto* p = ed.processor.state.getParameter (ids::autoGain);
            p->beginChangeGesture(); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); p->endChangeGesture();
        };
    }
    void meters (float in, float out, float gr)
    {
        auto fall = [] (float& m, float v) { m = v > m ? v : m * 0.86f + v * 0.14f; };
        fall (inM, in); fall (outM, out); fall (grM, gr);
        for (int i = 0; i < knobs.size(); ++i) knobs[i]->setValueQuiet (ed.processor.state.getRawParameterValue (ids_[i])->load());
        repaint();
    }
    void resized() override
    {
        for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (14 + i * 82, 150, 78, 96);
        autoToggle.setBounds (20, getHeight() - 40, 140, 26);
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::line); g.drawVerticalLine (0, 0, (float) getHeight());
        auto bar = [&] (float x, float level, bool fromTop)
        {
            auto r = juce::Rectangle<float> (x, 18, 7, 100);
            g.setColour (juce::Colour (0xff0b0d10)); g.fillRoundedRectangle (r, 2);
            const float h = juce::jlimit (0.0f, 1.0f, level) * r.getHeight();
            if (fromTop) { g.setColour (col::txt); g.fillRoundedRectangle (r.withHeight (h), 2); return; }
            juce::ColourGradient grad (col::red, 0, r.getY(), col::green, 0, r.getBottom(), false);
            grad.addColour (0.12, col::yellow); grad.addColour (0.3, col::green);
            g.setGradientFill (grad); g.fillRoundedRectangle (r.withTop (r.getBottom() - h), 2);
        };
        auto norm = [] (float lin) { return (juce::Decibels::gainToDecibels (lin, -60.0f) + 48.0f) / 48.0f; };
        bar (18, norm (inM), false); bar (28, norm (inM * 0.97f), false);
        bar (58, grM / 12.0f, true);
        bar (86, norm (outM), false); bar (96, norm (outM * 0.97f), false);
        g.setColour (col::mut); g.setFont (font (10));
        g.drawText (tx ("Entrée"), 2, 122, 48, 12, juce::Justification::centred);
        g.drawText (tr ("GR", "Réd.", "Red."), 42, 122, 40, 12, juce::Justification::centred);
        g.drawText (tx ("Sortie"), 76, 122, 48, 12, juce::Justification::centred);
        if (auto* s = ed.scopeView)
        {
            juce::ignoreUnused (s);
        }
        const juce::String labels[] { tr ("Peak", "Crête", "Pico"), tr ("LUFS short", "LUFS court", "LUFS corto"), tx ("Réduction"),
                                      tr ("Dynamics", "Dynamique", "Dinámica") };
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (col::mut); g.setFont (font (11));
            g.drawText (labels[i], 134, 52 + i * 18, 70, 14, juce::Justification::centredLeft);
            g.setColour (col::txt); g.setFont (font (11, true));
            g.drawText (readouts[i], 180, 52 + i * 18, getWidth() - 200, 14, juce::Justification::centredRight);
        }
        g.setColour (col::line); g.drawHorizontalLine (getHeight() - 52, 20, (float) getWidth() - 20);
        const bool on = ed.processor.state.getRawParameterValue (ids::autoGain)->load() > 0.5f;
        auto sw = juce::Rectangle<float> (20, (float) getHeight() - 36, 34, 18);
        g.setColour (on ? col::acc : col::line2); g.fillRoundedRectangle (sw, 9);
        g.setColour (juce::Colours::white); g.fillEllipse (on ? sw.getRight() - 15 : sw.getX() + 3, sw.getY() + 3, 12, 12);
        g.setColour (col::txt); g.setFont (font (12));
        g.drawText (tr ("Auto volume", "Volume auto", "Volumen auto"), 64, (int) sw.getY() - 2, 100, 22, juce::Justification::centredLeft);
        g.setFont (font (12, true));
        g.drawText (on ? formatValue (ed.processor.autoGainDb(), "dB") : juce::String ("Off"), getWidth() - 120, (int) sw.getY() - 2, 100, 22, juce::Justification::centredRight);
    }
    juce::String readouts[4] { "-", "-", "-", "-" };
    float inM = 0, outM = 0, grM = 0;
private:
    ChainEditor& ed;
    juce::OwnedArray<Knob> knobs;
    juce::StringArray ids_;
    struct Hit : juce::Button { Hit() : juce::Button ("auto") { setMouseCursor (juce::MouseCursor::PointingHandCursor); } void paintButton (juce::Graphics&, bool, bool) override {} } autoToggle;
};

//==============================================================================
/** Overlay base: covers the editor, closes when clicking outside its panel. */
class Overlay : public juce::Component
{
public:
    explicit Overlay (ChainEditor& e) : ed (e) {}
    juce::Rectangle<int> panelArea;
    void mouseDown (const juce::MouseEvent& e) override { if (! panelArea.contains (e.getPosition())) ed.closeOverlays(); }
    void paintPanel (juce::Graphics& g)
    {
        auto r = panelArea.toFloat();
        for (int i = 6; i > 0; --i) { g.setColour (juce::Colours::black.withAlpha (0.06f)); g.fillRoundedRectangle (r.expanded ((float) i * 2).translated (0, 8), 12); }
        g.setColour (juce::Colour (0xff1a1d24)); g.fillRoundedRectangle (r, 10);
        g.setColour (col::line2); g.drawRoundedRectangle (r, 10, 1);
    }
protected:
    ChainEditor& ed;
};

/** The chain presets: categories, search, list; new chain; save and open the user's chains. */
class PresetBrowser final : public Overlay
{
public:
    explicit PresetBrowser (ChainEditor& e) : Overlay (e)
    {
        addAndMakeVisible (search);
        search.setTextToShowWhenEmpty (tr ("Search presets", "Chercher un preset", "Buscar un preset"), col::dim);
        search.setFont (font (13));
        search.onTextChange = [this] { scroll = 0; repaint(); };
        addAndMakeVisible (newChain); addAndMakeVisible (save);
        newChain.onClick = [this] { ed.processor.newChain(); ed.edited(); ed.select (0); ed.closeOverlays(); };
        save.onClick = [this] { saveChain(); };
    }
    void resized() override
    {
        panelArea = juce::Rectangle<int> (0, 0, 620, 470).withCentre ({ getWidth() / 2, 50 + 235 });
        search.setBounds (panelArea.getX() + 170, panelArea.getY() + 10, panelArea.getWidth() - 180, 32);
        newChain.setBounds (panelArea.getX() + 10, panelArea.getBottom() - 42, 150, 30);
        save.setBounds (panelArea.getX() + 10, panelArea.getBottom() - 76, 150, 30);
    }
    /** The categories, as keys (French): shown with tx(). */
    juce::StringArray categories() const
    {
        juce::StringArray c { "Tous" };
        for (const auto& p : chain::chainPresets()) c.addIfNotAlreadyThere (fromUtf8 (p.style));
        c.add (fromUtf8 ("Mes chaînes"));
        return c;
    }
    struct Item { juce::String name, detail; int preset = -1, user = -1; };
    std::vector<Item> items() const
    {
        std::vector<Item> list;
        const auto q = search.getText().trim().toLowerCase();
        const bool mine = category == fromUtf8 ("Mes chaînes");
        if (! mine)
            for (size_t i = 0; i < chain::chainPresets().size(); ++i)
            {
                const auto& p = chain::chainPresets()[i];
                const auto style = fromUtf8 (p.style), name = fromUtf8 (p.name);
                if (category != "Tous" && category != style) continue;
                if (q.isNotEmpty() && ! (tx (name) + " " + tx (style) + " " + name + " " + style).toLowerCase().contains (q)) continue;
                juce::StringArray mods;
                for (const auto& s : p.steps) mods.add (fromUtf8 (chain::info (s.type).shortName));
                list.push_back ({ name, mods.joinIntoString (fromUtf8 (" · ")), (int) i, -1 });
            }
        if (mine || category == "Tous")
            for (int i = 0; i < ed.library.chainCount(); ++i)
            {
                const auto name = ed.library.chain (i).getProperty ("name").toString();
                if (q.isNotEmpty() && ! name.toLowerCase().contains (q)) continue;
                list.push_back ({ name, tr ("My chain", "Ma chaîne", "Mi cadena"), -1, i });
            }
        return list;
    }
    void paint (juce::Graphics& g) override
    {
        paintPanel (g);
        auto r = panelArea;
        g.setColour (col::line); g.drawVerticalLine (r.getX() + 160, (float) r.getY(), (float) r.getBottom());
        const auto cats = categories();
        for (int i = 0; i < cats.size(); ++i)
        {
            auto c = juce::Rectangle<int> (r.getX() + 8, r.getY() + 8 + i * 30, 144, 28);
            if (cats[i] == category) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (c.toFloat(), 6); }
            g.setColour (cats[i] == category ? col::txt : col::mut); g.setFont (font (12));
            g.drawText (tx (cats[i]), c.reduced (10, 0), juce::Justification::centredLeft);
        }
        const auto list = items();
        const int x = r.getX() + 166, w = r.getWidth() - 176;
        scroll = juce::jlimit (0, std::max (0, (int) list.size() - visibleRows()), scroll);
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (x, r.getY() + 48, w, r.getHeight() - 56);
        int y = r.getY() + 50 - scroll * 32;
        for (size_t i = 0; i < list.size(); ++i, y += 32)
        {
            if (y < r.getY() + 18 || y > r.getBottom()) continue;
            auto row = juce::Rectangle<int> (x, y, w, 30);
            const bool current = list[i].preset >= 0 && list[i].preset == ed.processor.currentChainIndex() && ed.processor.chainName() == list[i].name;
            if (row.contains (mouse)) { g.setColour (juce::Colours::white.withAlpha (0.04f)); g.fillRoundedRectangle (row.toFloat(), 6); }
            g.setColour (current ? col::acc : col::txt); g.setFont (font (13));
            g.drawText (list[i].preset >= 0 ? tx (list[i].name) : list[i].name, row.reduced (10, 0), juce::Justification::centredLeft);
            g.setColour (col::dim); g.setFont (font (11));
            g.drawText (list[i].detail, row.reduced (10, 0), juce::Justification::centredRight);
        }
        if (list.empty()) { g.setColour (col::mut); g.setFont (font (12)); g.drawText (tr ("No presets", "Aucun preset", "Ningún preset"), x + 10, r.getY() + 54, w, 20, juce::Justification::centredLeft); }
    }
    void mouseMove (const juce::MouseEvent& e) override { mouse = e.getPosition(); repaint (panelArea); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        wheel -= w.deltaY * 8.0f;
        const int steps = (int) wheel;
        if (steps != 0) { scroll += steps; wheel -= (float) steps; repaint (panelArea); }
    }
    int visibleRows() const { return (panelArea.getHeight() - 56) / 32; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        Overlay::mouseDown (e);
        if (! panelArea.contains (e.getPosition())) return;
        const auto p = e.getPosition();
        const auto cats = categories();
        for (int i = 0; i < cats.size(); ++i)
            if (juce::Rectangle<int> (panelArea.getX() + 8, panelArea.getY() + 8 + i * 30, 144, 28).contains (p)) { category = cats[i]; scroll = 0; repaint(); return; }
        const auto list = items();
        int y = panelArea.getY() + 50 - scroll * 32;
        for (size_t i = 0; i < list.size(); ++i, y += 32)
            if (y >= panelArea.getY() + 48 && juce::Rectangle<int> (panelArea.getX() + 166, y, panelArea.getWidth() - 176, 30).contains (p))
            {
                if (list[i].preset >= 0) ed.processor.loadChain (list[i].preset);
                else ed.processor.loadUserChain (ed.library.chain (list[i].user));
                ed.edited(); ed.select (0); ed.closeOverlays();
                return;
            }
    }
    void saveChain()
    {
        auto* w = new juce::AlertWindow (tr ("Save chain", "Enregistrer la chaîne", "Guardar la cadena"),
                                         tr ("Name of your chain:", "Nom de ta chaîne :", "Nombre de tu cadena:"), juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", ed.processor.isUserChain() ? ed.processor.chainName() : tx (ed.processor.chainName()));
        w->addButton (tr ("Save", "Enregistrer", "Guardar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (tr ("Cancel", "Annuler", "Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<PresetBrowser> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
        {
            if (safe == nullptr || r != 1) return;
            const auto name = w->getTextEditorContents ("name").trim();
            if (name.isEmpty()) return;
            safe->ed.library.saveChain (name, safe->ed.processor.captureChain());
            auto t = safe->ed.processor.captureChain(); t.setProperty ("name", name, nullptr);
            safe->ed.processor.loadUserChain (t);
            safe->category = fromUtf8 ("Mes chaînes");
            safe->ed.edited();
            safe->repaint();
        }), true);
    }
    juce::String category { "Tous" };
    int scroll = 0;
    float wheel = 0;
private:
    juce::TextEditor search;
    FlatButton newChain { tx ("Nouvelle chaîne") }, save { tr ("Save chain", "Enregistrer la chaîne", "Guardar la cadena") };
    juce::Point<int> mouse;
};

/** The list of modules, opened from « + Module »: grouped by what they are for, each with one plain sentence. */
class ModuleMenu final : public Overlay
{
public:
    ModuleMenu (ChainEditor& e, int s, juce::Rectangle<int> anchor) : Overlay (e), slot (s)
    {
        // Two columns: Corriger and Compresser on the left, Faire ressortir and Effets on the right.
        const char* groups[] { "Corriger", "Compresser", "Faire ressortir", "Effets" };
        int y[2] { 14, 14 };
        for (int g = 0; g < 4; ++g)
        {
            const int c = g / 2;
            headers.push_back ({ fromUtf8 (groups[g]), c, y[c] });
            y[c] += 24;
            for (int t = 1; t < chain::typeCount; ++t)
                if (juce::String (chain::info ((chain::Type) t).group) == groups[g]) { rows.push_back ({ t, c, y[c] }); y[c] += 46; }
            y[c] += 8;
        }
        const int h = std::max (y[0], y[1]) + 4, w = 620;
        panelArea = juce::Rectangle<int> (juce::jlimit (8, 1280 - w - 8, anchor.getCentreX() - w / 2), std::max (8, anchor.getY() - h - 8), w, h);
    }
    juce::Rectangle<int> rowArea (const std::tuple<int, int, int>& r) const
    {
        return { panelArea.getX() + 8 + std::get<1> (r) * (panelArea.getWidth() / 2), panelArea.getY() + std::get<2> (r), panelArea.getWidth() / 2 - 16, 44 };
    }
    void paint (juce::Graphics& g) override
    {
        paintPanel (g);
        g.setColour (col::line); g.drawVerticalLine (panelArea.getCentreX(), (float) panelArea.getY() + 12, (float) panelArea.getBottom() - 12);
        for (const auto& [name, c, y] : headers)
        {
            g.setColour (col::dim); g.setFont (font (11, true));
            g.drawText (tx (name), panelArea.getX() + 18 + c * (panelArea.getWidth() / 2), panelArea.getY() + y, 200, 18, juce::Justification::centredLeft);
        }
        for (const auto& r : rows)
        {
            const auto row = rowArea (r);
            const int t = std::get<0> (r);
            if (row.contains (mouse)) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (row.toFloat(), 6); }
            auto box = juce::Rectangle<float> ((float) row.getX() + 8, (float) row.getCentreY() - 14, 28, 28);
            g.setColour (juce::Colours::white.withAlpha (0.03f)); g.fillRoundedRectangle (box, 7);
            g.setColour (col::line2); g.drawRoundedRectangle (box, 7, 1);
            drawIcon (g, t, box.reduced (6), juce::Colour (0xffcfd2d8));
            const auto& inf = chain::info ((chain::Type) t);
            g.setColour (col::txt); g.setFont (font (13, true));
            g.drawText (tx (inf.name), row.withTrimmedLeft (46).withHeight (24).translated (0, 3), juce::Justification::centredLeft);
            g.setColour (col::mut); g.setFont (font (11));
            g.drawText (tx (inf.role), row.withTrimmedLeft (46).withTrimmedTop (22).withHeight (16), juce::Justification::centredLeft, true);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { mouse = e.getPosition(); repaint (panelArea); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        Overlay::mouseDown (e);
        for (const auto& r : rows)
            if (rowArea (r).contains (e.getPosition()))
            {
                const int t = std::get<0> (r);
                ed.processor.setSlotType (slot, (chain::Type) t);
                ed.eqBand = 0;
                ed.edited();
                ed.select (slot);
                ed.closeOverlays();
                return;
            }
    }
private:
    int slot;
    std::vector<std::tuple<juce::String, int, int>> headers;   // group key (French, as in Modules.h), column, y
    std::vector<std::tuple<int, int, int>> rows;   // type, column, y
    juce::Point<int> mouse;
};

void ModulePanel::findResonances()
{
    if (auto* s = ed.scopeView) s->findResonances();
    updateResonanceButtons();
}

void ModulePanel::fixAllResonances()
{
    auto* s = ed.scopeView;
    if (s == nullptr) return;
    for (const auto& r : s->resonances)
    {
        swelleq::BandSettings b;
        b.type = swelleq::BandType::bell; b.freq = r.hz; b.gain = -r.depth; b.q = 6; b.slope = 1;
        const int i = ed.processor.addEqBand (ed.selected, b);
        if (i >= 0) ed.eqBand = i;
    }
    s->resonances.clear();
    ed.edited();
}

void ModulePanel::updateResonanceButtons()
{
    if (! isEq) return;
    auto* s = ed.scopeView;
    const int n = s != nullptr && s->resState == 2 ? (int) s->resonances.size() : 0;
    const int state = s != nullptr ? s->resState : 0;
    resSearch.setButtonText (state == 1 ? tr ("Listening to the voice…", "Écoute de la voix…", "Escuchando la voz…")
                                        : tr ("Find resonances", "Chercher les résonances", "Buscar resonancias"));
    resFix.setVisible (n > 0);
    resFix.setButtonText (tr ("Reduce all ", "Atténuer les ", "Atenuar las ") + juce::String (n));
    const auto found = n > 1 ? tr (" resonances found: click an orange dot to reduce it.",
                                   " résonances repérées : clique un point orange pour l'atténuer.",
                                   " resonancias detectadas: haz clic en un punto naranja para atenuarla.")
                             : tr (" resonance found: click the orange dot to reduce it.",
                                   " résonance repérée : clique le point orange pour l'atténuer.",
                                   " resonancia detectada: haz clic en el punto naranja para atenuarla.");
    const auto text = state == 2 ? (n > 0 ? juce::String (n) + found : tr ("Resonances reduced.", "Résonances atténuées.", "Resonancias atenuadas."))
                                 : tr ("Finds the frequencies that sound harsh or nasal in the voice.",
                                       "Repère les fréquences qui sonnent dur ou nasillard dans la voix.",
                                       "Detecta las frecuencias que suenan duras o nasales en la voz.");
    if (text != resHintText) { resHintText = text; repaint (resHint); }
}
} // namespace ui

//==============================================================================
static ui::Look& look() { static ui::Look l; return l; }

ChainEditor::ChainEditor (ChainProcessor& p) : AudioProcessorEditor (p), processor (p)
{
    setLookAndFeel (&look());
    top = std::make_unique<ui::TopBar> (*this);
    addAndMakeVisible (*top);
    scope = std::make_unique<ui::Scope> (*this);
    scopeView = scope.get();
    scope->init();
    addAndMakeVisible (*scope);
    addAndMakeVisible (chainView);
    chainView.setViewedComponent (&chainContent, false);
    chainView.setScrollBarsShown (false, false, false, true);
    chainView.onMove = [this] { repaint (0, 462, getWidth(), 8); };
    for (int i = 0; i < chain::slotCount + chain::sendCount; ++i)
    {
        auto* t = tiles.add (new ui::SlotTile (*this, i));
        if (i < chain::slotCount) chainContent.addAndMakeVisible (t); else addAndMakeVisible (t);
    }
    module = std::make_unique<ui::ModulePanel> (*this);
    addAndMakeVisible (*module);
    output = std::make_unique<ui::OutputPanel> (*this);
    addAndMakeVisible (*output);
    setSize (1280, 800);
    // Start on the first module of the chain, if there is one.
    selected = 0;
    for (int s = 0; s < chain::slotCount; ++s) if (processor.slot (s).type != chain::Type::empty) { selected = s; break; }
    module->rebuild();
    lastSignature = signature();
    startTimerHz (30);
}

ChainEditor::~ChainEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ChainEditor::paint (juce::Graphics& g)
{
    g.fillAll (ui::col::bg);
    g.setColour (ui::col::line);
    g.drawHorizontalLine (396, 0, (float) getWidth());
    g.drawHorizontalLine (472, 0, (float) getWidth());
    g.drawHorizontalLine (774, 0, (float) getWidth());
    // « Envois » between the inserts and the sends.
    const int sepX = chainView.getRight() + 13;
    // A thin bar under the chain when it is longer than the row: where we are in it.
    if (chainContent.getWidth() > chainView.getWidth())
    {
        const float track = (float) chainView.getWidth(), ratio = track / (float) chainContent.getWidth();
        const float x = (float) chainView.getX() + (float) chainView.getViewPositionX() * ratio;
        g.setColour (ui::col::line); g.fillRoundedRectangle ((float) chainView.getX(), 465, track, 2, 1);
        g.setColour (ui::col::mut); g.fillRoundedRectangle (x, 465, track * ratio, 2, 1);
    }
    g.setColour (ui::col::line2); g.drawVerticalLine (sepX, 412, 456);
    g.setColour (ui::col::bg); g.fillRect (sepX - 7, 410, 14, 48);
    {
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, (float) sepX, 434));
        g.setColour (ui::col::dim); g.setFont (ui::font (10));
        g.drawText (ui::tr ("Sends", "Envois", "Envíos"), sepX - 30, 428, 60, 12, juce::Justification::centred);
    }
    g.setColour (ui::col::dim); g.setFont (ui::font (11));
    g.drawText (juce::String::fromUTF8 ("Swell-audio · Chain 0.4"), 20, 774, 400, 26, juce::Justification::centredLeft);
    const double ms = processor.latencySamples() * 1000.0 / std::max (8000.0, processor.currentRate());
    g.drawText (ui::tr ("Latency ", "Latence ", "Latencia ") + chain::decimal (juce::String (ms, 1))
                    + ui::tr (" ms · output protected at -1 dB", " ms · sortie protégée à -1 dB", " ms · salida protegida a -1 dB"),
                getWidth() - 420, 774, 400, 26, juce::Justification::centredRight);
}

void ChainEditor::resized()
{
    top->setBounds (0, 0, getWidth(), 56);
    scope->setBounds (0, 56, getWidth(), 340);
    // Five tiles fit in the row; more modules scroll sideways. The two sends stay on the right.
    const int x0 = 20, gap = 8, sep = 18, w = (getWidth() - 2 * x0 - sep - 6 * gap) / 7;
    const int rowW = 5 * w + 4 * gap;
    chainView.setBounds (x0 - 3, 404, rowW + 6, 60);
    int x = x0 + rowW + gap + sep + gap;
    for (int i = 0; i < chain::sendCount; ++i) { tiles[chain::slotCount + i]->setBounds (x, 408, w, 52); x += w + gap; }
    shownSlots = -1;
    layoutChain();
    module->setBounds (0, 472, getWidth() - 270, 302);
    output->setBounds (getWidth() - 270, 472, 270, 302);
    if (browser) browser->setBounds (getLocalBounds());
    if (menu) menu->setBounds (getLocalBounds());
}

int ChainEditor::firstEmpty() const
{
    for (int s = 0; s < chain::slotCount; ++s) if (processor.slot (s).type == chain::Type::empty) return s;
    return chain::slotCount - 1;
}

int ChainEditor::visibleSlots() const
{
    int last = -1;
    for (int s = 0; s < chain::slotCount; ++s) if (processor.slot (s).type != chain::Type::empty) last = s;
    return juce::jlimit (5, chain::slotCount, last + 2);
}

void ChainEditor::layoutChain()
{
    const int n = visibleSlots();
    if (n == shownSlots) return;
    shownSlots = n;
    const int gap = 8, w = (getWidth() - 40 - 18 - 6 * gap) / 7;
    for (int i = 0; i < chain::slotCount; ++i)
    {
        tiles[i]->setVisible (i < n);
        tiles[i]->setBounds (3 + i * (w + gap), 4, w, 52);
    }
    chainContent.setSize (6 + n * w + (n - 1) * gap, 60);
    repaint();
}

void ChainEditor::select (int index)
{
    selected = juce::jlimit (0, chain::slotCount + chain::sendCount - 1, index);
    if (! isSend())
    {
        const auto t = processor.slot (selected).type;
        if (t == chain::Type::eq || t == chain::Type::match) setSpectrum (true);
    }
    hoveredKnob = -1;
    module->rebuild();
    for (auto* t : tiles) t->repaint();
    if (selected < chain::slotCount)
    {
        // Scroll the chain so the chosen tile is in view.
        const auto b = tiles[selected]->getBounds();
        auto pos = chainView.getViewPositionX();
        if (b.getX() < pos) pos = b.getX() - 3;
        if (b.getRight() > pos + chainView.getWidth()) pos = b.getRight() + 3 - chainView.getWidth();
        chainView.setViewPosition (juce::jmax (0, pos), 0);
        repaint (0, 462, getWidth(), 8);
    }
    lastSignature = signature();
}

void ChainEditor::edited()
{
    processor.pushUndo();
    refreshAll();
}

void ChainEditor::refreshAll()
{
    layoutChain();
    const auto sig = signature();
    if (sig != lastSignature) { lastSignature = sig; module->rebuild(); }
    else module->refresh();
    for (auto* t : tiles) t->repaint();
    top->refresh();
    scope->repaint();
}

void ChainEditor::moveSlot (int from, int to)
{
    processor.moveSlot (from, to);
    if (selected == from) selected = to;
    edited();
}

void ChainEditor::openModuleMenu (int slot, juce::Rectangle<int> anchor)
{
    closeOverlays();
    menu = std::make_unique<ui::ModuleMenu> (*this, slot, anchor);
    addAndMakeVisible (*menu);
    menu->setBounds (getLocalBounds());
}

void ChainEditor::openPresets()
{
    closeOverlays();
    browser = std::make_unique<ui::PresetBrowser> (*this);
    addAndMakeVisible (*browser);
    browser->setBounds (getLocalBounds());
}

void ChainEditor::closeOverlays()
{
    // Deleted asynchronously: this can be called from one of their own mouse handlers.
    juce::Component::SafePointer<ChainEditor> safe (this);
    auto* b = browser.release();
    auto* m = menu.release();
    if (b) b->setVisible (false);
    if (m) m->setVisible (false);
    juce::MessageManager::callAsync ([b, m] { delete b; delete m; });
}

void ChainEditor::setSpectrum (bool spectrum) { scope->setSpectrum (spectrum); }

juce::String ChainEditor::signature() const
{
    // What changes the layout of the module panel: the chosen tile, its module, preset and (for the EQ) its bands.
    juce::String s (selected);
    if (! isSend())
    {
        const auto st = processor.slot (selected);
        s << ":" << (int) st.type << ":" << st.preset;
        if (st.type == chain::Type::eq) { s << ":" << st.eq.count() << ":" << eqBand; if (eqBand >= 0) s << ":" << (int) st.eq.bands[(size_t) juce::jlimit (0, 7, eqBand)].type; }
    }
    else s << ":" << processor.send (sendIndex()).preset;
    return s;
}

void ChainEditor::timerCallback()
{
    processor.pollAnalysis();
    const float in = processor.takeInputPeak(), out = processor.takeOutputPeak(), gr = processor.takeReduction();
    std::array<float, 3> match { processor.takeMatchBand (0), processor.takeMatchBand (1), processor.takeMatchBand (2) };
    scope->update (gr, match);
    output->meters (in, out, gr);
    output->readouts[0] = scope->peakDb > -100 ? ui::formatValue (scope->peakDb, "dB") : juce::String ("-");
    output->readouts[1] = scope->lufs > -100 ? chain::decimal (juce::String (scope->lufs, 1)) : juce::String ("-");
    output->readouts[2] = ui::formatValue (-scope->reductionDb, "dB");
    output->readouts[3] = chain::decimal (juce::String (scope->dynamics, 1)) + " dB";
    refreshAll();
}

void ChainEditor::settleMeters()
{
    output->inM = output->outM = 0;
}
