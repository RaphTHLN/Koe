# Koe

Channel strip vocal en VST3, pensé pour un micro sur Discord (via Elgato Wave Link sous Windows).

Toute la chaîne travaille en mono :

**Input** (choix L / R / L+R, trim) → **HPF** → **Denoiser** (RNNoise) → **Gate** → **EQ** 4 bandes → **Compresseur** → **Tone** (Low End / Mid Drive / Air) → **De-esser** → **Sortie** (gain + limiteur à lookahead)

- Latence : 480 échantillons (trame RNNoise) + 2 ms (lookahead du limiteur), soit environ 12 ms à 48 kHz.
- Le denoiser exige **48 kHz**. À une autre fréquence, il reste en bypass.
- L'interface est temporaire : c'est l'éditeur générique de JUCE.

## Compiler

### Windows (pour Wave Link)
Chaque push sur `main` lance le workflow GitHub Actions *Build VST3*. Il produit les artefacts **Koe-Windows**, **Koe-macOS** et **Koe-Linux**. Pour installer la version Windows :
1. Télécharger l'artefact et le dézipper.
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
RNNoise (Jean-Marc Valin, Xiph.Org Foundation, Mozilla, Amazon et al.) est sous licence BSD 3-clause. Voir `ThirdParty/rnnoise/COPYING`.
