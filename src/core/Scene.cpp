// Escenarios: decoraciones de capas grandes armadas con figuras basicas de GD
// (cuadro coloreado, triangulo coloreado, brillos y engranajes) estiradas y giradas.
#include "Core.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace al {
namespace {
    constexpr float PI = 3.14159265f;
    constexpr int RECT = 211, TRI = 216, GLOWBALL = 1888, SPIKEGLOW = 1886, DOT = 1764, OUTLINE = 467,
                  GEAR_L = 85, GEAR_M = 86, GEAR_S = 87;

    struct Artist {
        std::vector<Prim> out;
        std::mt19937 g;
        float detail = 1.f;
        int order = 0;

        float rnd(float a, float b) { return a + (b - a) * (g() % 10001) / 10000.f; }
        int count(float n) { return std::max(1, static_cast<int>(std::lround(n * detail))); }

        void put(int id, float x, float y, float sx, float sy, float rot, int ink, int z) {
            out.push_back({id, x, y, sx, sy, rot, ink, z, ++order});
        }
        void rect(float x, float y, float w, float h, int ink, int z, float rot = 0) {
            put(RECT, x, y, w / 30.f, h / 30.f, rot, ink, z);
        }
        void line(float ax, float ay, float bx, float by, float thick, int ink, int z) {
            float const len = std::hypot(bx - ax, by - ay);
            rect((ax + bx) / 2, (ay + by) / 2, len, thick, ink, z, -std::atan2(by - ay, bx - ax) * 180 / PI);
        }
        // triangulo de base w y alto h que apunta hacia "angle" (grados, 90 = arriba) desde su base
        void shard(float bx, float by, float w, float h, float angle, int ink, int z) {
            float const a = angle * PI / 180;
            put(TRI, bx + std::cos(a) * h / 2, by + std::sin(a) * h / 2, w / 30.f, h / 30.f, 90 - angle, ink, z);
        }
        void glow(float x, float y, float scale, int ink, int z) { put(GLOWBALL, x, y, scale, scale, 0, ink, z); }
        void dot(float x, float y, float size, int ink, int z) { rect(x, y, size, size, ink, z, rnd(0, 90)); }
        void frame(float x, float y, float w, float h, float thick, int ink, int z) {
            rect(x, y + h / 2, w + thick, thick, ink, z);
            rect(x, y - h / 2, w + thick, thick, ink, z);
            rect(x - w / 2, y, thick, h, ink, z);
            rect(x + w / 2, y, thick, h, ink, z);
        }
    };

    enum { FAR, DARKINK, FACE, GLOWINK, SOFT, BLACK, LINE, WHITE, EXTRA_A, EXTRA_B };

    // ---------- cueva de cristales ----------
    void crystals(Artist& a, float x0, float x1, float top) {
        for (float x = x0; x < x1; x += 210) {   // rayos de luz en diagonal
            float const at = x + a.rnd(-60, 60);
            a.line(at, top + 40, at - 150, -20, a.rnd(20, 48), SOFT, -5);
            a.line(at + 45, top + 40, at - 105, -20, a.rnd(5, 10), SOFT, -5);
        }
        for (float x = x0; x < x1; x += 75)      // roca del fondo
            a.rect(x + a.rnd(-20, 20), a.rnd(70, top - 70), a.rnd(70, 130), a.rnd(70, 130), FAR, -5, a.rnd(20, 70));
        auto cluster = [&](float cx, float cy, float dir, float size, int z) {
            a.glow(cx, cy + (dir > 0 ? 40 : -40) * size, 3.2f * size, SOFT, z);
            int const n = a.count(6);
            for (int i = 0; i < n; ++i) {
                float const spread = n > 1 ? (static_cast<float>(i) / (n - 1) - .5f) : 0;
                float const angle = dir - spread * 95 + a.rnd(-8, 8);
                float const h = (115 - std::abs(spread) * 90) * size * a.rnd(.8f, 1.2f);
                float const w = h * a.rnd(.30f, .42f);
                float const bx = cx + spread * 70 * size;
                a.shard(bx, cy, w * 1.25f, h * 1.1f, angle, BLACK, z);
                a.shard(bx, cy, w, h, angle, i % 2 ? FACE : DARKINK, z);
                a.shard(bx + 2, cy, w * .34f, h * .86f, angle, GLOWINK, z);
                a.shard(bx - w * .18f, cy, w * .12f, h * .6f, angle, WHITE, z);
            }
            for (int i = 0; i < a.count(4); ++i)   // base de roca
                a.rect(cx + a.rnd(-38, 38) * size, cy + a.rnd(-8, 8), 32 * size, 32 * size, BLACK, z, a.rnd(25, 65));
        };
        for (float x = x0; x < x1; x += 190) {
            cluster(x + a.rnd(-30, 30), a.rnd(0, 18), 90, a.rnd(.9f, 1.25f), -3);
            cluster(x + 95 + a.rnd(-30, 30), top - a.rnd(0, 18), 270, a.rnd(.8f, 1.15f), -3);
        }
        for (float x = x0 + 60; x < x1; x += 330)   // cristal flotante central
            for (int i = 0; i < 6; ++i)
                a.shard(x, top * .52f, 16, 40 + (i % 2) * 16, i * 60 + 20, i % 2 ? GLOWINK : FACE, -1);
        for (float x = x0; x < x1; x += 170) {      // relampagos
            float px = x, py = top - a.rnd(5, 30);
            for (int i = 0; i < 5; ++i) {
                float const nx = px + a.rnd(14, 30), ny = py + a.rnd(-18, 18);
                a.line(px, py, nx, ny, 2.2f, GLOWINK, -1);
                if (i == 2) a.line(nx, ny, nx + a.rnd(-10, 20), ny - a.rnd(16, 30), 1.6f, GLOWINK, -1);
                px = nx;
                py = ny;
            }
        }
        for (float x = x0; x < x1; x += 34 / a.detail)
            a.dot(x + a.rnd(-12, 12), a.rnd(20, top - 20), a.rnd(3, 9), a.g() % 3 ? FACE : WHITE, -1);
        for (float x = x0; x < x1; x += 120) {      // sombra en los bordes
            a.rect(x, -12, 140, 50, BLACK, 9, a.rnd(-6, 6));
            a.rect(x + 60, top + 24, 140, 44, BLACK, 9, a.rnd(-6, 6));
        }
    }

    // ---------- maquina oscura ----------
    void machine(Artist& a, float x0, float x1, float top) {
        for (float x = x0; x < x1; x += 150) {   // engranajes lejanos
            float const s = a.rnd(1.3f, 2.4f);
            a.put(a.g() % 2 ? GEAR_L : GEAR_M, x + a.rnd(-30, 30), a.rnd(50, top - 50), s, s, 0, FAR, -5);
        }
        auto chain = [&](float x, float from, float to, int z) {
            for (float y = from; y < to; y += 20) {
                bool const flat = std::lround((y - from) / 20) % 2;
                if (flat) a.rect(x, y + 8, 4, 18, FAR, z);
                else a.frame(x, y + 8, 9, 18, 3.5f, FAR, z);
            }
        };
        for (float x = x0 + 40; x < x1; x += 230) {
            chain(x, top - a.rnd(90, 160), top + 20, -3);
            chain(x + 118, -10, a.rnd(60, 130), -3);
        }
        // mandibulas: dos bloques grandes con dientes y contorno claro
        auto jaw = [&](float cx, float edge, float dir) {   // dir = hacia donde miran los dientes
            float const w = 190, h = 85;
            float const cy = edge - dir * h / 2;
            a.rect(cx, cy, w, h, DARKINK, -3);
            a.frame(cx, cy, w, h, 2.f, LINE, -3);
            a.frame(cx, cy, w - 24, h - 24, 1.f, FACE, -3);
            int const teeth = 9;
            for (int i = 0; i < teeth; ++i) {
                float const tx = cx - w / 2 + (i + .5f) * w / teeth, th = i % 3 == 1 ? 30 : 17;
                a.shard(tx, edge - dir * 1, w / teeth + 1, th + 3, dir > 0 ? 90 : 270, LINE, -1);
                a.shard(tx, edge - dir * 3, w / teeth - 2, th, dir > 0 ? 90 : 270, DARKINK, -1);
            }
            for (int side : {-1, 1}) {   // ojos o remaches encendidos
                float const ex = cx + side * 46;
                a.shard(ex, cy - dir * 6, 38, 30, side > 0 ? 160 : 20, LINE, -1);
                a.shard(ex, cy - dir * 6, 28, 22, side > 0 ? 160 : 20, BLACK, -1);
                a.glow(ex + side * 4, cy - dir * 6, .7f, WHITE, -1);
                for (int c : {-1, 1})
                    a.put(OUTLINE, cx + side * (w / 2 - 14), cy + c * (h / 2 - 14), .5f, .5f, 0, LINE, -1);
            }
        };
        for (float x = x0 + 120; x < x1; x += 420) {
            jaw(x, top - 92, -1);
            jaw(x, 78, 1);
            for (int i = -1; i <= 1; ++i) {   // nucleos giratorios entre las mandibulas
                a.put(GEAR_S, x + i * 56, top * .47f, .9f, .9f, 0, BLACK, -1);
                a.dot(x + i * 56, top * .47f, 9, WHITE, -1);
            }
        }
        for (float x = x0 + 300; x < x1; x += 420) {   // columnas con engranajes blancos
            a.rect(x, top / 2, 34, top, DARKINK, -3);
            a.frame(x, top / 2, 34, top, 1.5f, FACE, -3);
            for (float y = 45; y < top - 20; y += 72) {
                a.glow(x, y, 1.1f, SOFT, -1);
                a.put(GEAR_M, x, y, .75f, .75f, 0, FACE, -1);
                a.put(GEAR_S, x, y, .7f, .7f, 0, LINE, -1);
                a.dot(x, y, 6, BLACK, -1);
            }
        }
        for (float x = x0; x < x1; x += 46 / a.detail)
            a.dot(x + a.rnd(-16, 16), a.rnd(10, top - 10), a.rnd(2, 5), EXTRA_A, -1);
        for (float x = x0; x < x1; x += 70) {    // rocas negras arriba y abajo
            a.rect(x, -16, a.rnd(60, 90), a.rnd(50, 70), BLACK, 9, a.rnd(25, 65));
            a.rect(x + 30, top + 28, a.rnd(60, 90), a.rnd(50, 70), BLACK, 9, a.rnd(25, 65));
        }
    }

    // ---------- espinas de luz ----------
    void thorns(Artist& a, float x0, float x1, float top) {
        for (float x = x0; x < x1; x += 140)
            a.glow(x + a.rnd(-40, 40), a.rnd(top * .3f, top * .7f), a.rnd(3.5f, 5.f), SOFT, -5);
        for (float y = 40; y < top - 20; y += 46)   // franjas horizontales
            a.rect((x0 + x1) / 2, y, x1 - x0, static_cast<int>(y / 46) % 2 ? 26 : 12, FAR, -5);
        for (float x = x0 + 90; x < x1; x += 250) {   // columnas de luz
            a.rect(x, top / 2, 26, top, SOFT, -3);
            a.rect(x, top / 2, 7, top, WHITE, -3);
            a.frame(x, top / 2, 16, top, 2.f, BLACK, -3);
            for (float y = 55; y < top; y += 95) {
                a.put(OUTLINE, x, y, .9f, .9f, 45, WHITE, -1);
                a.glow(x, y, .6f, WHITE, -1);
            }
        }
        for (float x = x0 + 200; x < x1; x += 330) {   // nucleo central con flechas
            float const y = top * .5f;
            for (int side : {-1, 1}) a.shard(x, y, 46, 90, side > 0 ? 0 : 180, BLACK, -3);
            a.rect(x, y, 90, 30, BLACK, -3);
            a.rect(x, y, 70, 6, WHITE, -1);
            for (int i = -6; i <= 6; ++i) {
                a.shard(x + i * 10, y + 14, 8, a.rnd(8, 20), 90, BLACK, -3);
                a.shard(x + i * 10, y - 14, 8, a.rnd(8, 20), 270, BLACK, -3);
            }
            for (int i = 0; i < 3; ++i)   // galones >>>
                for (int c : {-1, 1}) {
                    float const cx = x + 70 + i * 18;
                    a.line(cx, y + c * 14, cx + 11, y, 4, FACE, -1);
                }
        }
        auto ball = [&](float x, float y, float size) {
            int const n = 13;
            for (int i = 0; i < n; ++i)
                a.shard(x, y, 9 * size, a.rnd(24, 46) * size, i * 360.f / n + a.rnd(-10, 10), BLACK, -1);
            a.rect(x, y, 22 * size, 22 * size, BLACK, -1, 45);
            a.rect(x, y, 22 * size, 22 * size, BLACK, -1);
            a.dot(x, y, 6 * size, WHITE, -1);
        };
        for (float x = x0; x < x1; x += 130) {
            ball(x + a.rnd(-30, 30), a.rnd(12, 40), a.rnd(.7f, 1.2f));
            ball(x + 65 + a.rnd(-30, 30), top - a.rnd(12, 40), a.rnd(.7f, 1.2f));
        }
        for (float x = x0; x < x1; x += 17) {   // borde de espinas
            a.shard(x, -4, a.rnd(14, 24), a.rnd(24, 74), 90 + a.rnd(-32, 32), BLACK, 9);
            a.shard(x + 8, top + 4, a.rnd(14, 24), a.rnd(24, 74), 270 + a.rnd(-32, 32), BLACK, 9);
        }
        a.rect((x0 + x1) / 2, -14, x1 - x0, 30, BLACK, 9);
        a.rect((x0 + x1) / 2, top + 16, x1 - x0, 30, BLACK, 9);
        for (float x = x0; x < x1; x += 28 / a.detail) {
            int const inks[] = {EXTRA_A, EXTRA_B, WHITE};
            a.dot(x + a.rnd(-10, 10), a.rnd(30, top - 30), a.rnd(2.5f, 6), inks[a.g() % 3], -1);
        }
    }

    // ---------- abismo rojo ----------
    void abyss(Artist& a, float x0, float x1, float top) {
        for (float x = x0; x < x1; x += 110) {   // zigzags muy tenues
            for (float y : {top * .2f, top * .55f}) {
                a.line(x, y, x + 55, y + 55, 2.f, FAR, -5);
                a.line(x + 55, y + 55, x + 110, y, 2.f, FAR, -5);
                a.line(x, y - 16, x + 55, y + 39, 1.f, FAR, -5);
                a.line(x + 55, y + 39, x + 110, y - 16, 1.f, FAR, -5);
            }
        }
        for (float x = x0 + 50; x < x1; x += 190) {   // cuadros dentro de cuadros
            float const y = a.rnd(top * .25f, top * .75f);
            for (float s : {48.f, 32.f, 16.f}) a.frame(x, y, s, s, 1.5f, FAR, -5);
            a.shard(x + 90, y - 30, 70, 60, 90, FAR, -5);
        }
        for (float x = x0; x < x1; x += 62) {   // chorros de luz que caen
            float const at = x + a.rnd(-20, 20), h = a.rnd(70, top * .75f);
            float const w = a.rnd(4, 13);
            a.rect(at, top - h / 2, w * 2.6f, h, SOFT, -3);
            a.rect(at, top - h / 2, w, h, FACE, -3);
            a.shard(at, top - h, w, a.rnd(14, 34), 270, FACE, -3);
            a.rect(at + 1, top - h / 2, w * .25f, h, GLOWINK, -3);
        }
        for (float x = x0 + 80; x < x1; x += 260) {   // torres de celosia negras
            float const w = 40, lean = a.rnd(-14, 14);
            auto at = [&](float side, float y) { return x + side * w / 2 + lean * (y / top - .5f); };
            for (int side : {-1, 1}) a.line(at(side, -20), -20, at(side, top + 20), top + 20, 9, BLACK, -1);
            for (float y = -20; y < top; y += 38) {
                a.line(at(-1, y), y, at(1, y + 38), y + 38, 5.5f, BLACK, -1);
                a.line(at(1, y), y, at(-1, y + 38), y + 38, 5.5f, BLACK, -1);
                a.line(at(-1, y), y, at(1, y), y, 3.5f, BLACK, -1);
            }
        }
        for (float x = x0; x < x1; x += 15) {   // estalactitas y suelo roto
            a.shard(x, top + 8, a.rnd(10, 20), a.rnd(16, 52), 270, BLACK, 9);
            a.shard(x + 7, -8, a.rnd(10, 22), a.rnd(14, 40), 90, BLACK, 9);
        }
        a.rect((x0 + x1) / 2, top + 20, x1 - x0, 28, BLACK, 9);
        a.rect((x0 + x1) / 2, -18, x1 - x0, 24, BLACK, 9);
        for (float x = x0; x < x1; x += 40 / a.detail)
            a.dot(x + a.rnd(-14, 14), a.rnd(25, top - 25), a.rnd(3, 7), a.g() % 4 ? EXTRA_A : EXTRA_B, -1);
    }

    Rgb blendRgb(Rgb a, Rgb b, float t) {
        auto f = [&](int x, int y) { return static_cast<int>(x + (y - x) * t); };
        return {f(a.r, b.r), f(a.g, b.g), f(a.b, b.b)};
    }
}

std::vector<Ink> sceneInks(Style const& s) {
    Rgb const white{255, 255, 255};
    Rgb extraA{0, 220, 255}, extraB{90, 255, 140};
    if (s.scene == 4) extraA = {230, 20, 40}, extraB = {120, 255, 60};
    // en el mismo orden que el enum de tintas
    return {
        {s.channels[MID], s.scene == 3 ? .30f : .55f, false},
        {s.channels[DARK], 1.f, false},
        {s.channels[ACCENT], .88f, false},
        {s.channels[GLOW], .70f, true},
        {s.channels[GLOW], .20f, true},
        {blendRgb(s.bg, {0, 0, 0}, s.scene == 3 ? .97f : .85f), 1.f, false},
        {s.line, .95f, false},
        {white, .55f, true},
        {extraA, .9f, true},
        {extraB, .9f, true},
    };
}

std::vector<Prim> buildScene(std::vector<Obj> const& layout, int scene, unsigned seed, int density) {
    Artist a;
    a.g.seed(seed);
    a.detail = .4f + .3f * std::clamp(density, 1, 3);
    if (layout.empty()) return a.out;

    float minX = layout.front().x, maxX = minX, high = 0;
    for (auto const& o : layout) {
        minX = std::min(minX, o.x);
        maxX = std::max(maxX, o.x);
        high = std::max(high, o.y);
    }
    float const x0 = std::max(0.f, minX - 240), x1 = maxX + 300;
    float const top = std::clamp(high + 45, 310.f, 480.f);
    if (scene == 1) crystals(a, x0, x1, top);
    else if (scene == 2) machine(a, x0, x1, top);
    else if (scene == 3) thorns(a, x0, x1, top);
    else abyss(a, x0, x1, top);

    // piel de bloques y picos, para que el juego se lea encima del fondo
    for (auto const& o : layout) {
        if (isSolid(o.id)) {
            a.rect(o.x, o.y, 30, 30, DARKINK, 3);
            a.put(OUTLINE, o.x, o.y, 1.f, 1.f, 0, LINE, 5);
            if (scene == 1) a.shard(o.x, o.y - 13, 12, 22, 90, FACE, 5);
            else if (scene == 2) a.put(OUTLINE, o.x, o.y, .45f, .45f, 0, FACE, 5);
            else if (scene == 3) a.dot(o.x, o.y, 5, WHITE, 5);
            else a.put(OUTLINE, o.x, o.y, .6f, .6f, 0, FACE, 5);
        } else if (isHazard(o.id)) {
            a.put(SPIKEGLOW, o.x, o.y, 1.1f, 1.1f, o.rot, GLOWINK, 3);
        }
    }
    return a.out;
}

}
