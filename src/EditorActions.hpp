#pragma once
#include <Geode/Geode.hpp>
#include "core/Core.hpp"

// Todo lo que modifica el editor. Cada funcion devuelve un mensaje para el usuario.
namespace aleditor {
    constexpr int LAYOUT_LAYER = 98;
    constexpr int DECO_LAYER = 99;

    geode::Result<std::string> generate(al::LayoutOptions options);
    geode::Result<std::string> decorate(al::Style const& style, al::DecoOptions options);
    geode::Result<std::string> removeLayer(int editorLayer);
    geode::Result<std::string> captureStyle();
    geode::Result<std::string> imageToArt(std::filesystem::path const& image, int width);
}
