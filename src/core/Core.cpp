#include "Core.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <set>
#include <utility>

namespace al {
namespace {
    constexpr float B = 30.f;

    int rnd(std::mt19937& g, int a, int b) { return a + static_cast<int>(g() % (b - a + 1)); }
    float noise(std::mt19937& g, float amount) {
        return amount <= 0 ? 0.f : (static_cast<int>(g() % 2001) - 1000) / 1000.f * amount;
    }
    std::string num(float v) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.2f", v);
        return buf;
    }
    std::string kv(int key, float v) { return "," + std::to_string(key) + "," + num(v); }
    std::string kv(int key, int v) { return "," + std::to_string(key) + "," + std::to_string(v); }

    std::string object(int id, float x, float y, int layer, std::string const& extra = "") {
        return "1," + std::to_string(id) + kv(2, x) + kv(3, y) + kv(20, layer) + extra + ";";
    }

    std::string colorTrigger(int channel, Rgb c, bool blend, int layer, float y) {
        return object(899, 0, y, layer,
            kv(7, c.r) + kv(8, c.g) + kv(9, c.b) + kv(10, 0) + kv(23, channel) +
            kv(35, 1) + (blend ? kv(17, 1) : ""));
    }
}

bool isHazard(int id) {
    static std::set<int> const ids{8, 9, 39, 61, 88, 89, 98, 103, 392};
    return ids.count(id) > 0;
}

bool isSolid(int id) {
    static std::set<int> const ids{1, 2, 3, 4, 5, 6, 7, 40, 62, 63, 64, 65, 66, 68};
    return ids.count(id) > 0;
}

std::vector<Obj> generateLayout(LayoutOptions const& o) {
    std::mt19937 g(o.seed);
    std::vector<Obj> out;
    int const d = std::clamp(o.difficulty, 0, 5);
    int const rest[] = {8, 7, 6, 5, 5, 4};
    int const spikes[] = {1, 2, 2, 3, 3, 3};
    float const length = 2400.f + 1500.f * std::clamp(o.length, 0, 4);
    float const end = o.startX + length;
    float x = std::round(o.startX / B) * B + 15.f;

    auto add = [&](int id, float px, float py) { out.push_back({id, px, py}); };
    auto column = [&](float px, int from, int to) {
        for (int h = from; h < to; ++h) add(1, px, 15 + h * B);
    };

    bool shipDone = !o.ship;
    while (x < end) {
        if (!shipDone && x > o.startX + length * .45f) {
            shipDone = true;
            int const gaps[] = {6, 6, 5, 5, 4, 4};
            int const gap = gaps[d];
            add(13, x, 45);                     // portal de nave
            x += 8 * B;
            int floor = 1;
            for (int i = 0; i < 6 + d; ++i) {
                floor = std::clamp(floor + rnd(g, -1, 1), 0, 10 - gap);
                for (int w = 0; w < 2; ++w) {
                    column(x + w * B, 0, floor);
                    column(x + w * B, floor + gap, 10);
                }
                x += 7 * B;
            }
            // salida: hueco de 3 bloques con el portal de cubo dentro
            column(x, 0, floor);
            column(x, floor + 3, 10);
            add(12, x, floor * B + 45);
            x += 10 * B;
            continue;
        }

        int const pattern = rnd(g, 0, d >= 3 ? 3 : (d >= 1 ? 2 : 1));
        if (pattern == 0) {                      // picos
            int const n = rnd(g, 1, spikes[d]);
            for (int i = 0; i < n; ++i) add(8, x + i * B, 15);
            x += n * B;
        } else if (pattern == 1) {               // plataforma
            int const len = rnd(g, d >= 4 ? 7 : 4, 8);
            for (int i = 0; i < len; ++i) add(1, x + i * B, 15);
            if (d >= 4 && len >= 8) add(8, x + 5 * B, 45);
            x += len * B;
        } else if (pattern == 2) {               // escalera
            int const steps = rnd(g, 2, d >= 3 ? 3 : 2);
            for (int s = 0; s < steps; ++s)
                for (int i = 0; i < 3; ++i) column(x + (s * 3 + i) * B, 0, s + 1);
            x += steps * 3 * B;
        } else {                                 // plataformas sobre picos
            int const count = rnd(g, 2, 3);
            for (int p = 0; p < count; ++p) {
                for (int i = 0; i < 2; ++i) add(1, x + i * B, 15);
                x += 2 * B;
                if (p + 1 < count) {
                    add(8, x, 15);
                    add(8, x + B, 15);
                    x += 2 * B;
                }
            }
        }
        x += rest[d] * B;
    }
    return out;
}

std::string layoutString(std::vector<Obj> const& layout, int editorLayer) {
    std::string s;
    for (auto const& o : layout) s += object(o.id, o.x, o.y, editorLayer);
    return s;
}

std::string decorate(std::vector<Obj> const& layout, Style const& st, DecoOptions const& o) {
    if (layout.empty()) return "";
    std::mt19937 g(o.seed);
    int const layer = o.editorLayer;
    int const firstChannel = 900, group = 990;

    std::set<std::pair<int, int>> solid;
    auto key = [](float x, float y) {
        return std::make_pair(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)));
    };
    float minX = layout.front().x, maxX = minX;
    for (auto const& obj : layout) {
        minX = std::min(minX, obj.x);
        maxX = std::max(maxX, obj.x);
        if (isSolid(obj.id)) solid.insert(key(obj.x, obj.y));
    }

    std::string s;
    s += colorTrigger(1000, st.bg, false, layer, 915);
    s += colorTrigger(1001, st.ground, false, layer, 885);
    s += colorTrigger(1002, st.line, false, layer, 855);
    s += colorTrigger(1004, st.obj, false, layer, 825);
    for (int i = 0; i < 3; ++i)
        s += colorTrigger(firstChannel + i, st.channels[i], i == GLOW, layer, 795 - i * 30);

    auto put = [&](Piece const& p, float x, float y) {
        float const scale = std::max(.1f, p.scale + noise(g, p.jitter * .01f));
        std::string extra = kv(121, 1) + kv(24, p.z);   // 121 = sin colisión (No Touch)
        if (scale != 1.f) extra += kv(32, scale);
        if (p.rot != 0) extra += kv(6, p.rot);
        if (p.channel != KEEP) extra += kv(21, firstChannel + p.channel) + kv(22, firstChannel + p.channel);
        if (o.animation == Animation::Float && p.z < 0) extra += kv(57, group);
        s += object(p.id, x, y, layer, extra);
    };

    for (auto const& p : st.pieces) {
        if (p.anchor == Anchor::Repeat) {
            float const step = std::max(30.f, p.every * (p.z < 0 ? 2.f / std::clamp(o.density, 1, 3) : 1.f));
            for (float x = minX - 150; x <= maxX + 150; x += step)
                put(p, x + noise(g, p.jitter), p.dy + noise(g, p.jitter));
            continue;
        }
        for (auto const& obj : layout) {
            bool const isBlock = isSolid(obj.id);
            bool match = false;
            if (p.anchor == Anchor::Block) match = isBlock;
            else if (p.anchor == Anchor::Spike) match = isHazard(obj.id);
            else if (p.anchor == Anchor::Top) match = isBlock && !solid.count(key(obj.x, obj.y + B));
            else if (p.anchor == Anchor::Bottom)
                match = isBlock && obj.y > B && !solid.count(key(obj.x, obj.y - B));
            if (match) put(p, obj.x + p.dx, obj.y + p.dy);
        }
    }

    // Animación elegida
    float const start = std::max(0.f, minX - 300);
    int const enter = o.animation == Animation::Fade ? 22
        : o.animation == Animation::FromBottom ? 23
        : o.animation == Animation::FromTop ? 24
        : o.animation == Animation::Grow ? 27 : 0;
    if (enter) s += object(enter, start, 705, layer);
    if (o.animation == Animation::Pulse) {
        for (float x = start; x <= maxX; x += 156)
            s += object(1006, x, 675, layer,
                kv(7, 255) + kv(8, 255) + kv(9, 255) + kv(45, .05f) + kv(46, .05f) +
                kv(47, .35f) + kv(51, firstChannel + GLOW) + kv(52, 0));
    }
    if (o.animation == Animation::Float) {
        int i = 0;
        for (float x = start; x <= maxX; x += 312, ++i)
            s += object(901, x, 645, layer,
                kv(28, 0) + kv(29, i % 2 ? -10 : 10) + kv(10, 1) + kv(30, 1) + kv(51, group));
    }
    return s;
}

std::vector<Style> builtinStyles() {
    Style red;
    red.name = "Infierno rojo";
    red.bg = {48, 0, 0};
    red.ground = {18, 0, 0};
    red.line = {200, 20, 10};
    red.obj = {255, 60, 40};
    red.channels = {{{14, 0, 0}, {105, 6, 2}, {255, 25, 0}}};
    red.pieces = {
        // anchor, id, dx, dy, scale, rot, z, canal, cada, variacion
        {Anchor::Block, 1, 0, 0, .55f, 0, 3, ACCENT},
        {Anchor::Top, 503, 0, 18, 1, 0, -1, GLOW},
        {Anchor::Bottom, 8, 0, -27, .8f, 180, -1, DARK},
        {Anchor::Spike, 503, 0, 12, 1.4f, 0, -1, GLOW},
        {Anchor::Repeat, 1, 0, 60, 3.2f, 45, -3, DARK, 150, 25},
        {Anchor::Repeat, 1, 0, 150, 2.4f, 40, -3, DARK, 180, 30},
        {Anchor::Repeat, 85, 0, 165, 1.6f, 0, -1, ACCENT, 390, 45},
        {Anchor::Repeat, 8, 0, 300, 3.4f, 180, -1, DARK, 135, 30},
        {Anchor::Repeat, 8, 0, 6, .7f, 0, 3, DARK, 45, 6},
    };

    Style ice;
    ice.name = "Hielo azul";
    ice.bg = {2, 14, 42};
    ice.ground = {4, 20, 55};
    ice.line = {120, 220, 255};
    ice.obj = {210, 245, 255};
    ice.channels = {{{8, 40, 80}, {0, 120, 255}, {90, 210, 255}}};
    ice.pieces = {
        {Anchor::Block, 1, 0, 0, .5f, 45, 3, ACCENT},
        {Anchor::Block, 503, 0, 0, 1.5f, 0, -1, GLOW},
        {Anchor::Top, 503, 0, 18, 1, 0, 3, GLOW},
        {Anchor::Spike, 503, 0, 12, 1.6f, 0, -1, GLOW},
        {Anchor::Repeat, 8, 0, 90, 2.6f, 90, -3, DARK, 90, 8},
        {Anchor::Repeat, 8, 0, 195, 2.6f, 270, -3, DARK, 90, 8},
        {Anchor::Repeat, 86, 0, 190, 1.2f, 0, -1, ACCENT, 270, 50},
        {Anchor::Repeat, 8, 0, 8, .8f, 15, 3, GLOW, 30, 7},
        {Anchor::Repeat, 8, 0, 4, .6f, -30, 3, ACCENT, 36, 6},
    };
    return {red, ice};
}

Style mixStyles(Style const& colors, Style const& pieces) {
    Style s = colors;
    s.pieces = pieces.pieces;
    s.name = "Mezcla " + colors.name + " + " + pieces.name;
    if (s.name.size() > 40) s.name.resize(40);
    return s;
}

}
