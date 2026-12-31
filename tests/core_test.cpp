#include "../src/core/Core.hpp"
#include <cassert>
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>
using namespace al;
int main() {
    auto styles = builtinStyles();
    for (int d = 0; d < 6; ++d)
        for (int len = 0; len < 5; ++len)
            for (unsigned seed = 1; seed < 41; ++seed) {
                LayoutOptions o; o.difficulty = d; o.length = len; o.seed = seed; o.theme = seed % 4;
                o.ship = seed % 2; o.ufo = seed % 3 == 0; o.wave = seed % 5 < 2; o.orbs = seed % 7 != 0;
                auto l = buildLayout(o);
                assert(!l.objects.empty() && !l.path.empty());
                std::set<std::tuple<int, float, float>> unique;
                for (auto const& ob : l.objects) {
                    assert(ob.x >= 465 && ob.y >= 0);
                    assert(unique.insert({ob.id, ob.x, ob.y}).second);   // sin superpuestos
                }
                // la ruta llega al final, sin huecos y sin tocar peligros ni bloques
                assert(l.path.back().x > l.end - 90);
                for (size_t i = 1; i < l.path.size(); ++i) assert(l.path[i].x - l.path[i - 1].x < 80);
                for (auto const& p : l.path)
                    for (auto const& ob : l.objects) {
                        float const dx = std::abs(ob.x - p.x), dy = std::abs(ob.y - p.y);
                        if (ob.id == 8) assert(!(dx < 15 && dy < 17));
                        if (ob.id == 1) assert(!(dx < 18 && dy < 18));
                    }
            }
    LayoutOptions o; o.length = 4; o.ship = true;
    auto l = generateLayout(o);
    for (auto const& st : styles)
        for (int a = 0; a < int(Animation::Count); ++a) {
            DecoOptions d; d.animation = Animation(a);
            auto s = decorate(l, st, d);
            assert(!s.empty() && s.back() == ';');
            std::printf("%s anim %d: %zu layout, %ld objetos deco\n", st.name.c_str(), a, l.size(),
                (long)std::count(s.begin(), s.end(), ';'));
        }
    for (auto const& st : styles)
        if (st.scene) {
            auto prims = buildScene(l, st.scene, 3, 3);
            int const inks = static_cast<int>(sceneInks(st).size());
            assert(prims.size() > 500);
            for (auto const& p : prims) {
                assert(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.rot));
                assert(p.sx > 0 && p.sy > 0 && p.ink >= 0 && p.ink < inks);
            }
        }
    DecoOptions lim; lim.maxObjects = 500;
    auto s = decorate(l, styles[0], lim);
    assert(std::count(s.begin(), s.end(), ';') <= 500 + 20);
    assert(decorate({}, styles[0], {}).empty());
    puts("OK");
}
