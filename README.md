# Reverb RD — Professional Reverb Plugin by Flakito Gil Prod

Plugin de audio **VST3** (Windows 10/11, x64) hecho con **C++17 + JUCE 8 + CMake**.

## Compilar (Windows, Visual Studio 2022)

Requisitos: Visual Studio 2022 (carga de trabajo "Desarrollo para el escritorio con C++"), CMake 3.22+ y Git.

```bat
git clone <tu-repositorio> ReverbRD
cd ReverbRD
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
```

El plugin queda en `build\ReverbRD_artefacts\Release\VST3\Reverb RD.vst3`.
Copia esa carpeta/archivo a `C:\Program Files\Common Files\VST3\` y reescanea plugins en tu DAW
(FL Studio, Cubase, etc.). También se genera una versión Standalone para pruebas rápidas.

JUCE se descarga automáticamente con CMake (FetchContent, versión 8.0.4).

### Compilar con GitHub Actions
Cada `push` ejecuta `.github/workflows/build-windows.yml` y publica el `.vst3` como artefacto descargable.

## Estructura

```
CMakeLists.txt
Source/
  PluginProcessor.h/.cpp   parametros, audio, captura, reverb inversa
  PluginEditor.h/.cpp      interfaz neon (1000x680)
  DSP/ReverbEngine.h/.cpp  motor de reverb FDN estereo
  UI/                      look&feel de perillas, botones, visualizador
```

## Motor de reverb
Red de retardo realimentada (FDN) de 8 lineas con matriz Hadamard, lineas moduladas (sin sonido metalico),
predelay, difusores allpass (Diffusion + Density), amortiguacion de agudos dentro del lazo (Damping),
RT60 de 0.2 a 20 s (Decay), tamano de sala (Room Size), filtro de graves de la reverb (Low Cut),
anchura M/S (Width 0-200 %) y mezcla Dry/Wet. Latencia: 0 muestras.

## Controles
| Control | Funcion |
|---|---|
| Low Cut | Pasa-altos de la reverb (20-1000 Hz) |
| Width | Anchura estereo de la reverb (0-200 %) |
| Tail Length | Duracion del swell inverso sincronizada al BPM del host (1/2 beats, 1/2 compases, 4 compases) |
| Decay | Tiempo de decaimiento RT60 (0.2-20 s) |
| Room Size | Tamano de la sala |
| Dry/Wet | Mezcla |
| Pre-Delay / Diffusion / Damping / Density | Ajuste fino de la reverb |
| CAPTURE | Graba 0.8 s del audio de entrada y genera su reverb invertida |
| LOAD | Carga un archivo (wav, aiff, flac, ogg; hasta 10 s) |
| PLAY | Reproduce el swell inverso |
| REVERSE ONLY | Silencia la reverb normal y deja solo el swell inverso |
| TREMOLO / MIRROR | Trémolo sincronizado (corcheas) / intercambio L-R de la reverb |

## Licencia de JUCE
JUCE se distribuye bajo AGPLv3 o licencia comercial. Para vender el plugin sin publicar su código necesitas una licencia comercial de JUCE.
