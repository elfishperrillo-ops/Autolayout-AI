#include "Art.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>

namespace al {
namespace {
    constexpr float PI = 3.14159265f;
    constexpr float CELL = 7.5f;   // objeto 917 = 1/16 de bloque

    std::string num(float v) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.2f", v);
        return buf;
    }
    std::string kv(int key, float v) { return "," + std::to_string(key) + "," + num(v); }
    std::string kv(int key, int v) { return "," + std::to_string(key) + "," + std::to_string(v); }
    std::string object(int id, float x, float y, int layer, std::string const& extra) {
        return "1," + std::to_string(id) + kv(2, x) + kv(3, y) + kv(20, layer) + extra + ";";
    }

    // Recorre las celdas juntando cuadrados del mismo color (16, 8, 4, 2 o 1 de lado)
    template <typename F>
    void squares(Raster const& r, F&& emit) {
        std::vector<bool> used(r.cells.size(), false);
        auto fits = [&](int x, int y, int n, int c) {
            if (x + n > r.w || y + n > r.h) return false;
            for (int j = y; j < y + n; ++j)
                for (int i = x; i < x + n; ++i)
                    if (used[j * r.w + i] || r.get(i, j) != c) return false;
            return true;
        };
        for (int y = 0; y < r.h; ++y) {
            for (int x = 0; x < r.w; ++x) {
                int const c = r.get(x, y);
                if (c == EMPTY || used[y * r.w + x]) continue;
                int n = 16;
                while (n > 1 && !fits(x, y, n, c)) n /= 2;
                for (int j = y; j < y + n; ++j)
                    for (int i = x; i < x + n; ++i) used[j * r.w + i] = true;
                emit(x, y, n, c);
            }
        }
    }

    // Letras de 5x7: cada numero es una fila
    struct Glyph { char c; uint8_t rows[7]; };
    constexpr Glyph FONT[] = {
        {'A', {14,17,17,31,17,17,17}}, {'B', {30,17,17,30,17,17,30}}, {'C', {14,17,16,16,16,17,14}},
        {'D', {30,17,17,17,17,17,30}}, {'E', {31,16,16,30,16,16,31}}, {'F', {31,16,16,30,16,16,16}},
        {'G', {14,17,16,23,17,17,15}}, {'H', {17,17,17,31,17,17,17}}, {'I', {14,4,4,4,4,4,14}},
        {'J', {7,2,2,2,2,18,12}}, {'K', {17,18,20,24,20,18,17}}, {'L', {16,16,16,16,16,16,31}},
        {'M', {17,27,21,21,17,17,17}}, {'N', {17,25,21,19,17,17,17}}, {'O', {14,17,17,17,17,17,14}},
        {'P', {30,17,17,30,16,16,16}}, {'Q', {14,17,17,17,21,18,13}}, {'R', {30,17,17,30,20,18,17}},
        {'S', {15,16,16,14,1,1,30}}, {'T', {31,4,4,4,4,4,4}}, {'U', {17,17,17,17,17,17,14}},
        {'V', {17,17,17,17,17,10,4}}, {'W', {17,17,17,21,21,21,10}}, {'X', {17,17,10,4,10,17,17}},
        {'Y', {17,17,10,4,4,4,4}}, {'Z', {31,1,2,4,8,16,31}},
        {'0', {14,17,19,21,25,17,14}}, {'1', {4,12,4,4,4,4,14}}, {'2', {14,17,1,2,4,8,31}},
        {'3', {31,2,4,2,1,17,14}}, {'4', {2,6,10,18,31,2,2}}, {'5', {31,16,30,1,1,17,14}},
        {'6', {6,8,16,30,17,17,14}}, {'7', {31,1,2,4,8,8,8}}, {'8', {14,17,17,14,17,17,14}},
        {'9', {14,17,17,15,1,2,12}},
        {'!', {4,4,4,4,4,0,4}}, {'?', {14,17,1,2,4,0,4}}, {'.', {0,0,0,0,0,12,12}},
        {',', {0,0,0,0,12,4,8}}, {'-', {0,0,0,31,0,0,0}}, {':', {0,12,12,0,12,12,0}},
    };

    // Letras de trazo sobre una rejilla de 4x6 (x,y; y hacia abajo). Espacio = trazo nuevo

    char const* strokes(char c) {
        switch (c) {
            case 'A': return "06,02,20,42,46 04,44";
            case 'B': return "06,00,30,41,42,33,03 33,44,45,36,06";
            case 'C': return "41,30,10,01,05,16,36,45";
            case 'D': return "06,00,20,42,44,26,06";
            case 'E': return "40,00,06,46 03,33";
            case 'F': return "40,00,06 03,33";
            case 'G': return "41,30,10,01,05,16,36,45,43,23";
            case 'H': return "00,06 40,46 03,43";
            case 'I': return "10,30 20,26 16,36";
            case 'J': return "20,40 30,35,26,16,05";
            case 'K': return "00,06 40,03,46";
            case 'L': return "00,06,46";
            case 'M': return "06,00,23,40,46";
            case 'N': return "06,00,46,40";
            case 'O': return "10,30,41,45,36,16,05,01,10";
            case 'P': return "06,00,30,41,42,33,03";
            case 'Q': return "10,30,41,45,36,16,05,01,10 24,46";
            case 'R': return "06,00,30,41,42,33,03 23,46";
            case 'S': return "41,30,10,01,02,13,33,44,45,36,16,05";
            case 'T': return "00,40 20,26";
            case 'U': return "00,05,16,36,45,40";
            case 'V': return "00,26,40";
            case 'W': return "00,16,23,36,40";
            case 'X': return "00,46 40,06";
            case 'Y': return "00,23,40 23,26";
            case 'Z': return "00,40,06,46";
            case '0': return "10,30,41,45,36,16,05,01,10 14,32";
            case '1': return "11,20,26 16,36";
            case '2': return "01,10,30,41,42,06,46";
            case '3': return "00,40,22,33,44,45,36,16,05";
            case '4': return "36,30,04,44";
            case '5': return "40,00,02,32,43,45,36,06";
            case '6': return "30,10,01,05,16,36,45,44,33,03";
            case '7': return "00,40,16";
            case '8': return "10,30,41,42,33,13,02,01,10 13,04,05,16,36,45,44,33";
            case '9': return "43,13,02,01,10,30,41,45,36,16";
            case '!': return "20,23 26,26";
            case '?': return "01,10,30,41,42,23,24 26,26";
            case '.': return "26,26";
            case ',': return "25,16";
            case '-': return "13,33";
            case ':': return "22,22 25,25";
            default: return "";
        }
    }

    // Color mas claro u oscuro dentro de la paleta
    int tint(int color, float factor) {
        auto const c = paletteColor(color);
        auto f = [&](int v) {
            return static_cast<int>(factor > 1 ? v + (255 - v) * (factor - 1) : v * factor);
        };
        return nearestColor(f(c.r), f(c.g), f(c.b));
    }

    Raster pixelText(std::string const& s, bool bold, bool italic, int scale, int color) {
        int const advance = bold ? 7 : 6;
        Raster base(static_cast<int>(s.size()) * advance + (italic ? 3 : 0), 7);
        for (size_t i = 0; i < s.size(); ++i)
            for (auto const& g : FONT) {
                if (g.c != s[i]) continue;
                for (int y = 0; y < 7; ++y)
                    for (int x = 0; x < 5; ++x) {
                        if (!(g.rows[y] & (16 >> x))) continue;
                        int const px = static_cast<int>(i) * advance + x + (italic ? (6 - y) / 2 : 0);
                        base.set(px, y, color);
                        if (bold) base.set(px + 1, y, color);
                    }
            }
        Raster out(base.w * scale, base.h * scale);
        for (int y = 0; y < out.h; ++y)
            for (int x = 0; x < out.w; ++x) out.set(x, y, base.get(x / scale, y / scale));
        return out;
    }

    // Mascara de las letras de trazo: radius en celdas, square = esquinas rectas
    Raster strokeText(std::string const& s, bool italic, int unit, float radius, bool square) {
        int const pad = static_cast<int>(std::ceil(radius)) + 1;
        int const glyphW = 4 * unit, height = 6 * unit;
        int const advance = glyphW + static_cast<int>(2 * radius) + std::max(2, unit / 2 + 1);
        int const slant = italic ? height / 4 : 0;
        Raster out(static_cast<int>(s.size()) * advance + 2 * pad + slant, height + 2 * pad);
        auto segment = [&](float ax, float ay, float bx, float by) {
            int const r = static_cast<int>(std::ceil(radius)) + 1;
            for (int y = static_cast<int>(std::min(ay, by)) - r; y <= std::max(ay, by) + r; ++y)
                for (int x = static_cast<int>(std::min(ax, bx)) - r; x <= std::max(ax, bx) + r; ++x) {
                    float const dx = bx - ax, dy = by - ay, len = dx * dx + dy * dy;
                    float const t = len > 0 ? std::clamp(((x - ax) * dx + (y - ay) * dy) / len, 0.f, 1.f) : 0.f;
                    float const ex = x - ax - dx * t, ey = y - ay - dy * t;
                    float const d = square ? std::max(std::abs(ex), std::abs(ey)) : std::sqrt(ex * ex + ey * ey);
                    if (d > radius) continue;
                    int const lean = italic ? (height + pad - y) / 4 : 0;
                    out.set(x + lean, y, 1);
                }
        };
        for (size_t i = 0; i < s.size(); ++i) {
            float const left = static_cast<float>(pad + i * advance);
            char const* p = strokes(s[i]);
            bool pen = false;
            float px = 0, py = 0;
            while (*p) {
                if (*p == ' ') { pen = false; ++p; continue; }
                if (*p == ',') { ++p; continue; }
                float const x = left + (p[0] - '0') * unit, y = static_cast<float>(pad + (p[1] - '0') * unit);
                p += 2;
                if (pen) segment(px, py, x, y);
                else if (*p != ',') segment(x, y, x, y);   // punto suelto
                px = x; py = y; pen = true;
            }
        }
        return out;
    }

    struct Vec { float x, y, z; };
    using Tri = std::array<Vec, 3>;
    struct Model { std::vector<Tri> tris; std::vector<int> face, band; float period = PI / 2; };

    void polygon(Model& m, std::vector<Vec> const& p, int band = 0) {
        int const face = m.face.empty() ? 0 : m.face.back() + 1;
        for (size_t i = 1; i + 1 < p.size(); ++i) {
            m.tris.push_back({p[0], p[i], p[i + 1]});
            m.face.push_back(face);
            m.band.push_back(band);
        }
    }

    Model model(Shape s) {
        Model m;
        auto faces = [&](std::vector<Vec> const& v, std::vector<std::vector<int>> const& list, float k) {
            for (auto const& f : list) {
                std::vector<Vec> p;
                for (int i : f) p.push_back({v[i].x * k, v[i].y * k, v[i].z * k});
                polygon(m, p);
            }
        };
        if (s == Shape::Cube) {
            faces({{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}},
                  {{0,1,2,3},{5,4,7,6},{4,0,3,7},{1,5,6,2},{3,2,6,7},{4,5,1,0}}, 1);
        } else if (s == Shape::Pyramid) {
            faces({{-1,-1,-1},{1,-1,-1},{1,-1,1},{-1,-1,1},{0,1.3f,0}},
                  {{0,1,2,3},{0,4,1},{1,4,2},{2,4,3},{3,4,0}}, 1);
        } else if (s == Shape::Diamond) {
            faces({{1,0,0},{-1,0,0},{0,1.35f,0},{0,-1.35f,0},{0,0,1},{0,0,-1}},
                  {{0,2,4},{4,2,1},{1,2,5},{5,2,0},{4,3,0},{1,3,4},{5,3,1},{0,3,5}}, 1);
        } else if (s == Shape::Gem) {   // icosaedro
            float const t = 1.618f;
            faces({{-1,t,0},{1,t,0},{-1,-t,0},{1,-t,0},{0,-1,t},{0,1,t},{0,-1,-t},{0,1,-t},
                   {t,0,-1},{t,0,1},{-t,0,-1},{-t,0,1}},
                  {{0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},
                   {3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}}, .72f);
            m.period = PI;
        } else if (s == Shape::Star) {
            std::vector<Vec> rim;
            for (int i = 0; i < 10; ++i) {
                float const a = PI / 2 + i * PI / 5, r = i % 2 ? .65f : 1.55f;
                rim.push_back({std::cos(a) * r, std::sin(a) * r, 0});
            }
            for (int i = 0; i < 10; ++i) {   // dos puntas al centro dan relieve
                polygon(m, {{0, 0, .55f}, rim[i], rim[(i + 1) % 10]});
                polygon(m, {{0, 0, -.55f}, rim[(i + 1) % 10], rim[i]});
            }
            m.period = PI;
        } else if (s == Shape::Sphere) {
            auto at = [](int i, int j) {
                float const u = i * 2 * PI / 30, v = -PI / 2 + j * PI / 18;
                return Vec{1.45f * std::cos(v) * std::cos(u), 1.45f * std::sin(v), 1.45f * std::cos(v) * std::sin(u)};
            };
            for (int i = 0; i < 30; ++i)
                for (int j = 0; j < 18; ++j)
                    polygon(m, {at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)}, (i / 5) % 2);
            m.period = 2 * PI / 3;
        } else if (s == Shape::Heart) {
            std::vector<Vec> rim;
            for (int i = 0; i < 40; ++i) {
                float const t = i * 2 * PI / 40, sn = std::sin(t);
                rim.push_back({1.5f * sn * sn * sn,
                               (13 * std::cos(t) - 5 * std::cos(2 * t) - 2 * std::cos(3 * t) - std::cos(4 * t)) * .092f + .2f, 0});
            }
            auto mid = [](Vec a, float z) { return Vec{a.x * .6f, a.y * .6f + .05f, z}; };
            for (int i = 0; i < 40; ++i) {   // dos anillos para que se vea inflado
                Vec const a = rim[i], b = rim[(i + 1) % 40];
                for (float side : {1.f, -1.f}) {
                    polygon(m, {a, b, mid(b, .42f * side), mid(a, .42f * side)});
                    polygon(m, {mid(a, .42f * side), mid(b, .42f * side), {0, .1f, .6f * side}});
                }
            }
            m.period = PI;
        } else if (s == Shape::Crystal) {
            auto at = [](int i, float y) {
                float const a = i * PI / 3;
                return Vec{.75f * std::cos(a), y, .75f * std::sin(a)};
            };
            for (int i = 0; i < 6; ++i) {
                polygon(m, {at(i, -.8f), at(i + 1, -.8f), at(i + 1, .8f), at(i, .8f)});
                polygon(m, {at(i, .8f), at(i + 1, .8f), {0, 1.6f, 0}});
                polygon(m, {at(i + 1, -.8f), at(i, -.8f), {0, -1.6f, 0}});
            }
            m.period = PI / 3;
        } else if (s == Shape::Planet) {
            auto at = [](int i, int j) {
                float const u = i * 2 * PI / 24, v = -PI / 2 + j * PI / 14;
                return Vec{std::cos(v) * std::cos(u), std::sin(v), std::cos(v) * std::sin(u)};
            };
            for (int i = 0; i < 24; ++i)
                for (int j = 0; j < 14; ++j)
                    polygon(m, {at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)}, (i / 4) % 2);
            auto ring = [](int i, float radius) {
                float const u = i * 2 * PI / 36, x = radius * std::cos(u), z = radius * std::sin(u);
                return Vec{x, x * .22f, z};
            };
            for (int i = 0; i < 36; ++i)
                polygon(m, {ring(i, 1.35f), ring(i + 1, 1.35f), ring(i + 1, 1.7f), ring(i, 1.7f)}, (i / 3) % 2);
            m.period = 2 * PI / 3;
        } else if (s == Shape::Knot) {
            auto core = [](float t) {
                float const r = .95f + .4f * std::cos(3 * t);
                return Vec{r * std::cos(2 * t), r * std::sin(2 * t), .5f * std::sin(3 * t)};
            };
            auto at = [&](int i, int j) {
                float const t = i * 2 * PI / 90, v = j * 2 * PI / 9;
                Vec const p = core(t), q = core(t + .02f);
                Vec d{q.x - p.x, q.y - p.y, q.z - p.z};
                float const dl = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
                d = {d.x / dl, d.y / dl, d.z / dl};
                Vec n{d.y, -d.x, 0};
                float const nl = std::max(1e-4f, std::sqrt(n.x * n.x + n.y * n.y));
                n = {n.x / nl, n.y / nl, 0};
                Vec const b{d.y * n.z - d.z * n.y, d.z * n.x - d.x * n.z, d.x * n.y - d.y * n.x};
                float const cv = .24f * std::cos(v), sv = .24f * std::sin(v);
                return Vec{p.x + n.x * cv + b.x * sv, p.y + n.y * cv + b.y * sv, p.z + n.z * cv + b.z * sv};
            };
            for (int i = 0; i < 90; ++i)
                for (int j = 0; j < 9; ++j)
                    polygon(m, {at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)}, (i / 9) % 2);
            m.period = 2 * PI / 3;
        } else {   // dona
            auto at = [](int i, int j) {
                float const u = i * 2 * PI / 36, v = j * 2 * PI / 16, r = 1.12f + .48f * std::cos(v);
                return Vec{r * std::cos(u), r * std::sin(u), .48f * std::sin(v)};
            };
            for (int i = 0; i < 36; ++i)
                for (int j = 0; j < 16; ++j)
                    polygon(m, {at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)}, (i / 6) % 2);
            m.period = PI;
        }
        return m;
    }

    int level(int r, int g, int b) { return r * 16 + g * 4 + b; }
    // tono principal de cada rampa
    constexpr Color8 BASE[HUES] = {{255,55,110}, {0,205,255}, {255,200,20}, {40,220,110}, {165,80,255}, {175,190,215}};
}

Color8 paletteColor(int i) {
    i = std::clamp(i, 0, COLORS - 1);
    if (i < PALETTE) return {(i / 16) * 85, ((i / 4) % 4) * 85, (i % 4) * 85};
    auto const base = BASE[(i - PALETTE) / RAMP];
    int const shade = (i - PALETTE) % RAMP;
    // 0 = sombra profunda, 5 = tono puro, 7 = brillo casi blanco
    auto f = [&](int v) {
        if (shade <= 5) return static_cast<int>(v * (.18f + .164f * shade));
        return static_cast<int>(v + (255 - v) * (shade - 5) * .42f);
    };
    return {f(base.r), f(base.g), f(base.b)};
}

int nearestColor(int r, int g, int b) {
    auto q = [](int v) { return std::clamp((v + 42) / 85, 0, 3); };
    return level(q(r), q(g), q(b));
}

bool Raster::blank() const {
    return std::all_of(cells.begin(), cells.end(), [](int8_t c) { return c == EMPTY; });
}

void brushLine(Raster& r, int x0, int y0, int x1, int y1, int color, int size) {
    int const steps = std::max({std::abs(x1 - x0), std::abs(y1 - y0), 1});
    for (int s = 0; s <= steps; ++s) {
        int const x = x0 + static_cast<int>(std::lround((x1 - x0) * static_cast<float>(s) / steps));
        int const y = y0 + static_cast<int>(std::lround((y1 - y0) * static_cast<float>(s) / steps));
        for (int j = -(size - 1) / 2; j <= size / 2; ++j)
            for (int i = -(size - 1) / 2; i <= size / 2; ++i) r.set(x + i, y + j, color);
    }
}

void floodFill(Raster& r, int x, int y, int color) {
    if (!r.inside(x, y)) return;
    int const from = r.get(x, y);
    if (from == color) return;
    std::vector<std::pair<int, int>> stack{{x, y}};
    while (!stack.empty()) {
        auto [cx, cy] = stack.back();
        stack.pop_back();
        if (!r.inside(cx, cy) || r.get(cx, cy) != from) continue;
        r.set(cx, cy, color);
        stack.push_back({cx + 1, cy});
        stack.push_back({cx - 1, cy});
        stack.push_back({cx, cy + 1});
        stack.push_back({cx, cy - 1});
    }
}

int fillHoles(Raster& r, int color) {
    // lo vacio que no se alcanza desde el borde esta encerrado
    std::vector<bool> outside(r.cells.size(), false);
    std::vector<std::pair<int, int>> stack;
    for (int x = 0; x < r.w; ++x) { stack.push_back({x, 0}); stack.push_back({x, r.h - 1}); }
    for (int y = 0; y < r.h; ++y) { stack.push_back({0, y}); stack.push_back({r.w - 1, y}); }
    while (!stack.empty()) {
        auto [x, y] = stack.back();
        stack.pop_back();
        if (!r.inside(x, y) || outside[y * r.w + x] || r.get(x, y) != EMPTY) continue;
        outside[y * r.w + x] = true;
        stack.push_back({x + 1, y});
        stack.push_back({x - 1, y});
        stack.push_back({x, y + 1});
        stack.push_back({x, y - 1});
    }
    int filled = 0;
    for (size_t i = 0; i < r.cells.size(); ++i)
        if (r.cells[i] == EMPTY && !outside[i]) { r.cells[i] = static_cast<int8_t>(color); ++filled; }
    return filled;
}

void drawRect(Raster& r, int x0, int y0, int x1, int y1, int color, int size, bool filled) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    if (filled) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) r.set(x, y, color);
        return;
    }
    brushLine(r, x0, y0, x1, y0, color, size);
    brushLine(r, x1, y0, x1, y1, color, size);
    brushLine(r, x1, y1, x0, y1, color, size);
    brushLine(r, x0, y1, x0, y0, color, size);
}

void drawEllipse(Raster& r, int x0, int y0, int x1, int y1, int color, int size, bool filled) {
    float const cx = (x0 + x1) / 2.f, cy = (y0 + y1) / 2.f;
    float const rx = std::abs(x1 - x0) / 2.f, ry = std::abs(y1 - y0) / 2.f;
    if (filled) {
        for (int y = std::min(y0, y1); y <= std::max(y0, y1); ++y)
            for (int x = std::min(x0, x1); x <= std::max(x0, x1); ++x) {
                float const dx = (x - cx) / (rx + .5f), dy = (y - cy) / (ry + .5f);
                if (dx * dx + dy * dy <= 1.f) r.set(x, y, color);
            }
        return;
    }
    int const steps = std::max(8, static_cast<int>((rx + ry) * 4));
    int px = static_cast<int>(std::lround(cx + rx)), py = static_cast<int>(std::lround(cy));
    for (int i = 1; i <= steps; ++i) {
        float const a = i * 2 * PI / steps;
        int const x = static_cast<int>(std::lround(cx + rx * std::cos(a)));
        int const y = static_cast<int>(std::lround(cy + ry * std::sin(a)));
        brushLine(r, px, py, x, y, color, size);
        px = x;
        py = y;
    }
}

namespace {
    // el color mas parecido de los 112, pesando como ve el ojo
    int closest(float r, float g, float b) {
        static auto const table = [] {
            std::array<Color8, COLORS> t{};
            for (int i = 0; i < COLORS; ++i) t[i] = paletteColor(i);
            return t;
        }();
        int best = 0;
        float score = 1e12f;
        for (int i = 0; i < COLORS; ++i) {
            float const dr = r - table[i].r, dg = g - table[i].g, db = b - table[i].b;
            float const d = 2 * dr * dr + 4 * dg * dg + 3 * db * db;
            if (d < score) { score = d; best = i; }
        }
        return best;
    }
}

Raster fromImage(uint8_t const* data, int w, int h, ImageOptions const& o) {
    if (!data || w <= 0 || h <= 0 || o.width <= 0) return {};
    int cols = std::min(o.width, w);
    int rows = std::max(1, cols * h / w);
    if (rows > o.maxH) { rows = o.maxH; cols = std::max(1, rows * w / h); }
    std::vector<std::array<float, 3>> px(static_cast<size_t>(cols) * rows);
    std::vector<bool> solid(px.size(), false);
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < cols; ++x) {
            int const x0 = x * w / cols, x1 = std::max(x0 + 1, (x + 1) * w / cols);
            int const y0 = y * h / rows, y1 = std::max(y0 + 1, (y + 1) * h / rows);
            float sum[3] = {0, 0, 0};
            long count = 0, total = 0;
            for (int j = y0; j < y1; ++j)
                for (int i = x0; i < x1; ++i) {
                    auto p = data + (static_cast<size_t>(j) * w + i) * 4;
                    ++total;
                    if (p[3] < 128) continue;
                    ++count;
                    for (int c = 0; c < 3; ++c) sum[c] += p[c];
                }
            if (count * 2 < total) continue;
            size_t const at = static_cast<size_t>(y) * cols + x;
            solid[at] = true;
            for (int c = 0; c < 3; ++c) px[at][c] = sum[c] / count;
        }

    if (o.removeBg && solid[0]) {
        auto const bg = px[0];
        std::vector<std::pair<int, int>> stack;
        for (int x = 0; x < cols; ++x) { stack.push_back({x, 0}); stack.push_back({x, rows - 1}); }
        for (int y = 0; y < rows; ++y) { stack.push_back({0, y}); stack.push_back({cols - 1, y}); }
        while (!stack.empty()) {
            auto [x, y] = stack.back();
            stack.pop_back();
            if (x < 0 || y < 0 || x >= cols || y >= rows) continue;
            size_t const at = static_cast<size_t>(y) * cols + x;
            if (!solid[at]) continue;
            float const dr = px[at][0] - bg[0], dg = px[at][1] - bg[1], db = px[at][2] - bg[2];
            if (dr * dr + dg * dg + db * db > 48 * 48) continue;
            solid[at] = false;
            stack.push_back({x + 1, y});
            stack.push_back({x - 1, y});
            stack.push_back({x, y + 1});
            stack.push_back({x, y - 1});
        }
    }

    float const contrast = 1.f + o.contrast * .22f, saturation = 1.f + o.saturation * .3f;
    for (auto& p : px) {
        float const grey = .3f * p[0] + .59f * p[1] + .11f * p[2];
        for (auto& v : p) {
            v = grey + (v - grey) * saturation;
            v = (v - 128) * contrast + 128 + o.brightness * 28;
            v = std::clamp(v, 0.f, 255.f);
        }
    }

    Raster out(cols, rows);
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < cols; ++x) {
            size_t const at = static_cast<size_t>(y) * cols + x;
            if (!solid[at]) continue;
            auto const want = px[at];
            int const color = closest(want[0], want[1], want[2]);
            out.set(x, y, color);
            if (!o.dither) continue;
            // Floyd-Steinberg suavizado para no llenar todo de puntos sueltos
            auto const got = paletteColor(color);
            float const diff[3] = {want[0] - got.r, want[1] - got.g, want[2] - got.b};
            auto spread = [&](int i, int j, float part) {
                if (i < 0 || i >= cols || j >= rows) return;
                auto& p = px[static_cast<size_t>(j) * cols + i];
                for (int c = 0; c < 3; ++c) p[c] = std::clamp(p[c] + diff[c] * part * .8f, 0.f, 255.f);
            };
            spread(x + 1, y, 7 / 16.f);
            spread(x - 1, y + 1, 3 / 16.f);
            spread(x, y + 1, 5 / 16.f);
            spread(x + 1, y + 1, 1 / 16.f);
        }
    return out;
}

Raster neonEdges(Raster const& r) {
    Raster out(r.w, r.h);
    auto light = [](int c) {
        auto const k = paletteColor(c);
        return .3f * k.r + .59f * k.g + .11f * k.b;
    };
    for (int y = 0; y < r.h; ++y)
        for (int x = 0; x < r.w; ++x) {
            int const c = r.get(x, y);
            if (c == EMPTY) continue;
            auto differs = [&](int i, int j) {
                int const n = r.get(i, j);
                if (n == EMPTY) return true;
                auto const a = paletteColor(c), b = paletteColor(n);
                int const dr = a.r - b.r, dg = a.g - b.g, db = a.b - b.b;
                // solo marca el lado claro para que la linea no salga doble
                return dr * dr + dg * dg + db * db > 90 * 90 && light(c) >= light(n);
            };
            if (!differs(x + 1, y) && !differs(x - 1, y) && !differs(x, y + 1) && !differs(x, y - 1)) continue;
            auto const k = paletteColor(c);
            float const top = static_cast<float>(std::max({k.r, k.g, k.b, 1}));
            out.set(x, y, closest(k.r * 255 / top, k.g * 255 / top, k.b * 255 / top));
        }
    return out;
}

void outline(Raster& r, int color) {
    auto const before = r;
    for (int y = 0; y < r.h; ++y)
        for (int x = 0; x < r.w; ++x) {
            if (before.get(x, y) != EMPTY) continue;
            if (before.get(x + 1, y) != EMPTY || before.get(x - 1, y) != EMPTY ||
                before.get(x, y + 1) != EMPTY || before.get(x, y - 1) != EMPTY)
                r.set(x, y, color);
        }
}

Raster flipVertical(Raster const& r) {
    Raster out(r.w, r.h);
    for (int y = 0; y < r.h; ++y)
        for (int x = 0; x < r.w; ++x) out.set(x, r.h - 1 - y, r.get(x, y));
    return out;
}

Raster fromRGBA(uint8_t const* data, int w, int h, int channels, int targetW, int maxH) {
    if (!data || w <= 0 || h <= 0 || targetW <= 0) return {};
    int cols = std::min(targetW, w);
    int rows = std::max(1, cols * h / w);
    if (rows > maxH) { rows = maxH; cols = std::max(1, rows * w / h); }
    Raster out(cols, rows);
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            // promedio del area para que no se pierdan lineas finas
            int const x0 = x * w / cols, x1 = std::max(x0 + 1, (x + 1) * w / cols);
            int const y0 = y * h / rows, y1 = std::max(y0 + 1, (y + 1) * h / rows);
            long sum[3] = {0, 0, 0}, solid = 0, total = 0;
            for (int j = y0; j < y1; ++j) {
                for (int i = x0; i < x1; ++i) {
                    auto p = data + (static_cast<size_t>(j) * w + i) * channels;
                    ++total;
                    if (channels == 4 && p[3] < 128) continue;
                    ++solid;
                    for (int c = 0; c < 3; ++c) sum[c] += p[c];
                }
            }
            if (solid * 2 >= total)
                out.set(x, y, nearestColor(sum[0] / solid, sum[1] / solid, sum[2] / solid));
        }
    }
    return out;
}

void removeBackground(Raster& r) {
    if (r.w == 0) return;
    int const bg = r.get(0, 0);
    if (bg == EMPTY) return;
    std::vector<std::pair<int, int>> stack;
    for (int x = 0; x < r.w; ++x) { stack.push_back({x, 0}); stack.push_back({x, r.h - 1}); }
    for (int y = 0; y < r.h; ++y) { stack.push_back({0, y}); stack.push_back({r.w - 1, y}); }
    while (!stack.empty()) {
        auto [x, y] = stack.back();
        stack.pop_back();
        if (!r.inside(x, y) || r.get(x, y) != bg) continue;
        r.set(x, y, EMPTY);
        stack.push_back({x + 1, y});
        stack.push_back({x - 1, y});
        stack.push_back({x, y + 1});
        stack.push_back({x, y - 1});
    }
}

Raster sketch(Raster const& r) {
    Raster out(r.w, r.h);
    for (int y = 0; y < r.h; ++y)
        for (int x = 0; x < r.w; ++x) {
            int const c = r.get(x, y);
            if ((x + 1 < r.w && r.get(x + 1, y) != c) || (y + 1 < r.h && r.get(x, y + 1) != c))
                out.set(x, y, PALETTE - 1);
        }
    return out;
}

Raster rotate90(Raster const& r) {
    Raster out(r.h, r.w);
    for (int y = 0; y < r.h; ++y)
        for (int x = 0; x < r.w; ++x) out.set(r.h - 1 - y, x, r.get(x, y));
    return out;
}

Raster mirror(Raster const& r) {
    Raster out(r.w, r.h);
    for (int y = 0; y < r.h; ++y)
        for (int x = 0; x < r.w; ++x) out.set(r.w - 1 - x, y, r.get(x, y));
    return out;
}

Raster textRaster(std::string const& text, bool bold, bool italic, int scale, int color, Font font) {
    scale = std::clamp(scale, 1, 4);
    std::string s = text.substr(0, 16);
    if (s.empty()) return {};
    for (auto& ch : s) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    if (font == Font::Pixel) return pixelText(s, bold, italic, scale, color);

    int const unit = scale + 1;
    float radius = std::max(.5f, unit * .42f);
    if (font == Font::Block || font == Font::Outline) radius = std::max(1.5f, unit * .75f);
    if (font == Font::Digital) radius = std::max(.5f, unit * .25f);
    if (font == Font::Dots) radius = std::max(.5f, unit * .5f);
    if (bold) radius += std::max(.6f, unit * .2f);
    Raster const mask = strokeText(s, italic, unit, radius, font == Font::Block || font == Font::Digital);

    auto solid = [&](int x, int y) { return mask.get(x, y) != EMPTY; };
    auto edge = [&](int x, int y) {
        return !solid(x - 1, y) || !solid(x + 1, y) || !solid(x, y - 1) || !solid(x, y + 1);
    };
    int const depth = font == Font::Depth ? std::max(2, unit / 2 + 1) : 0;
    int const halo = font == Font::Neon ? 2 : 0;
    Raster out(mask.w + depth + 2 * halo, mask.h + depth + 2 * halo);
    if (depth)   // lados del bloque hacia abajo a la derecha
        for (int k = depth; k > 0; --k)
            for (int y = 0; y < mask.h; ++y)
                for (int x = 0; x < mask.w; ++x)
                    if (solid(x, y)) out.set(x + k, y + k, tint(color, .4f));
    if (halo)
        for (int y = -halo; y < mask.h + halo; ++y)
            for (int x = -halo; x < mask.w + halo; ++x) {
                bool near = false;
                for (int j = -halo; j <= halo && !near; ++j)
                    for (int i = -halo; i <= halo && !near; ++i)
                        near = i * i + j * j <= halo * halo + 1 && solid(x + i, y + j);
                if (near) out.set(x + halo, y + halo, tint(color, .65f));
            }
    for (int y = 0; y < mask.h; ++y)
        for (int x = 0; x < mask.w; ++x) {
            if (!solid(x, y)) continue;
            int c = color;
            float const down = std::clamp((y - radius) / (6.f * unit), 0.f, .999f);
            if (font == Font::Outline && !edge(x, y)) continue;
            if (font == Font::Neon) c = edge(x, y) ? color : PALETTE - 1;
            if (font == Font::Depth && (!solid(x, y - 1) || !solid(x - 1, y))) c = tint(color, 1.5f);
            if (font == Font::Fire) c = level(3, down < .25f ? 3 : down < .5f ? 2 : down < .75f ? 1 : 0, down < .2f ? 1 : 0);
            if (font == Font::Chrome) {
                float const t = down < .5f ? 1.75f - down * 1.5f : 1.45f - (down - .5f) * 1.7f;
                c = tint(color, t);
            }
            if (font == Font::Dots) {
                int const step = std::max(2, unit / 2 + 1);
                if (x % (step + 1) == step || y % (step + 1) == step) continue;
            }
            out.set(x + halo, y + halo, c);
        }
    return out;
}

std::vector<Raster> render3D(Shape shape, int hue, int size, int frames, Look look, Spin spin) {
    auto const m = model(shape);
    size = std::clamp(size, 12, 64);
    frames = std::clamp(frames, 1, 16);
    hue = std::clamp(hue, 0, HUES - 1);
    bool const smooth = shape == Shape::Sphere || shape == Shape::Torus || shape == Shape::Heart ||
                        shape == Shape::Planet || shape == Shape::Knot;
    std::vector<Raster> out;
    for (int f = 0; f < frames; ++f) {
        // voltear y libre dan la vuelta completa para que el bucle no salte
        float const a = (spin == Spin::Turn ? m.period : 2 * PI) * f / frames;
        auto turn = [&](Vec v) {
            float tilt = .45f;
            if (spin == Spin::Turn && shape == Shape::Knot) {   // de frente se ve el trebol
                v = {v.x * std::cos(a) - v.y * std::sin(a), v.x * std::sin(a) + v.y * std::cos(a), v.z};
                return Vec{v.x, v.y * .94f - v.z * .34f, v.y * .34f + v.z * .94f};
            }
            if (spin == Spin::Flip) {
                v = {v.x, v.y * std::cos(a) - v.z * std::sin(a), v.y * std::sin(a) + v.z * std::cos(a)};
                return Vec{v.x * .92f + v.z * .39f, v.y, -v.x * .39f + v.z * .92f};
            }
            if (spin == Spin::Free) {
                v = {v.x * std::cos(a) - v.y * std::sin(a), v.x * std::sin(a) + v.y * std::cos(a), v.z};
                v = {v.x * std::cos(a) + v.z * std::sin(a), v.y, -v.x * std::sin(a) + v.z * std::cos(a)};
                return Vec{v.x, v.y * .9f - v.z * .43f, v.y * .43f + v.z * .9f};
            }
            if (shape == Shape::Torus) {   // la dona da vueltas sobre si misma
                v = {v.x, v.y * std::cos(a) - v.z * std::sin(a), v.y * std::sin(a) + v.z * std::cos(a)};
                return Vec{v.x * .96f + v.z * .28f, v.y, -v.x * .28f + v.z * .96f};
            }
            if (shape == Shape::Star) tilt = .2f;
            float const x = v.x * std::cos(a) + v.z * std::sin(a);
            float const z = -v.x * std::sin(a) + v.z * std::cos(a);
            return Vec{x, v.y * std::cos(tilt) - z * std::sin(tilt), v.y * std::sin(tilt) + z * std::cos(tilt)};
        };
        Raster r(size, size);
        std::vector<float> depth(r.cells.size(), -1e9f);
        std::vector<int> face(r.cells.size(), -1);
        float const k = size * (shape == Shape::Planet || shape == Shape::Knot ? .27f : .29f);
        for (size_t t = 0; t < m.tris.size(); ++t) {
            Vec const p = turn(m.tris[t][0]), q = turn(m.tris[t][1]), w = turn(m.tris[t][2]);
            Vec n{(q.y - p.y) * (w.z - p.z) - (q.z - p.z) * (w.y - p.y),
                  (q.z - p.z) * (w.x - p.x) - (q.x - p.x) * (w.z - p.z),
                  (q.x - p.x) * (w.y - p.y) - (q.y - p.y) * (w.x - p.x)};
            float const len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
            if (len < 1e-6f) continue;
            float const flip = n.z < 0 ? -1.f / len : 1.f / len;   // lo visible mira a la camara
            n = {n.x * flip, n.y * flip, n.z * flip};
            float const ax = size / 2.f + p.x * k, ay = size / 2.f - p.y * k;
            float const bx = size / 2.f + q.x * k, by = size / 2.f - q.y * k;
            float const cx = size / 2.f + w.x * k, cy = size / 2.f - w.y * k;
            float const area = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy);
            if (std::abs(area) < 1e-5f) continue;
            int const x0 = std::max(0, static_cast<int>(std::min({ax, bx, cx})));
            int const x1 = std::min(size - 1, static_cast<int>(std::max({ax, bx, cx})));
            int const y0 = std::max(0, static_cast<int>(std::min({ay, by, cy})));
            int const y1 = std::min(size - 1, static_cast<int>(std::max({ay, by, cy})));
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x) {
                    float const px = x + .5f, py = y + .5f;
                    float const u = ((by - cy) * (px - cx) + (cx - bx) * (py - cy)) / area;
                    float const v = ((cy - ay) * (px - cx) + (ax - cx) * (py - cy)) / area;
                    float const s = 1 - u - v;
                    if (u < -.001f || v < -.001f || s < -.001f) continue;
                    float const z = u * p.z + v * q.z + s * w.z;
                    size_t const i = static_cast<size_t>(y) * size + x;
                    if (z <= depth[i]) continue;
                    depth[i] = z;
                    float const light = std::max(0.f, -.45f * n.x + .62f * n.y + .64f * n.z);
                    int shade = 1 + static_cast<int>(light * 4.6f);
                    if (m.band[t]) shade -= 2;
                    if (smooth && light > .93f) shade = light > .975f ? 7 : 6;   // brillo
                    r.set(x, y, rampColor(hue, std::clamp(shade, 0, RAMP - 1)));
                    face[i] = m.face[t];
                }
        }
        if (look != Look::Solid) {
            // silueta, cambios de profundidad y aristas (o las bandas en figuras redondas)
            auto group = [&](int x, int y) {
                if (!r.inside(x, y) || face[y * size + x] < 0) return -1;
                int const id = face[y * size + x];
                if (!smooth) return id;
                return shape == Shape::Torus || shape == Shape::Knot ? id / 27 : id / 42;
            };
            Raster lines(size, size);
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x) {
                    int const here = group(x, y);
                    if (here < 0) continue;
                    bool const rim = group(x - 1, y) < 0 || group(x, y - 1) < 0 || group(x + 1, y) < 0 ||
                                     group(x, y + 1) < 0;
                    if (rim || group(x + 1, y) != here || group(x, y + 1) != here)
                        lines.set(x, y, rampColor(hue, rim ? 6 : 5));
                }
            if (look == Look::Neon) {   // halo tenue y nucleo casi blanco
                Raster glow = lines;
                outline(glow, rampColor(hue, 3));
                for (int y = 0; y < size; ++y)
                    for (int x = 0; x < size; ++x) {
                        if (lines.get(x, y) != EMPTY) glow.set(x, y, rampColor(hue, 7));
                        else if (glow.get(x, y) == EMPTY && face[y * size + x] >= 0) glow.set(x, y, rampColor(hue, 0));
                    }
                r = std::move(glow);
            } else {
                r = std::move(lines);
            }
        } else if (!smooth) {   // aristas luminosas
            auto const at = [&](int x, int y) { return r.inside(x, y) ? face[y * size + x] : -1; };
            std::vector<std::pair<int, int>> edges;
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x) {
                    int const here = at(x, y);
                    if (here < 0) continue;
                    if (at(x + 1, y) != here || at(x, y + 1) != here || at(x - 1, y) < 0 || at(x, y - 1) < 0)
                        edges.push_back({x, y});
                }
            for (auto [x, y] : edges) r.set(x, y, rampColor(hue, 6));
        }
        out.push_back(std::move(r));
    }
    return out;
}

bool decodeGif(uint8_t const* data, size_t size, Gif& out) {
    out = {};
    if (size < 13 || (std::memcmp(data, "GIF87a", 6) && std::memcmp(data, "GIF89a", 6))) return false;
    size_t pos = 6;
    auto byte = [&]() -> int { return pos < size ? data[pos++] : -1; };
    auto word = [&]() { int const a = byte(), b = byte(); return a < 0 || b < 0 ? -1 : a | (b << 8); };

    out.w = word();
    out.h = word();
    int const flags = byte();
    pos += 2;
    if (out.w <= 0 || out.h <= 0 || out.w > 2048 || out.h > 2048) return false;
    std::vector<uint8_t> global;
    auto readTable = [&](std::vector<uint8_t>& table, int f) {
        size_t const n = 3u << ((f & 7) + 1);
        if (pos + n > size) return false;
        table.assign(data + pos, data + pos + n);
        pos += n;
        return true;
    };
    if ((flags & 0x80) && !readTable(global, flags)) return false;

    std::vector<uint8_t> canvas(static_cast<size_t>(out.w) * out.h * 4, 0);
    int transparent = -1, disposal = 0;
    size_t budget = 64u << 20;   // tope de memoria para todos los cuadros

    auto skip = [&] {
        for (int n = byte(); n > 0; n = byte()) pos += n;
    };

    while (pos < size) {
        int const block = byte();
        if (block == 0x3B || block < 0) break;
        if (block == 0x21) {
            int const label = byte();
            if (label == 0xF9 && byte() == 4) {
                int const f = byte();
                word();
                int const t = byte();
                transparent = (f & 1) ? t : -1;
                disposal = (f >> 2) & 7;
            }
            skip();
            continue;
        }
        if (block != 0x2C) break;

        int const left = word(), top = word(), w = word(), h = word(), f = byte();
        if (w <= 0 || h <= 0 || left < 0 || top < 0 || w > 2048 || h > 2048) break;
        std::vector<uint8_t> local;
        if ((f & 0x80) && !readTable(local, f)) break;
        auto const& table = local.empty() ? global : local;

        int const minCode = byte();
        if (minCode < 2 || minCode > 8) break;
        std::vector<uint8_t> packed;
        for (int n = byte(); n > 0; n = byte()) {
            if (pos + n > size) break;
            packed.insert(packed.end(), data + pos, data + pos + n);
            pos += n;
        }

        // LZW
        std::vector<uint8_t> pixels;
        size_t const want = static_cast<size_t>(w) * h;
        pixels.reserve(want);
        int const clear = 1 << minCode, end = clear + 1;
        std::array<int, 4096> prefix{};
        std::array<uint8_t, 4096> suffix{}, first{};
        for (int i = 0; i < clear; ++i) { prefix[i] = -1; suffix[i] = first[i] = static_cast<uint8_t>(i); }
        int codeSize = minCode + 1, next = end + 1, previous = -1;
        unsigned bits = 0;
        int count = 0;
        size_t in = 0;
        std::vector<uint8_t> stack;
        while (pixels.size() < want) {
            while (count < codeSize && in < packed.size()) { bits |= packed[in++] << count; count += 8; }
            if (count < codeSize) break;
            int const code = bits & ((1u << codeSize) - 1);
            bits >>= codeSize;
            count -= codeSize;
            if (code == clear) { codeSize = minCode + 1; next = end + 1; previous = -1; continue; }
            if (code == end || code > next || (previous < 0 && code >= clear)) break;
            if (previous >= 0 && next < 4096) {
                prefix[next] = previous;
                first[next] = first[previous];
                suffix[next] = code == next ? first[previous] : first[code];
                ++next;
                if (next == (1 << codeSize) && codeSize < 12) ++codeSize;
            }
            previous = code;
            stack.clear();
            for (int c = code; c >= 0 && stack.size() < 4096; c = prefix[c]) stack.push_back(suffix[c]);
            for (auto it = stack.rbegin(); it != stack.rend() && pixels.size() < want; ++it) pixels.push_back(*it);
        }

        auto const before = canvas;
        bool const interlaced = f & 0x40;
        std::vector<int> order;
        if (interlaced) {
            int const starts[] = {0, 4, 2, 1}, steps[] = {8, 8, 4, 2};
            for (int pass = 0; pass < 4; ++pass)
                for (int y = starts[pass]; y < h; y += steps[pass]) order.push_back(y);
        } else {
            for (int y = 0; y < h; ++y) order.push_back(y);
        }
        for (size_t i = 0; i < pixels.size(); ++i) {
            int const x = left + static_cast<int>(i % w), y = top + order[i / w];
            int const c = pixels[i];
            if (x >= out.w || y >= out.h || c == transparent || static_cast<size_t>(c * 3 + 2) >= table.size()) continue;
            auto d = &canvas[(static_cast<size_t>(y) * out.w + x) * 4];
            d[0] = table[c * 3]; d[1] = table[c * 3 + 1]; d[2] = table[c * 3 + 2]; d[3] = 255;
        }
        if (canvas.size() > budget) break;
        budget -= canvas.size();
        out.frames.push_back({canvas});
        if (out.frames.size() >= 64) break;

        if (disposal == 2) {
            for (int y = top; y < std::min(top + h, out.h); ++y)
                for (int x = left; x < std::min(left + w, out.w); ++x)
                    std::memset(&canvas[(static_cast<size_t>(y) * out.w + x) * 4], 0, 4);
        } else if (disposal == 3) {
            canvas = before;
        }
        transparent = -1;
        disposal = 0;
    }
    return !out.frames.empty();
}

int countPieces(Raster const& r) {
    int n = 0;
    squares(r, [&](int, int, int, int) { ++n; });
    return n;
}

std::string artString(std::vector<Raster> const& frames, Placement const& p) {
    std::string s;
    std::vector<bool> used(COLORS, false);
    bool const animated = frames.size() > 1;
    for (size_t f = 0; f < frames.size(); ++f) {
        auto const& r = frames[f];
        squares(r, [&](int x, int y, int n, int c) {
            used[c] = true;
            // 211 es el cuadrado de 1 bloque: con escala cubre los tamanos grandes
            int const id = n >= 4 ? 211 : n == 2 ? 916 : 917;
            float const scale = p.cell / CELL * (n >= 4 ? n / 4.f : 1.f);
            std::string extra = kv(121, 1) + kv(21, FIRST_ART_CHANNEL + c) + kv(22, FIRST_ART_CHANNEL + c);
            if (std::abs(scale - 1.f) > .001f) extra += kv(32, scale);
            if (animated) extra += kv(57, p.firstGroup + static_cast<int>(f));
            s += object(id, p.x + (x + n / 2.f) * p.cell, p.y + (r.h - y - n / 2.f) * p.cell, p.layer, extra);
        });
    }
    if (s.empty()) return s;
    for (int c = 0; c < COLORS; ++c) {
        if (!used[c]) continue;
        auto const rgb = paletteColor(c);
        s += object(899, 0, 915 + c * 2, p.layer,
            kv(7, rgb.r) + kv(8, rgb.g) + kv(9, rgb.b) + kv(10, 0) + kv(23, FIRST_ART_CHANNEL + c) + kv(35, 1));
    }
    if (!animated) return s;

    auto toggle = [&](float x, int frame, bool on) {
        std::string extra = kv(51, p.firstGroup + frame);
        if (on) extra += kv(56, 1);
        s += object(1049, x, 1100, p.layer, extra);
    };
    int const n = static_cast<int>(frames.size());
    for (int f = 1; f < n; ++f) toggle(0, f, false);
    // la animacion corre mientras el jugador pasa cerca (velocidad 1x = 311.58/s)
    float const step = 311.58f / std::clamp(p.fps, 1.f, 30.f);
    int current = 0;
    int const steps = std::min(400, static_cast<int>(1400 / step));
    for (int i = 1; i <= steps; ++i) {
        float const x = std::max(1.f, p.x - 600) + i * step;
        int const next = i % n;
        toggle(x, next, true);
        toggle(x, current, false);
        current = next;
    }
    return s;
}

std::string effectString(EffectOptions const& o) {
    std::mt19937 g(o.seed);
    int const power = std::clamp(o.intensity, 1, 3);
    float const beat = 311.58f * 60.f / std::clamp(o.bpm, 60.f, 240.f);
    float const end = std::max(o.endX, o.startX + beat * 8);
    std::string s;
    Color8 const vivid[] = {{255,40,140}, {0,200,255}, {140,70,255}, {255,160,0}, {30,230,130}};
    Color8 const soft[] = {{20,30,70}, {40,20,70}, {10,50,70}, {50,20,50}};

    auto pulse = [&](float x, int channel, Color8 c, float out) {
        s += object(1006, x, 930, o.layer, kv(7, c.r) + kv(8, c.g) + kv(9, c.b) + kv(45, .02f) +
                    kv(46, .03f) + kv(47, out) + kv(51, channel) + kv(52, 0));
    };
    auto color = [&](float x, int channel, Color8 c, float time) {
        s += object(899, x, 960, o.layer,
                    kv(7, c.r) + kv(8, c.g) + kv(9, c.b) + kv(10, time) + kv(23, channel) + kv(35, 1));
    };
    auto shake = [&](float x, float strength) {
        s += object(1520, x, 990, o.layer, kv(75, strength) + kv(84, 0) + kv(10, .2f));
    };
    auto enter = [&](float x, int id) { s += object(id, x, 1020, o.layer, ""); };

    int const beats = static_cast<int>((end - o.startX) / beat);
    for (int i = 0; i < beats && i < 2000; ++i) {
        float const x = o.startX + i * beat;
        if (o.preset == Preset::Epic) {
            if (i % (4 - power) == 0) pulse(x, 1000, vivid[(i / 8) % 5], beat / 400);
            if (i % 4 == 0) shake(x, .5f * power);
            if (i % 8 == 0) color(x, 1001, vivid[(i / 8 + 2) % 5], .3f);
            if (i % 16 == 0) enter(x, (i / 16) % 2 ? 23 : 27);
        } else if (o.preset == Preset::Neon) {
            pulse(x, 1002, vivid[i % 5], beat / 350);
            if (i % 2 == 0) pulse(x, 1004, vivid[(i + 2) % 5], beat / 350);
            if (i % 8 == 0) color(x, 1000, soft[(i / 8) % 4], 1);
            if (power > 1 && i % 8 == 4) pulse(x, 1000, vivid[(i / 8) % 5], .2f);
        } else if (o.preset == Preset::Calm) {
            if (i % 8 == 0) color(x, 1000, soft[(i / 8) % 4], 2);
            if (i % 8 == 4) color(x, 1001, soft[(i / 8 + 1) % 4], 2);
            if (i == 0) enter(x, 22);
        } else {   // confeti: piezas de colores que caen en grupos que se mueven
            for (int k = 0; k < power * 2; ++k) {
                int const c = static_cast<int>(g() % 5);
                float const px = x + static_cast<int>(g() % 1000) / 1000.f * beat;
                float const py = 120 + static_cast<int>(g() % 300);
                s += object(1764, px, py, o.layer, kv(121, 1) + kv(32, .45f) + kv(6, static_cast<int>(g() % 360)) +
                            kv(21, 990 + c) + kv(22, 990 + c) + kv(24, 7) + kv(57, 8990));
            }
            if (i % 4 == 0)   // bajan y vuelven a subir
                s += object(901, x, 1050, o.layer,
                            kv(28, 0) + kv(29, (i / 4) % 2 ? 30 : -30) + kv(10, beat * 4 / 311.58f) + kv(51, 8990));
        }
    }
    if (o.preset == Preset::Confetti)
        for (int c = 0; c < 5; ++c) color(0, 990 + c, vivid[c], 0);
    return s;
}

}
