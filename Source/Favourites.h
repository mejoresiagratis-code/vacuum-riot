#pragma once
#include <juce_core/juce_core.h>

/** Favoritos del usuario: un archivo de texto comun a todos los proyectos e instancias, una clave por linea. */
class Favourites
{
public:
    explicit Favourites (juce::File f = defaultFile()) : file (std::move (f)) { reload(); }
    static juce::File defaultFile() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Vacuum Riot").getChildFile ("favorites.txt"); }

    static juce::String preset (const juce::String& name)  { return "preset:" + name; }
    static juce::String riff (const juce::String& name)    { return "riff:" + name; }
    static juce::String userFile (const juce::File& f)     { return "file:" + f.getFileName(); }

    /** Otra instancia puede haberlo cambiado: se relee al abrir cada menu y antes de escribir. */
    void reload() { if (file.existsAsFile()) { keys.clear(); keys.addLines (file.loadFileAsString()); keys.removeEmptyStrings(); } else if (saved) keys.clear(); }
    bool has (const juce::String& key) const { return keys.contains (key); }
    /** false si no se pudo guardar; el cambio vale igualmente mientras el plugin siga abierto. */
    bool toggle (const juce::String& key)
    {
        reload();
        if (has (key)) keys.removeString (key); else keys.add (key);
        saved = file.getParentDirectory().createDirectory().wasOk() && file.replaceWithText (keys.joinIntoString ("\n") + "\n");
        return saved;
    }
private:
    juce::File file; juce::StringArray keys; bool saved = true;
};
