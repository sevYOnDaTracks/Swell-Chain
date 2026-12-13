#pragma once
// Texte affiché de Swell Chain dans la langue choisie (anglais par défaut, français ou espagnol).
// Les tables de Modules.h, ChainPresets.h et Profiles.h gardent leurs textes français : ce sont des clés internes
// (bulles d'aide, groupes du menu, catégories de presets). On ne traduit qu'au moment d'afficher, avec tx().
// Les sessions enregistrent des types de module et des numéros de preset, jamais ces textes.
#include "SwellLang.h"
#include <map>
#include <string>

namespace chain
{
/** The displayed text for a French key of the tables; the key itself in French, or when it needs no translation. */
inline juce::String tx (const juce::String& fr)
{
    if (swell::language() == swell::Lang::fr || fr.isEmpty()) return fr;
    struct Words { const char* en; const char* es; };
    static const std::map<std::string, Words> words {
        // Modules, groups of the module list
        { "Vide", { "Empty", "Vacío" } },
        { "Corriger", { "Fix", "Corregir" } },
        { "Compresser", { "Compress", "Comprimir" } },
        { "Faire ressortir", { "Bring out", "Destacar" } },
        { "Effets", { "Effects", "Efectos" } },
        // What each module does
        { "Égalise et compresse ta voix automatiquement", { "Automatically EQs and compresses your voice", "Ecualiza y comprime tu voz automáticamente" } },
        { "Nettoie, compresse et adoucit les sifflantes", { "Cleans, compresses and tames sibilance", "Limpia, comprime y suaviza las sibilantes" } },
        { "Fait ressortir la voix dans le mix", { "Brings the voice forward in the mix", "Hace destacar la voz en la mezcla" } },
        { "Égaliseur 8 bandes, à régler sur la courbe", { "8-band EQ, edited on the curve", "Ecualizador de 8 bandas, se ajusta en la curva" } },
        { "Rend la voix forte et régulière, coupe le bruit", { "Makes the voice loud and steady, cuts the noise", "Hace la voz fuerte y estable, corta el ruido" } },
        { "Ajoute du grain et du mordant", { "Adds grit and bite", "Añade grano y mordiente" } },
        { "Doublure, octave, voix aiguë ou grave", { "Doubling, octaves, high or low voice", "Doblaje, octavas, voz aguda o grave" } },
        { "Effet cassette, radio, téléphone", { "Tape, radio and phone effects", "Efecto casete, radio, teléfono" } },
        { "Élargit et fait bouger la voix (chorus, flanger)", { "Widens and moves the voice (chorus, flanger)", "Ensancha y mueve la voz (chorus, flanger)" } },
        { "Coupe le bruit de fond dès que tu t'arrêtes de chanter", { "Cuts background noise as soon as you stop singing", "Corta el ruido de fondo cuando dejas de cantar" } },
        { "Reverb en parallèle de la chaîne", { "Reverb in parallel with the chain", "Reverb en paralelo a la cadena" } },
        { "Écho en parallèle de la chaîne", { "Echo in parallel with the chain", "Eco en paralelo a la cadena" } },
        // Knobs
        { "Intensité", { "Amount", "Intensidad" } },
        { "Anti-résonance", { "Anti-resonance", "Antirresonancia" } },
        { "Sifflantes", { "Sibilance", "Sibilantes" } },
        { "Sifflantes (auto)", { "Sibilance (auto)", "Sibilantes (auto)" } },
        { "Nettoyage", { "Clean", "Limpieza" } },
        { "Compression", { "Compression", "Compresión" } },
        { "Air", { "Air", "Aire" } },
        { "Chaleur", { "Warmth", "Calidez" } },
        { "Sortie", { "Output", "Salida" } },
        { "Entrée", { "Input", "Entrada" } },
        { "Présence", { "Presence", "Presencia" } },
        { "Anti-bruit", { "Noise gate", "Antirruido" } },
        { "Gain", { "Gain", "Ganancia" } },
        { "Attaque", { "Attack", "Ataque" } },
        { "Saturation", { "Saturation", "Saturación" } },
        { "Mix", { "Mix", "Mezcla" } },
        { "Hauteur", { "Pitch", "Tono" } },
        { "Désaccord", { "Detune", "Desafinación" } },
        { "Grain", { "Grit", "Grano" } },
        { "Brillance", { "Brightness", "Brillo" } },
        { "Vitesse", { "Rate", "Velocidad" } },
        { "Profondeur", { "Depth", "Profundidad" } },
        { "Largeur", { "Width", "Anchura" } },
        { "Seuil", { "Threshold", "Umbral" } },
        { "Réduction", { "Reduction", "Reducción" } },
        { "Maintien", { "Hold", "Retención" } },
        { "Relâchement", { "Release", "Liberación" } },
        { "Envoi", { "Send", "Envío" } },
        { "Taille", { "Size", "Tamaño" } },
        { "Pré-délai", { "Pre-delay", "Predelay" } },
        { "Voix devant", { "Ducking", "Voz delante" } },
        { "Répétitions", { "Feedback", "Repeticiones" } },
        { "Fréquence", { "Frequency", "Frecuencia" } },
        { "Coupe-bas", { "Low cut", "Corte de graves" } },
        { "Bas-médium", { "Low mids", "Medios graves" } },
        // EQ band types
        { "Cloche", { "Bell", "Campana" } },
        { "Plateau grave", { "Low shelf", "Estante graves" } },
        { "Plateau aigu", { "High shelf", "Estante agudos" } },
        { "Coupe-haut", { "High cut", "Corte de agudos" } },
        { "Coupe-bande", { "Notch", "Notch" } },
        // Bands of Match
        { "Corps", { "Body", "Cuerpo" } },
        // Voice types
        { "Grave", { "Low", "Grave" } },
        { "Médium", { "Mid", "Media" } },
        { "Aiguë", { "High", "Aguda" } },
        // What the analysis heard
        { "Dynamique forte", { "Wide dynamics", "Dinámica amplia" } },
        { "Dynamique serrée", { "Tight dynamics", "Dinámica estrecha" } },
        { "Sifflantes marquées", { "Strong sibilance", "Sibilantes marcadas" } },
        { "Sifflantes discrètes", { "Soft sibilance", "Sibilantes discretas" } },
        // Module presets
        { "Neutre", { "Neutral", "Neutro" } },
        { "Rap · présence", { "Rap · presence", "Rap · presencia" } },
        { "Rap · chaud", { "Rap · warm", "Rap · cálido" } },
        { "Chant · air", { "Singing · air", "Canto · aire" } },
        { "Chant · clarté", { "Singing · clarity", "Canto · claridad" } },
        { "Voix · anti-boue", { "Voice · de-mud", "Voz · sin barro" } },
        { "Voix · douce", { "Voice · soft", "Voz · suave" } },
        { "Chœurs · derrière", { "Backing · behind", "Coros · detrás" } },
        { "Chant", { "Singing", "Canto" } },
        { "Serré", { "Tight", "Ajustado" } },
        { "Doux", { "Soft", "Suave" } },
        { "Devant tout", { "Upfront", "Al frente" } },
        { "Voix", { "Voice", "Voz" } },
        { "Saturé parallèle", { "Parallel drive", "Saturación paralela" } },
        { "Doubleur", { "Doubler", "Doblador" } },
        { "Octave bas", { "Octave down", "Octava abajo" } },
        { "Démon", { "Demon", "Demonio" } },
        { "Quinte", { "Fifth", "Quinta" } },
        { "Octave haut", { "Octave up", "Octava arriba" } },
        { "Pièce bruyante", { "Noisy room", "Sala ruidosa" } },
        { "Chaud", { "Warm", "Cálido" } },
        { "Téléphone", { "Phone", "Teléfono" } },
        { "Mégaphone", { "Megaphone", "Megáfono" } },
        { "Chorus large", { "Wide chorus", "Chorus amplio" } },
        { "Petite pièce", { "Small room", "Sala pequeña" } },
        { "Hall chaud", { "Warm hall", "Hall cálido" } },
        { "Nuages", { "Clouds", "Nubes" } },
        { "Écho clair", { "Clean echo", "Eco limpio" } },
        { "Pointé", { "Dotted", "Con puntillo" } },
        { "Écho piano", { "Piano echo", "Eco piano" } },
        { "Dérive", { "Drift", "Deriva" } },
        // Chain presets: categories and default name
        { "Voix femme", { "Female vocal", "Voz femenina" } },
        { "Voix homme", { "Male vocal", "Voz masculina" } },
        { "Tous", { "All", "Todos" } },
        { "Mes chaînes", { "My chains", "Mis cadenas" } },
        { "Nouvelle chaîne", { "New chain", "Nueva cadena" } },
        { "Aucun", { "None", "Ninguno" } },
    };
    const auto it = words.find (fr.toStdString());
    if (it == words.end()) return fr;   // names and words that stay as they are (Vox, Mix, Rap throw…)
    return juce::String::fromUTF8 (swell::language() == swell::Lang::es ? it->second.es : it->second.en);
}

inline juce::String tx (const char* frUtf8) { return tx (juce::String::fromUTF8 (frUtf8)); }

/** A « Module · Réglage » label, each part translated. */
inline juce::String txParts (const juce::String& fr)
{
    const auto dot = juce::String::fromUTF8 (" · ");
    if (! fr.contains (dot) || swell::language() == swell::Lang::fr) return tx (fr);
    juce::StringArray out;
    juce::String rest = fr;
    while (rest.contains (dot)) { out.add (tx (rest.upToFirstOccurrenceOf (dot, false, false))); rest = rest.fromFirstOccurrenceOf (dot, false, false); }
    out.add (tx (rest));
    return out.joinIntoString (dot);
}

/** A number written with the decimal separator of the language (comma in French and Spanish). */
inline juce::String decimal (const juce::String& number)
{
    return swell::language() == swell::Lang::en ? number : number.replace (".", ",");
}
} // namespace chain
