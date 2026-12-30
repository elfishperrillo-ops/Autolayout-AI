#include "../src/core/Core.hpp"
#include <cassert>
#include <cstdio>
#include <algorithm>
using namespace al;
int main() {
    auto styles = builtinStyles();
    for (int d = 0; d < 6; ++d)
        for (int len = 0; len < 5; ++len)
            for (unsigned seed = 1; seed < 200; ++seed) {
                LayoutOptions o; o.difficulty = d; o.length = len; o.seed = seed; o.ship = seed % 2; o.ufo = seed % 3;
                auto l = generateLayout(o);
                assert(!l.empty());
                for (size_t i = 0; i < l.size(); ++i) assert(l[i].x >= 465 && l[i].y >= 0);
                for (size_t i = 0; i < l.size(); ++i)        // sin objetos superpuestos
                    for (size_t j = i + 1; j < std::min(l.size(), i + 40); ++j)
                        assert(!(l[i].x == l[j].x && l[i].y == l[j].y && l[i].id == l[j].id));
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
    DecoOptions lim; lim.maxObjects = 500;
    auto s = decorate(l, styles[0], lim);
    assert(std::count(s.begin(), s.end(), ';') <= 500 + 12);
    assert(decorate({}, styles[0], {}).empty());
    puts("OK");
}
