#include "EditorInserter.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_set>

using namespace geode::prelude;

namespace autolayout {
    // En el editor, el suelo está a 90 unidades del origen
    constexpr float GROUND_Y = 90.f;

    InsertJob startInsert(EditorUI* ui, Layout layout) {
        float lastX = 0.f;
        for (auto object : CCArrayExt<GameObject*>(ui->m_editorLayer->m_objects)) {
            lastX = std::max(lastX, object->getPositionX());
        }
        // De izquierda a derecha: si se cancela, queda un tramo continuo
        std::stable_sort(layout.items.begin(), layout.items.end(),
            [](Item const& a, Item const& b) { return a.column < b.column; });

        ui->deselectAll();
        InsertJob job;
        job.layout = std::move(layout);
        job.offset = std::ceil(lastX / CELL) * CELL;
        return job;
    }

    void insertBatch(EditorUI* ui, InsertJob& job, Generated& generated, std::size_t amount) {
        std::size_t end = std::min(job.next + amount, job.layout.items.size());
        for (; job.next < end; ++job.next) {
            auto const& item = job.layout.items[job.next];
            CCPoint position = {
                job.offset + item.column * CELL + CELL / 2.f,
                GROUND_Y + item.row * CELL + CELL / 2.f
            };
            if (auto object = ui->m_editorLayer->createObject(item.id, position, true)) {
                generated.push_back(object);
            }
        }
        if (!job.active()) ui->updateButtons();
    }

    int removeGenerated(EditorUI* ui, Generated& generated) {
        auto editor = ui->m_editorLayer;
        int removed = 0;

        std::unordered_set<GameObject*> present;
        for (auto object : CCArrayExt<GameObject*>(editor->m_objects)) {
            present.insert(object);
        }

        ui->deselectAll();
        for (auto const& object : generated) {
            // Se omiten los que el usuario ya borró a mano
            if (present.contains(object.data())) {
                editor->removeObject(object.data(), true);
                ++removed;
            }
        }
        generated.clear();
        ui->updateButtons();
        return removed;
    }
}
