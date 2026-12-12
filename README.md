![Koe, vocal channel strip by Kotoba Audio](docs/banner.png)

# Koe

Channel strip vocal en VST3 par **Kotoba Audio**, pensé pour un micro sur Discord (via Elgato Wave Link sous Windows).

![Interface de Koe](docs/screenshot.png)

Toute la chaîne travaille en mono :

**Input** (choix L / R / L+R, trim) → **HPF** → **Denoiser** (RNNoise) → **Gate** → **EQ** 4 bandes → **Compresseur** → **Tone** (Low End / Mid Drive / Air) → **De-esser** → **Sortie** (gain + limiteur à lookahead)

- Latence : 480 échantillons (trame RNNoise) + 2 ms (lookahead du limiteur), soit environ 12 ms à 48 kHz.
- Le denoiser exige **48 kHz**. À une autre fréquence, il reste en bypass.

## Interface
L'interface suit le design system [Kotoba Audio](https://github.com/kotoba-audio/DesignSystem) : papier crème, encre noire, filets gris, angles droits, textes en anglais. Les mots sont en Unageo, les valeurs en JetBrains Mono. Chaque module est un cadre numéroté dans l'ordre du signal (01 INPUT … 09 OUTPUT) ; le vert signale ce qui est actif (interrupteurs, gate ouvert, voix détectée).

- **Potards** : glisser pour régler, double-clic pour revenir à la valeur par défaut.
- **Égaliseur** : glisser une poignée de la courbe (L, 1, 2, H) pour régler sa fréquence et son gain. La molette règle le Q des médiums, et un double-clic remet le gain à 0 dB.
- **Gate** : glisser verticalement les cases Attack, Hold et Release.
- **Vumètres** : niveaux d'entrée et de sortie, réduction de gain du compresseur, du de-esser et du limiteur, probabilité de voix détectée par RNNoise, état du gate.
- Un module coupé apparaît atténué.
- L'en-tête indique la fréquence d'échantillonnage, l'état du débruiteur et la latence ; **Credits** ouvre les crédits.
- La fenêtre est redimensionnable (proportions conservées) et se souvient de sa taille.

## Compiler

### Windows (pour Wave Link)
Chaque push sur `main` lance le workflow GitHub Actions *Build VST3*. Il compile le plugin pour Windows, macOS et Linux, puis publie une nouvelle [release](https://github.com/kotoba-audio/Koe/releases) (`v<version>-build.<n>`, la version vient de `CMakeLists.txt`) avec `Koe-Windows-VST3.zip`, `Koe-macOS-VST3.zip` et `Koe-Linux-VST3.zip`. Pour installer la version Windows :
1. Télécharger `Koe-Windows-VST3.zip` depuis la dernière release et le dézipper.
2. Copier le dossier `Koe.vst3` dans `C:\Program Files\Common Files\VST3`.
3. Dans Wave Link, ajouter Koe sur la piste micro.

Pour compiler en local (Visual Studio 2022 et CMake) :
```
cmake -B build -A x64
cmake --build build --config Release --target Koe_VST3
```
JUCE vient du sous-module (`git submodule update --init`). S'il est absent, JUCE 9.0.1 est téléchargé automatiquement.

L'interface utilise le module JUCE `kotoba_ui` du design system Kotoba Audio : le dépôt `DesignSystem` est pris à côté de celui-ci (`../DesignSystem`) s'il existe, sinon il est téléchargé (`-DKOTOBA_DESIGN_SYSTEM_DIR=…` pour un autre chemin).

### Linux
Dépendances Fedora : `sudo dnf install cmake gcc-c++ alsa-lib-devel freetype-devel libX11-devel libXrandr-devel libXinerama-devel libXcursor-devel`

```
cmake -B build -DKOE_JUCE_PATH=$HOME/Téléchargements/JUCE   # ou sans -D : sous-module ou téléchargement
cmake --build build --target Koe_VST3 Koe_Standalone
```
L'application autonome (`build/Koe_artefacts/Standalone/Koe`) permet de tester avec le micro.

## Licences
- RNNoise (Jean-Marc Valin, Xiph.Org Foundation, Mozilla, Amazon et al.) est sous licence BSD 3-clause. Voir `ThirdParty/rnnoise/COPYING`.
- Les polices intégrées (Unageo, JetBrains Mono, Kotoba Kana dérivée de Noto Sans CJK JP) viennent du design system Kotoba Audio et sont sous licence SIL Open Font License 1.1. Voir `fonts/` dans le dépôt `DesignSystem`.
