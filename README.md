# Swell Chain — 0.3.0

Une chaîne vocale avec les plugins Swell, dans un seul plugin. VST3 / AU / Standalone, par **Swell-audio** · @sevyondatracks.

![Swell Chain 0.3](docs/v03-signal.png)

## Ce qu'il y a

- **Interface sombre et plate**, une seule couleur d'accent, des icônes au trait. Le plugin s'ouvre sur une **chaîne vide**.
- **L'écran** : « Signal » (la vraie forme d'onde entrée / sortie et la réduction de gain, pour juger la compression et le volume)
  ou « Spectre » (avant / après, la courbe de l'EQ à éditer à la souris, et ce que fait Match : sa courbe, la compression de ses 3 bandes,
  l'anti-résonance, le de-esser ; survoler un potard éclaire ce qu'il règle).
- **Jusqu'à 16 modules en série** : la rangée défile au-delà de cinq. On/Off, retirer (×, les suivants se resserrent), déplacer en glissant.
- **9 modules** : Vocal match (EQ 4 bandes, compression 3 bandes, de-esser, anti-résonance après l'analyse), Vox (Clean, Compress, De-ess,
  Air, Warmth), Vocal lift, **EQ** (celui de Swell EQ : 8 bandes, 6 types, pentes, Q, résonances, presets voix), **Lead** (Swell Lead :
  compression en un bouton et gate), Knock, **Pitch**, **Color** et **Mod** (les étages d'Ad-lib FX, séparés). Chaque module a ses presets.
- **2 envois en parallèle** : **Space** (reverb) et **Time** (delay), nourris par la voix traitée : ils ne s'empilent plus dans la chaîne.
  Chacun règle sa largeur stéréo (Width) ; Time a aussi le ping-pong.
- **22 presets de chaînes** : Voix femme, Voix homme, Trap, R&B, Rap, Afro, Drill, Ad-libs, Topline. Navigateur avec recherche,
  chaînes perso (« Mes chaînes »), « Nouvelle chaîne ».
- **Adapter à ma voix** : 12 secondes de voix, puis la chaîne se recale (entrée, Vox, Match, bandes de l'EQ) et une fiche liste chaque
  réglage changé, avec Garder / Annuler.
- **Annuler** (60 étapes), **A/B**, **Bypass**, **Volume auto**, Entrée / Mix / Gain, mesures (crête, LUFS court, réduction, dynamique).
- **Latence fixe** de 96 échantillons (2 ms à 48 kHz) : elle ne bouge pas quand on change de modules.
- **Sortie protégée** : rien ne change sous -1 dBFS, puis une courbe douce qui ne dépasse jamais 0 dBFS.
- **Sessions 0.2** : relues ; Ad-lib FX et Glue n'existent plus, Space & Time devient les deux envois.

Les presets sont des points de départ, à valider à l'écoute dans de vraies sessions.

## Compiler

Mac : `./build-mac.sh` (universel Apple Silicon et Intel, macOS 11+).
Windows : `.\build.ps1` (Visual Studio 2022 Build Tools et CMake).

Pour réutiliser un JUCE 8.0.6 déjà téléchargé :
`./build-mac.sh -DFETCHCONTENT_SOURCE_DIR_JUCE=../Swell-Glue/build/_deps/juce-src`

Le dossier `build-mac/` a été configuré depuis le Bureau : CMake le refuse. Utiliser un dossier neuf (ex. `build-ssd/`).

## Tests

`ctest --test-dir build-ssd` : chaîne vide neutre et retard exact, chaque module à 44,1 / 48 / 96 kHz,
les 22 presets stables avec le volume auto, silence, bypass, EQ neutre transparent, envois parallèles,
changements de presets pendant la lecture.

`ChainSnapshot etat` : sessions (bandes d'EQ, envois), retirer / annuler, reprise d'une session 0.2, Adapter à ma voix et son Annuler.
`ChainSnapshot docs/v03-signal.png 1 1` : capture de l'interface (modes : spectre, presets, modules, vide, adapter).
Validation Apple AU (auval) réussie sur Mac (0.3.0, installée, arm64).
