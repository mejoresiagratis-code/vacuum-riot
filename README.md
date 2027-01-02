# Vacuum Riot

Sintetizador VST3 para Windows de hoovers y screeches: 8 voces, dos motores con mezcla continua, 92 presets, generador de variaciones, secuenciador de riffs, capa de audio importado, distorsión, delay, reverb y expresión MIDI.

![Interfaz de Vacuum Riot](docs/interfaz.png)

**[Manual corto (PDF)](docs/manual.pdf)** · Demos con bombo de los 116 riffs: [makina](docs/demo-makina.mp3) · [gabber](docs/demo-gabber.mp3) · [hard techno y rave](docs/demo-hard-techno.mp3)

## Descargar

Instaladores en la [página de versiones](https://github.com/mejoresiagratis-code/vacuum-riot/releases/latest).

- **`…-Windows-Setup.exe`** (Windows 10/11, 64 bits): instala, o actualiza si ya lo tenías. No lleva firma comercial: si SmartScreen avisa, *Más información → Ejecutar de todas formas*.
- **`…-Manual.pdf`**: el manual. El instalador también lo deja en el menú Inicio.
- **`…-Windows-VST3.zip`**: para instalar a mano. Copia `Vacuum Riot.vst3` en `C:\Program Files\Common Files\VST3`.

La versión y el número de compilación se ven junto al logo del plugin.

Después, vuelve a escanear los plugins en tu DAW.

## Compilar

CMake 3.22+ y Visual Studio 2022:

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

Cada cambio se compila y prueba en Windows; el número de compilación es el del run de Actions. `VRTests --quick` es la versión corta que usa el CI: pasa `VRTests` completo antes de subir.

Para publicar: cambia `VERSION` en `CMakeLists.txt`, escribe `Installer/notas-X.Y.Z.md`, sube y crea la etiqueta `vX.Y.Z`. No se recompila: se publican los archivos ya probados de ese commit.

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

## Temas

El botón del círculo, junto a la estrella, cambia los colores: Taller (claro), Noche, Acero (el de serie) y Ácido. Se recuerda para todos los proyectos (`%APPDATA%\Vacuum Riot\theme.txt`). Al mover un mando, su nombre muestra el valor. La ventana se agranda desde la esquina y recuerda su tamaño.

## Favoritos

Pulsa la estrella de un preset o un riff en su menú, o la que hay junto al nombre del preset, y aparecerá en la columna FAVORITES. Se guardan en tu usuario de Windows (`%APPDATA%\Vacuum Riot\favorites.txt`): valen para todos los proyectos y se conservan al actualizar.

## BUZZ y MIX

- **BUZZ** (bloque central) hace vibrar el tono muy deprisa, como los pitos de makina: fijo (STEADY), creciendo al mantener la nota (SWELL) o frenando (BRAKE). SWEEP marca cuánto tarda.
- **MIX**: LOW CUT quita graves (12 dB/oct, hasta 600 Hz) y DUCK baja el volumen con el bombo, como un sidechain, al tempo del proyecto. Junto al título eliges los golpes: cada negra, cada corchea, doble o triple (en semicorcheas); LENGTH marca cuánto tarda en volver. Los presets, riffs y GENERATE no los cambian.

## Riff

En la pestaña RIFF, actívalo y mantén una tecla: suena una frase de hasta 32 pasos (dos partes de 16) transportada a esa nota, sincronizada con el DAW.

- Arrastra un paso en vertical para cambiar su tono; un clic lo activa o silencia. ACC acentúa; un segundo clic lo convierte en GHOST, una nota fantasma muy floja. SLIDE liga con el siguiente.
- RIFFS ofrece 116 frases de fábrica (rave, gabber, makina y hard techno). Las de gabber y las columnas A+B son de dos partes, algunas con swing. Cada una carga su preset, su RATE y su GATE y se activa sola; el menú sugiere el tempo y la nota. Los bloques con LOCK no cambian, y al desmarcar *Load sound + rate* solo se carga la frase.
- *Save this riff...*, en el menú RIFFS, guarda tu frase con su sonido, el tempo y la última tecla tocada (y el audio importado, si lo hay) en `Documentos/Vacuum Riot Riffs`. Aparece en la columna USER; para borrarla o renombrarla, usa *Open riff folder*.
- NEW RIFF inventa otra frase sin tocar el sonido.
- VARY hace una variación de la frase que ves, sea de fábrica, tuya o de un MIDI: cambia unos pocos pasos, sobre todo hacia el final, con notas que ya estaban en ella, y los ilumina un momento. UNDO la deshace.
- A y B eligen qué parte ves y editas; A+B toca una detrás de otra. Si B está vacía, nace como variación de A.
- MIDI IN convierte un archivo MIDI en riff (o suéltalo encima del plugin): toma la pista con más notas, hasta 32 pasos, y busca sola el RATE y el SWING. Es monofónico: de cada acorde queda la nota más aguda, y busca la tecla con la que todo suena en su octava original (te la dice al importar). Solo si el MIDI abarca más de dos octavas se acercan las notas que no caben.
- Los nombres de las notas siguen al DAW: en FL Studio el do central (MIDI 60) es C5, como en su piano roll; en los demás, C3.
- SWING retrasa los pasos pares: 33 % equivale a tresillo.
- DRAG MIDI se arrastra a una pista del DAW para seguir editando la frase allí, con las dos partes y el swing. En FL Studio, suéltalo en el botón del canal (sustituye sus notas) o en el piano roll; la Playlist no lo acepta.

## Generador

NEW RIOT crea un sonido nuevo dentro de márgenes musicales; MUTATE varía el actual. LOCK protege un bloque y UNDO vuelve atrás (50 pasos).

## Roadmap

Qué está hecho y qué viene después: [ROADMAP.md](ROADMAP.md).

## Código

`Source/Dsp.h` bloques DSP · `Source/Engine.h` voces y motor · `Source/Riff.h` secuenciador · `Source/Params.h` parámetros y márgenes del generador · `Source/Presets.h` presets · `Source/Theme.h` temas de color · `Tests/Tests.cpp` pruebas (`VRTests carpeta` exporta un WAV por preset).

## Licencia

Vacuum Riot es software libre bajo la [GNU Affero General Public License v3.0](LICENSE) (AGPLv3). Se distribuye sin ninguna garantía.

Componentes de terceros:

- JUCE 8: AGPLv3 o licencia comercial. Aquí se usa bajo AGPLv3; una versión de código cerrado requiere la licencia comercial de JUCE.
- Tipografías Shrikhand y Barlow Condensed: SIL Open Font License (textos en `Resources/`).
