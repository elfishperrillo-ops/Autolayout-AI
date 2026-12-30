#include "EditorActions.hpp"
#include "StyleStore.hpp"

#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/utils/string.hpp>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <map>
#include <set>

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
    Result<std::string> generate(al::LayoutOptions options) {
        auto lel = LevelEditorLayer::get();
        if (!lel) return Err(NO_EDITOR);

        // Se genera despues de lo que ya existe para no encimar nada
        float last = 0;
        for (auto obj : objects(lel)) last = std::max(last, obj->getPositionX());
        options.startX = std::max(465.f, last + 300.f);

        auto count = insert(lel, al::layoutString(al::generateLayout(options), LAYOUT_LAYER));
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

    Result<std::string> imageToArt(std::filesystem::path const& path, int width) {
        auto lel = LevelEditorLayer::get();
        if (!lel) return Err(NO_EDITOR);

        auto ext = utils::string::toLower(path.extension().string());
        if (ext != ".png" && ext != ".jpg" && ext != ".jpeg") return Err("Usa una imagen PNG o JPG");

        auto image = new CCImage();
        auto format = ext == ".png" ? CCImage::kFmtPng : CCImage::kFmtJpg;
        if (!image->initWithImageFile(path.string().c_str(), format)) {
            image->release();
            return Err("No se pudo leer la imagen");
        }

        int const w = image->getWidth(), h = image->getHeight();
        int const step = image->hasAlpha() ? 4 : 3;
        auto const data = image->getData();
        if (!data || w <= 0 || h <= 0) {
            image->release();
            return Err("Imagen vacia");
        }
        int const cols = std::min(width, w);
        int const rows = std::clamp(cols * h / w, 1, 96);

        // Reducir a pocos tonos y quedarse con los 16 mas usados
        struct Pixel { int x, y, r, g, b; };
        std::vector<Pixel> pixels;
        std::map<int, int> histogram;
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < cols; ++x) {
                auto p = data + (static_cast<size_t>(y * h / rows) * w + x * w / cols) * step;
                if (step == 4 && p[3] < 128) continue;
                Pixel px{x, y, p[0] / 64 * 64 + 32, p[1] / 64 * 64 + 32, p[2] / 64 * 64 + 32};
                pixels.push_back(px);
                ++histogram[px.r << 16 | px.g << 8 | px.b];
            }
        }
        image->release();
        if (pixels.empty()) return Err("La imagen es totalmente transparente");

        std::vector<std::pair<int, int>> ranked;
        for (auto const& [rgb, n] : histogram) ranked.push_back({n, rgb});
        std::sort(ranked.rbegin(), ranked.rend());
        if (ranked.size() > 16) ranked.resize(16);

        float startX = 465;
        for (auto obj : objects(lel)) startX = std::max(startX, obj->getPositionX() + 300);

        std::string out;
        for (size_t i = 0; i < ranked.size(); ++i) {
            int const rgb = ranked[i].second;
            out += fmt::format("1,899,2,0,3,{},20,{},7,{},8,{},9,{},10,0,23,{},35,1;",
                795 - static_cast<int>(i) * 30, DECO_LAYER,
                rgb >> 16, (rgb >> 8) & 255, rgb & 255, 920 + i);
        }
        constexpr float SIZE = 7.5f;   // objeto 917 = 1/16 de bloque
        for (auto const& px : pixels) {
            size_t best = 0;
            int bestDistance = 1 << 30;
            for (size_t i = 0; i < ranked.size(); ++i) {
                int const c = ranked[i].second;
                int const dr = px.r - (c >> 16), dg = px.g - ((c >> 8) & 255), db = px.b - (c & 255);
                int const distance = dr * dr + dg * dg + db * db;
                if (distance < bestDistance) { best = i; bestDistance = distance; }
            }
            out += fmt::format("1,917,2,{},3,{},20,{},121,1,21,{},22,{};",
                startX + px.x * SIZE, 45 + (rows - 1 - px.y) * SIZE, DECO_LAYER, 920 + best, 920 + best);
        }
        auto count = insert(lel, out);
        if (!count) return Err("El editor no acepto los objetos");
        return Ok(fmt::format("Arte creado: {}x{} pixeles", cols, rows));
    }
}
