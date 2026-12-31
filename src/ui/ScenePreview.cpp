#include "ScenePreview.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

using namespace cocos2d;

namespace {
    constexpr float WORLD_H = 340.f, VIEW_X = 600.f, VIEW_Y = -5.f;

    std::vector<al::Prim> const& demoScene(int scene, int density) {
        static std::map<int, std::vector<al::Prim>> cache;
        auto& prims = cache[scene * 10 + density];
        if (!prims.empty()) return prims;
        std::vector<al::Obj> layout;
        for (int i = 0; i < 90; ++i) {
            float const x = 465.f + i * 30.f;
            if (i % 14 < 6 && i > 2) layout.push_back({1, x, 15.f, 0.f});
            if (i % 14 == 9) layout.push_back({8, x, 15.f, 0.f});
        }
        prims = al::buildScene(layout, scene, 5u, density);
        std::stable_sort(prims.begin(), prims.end(), [](al::Prim const& a, al::Prim const& b) {
            return a.z != b.z ? a.z < b.z : a.order < b.order;
        });
        return prims;
    }

    // Pinta poligonos convexos recortados a la caja. Alfa premultiplicado:
    // asi la misma capa mezcla colores normales y luces aditivas.
    struct Painter {
        CCDrawNode* node;
        float w, h;
        std::vector<CCPoint> a, b;

        void cut(int side) {
            auto inside = [&](CCPoint const& p) {
                return side == 0 ? p.x >= 0 : side == 1 ? p.x <= w : side == 2 ? p.y >= 0 : p.y <= h;
            };
            float const limit = side == 1 ? w : side == 3 ? h : 0.f;
            b.clear();
            for (size_t i = 0; i < a.size(); ++i) {
                CCPoint const p = a[i], q = a[(i + 1) % a.size()];
                if (inside(p)) b.push_back(p);
                if (inside(p) != inside(q)) {
                    float const t = side < 2 ? (limit - p.x) / (q.x - p.x) : (limit - p.y) / (q.y - p.y);
                    b.push_back(ccp(p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t));
                }
            }
            a.swap(b);
        }

        void draw(ccColor4F const& color) {
            for (int side = 0; side < 4 && !a.empty(); ++side) this->cut(side);
            b.clear();
            for (auto const& p : a)   // sin puntos repetidos
                if (b.empty() || std::abs(p.x - b.back().x) + std::abs(p.y - b.back().y) > .05f) b.push_back(p);
            if (b.size() > 1 && std::abs(b[0].x - b.back().x) + std::abs(b[0].y - b.back().y) <= .05f) b.pop_back();
            if (b.size() < 3) return;
            node->drawPolygon(b.data(), static_cast<unsigned int>(b.size()), color, 0.f, {0, 0, 0, 0});
        }
    };

    ccColor4F premultiplied(al::Rgb c, float alpha, bool light) {
        return {c.r / 255.f * alpha, c.g / 255.f * alpha, c.b / 255.f * alpha, light ? 0.f : alpha};
    }
}

CCDrawNode* ui::scenePreview(al::Style const& style, CCSize size, int density) {
    auto node = CCDrawNode::create();
    node->setBlendFunc({GL_ONE, GL_ONE_MINUS_SRC_ALPHA});
    Painter paint{node, size.width, size.height, {}, {}};
    float const scale = size.height / WORLD_H;

    paint.a = {ccp(0, 0), ccp(size.width, 0), ccp(size.width, size.height), ccp(0, size.height)};
    paint.draw(premultiplied(style.bg, 1.f, false));

    auto const inks = al::sceneInks(style);
    for (auto const& p : demoScene(style.scene, density)) {
        float const cx = (p.x - VIEW_X) * scale, cy = (p.y - VIEW_Y) * scale;
        float const reach = 70.f * std::max(p.sx, p.sy) * scale;
        if (cx + reach < 0 || cx - reach > size.width || p.ink < 0 || p.ink >= static_cast<int>(inks.size())) continue;
        auto const& ink = inks[p.ink];
        float const turn = p.rot * 3.14159265f / 180.f, cs = std::cos(turn), sn = std::sin(turn);
        // GD gira en el sentido del reloj
        auto at = [&](float x, float y) {
            x *= p.sx * scale;
            y *= p.sy * scale;
            return ccp(cx + x * cs + y * sn, cy - x * sn + y * cs);
        };
        auto const color = premultiplied(ink.color, ink.opacity, ink.blend);
        auto quad = [&](float x0, float y0, float x1, float y1) {
            paint.a = {at(x0, y0), at(x1, y0), at(x1, y1), at(x0, y1)};
            paint.draw(color);
        };

        if (p.id == 216) {
            paint.a = {at(-15, -15), at(15, -15), at(0, 15)};
            paint.draw(color);
        } else if (p.id == 467) {
            quad(-15, 13, 15, 15);
            quad(-15, -15, 15, -13);
            quad(-15, -13, -13, 13);
            quad(13, -13, 15, 13);
        } else if (p.id >= 85 && p.id <= 87) {
            float const r = p.id == 85 ? 45.f : p.id == 86 ? 30.f : 16.f;
            for (int k = 0; k < 20; ++k) {   // anillo dentado, triangulo por triangulo
                float const a0 = k * .314159f, a1 = (k + 1) * .314159f;
                float const r0 = k % 2 ? r * .75f : r, r1 = k % 2 ? r : r * .75f;
                paint.a = {at(std::cos(a0) * r * .3f, std::sin(a0) * r * .3f),
                           at(std::cos(a0) * r0, std::sin(a0) * r0), at(std::cos(a1) * r1, std::sin(a1) * r1),
                           at(std::cos(a1) * r * .3f, std::sin(a1) * r * .3f)};
                paint.draw(color);
            }
        } else if (p.id == 1888 || p.id == 1886) {   // brillo: discos suaves encimados
            float const r = p.id == 1888 ? 28.f : 20.f;
            auto const soft = premultiplied(ink.color, ink.opacity * .2f, true);
            for (float ring : {1.f, .68f, .38f}) {
                paint.a.clear();
                for (int k = 0; k < 12; ++k)
                    paint.a.push_back(at(std::cos(k * .523599f) * r * ring, std::sin(k * .523599f) * r * ring));
                paint.draw(soft);
            }
        } else {
            quad(-15, -15, 15, 15);
        }
    }
    return node;
}
