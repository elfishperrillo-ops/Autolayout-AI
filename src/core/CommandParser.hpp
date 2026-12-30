#pragma once

#include <string>

// Interpreta frases por palabras clave. No es inteligencia artificial.
namespace autolayout {
    struct Command {
        bool understood = false;
        bool remove = false;
        bool regenerate = false;
        bool cancel = false;
        bool unsupported = false; // pidió algo que aún no existe
        int difficulty = -1;      // -1 = sin cambios
        int density = -1;
        int seconds = -1;
        int mode = -1;
    };

    Command parseCommand(std::string const& text);
}
