![Koe, channel strip vocal](docs/banner.png)

# Koe

Channel strip vocal en VST3 par **Kotoba Audio**, pensé pour un micro sur Discord (via Elgato Wave Link sous Windows).

![Interface de Koe](docs/screenshot.png)

Toute la chaîne travaille en mono :

**Input** (choix L / R / L+R, trim) → **HPF** → **Denoiser** (RNNoise) → **Gate** → **EQ** 4 bandes → **Compresseur** → **Tone** (Low End / Mid Drive / Air) → **De-esser** → **Sortie** (gain + limiteur à lookahead)

- Latence : 480 échantillons (trame RNNoise) + 2 ms (lookahead du limiteur), soit environ 12 ms à 48 kHz.
- Le denoiser exige **48 kHz**. À une autre fréquence, il reste en bypass.

## Interface
- **Potards** : glisser pour régler, double-clic pour revenir à la valeur par défaut.
- **Égaliseur** : glisser un point de la courbe pour régler sa fréquence et son gain. La molette règle le Q des médiums, et un double-clic remet le gain à 0 dB.
- **Gate** : glisser verticalement les cases Attaque, Maintien et Relâche.
- **Vumètres** : niveaux d'entrée et de sortie, réduction de gain du compresseur, du de-esser et du limiteur, probabilité de voix détectée par RNNoise, état du gate.
- Un module coupé apparaît grisé.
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

### Linux
Dépendances Fedora : `sudo dnf install cmake gcc-c++ alsa-lib-devel freetype-devel libX11-devel libXrandr-devel libXinerama-devel libXcursor-devel`

```
cmake -B build -DKOE_JUCE_PATH=$HOME/Téléchargements/JUCE   # ou sans -D : sous-module ou téléchargement
cmake --build build --target Koe_VST3 Koe_Standalone
```
L'application autonome (`build/Koe_artefacts/Standalone/Koe`) permet de tester avec le micro.

## Licences
- RNNoise (Jean-Marc Valin, Xiph.Org Foundation, Mozilla, Amazon et al.) est sous licence BSD 3-clause. Voir `ThirdParty/rnnoise/COPYING`.
- Les polices intégrées (Inter, Space Grotesk, Noto Sans JP) sont sous licence SIL Open Font License 1.1. Voir `Resources/Fonts/`.
