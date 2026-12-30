#include "EditorInserter.hpp"

#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace autolayout {
    // En el editor, el suelo está a 90 unidades del origen
    constexpr float GROUND_Y = 90.f;

    void insertLayout(EditorUI* ui, Layout const& layout, Generated& generated) {
        auto editor = ui->m_editorLayer;

        float lastX = 0.f;
        for (auto object : CCArrayExt<GameObject*>(editor->m_objects)) {
            lastX = std::max(lastX, object->getPositionX());
        }
        // Si ya hay objetos, se empieza después de ellos
        float offset = std::ceil(lastX / CELL) * CELL;

        ui->deselectAll();
        for (auto const& item : layout.items) {
            CCPoint position = {
                offset + item.column * CELL + CELL / 2.f,
                GROUND_Y + item.row * CELL + CELL / 2.f
            };
            if (auto object = editor->createObject(item.id, position, true)) {
                generated.push_back(object);
            }
        }
        ui->updateButtons();
    }

    int removeGenerated(EditorUI* ui, Generated& generated) {
        auto editor = ui->m_editorLayer;
        int removed = 0;

        ui->deselectAll();
        for (auto const& object : generated) {
            // Se omiten los que el usuario ya borró a mano
            if (editor->m_objects->containsObject(object.data())) {
                editor->removeObject(object.data(), true);
                ++removed;
            }
        }
        generated.clear();
        ui->updateButtons();
        return removed;
    }
}
