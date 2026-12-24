# Vacuum Riot

Sintetizador VST3 / AU / standalone de hoovers y screeches: 8 voces, dos motores con mezcla continua, 32 presets, generador de variaciones, capa de audio importado, distorsión, delay, reverb y expresión MIDI.

## Obtener los binarios

El flujo `.github/workflows/build.yml` compila, prueba y valida (pluginval) en Windows, macOS (Intel + Apple Silicon) y Linux. En GitHub: *Actions → build → Artifacts*.

Compilar a mano (CMake 3.22+ y Visual Studio 2022, Xcode o GCC):

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

| Sistema | Copiar `Vacuum Riot.vst3` en |
|---|---|
| Windows | `C:\Program Files\Common Files\VST3` |
| macOS | `/Library/Audio/Plug-Ins/VST3` |
| Linux | `~/.vst3` |

En macOS, sin notarizar, hace falta: `xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Vacuum Riot.vst3"`.

## Cómo suena por dentro

**Hoover** (modelo del Roland Alpha Juno, preset «What the»)
- Rampa cortada por un pulso una octava por encima (dos huecos por ciclo), con PWM. Antialiasing BLEP para los saltos y BLAMP para los cambios de pendiente.
- Cinco sierras desafinadas en estéreo, pulso PWM a la altura tocada y sub al 25 % dos octavas abajo.
- WAIL: el tono arranca grave, sobrepasa la nota, se asienta, y cae al soltar.
- Chorus de dos retardos de 3,5 ms ±34 % en cuadratura.

**Screech**
- FM con moduladora a 2× (armónicos impares) → saturación → filtro resonante ZDF más segundo formante a 2,6× → saturación.
- MOVE modula filtro e índice de FM, libre o a tempo.

Voces y distorsión trabajan a 2× (hasta 96 kHz) con saturación ADAA.

## MIDI

| Control | Efecto |
|---|---|
| Pitch bend | 1–24 semitonos (clic derecho en la rueda BEND) |
| Rueda de modulación | Vibrato, batido del hoover y movimiento del screech |
| Aftertouch (canal y polifónico) | Brillo, FM y apertura del filtro |
| CC74 | Desplaza TONE |
| CC64 | Sustain |

## Generador

NEW RIOT crea un sonido nuevo dentro de márgenes musicales; MUTATE varía el actual. LOCK protege un bloque y UNDO vuelve atrás (50 pasos).

## Código

`Source/Dsp.h` bloques DSP · `Source/Engine.h` voces y motor · `Source/Params.h` parámetros y márgenes del generador · `Source/Presets.h` presets · `Tests/Tests.cpp` pruebas (`VRTests carpeta` exporta un WAV por preset).

## Licencia

Vacuum Riot es software libre bajo la [GNU Affero General Public License v3.0](LICENSE) (AGPLv3). Se distribuye sin ninguna garantía.

Componentes de terceros:

- JUCE 8: AGPLv3 o licencia comercial. Aquí se usa bajo AGPLv3; una versión de código cerrado requiere la licencia comercial de JUCE.
- Tipografías Shrikhand y Barlow Condensed: SIL Open Font License (textos en `Resources/`).
