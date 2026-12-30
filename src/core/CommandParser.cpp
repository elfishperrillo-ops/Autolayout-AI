#include "CommandParser.hpp"

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <sstream>

namespace autolayout {
    Command parseCommand(std::string const& text) {
        std::string clean;
        for (unsigned char c : text) {
            clean += std::isalnum(c) ? static_cast<char>(std::tolower(c)) : ' ';
        }

        Command command;
        bool cube = false, ship = false;
        std::istringstream stream(clean);
        std::string word;

        while (stream >> word) {
            auto is = [&word](std::initializer_list<char const*> list) {
                return std::any_of(list.begin(), list.end(), [&](char const* w) { return word == w; });
            };
            if (is({"facil", "easy"})) command.difficulty = 0;
            else if (is({"normal", "medio", "medium"})) command.difficulty = 1;
            else if (is({"dificil", "hard"})) command.difficulty = 2;
            else if (is({"pocos", "few"})) command.density = 0;
            else if (is({"muchos", "many"})) command.density = 2;
            else if (is({"cube", "cubo"})) cube = true;
            else if (is({"ship", "nave"})) ship = true;
            else if (is({"borra", "borrar", "delete"})) command.remove = true;
            else if (is({"regenera", "regenerar", "otro", "regenerate"})) command.regenerate = true;
            else if (is({"cancela", "cancelar", "cancel"})) command.cancel = true;
            else if (is({"genera", "generar", "crea", "crear", "layout", "generate"})) {}
            else if (is({"wave", "ball", "bola", "ufo", "robot", "spider", "arana", "swing"})) command.unsupported = true;
            else if (std::isdigit(static_cast<unsigned char>(word[0]))) {
                int value = 0;
                for (char c : word) {
                    if (!std::isdigit(static_cast<unsigned char>(c)) || value > 100000) break;
                    value = value * 10 + (c - '0');
                }
                command.seconds = std::clamp(value, 10, 3600);
            }
            else continue;
            command.understood = true;
        }

        if (cube && ship) command.mode = 2;
        else if (ship) command.mode = 1;
        else if (cube) command.mode = 0;
        return command;
    }
}
