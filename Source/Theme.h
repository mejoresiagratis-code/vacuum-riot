#pragma once
#include <juce_graphics/juce_graphics.h>

/** Temas de color de la interfaz. Para anadir otro basta con una fila mas; la prueba "temas" comprueba que se lea. */
namespace ui
{
using juce::Colour;
struct Theme
{
    const char *id, *name;
    Colour bg1, bg2, text;                       // fondo y texto general
    Colour panel1, panel2;                       // paneles neutros: arriba y abajo
    Colour hoover1, hoover2, hooverText, screech1, screech2, screechText;
    Colour rack1, rack2, rackText;               // panel del riff y del audio importado
    Colour button1, button2, buttonText, rackButton1, rackButton2, rackButtonText;
    Colour on, onText, accent;                   // boton encendido; NEW RIOT, riff y nombre del preset
    Colour arc, arcHoover, arcScreech, track, trackPanel, hot;   // hot: ACC
    Colour waveHoover, waveScreech, glass1, glass2;
    Colour cap1, cap2, skirt1, skirt2, pointer, key, keyBlack;
    float light;                                 // brillo de los bordes superiores
};
inline const std::array<Theme, 4>& themes()
{
    using C = Colour;
    static const C w20 (0x33ffffff), k40 (0x66000000);
    static const std::array<Theme, 4> t { {
        { "taller", "Taller", C (0xffe4e2d9), C (0xffc6c3b7), C (0xff211e1b), C (0xffefede6), C (0xffdcd9cf),
          C (0xffe04a20), C (0xffc93a12), C (0xfffffaf0), C (0xff11797f), C (0xff0a5c62), C (0xfff4f1e6), C (0xff443e38), C (0xff2f2a26), C (0xfff4f1e6),
          C (0xfffffdf6), C (0xffe6e2d5), C (0xff211e1b), C (0xfffffdf6), C (0xffe6e2d5), C (0xff211e1b), C (0xff211e1b), C (0xfff4f1e6), C (0xfff0b310),
          C (0xffe6451c), C (0xfff0b310), C (0xfff0b310), C (0x44ffffff), C (0x2e211e1b), C (0xffff6a3d), C (0xffff7a50), C (0xff54d3d4), C (0xff0c0b0a), C (0xff1b1917),
          C (0xff5a544d), C (0xff26221f), C (0xff38332e), C (0xff110f0e), C (0xfff8f5ea), C (0xfff6f3e9), C (0xff24211e), 0.7f },
        { "noche", "Noche", C (0xff232120), C (0xff141312), C (0xffefebe0), C (0xff383431), C (0xff292624),
          C (0xffc23e18), C (0xff9d2e0e), C (0xfffff8ee), C (0xff0f666c), C (0xff08464b), C (0xffecf4f2), C (0xff2d2a27), C (0xff1f1d1b), C (0xffefebe0),
          C (0xff504a45), C (0xff393430), C (0xfff1ede2), C (0xff504a45), C (0xff393430), C (0xfff1ede2), C (0xfff0b310), C (0xff1a1714), C (0xfff0b310),
          C (0xffff6a3d), C (0xfff0b310), C (0xfff0b310), C (0x55000000), w20, C (0xffff6a3d), C (0xffff7a50), C (0xff54d3d4), C (0xff0c0b0a), C (0xff1b1917),
          C (0xff5a544d), C (0xff26221f), C (0xff38332e), C (0xff110f0e), C (0xfff8f5ea), C (0xffd9d5c9), C (0xff1a1816), 0.17f },
        { "acero", "Acero", C (0xff5a626b), C (0xff3d444c), C (0xfff3f5f7), C (0xff4a525b), C (0xff373e46),
          C (0xff454d56), C (0xff343a42), C (0xffffb198), C (0xff454d56), C (0xff343a42), C (0xff7ee6e6), C (0xff31373e), C (0xff252a30), C (0xffeef1f3),
          C (0xff626c77), C (0xff4d5660), C (0xfff5f7f8), C (0xff5b6570), C (0xff444c55), C (0xfff5f7f8), C (0xffffb01f), C (0xff1a1d20), C (0xffffb01f),
          C (0xffffb01f), C (0xffff7a4d), C (0xff4fd0d0), k40, k40, C (0xffff7a4d), C (0xffff7a50), C (0xff54d3d4), C (0xff0b0e11), C (0xff171c21),
          C (0xff7a848e), C (0xff3a4149), C (0xff454c54), C (0xff15181b), C (0xfff8f5ea), C (0xffe6eaed), C (0xff23282d), 0.2f },
        { "acido", "\xc3\x81" "cido", C (0xff1a1b1a), C (0xff0b0c0b), C (0xffeef2e6), C (0xff262826), C (0xff191b19),
          C (0xff262826), C (0xff191b19), C (0xffff6a56), C (0xff262826), C (0xff191b19), C (0xffcdf23a), C (0xff1f211f), C (0xff151715), C (0xffeef2e6),
          C (0xff3b3e3a), C (0xff282a27), C (0xffeef2e6), C (0xff3b3e3a), C (0xff282a27), C (0xffeef2e6), C (0xffcdf23a), C (0xff12140c), C (0xffcdf23a),
          C (0xffcdf23a), C (0xffff5a45), C (0xffcdf23a), w20, w20, C (0xffff5a45), C (0xffff5a45), C (0xffcdf23a), C (0xff0b0c0b), C (0xff181a18),
          C (0xff5a544d), C (0xff26221f), C (0xff38332e), C (0xff110f0e), C (0xfff8f5ea), C (0xffd6dacd), C (0xff171817), 0.13f } } };
    return t;
}
constexpr int defaultTheme = 2;                  // Acero

/** Comun a todas las ventanas del plugin abiertas en el mismo DAW, y recordado para la proxima vez. */
inline int& themeIndex() { static int i = -1; return i; }
inline juce::File themeFile() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Vacuum Riot").getChildFile ("theme.txt"); }
inline int readTheme (const juce::File& f)
{
    const auto id = f.loadFileAsString().trim();
    for (int i = 0; i < (int) themes().size(); ++i) if (id == themes()[(size_t) i].id) return i;
    return defaultTheme;
}
inline bool writeTheme (const juce::File& f, int i) { return f.getParentDirectory().createDirectory().wasOk() && f.replaceWithText (themes()[(size_t) i].id); }
inline const Theme& T() { auto& i = themeIndex(); if (i < 0) i = readTheme (themeFile()); return themes()[(size_t) i]; }

/** Tamano de la ventana elegido por el usuario; 1 es el normal. */
inline juce::File sizeFile() { return themeFile().getSiblingFile ("size.txt"); }
inline float readSize (const juce::File& f) { const float v = f.loadFileAsString().getFloatValue(); return v >= 0.6f && v <= 2.0f ? v : 1.0f; }
inline bool writeSize (const juce::File& f, float v) { return f.getParentDirectory().createDirectory().wasOk() && f.replaceWithText (juce::String (v, 3)); }
/** La escala mas grande que cabe en una pantalla, dejando sitio a la barra del DAW. */
inline float largestFor (juce::Rectangle<int> screen, int w, int h) { return juce::jlimit (0.6f, 2.0f, juce::jmin ((float) screen.getWidth() / (float) w, (float) (screen.getHeight() - 60) / (float) h)); }
} // namespace ui
