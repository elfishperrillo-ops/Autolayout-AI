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
    static std::set<int> const ids{8, 9, 39, 61, 88, 89, 98, 103, 177, 178, 179, 392, 1705, 1706, 1707};
    return ids.count(id) > 0;
}

bool isSolid(int id) {
    static std::set<int> const ids{1, 2, 3, 4, 5, 6, 7, 40, 62, 63, 64, 65, 66, 68,
        467, 468, 469, 470, 471, 472, 1202, 1203, 1204, 1205, 1208, 1209, 1210};
    return ids.count(id) > 0;
}

std::vector<Obj> generateLayout(LayoutOptions const& o) {
    std::mt19937 g(o.seed);
    std::vector<Obj> out;
    int const d = std::clamp(o.difficulty, 0, 5);
    int const rest[] = {8, 7, 6, 5, 5, 4};
    int const spikes[] = {1, 2, 2, 3, 3, 3};
    float const length = 2700.f + 1500.f * std::clamp(o.length, 0, 4);
    float const end = o.startX + length;
    float x = std::round(o.startX / B) * B + 15.f;
    constexpr int TOP = 10;     // altura del techo en bloques

    auto add = [&](int id, float px, float py, float rot = 0) { out.push_back({id, px, py, rot}); };
    auto column = [&](float px, int from, int to) {
        for (int h = from; h < to; ++h) add(1, px, 15 + h * B);
    };
    // pilar colgante con pico en la punta; "low" es el bloque mas bajo
    auto hanging = [&](float px, int low) {
        column(px, low, TOP);
        add(8, px, 15 + (low - 1) * B, 180);
    };
    auto gear = [&](float px, float py) { add(rnd(g, 0, 1) ? 85 : 86, px, py); };

    // Seccion de vuelo (nave u ovni): pares de pilares con picos en las puntas
    auto flight = [&](int portal) {
        bool const ufo = portal == 111;
        int const gaps[] = {6, 6, 5, 5, 4, 4};
        int const gap = gaps[d] + (ufo ? 1 : 0);   // espacio libre entre puntas
        add(portal, x, 45);
        x += 8 * B;
        int floor = 1;
        for (int i = 0; i < 4 + d / 2; ++i) {
            floor = std::clamp(floor + rnd(g, -1, 1), 0, TOP - gap - 2);
            for (int w = 0; w < 2; ++w) {
                column(x + w * B, 0, floor);
                add(8, x + w * B, 15 + floor * B);
                hanging(x + w * B, floor + gap + 2);
            }
            gear(x + 4.5f * B, i % 2 ? 75 : 225);
            x += (ufo ? 8 : 7) * B;
        }
        // salida: hueco de 3 bloques con el portal de cubo dentro
        column(x, 0, floor);
        column(x, floor + 3, TOP);
        add(12, x, floor * B + 45);
        x += 9 * B;
    };

    bool shipDone = !o.ship, ufoDone = !o.ufo;
    int sinceHang = 0;
    while (x < end) {
        float const progress = (x - o.startX) / length;
        if (!shipDone && progress > .3f) { shipDone = true; flight(13); continue; }
        if (!ufoDone && progress > .65f) { ufoDone = true; flight(111); continue; }

        float const before = x;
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
        // estructura de arriba: engranajes y pilares lejos del alcance del salto
        float const mid = (before + x) / 2;
        if (++sinceHang % 2 == 0) {
            float const hx = std::floor(mid / B) * B + 15;
            hanging(hx, 8);
            hanging(hx + B, 8);
        } else {
            gear(mid, 255);
        }
        x += rest[d] * B;
    }
    // techo continuo
    for (float px = std::round(o.startX / B) * B + 15.f; px < x; px += B) add(1, px, 15 + TOP * B);
    return out;
}

std::string layoutString(std::vector<Obj> const& layout, int editorLayer) {
    std::string s;
    for (auto const& o : layout)
        s += object(o.id, o.x, o.y, editorLayer, o.rot != 0 ? kv(6, o.rot) : "");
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
    for (int i = 0; i < CHANNELS; ++i)
        s += colorTrigger(firstChannel + i, st.channels[i], i == GLOW, layer, 795 - i * 30);

    int placed = 0;
    auto full = [&] { return o.maxObjects > 0 && placed >= o.maxObjects; };
    auto put = [&](Piece const& p, int order, float x, float y, float extraRot) {
        if (full()) return;
        float const scale = std::max(.1f, p.scale + noise(g, p.jitter * .006f));
        std::string extra = kv(121, 1) + kv(24, p.z) + kv(25, order);   // 121 = sin colision
        if (scale != 1.f) extra += kv(32, scale);
        float const rot = p.rot + extraRot;
        if (rot != 0) extra += kv(6, rot);
        if (p.channel != KEEP) extra += kv(21, firstChannel + p.channel) + kv(22, firstChannel + p.channel);
        if (o.animation == Animation::Float && p.z < 0) extra += kv(57, group);
        s += object(p.id, x, y, layer, extra);
        ++placed;
    };

    // Primero lo que va pegado al layout y despues el fondo, para que un
    // limite de objetos recorte el fondo antes que los bloques
    for (int pass = 0; pass < 2; ++pass) {
        int order = 0;
        for (auto const& p : st.pieces) {
            ++order;
            if ((p.anchor == Anchor::Repeat) != (pass == 1)) continue;
            if (!o.glow && p.channel == GLOW) continue;
            if (p.anchor == Anchor::Repeat) {
                // jitter 0 = figura armada: su separacion no cambia con la densidad
                float const factor = p.jitter > 0 ? 2.f / std::clamp(o.density, 1, 3) : 1.f;
                float const step = std::max(30.f, p.every * factor);
                float const first = p.jitter > 0 ? minX - 150 : minX + 450;
                for (float x = first; x <= maxX + 150; x += step)
                    put(p, order, x + p.dx + noise(g, p.jitter), p.dy + noise(g, p.jitter), 0);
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
                if (!match) continue;
                // los picos volteados voltean tambien su decoracion
                bool const flipped = p.anchor == Anchor::Spike && std::abs(std::abs(obj.rot) - 180) < 1;
                put(p, order, obj.x + p.dx, obj.y + (flipped ? -p.dy : p.dy), flipped ? 180 : 0);
            }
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

namespace {
    // Cara de demonio con pentagrama, armada con varias piezas
    void demonFace(Style& st, float every) {
        auto add = [&](int id, float dx, float y, float scale, float rot, int z, int channel) {
            st.pieces.push_back({Anchor::Repeat, id, dx, y, scale, rot, z, channel, every, 0});
        };
        add(1888, 0, 190, 3.2f, 0, -3, GLOW);              // resplandor
        add(1, 0, 190, 4.6f, 45, -1, DARK);                // cabeza
        add(1, 0, 190, 4.6f, 0, -1, DARK);
        add(1210, 0, 190, 4.6f, 0, -1, ACCENT);
        for (int i = -3; i <= 3; ++i) add(8, i * 18.f, 138, .65f, 180, -1, GLOW);   // colmillos
        for (int side : {-1, 1}) {
            add(1888, side * 34.f, 188, .55f, 0, -1, GLOW);             // ojos
            add(8, side * 34.f, 188, 1.f, side * 100.f, -1, GLOW);
        }
        // pentagrama: 5 lineas entre puntas alternas
        constexpr float PI = 3.14159265f;
        float const radius = 34, cy = 245;
        for (int k = 0; k < 5; ++k) {
            float const a = (90 + k * 72) * PI / 180, b = (90 + (k + 2) * 72) * PI / 180;
            float const ax = std::cos(a) * radius, ay = std::sin(a) * radius;
            float const bx = std::cos(b) * radius, by = std::sin(b) * radius;
            float const len = std::hypot(bx - ax, by - ay);
            add(1753, (ax + bx) / 2, cy + (ay + by) / 2, len / 30.f,
                -std::atan2(by - ay, bx - ax) * 180 / PI, -1, GLOW);
        }
        add(1764, 0, cy, 5.5f, 0, -1, ACCENT);
    }
}

std::vector<Style> builtinStyles() {
    // {anclaje, id, dx, dy, escala, rotacion, capa Z, canal, cada, variacion}
    Style red;
    red.name = "Infierno rojo";
    red.bg = {70, 2, 2};
    red.ground = {20, 0, 0};
    red.line = {235, 40, 20};
    red.obj = {150, 14, 8};
    red.channels = {{{12, 0, 0}, {140, 10, 4}, {255, 40, 0}, {40, 1, 1}}};
    red.pieces = {
        // columnas de ladrillo inclinadas al fondo
        {Anchor::Repeat, 116, 0, 45, 2.6f, 28, -3, MID, 170, 14},
        {Anchor::Repeat, 116, 30, 105, 2.3f, 28, -3, MID, 170, 14},
        {Anchor::Repeat, 116, 62, 168, 2.f, 28, -3, MID, 170, 14},
        {Anchor::Repeat, 113, 95, 230, 2.2f, -32, -3, MID, 190, 20},
        {Anchor::Repeat, 1888, 40, 120, 2.f, 0, -3, GLOW, 420, 50},
        {Anchor::Repeat, 85, 0, 90, 1.4f, 0, -1, DARK, 330, 40},
        {Anchor::Repeat, 87, 80, 230, 1.6f, 0, -1, DARK, 300, 40},
        {Anchor::Repeat, 107, 0, 250, 1.f, 0, -1, DARK, 270, 40},
        {Anchor::Repeat, 123, 0, 45, 1.5f, 0, -1, DARK, 240, 35},
        // estalactitas y suelo dentado
        {Anchor::Repeat, 18, 0, 285, 1.6f, 180, 3, DARK, 60, 8},
        {Anchor::Repeat, 8, 0, 268, 1.8f, 180, -1, DARK, 210, 40},
        {Anchor::Repeat, 18, 0, 10, 1.1f, 0, 3, DARK, 48, 6},
        {Anchor::Repeat, 1764, 20, 130, .6f, 0, 3, GLOW, 90, 70},
        // bloques y picos
        {Anchor::Block, 116, 0, 0, 1.f, 0, 3, DARK},
        {Anchor::Block, 467, 0, 0, .62f, 0, 5, ACCENT},
        {Anchor::Top, 503, 0, 15, 1.f, 0, 3, GLOW},
        {Anchor::Bottom, 18, 0, -20, .7f, 180, 3, DARK},
        {Anchor::Spike, 1886, 0, 0, 1.f, 0, -1, GLOW},
    };
    demonFace(red, 1350);

    Style ice;
    ice.name = "Hielo azul";
    ice.bg = {3, 18, 55};
    ice.ground = {2, 10, 34};
    ice.line = {190, 240, 255};
    ice.obj = {235, 252, 255};
    ice.channels = {{{2, 8, 24}, {0, 140, 255}, {70, 200, 255}, {8, 42, 90}}};
    ice.pieces = {
        // fondo de triangulos
        {Anchor::Repeat, 8, 0, 75, 2.2f, 0, -3, MID, 66, 0},
        {Anchor::Repeat, 8, 33, 75, 2.2f, 180, -3, MID, 66, 0},
        {Anchor::Repeat, 8, 33, 141, 2.2f, 0, -3, MID, 66, 0},
        {Anchor::Repeat, 8, 0, 207, 2.2f, 180, -3, MID, 66, 0},
        // sierras grandes con brillo
        {Anchor::Repeat, 1888, 0, 160, 1.9f, 0, -1, GLOW, 330, 0},
        {Anchor::Repeat, 1705, 0, 160, 1.f, 0, -1, DARK, 330, 0},
        {Anchor::Repeat, 1888, 165, 75, 1.3f, 0, -1, GLOW, 330, 0},
        {Anchor::Repeat, 1706, 165, 75, 1.f, 0, -1, DARK, 330, 0},
        // roca arriba y hielo abajo
        {Anchor::Repeat, 18, 0, 288, 1.5f, 180, 5, DARK, 50, 6},
        {Anchor::Repeat, 18, 0, 14, 1.5f, 0, 5, GLOW, 42, 5},
        {Anchor::Repeat, 19, 20, 8, 1.3f, 0, 7, ACCENT, 52, 8},
        {Anchor::Repeat, 1764, 0, 45, .5f, 0, 7, GLOW, 36, 24},
        // marcos de neon en los bloques
        {Anchor::Block, 1888, 0, 0, .85f, 0, -1, GLOW},
        {Anchor::Block, 1210, 0, 0, 1.f, 0, 5, GLOW},
        {Anchor::Block, 467, 0, 0, .72f, 0, 5, ACCENT},
        {Anchor::Block, 8, 0, 0, .45f, 90, 7, GLOW},
        {Anchor::Spike, 1886, 0, 0, 1.2f, 0, -1, GLOW},
    };

    Style neon;
    neon.name = "Neon oscuro";
    neon.bg = {10, 16, 18};
    neon.ground = {4, 8, 10};
    neon.line = {255, 255, 255};
    neon.obj = {255, 255, 255};
    neon.channels = {{{6, 10, 12}, {0, 225, 235}, {0, 190, 210}, {34, 46, 50}}};
    neon.pieces = {
        {Anchor::Repeat, 85, 0, 190, 2.2f, 0, -3, MID, 360, 30},
        {Anchor::Repeat, 86, 170, 80, 1.8f, 0, -3, MID, 360, 30},
        {Anchor::Repeat, 467, 90, 130, 2.f, 0, -3, MID, 270, 40},
        {Anchor::Repeat, 1764, 0, 140, .55f, 0, 3, ACCENT, 60, 90},
        {Anchor::Block, 467, 0, 0, .5f, 0, 5, MID},
        {Anchor::Top, 503, 0, 15, 1.f, 0, 3, GLOW},
        {Anchor::Spike, 1886, 0, 0, .9f, 0, -1, GLOW},
    };
    return {red, ice, neon};
}

Style mixStyles(Style const& colors, Style const& pieces) {
    Style s = colors;
    s.pieces = pieces.pieces;
    s.name = "Mezcla " + colors.name + " + " + pieces.name;
    if (s.name.size() > 40) s.name.resize(40);
    return s;
}

}
