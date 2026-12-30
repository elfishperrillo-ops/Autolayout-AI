#pragma once

#include <Geode/Geode.hpp>
#include <vector>

#include "LayoutGenerator.hpp"

namespace autolayout {
    using Generated = std::vector<geode::Ref<GameObject>>;

    // Inserta el layout después del último objeto existente
    void insertLayout(EditorUI* ui, Layout const& layout, Generated& generated);
    // Borra solo lo que insertó el generador; devuelve cuántos objetos quitó
    int removeGenerated(EditorUI* ui, Generated& generated);
}
