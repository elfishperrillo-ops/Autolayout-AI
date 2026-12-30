#pragma once
#include <Geode/Geode.hpp>
#include "core/Core.hpp"

// Estilos integrados + los que sube el usuario (JSON en la carpeta del mod)
namespace alstore {
    std::vector<al::Style> all();
    al::Style active();
    void setActive(std::string const& name);
    bool isBuiltin(std::string const& name);
    geode::Result<std::string> importJson(std::string const& json);  // devuelve el nombre
    geode::Result<> save(al::Style const& style);
    void remove(std::string const& name);
    std::string toJson(al::Style const& style);
}
