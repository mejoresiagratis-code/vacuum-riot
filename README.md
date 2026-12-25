# Vacuum Riot

Sintetizador VST3 / AU / standalone de hoovers y screeches: 8 voces, dos motores con mezcla continua, 48 presets, generador de variaciones, secuenciador de riffs, capa de audio importado, distorsión, delay, reverb y expresión MIDI.

![Interfaz de Vacuum Riot](docs/interfaz.png)

## Descargar

Instaladores en la [página de versiones](https://github.com/mejoresiagratis-code/vacuum-riot/releases/latest).

- **Windows 10/11 (64 bits):** ejecuta el `.exe`. No lleva firma comercial: si SmartScreen avisa, *Más información → Ejecutar de todas formas*.
- **macOS 10.13 o posterior (Intel y Apple Silicon):** abre el `.pkg`. No está notarizado: si macOS lo bloquea, *Ajustes del Sistema → Privacidad y seguridad → Abrir igualmente*.
- **Linux:** copia `VST3/Vacuum Riot.vst3` en `~/.vst3`.

Después, vuelve a escanear los plugins en tu DAW.

## Compilar

CMake 3.22+ y Visual Studio 2022, Xcode o GCC:

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

Para publicar una versión: cambia `VERSION` en `CMakeLists.txt`, escribe `Installer/notas-X.Y.Z.md` y sube la etiqueta `vX.Y.Z`. El flujo compila, prueba, valida y publica para Windows, macOS y Linux. Los demás cambios se compilan solo en Windows.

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

## Riff

En la pestaña RIFF, actívalo y mantén una tecla: suena una frase de hasta 16 pasos transportada a esa nota, sincronizada con el DAW.

- Arrastra un paso en vertical para cambiar su tono; un clic lo activa o silencia. ACC acentúa y SLIDE liga con el siguiente.
- RIFFS ofrece 26 frases de fábrica (rave, makina y hard techno). Cada una carga su preset, su RATE y su GATE y se activa sola; el menú sugiere el tempo y la nota. Los bloques con LOCK no cambian, y al desmarcar *Load sound + rate* solo se carga la frase.
- *Save this riff...*, en el menú RIFFS, guarda tu frase con su sonido, el tempo y la última tecla tocada (y el audio importado, si lo hay) en `Documentos/Vacuum Riot Riffs`. Aparece en la columna USER; para borrarla o renombrarla, usa *Open riff folder*.
- NEW RIFF inventa otra frase sin tocar el sonido.
- DRAG MIDI se arrastra a una pista del DAW para seguir editando la frase allí.

## Generador

NEW RIOT crea un sonido nuevo dentro de márgenes musicales; MUTATE varía el actual. LOCK protege un bloque y UNDO vuelve atrás (50 pasos).

## Código

`Source/Dsp.h` bloques DSP · `Source/Engine.h` voces y motor · `Source/Riff.h` secuenciador · `Source/Params.h` parámetros y márgenes del generador · `Source/Presets.h` presets · `Tests/Tests.cpp` pruebas (`VRTests carpeta` exporta un WAV por preset).

## Licencia

Vacuum Riot es software libre bajo la [GNU Affero General Public License v3.0](LICENSE) (AGPLv3). Se distribuye sin ninguna garantía.

Componentes de terceros:

- JUCE 8: AGPLv3 o licencia comercial. Aquí se usa bajo AGPLv3; una versión de código cerrado requiere la licencia comercial de JUCE.
- Tipografías Shrikhand y Barlow Condensed: SIL Open Font License (textos en `Resources/`).
