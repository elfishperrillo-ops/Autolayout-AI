#pragma once
#include <Geode/Geode.hpp>
#include "core/Core.hpp"
#include "core/Art.hpp"

// Todo lo que modifica el editor. Cada funcion devuelve un mensaje para el usuario.
namespace aleditor {
    constexpr int LAYOUT_LAYER = 98;
    constexpr int DECO_LAYER = 99;

    geode::Result<std::string> generate(al::LayoutOptions options);
    geode::Result<std::string> decorate(al::Style const& style, al::DecoOptions options);
    geode::Result<std::string> removeLayer(int editorLayer);
    geode::Result<std::string> captureStyle();
    geode::Result<std::string> placeArt(std::vector<al::Raster> const& frames, float fps);
    geode::Result<std::string> addEffects(al::EffectOptions options);

    constexpr int ART_LAYER = 97;
    constexpr int EFFECT_LAYER = 96;
    constexpr int MAX_OBJECTS = 10000;
}
