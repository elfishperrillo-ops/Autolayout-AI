#pragma once

#include <Geode/Geode.hpp>
#include <cstddef>
#include <vector>

#include "LayoutGenerator.hpp"

namespace autolayout {
    using Generated = std::vector<geode::Ref<GameObject>>;

    // Inserción por tandas para no congelar el juego
    struct InsertJob {
        Layout layout;
        std::size_t next = 0;
        float offset = 0.f;

        bool active() const { return next < layout.items.size(); }
    };

    InsertJob startInsert(EditorUI* ui, Layout layout);
    void insertBatch(EditorUI* ui, InsertJob& job, Generated& generated, std::size_t amount);
    // Borra solo lo que insertó el generador; devuelve cuántos objetos quitó
    int removeGenerated(EditorUI* ui, Generated& generated);
}
