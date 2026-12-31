#include "EditorActions.hpp"
#include "StyleStore.hpp"

#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/utils/string.hpp>
#include <algorithm>
#include <cmath>
#include <ctime>

using namespace geode::prelude;

namespace {
    // El editor dibuja los objetos 90 unidades mas arriba que en el string de nivel
    constexpr float EDITOR_Y = 90.f;
    char const* const NO_EDITOR = "Abre un nivel en el editor y vuelve a intentarlo";

    std::vector<GameObject*> objects(LevelEditorLayer* lel) {
        std::vector<GameObject*> out;
        for (auto obj : CCArrayExt<GameObject*>(lel->m_objects)) out.push_back(obj);
        return out;
    }

    bool isLayoutObject(int id) {
        return al::isSolid(id) || al::isHazard(id);
    }

    size_t insert(LevelEditorLayer* lel, std::string const& data) {
        auto created = lel->createObjectsFromString(data, true, true);
        return created ? created->count() : 0;
    }
}

namespace aleditor {
    Result<std::string> placeLayout(al::Layout const& layout) {
        auto lel = LevelEditorLayer::get();
        if (!lel) return Err(NO_EDITOR);
        if (layout.objects.empty()) return Err("No hay layout que colocar");

        // Se pone despues de lo que ya existe para no encimar nada
        float last = 0;
        for (auto obj : objects(lel)) last = std::max(last, obj->getPositionX());
        float const shift = std::round((std::max(465.f, last + 300.f) - 465.f) / 30.f) * 30.f;
        auto moved = layout.objects;
        for (auto& ob : moved) ob.x += shift;

        auto count = insert(lel, al::layoutString(moved, LAYOUT_LAYER));
        if (!count) return Err("El editor no acepto los objetos");
        return Ok(fmt::format("Layout creado: {} objetos (capa {})", count, LAYOUT_LAYER));
    }

    Result<std::string> decorate(al::Style const& style, al::DecoOptions options) {
        auto lel = LevelEditorLayer::get();
        if (!lel) return Err(NO_EDITOR);

        std::vector<al::Obj> layout;
        std::vector<GameObject*> old;
        for (auto obj : objects(lel)) {
            if (obj->m_editorLayer == DECO_LAYER) old.push_back(obj);
            else if (isLayoutObject(obj->m_objectID))
                layout.push_back({obj->m_objectID, obj->getPositionX(), obj->getPositionY() - EDITOR_Y,
                    obj->getRotation()});
        }
        if (layout.empty()) return Err("No hay bloques ni picos que decorar");

        // La decoracion anterior se reemplaza, no se acumula
        for (auto obj : old) lel->removeObject(obj, true);

        options.editorLayer = DECO_LAYER;
        auto count = insert(lel, al::decorate(layout, style, options));
        if (!count) return Err("El editor no acepto la decoracion");
        return Ok(fmt::format("{}: {} objetos (capa {})", style.name, count, DECO_LAYER));
    }

    Result<std::string> removeLayer(int layer) {
        auto lel = LevelEditorLayer::get();
        if (!lel) return Err(NO_EDITOR);
        std::vector<GameObject*> found;
        for (auto obj : objects(lel))
            if (obj->m_editorLayer == layer) found.push_back(obj);
        if (found.empty()) return Err("No hay nada que borrar");
        if (lel->m_editorUI) lel->m_editorUI->deselectAll();
        for (auto obj : found) lel->removeObject(obj, true);
        return Ok(fmt::format("{} objetos borrados", found.size()));
    }

    // El usuario selecciona un bloque normal (ID 1) y su decoracion alrededor
    Result<std::string> captureStyle() {
        auto lel = LevelEditorLayer::get();
        if (!lel || !lel->m_editorUI) return Err(NO_EDITOR);
        auto selected = lel->m_editorUI->getSelectedObjects();
        if (!selected || selected->count() < 2)
            return Err("Selecciona un bloque normal y la decoracion que lo rodea");

        GameObject* base = nullptr;
        for (auto obj : CCArrayExt<GameObject*>(selected)) {
            if (obj->m_objectID != 1) continue;
            if (base) return Err("Selecciona solo UN bloque normal como base");
            base = obj;
        }
        if (!base) return Err("Falta el bloque normal que sirve de base");

        auto style = alstore::active();
        style.name = fmt::format("Mi estilo {}", static_cast<long long>(std::time(nullptr)) % 100000);
        style.pieces.clear();
        style.scene = 0;
        for (auto obj : CCArrayExt<GameObject*>(selected)) {
            if (obj == base || style.pieces.size() >= 80) continue;
            al::Piece p;
            p.anchor = al::Anchor::Block;
            p.id = obj->m_objectID;
            p.dx = obj->getPositionX() - base->getPositionX();
            p.dy = obj->getPositionY() - base->getPositionY();
            p.scale = std::abs(obj->getScaleX());
            p.rot = obj->getRotation();
            p.channel = al::KEEP;
            style.pieces.push_back(p);
        }
        GEODE_UNWRAP(alstore::save(style));
        alstore::setActive(style.name);
        return Ok(fmt::format("Guardado como {}", style.name));
    }

    // Pone el dibujo en el centro de lo que se esta viendo en el editor
    Result<std::string> placeArt(std::vector<al::Raster> const& frames, float fps, float cell) {
        auto lel = LevelEditorLayer::get();
        if (!lel) return Err(NO_EDITOR);
        if (frames.empty() || frames.front().blank()) return Err("No hay nada que colocar");

        auto layer = lel->m_objectLayer;
        auto win = CCDirector::get()->getWinSize();
        float const zoom = layer->getScale() > 0 ? layer->getScale() : 1.f;
        float const cx = (win.width / 2.f - layer->getPositionX()) / zoom;
        float const cy = (win.height / 2.f - layer->getPositionY()) / zoom - EDITOR_Y;

        al::Placement place;
        place.layer = ART_LAYER;
        place.fps = fps;
        place.cell = cell;
        place.x = std::max(15.f, std::round((cx - frames.front().w * cell / 2.f) / 15.f) * 15.f);
        place.y = std::max(0.f, std::round((cy - frames.front().h * cell / 2.f) / 15.f) * 15.f);
        if (frames.size() > 1) {
            // cada animacion usa sus propios grupos
            int next = static_cast<int>(Mod::get()->getSavedValue<int64_t>("next-group", 9000));
            if (next < 9000 || next + static_cast<int>(frames.size()) > 9900) next = 9000;
            place.firstGroup = next;
            Mod::get()->setSavedValue<int64_t>("next-group", next + static_cast<int64_t>(frames.size()));
        }
        auto count = insert(lel, al::artString(frames, place));
        if (!count) return Err("El editor no acepto los objetos");
        return Ok(fmt::format("Listo: {} objetos{}", count, frames.size() > 1 ? " (animado)" : ""));
    }

    Result<std::string> addEffects(al::EffectOptions options) {
        auto lel = LevelEditorLayer::get();
        if (!lel) return Err(NO_EDITOR);
        std::vector<GameObject*> old;
        float last = 0;
        for (auto obj : objects(lel)) {
            if (obj->m_editorLayer == EFFECT_LAYER) old.push_back(obj);
            else last = std::max(last, obj->getPositionX());
        }
        for (auto obj : old) lel->removeObject(obj, true);
        options.layer = EFFECT_LAYER;
        options.startX = 0;
        options.endX = std::max(3000.f, last);
        auto count = insert(lel, al::effectString(options));
        if (!count) return Err("El editor no acepto los triggers");
        return Ok(fmt::format("Efectos puestos: {} objetos", count));
    }
}
