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

    // Recorre las celdas juntando cuadrados del mismo color: 4x4, 2x2 o 1x1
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
                int const n = fits(x, y, 4, c) ? 4 : fits(x, y, 2, c) ? 2 : 1;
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

    struct Vec { float x, y, z; };
    struct Mesh { std::vector<Vec> v; std::vector<std::vector<int>> faces; };

    Mesh mesh(Shape s) {
        if (s == Shape::Cube)
            return {{{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}},
                    {{0,1,2,3},{5,4,7,6},{4,0,3,7},{1,5,6,2},{3,2,6,7},{4,5,1,0}}};
        if (s == Shape::Pyramid)
            return {{{-1,-1,-1},{1,-1,-1},{1,-1,1},{-1,-1,1},{0,1.3f,0}},
                    {{0,1,2,3},{0,4,1},{1,4,2},{2,4,3},{3,4,0}}};
        if (s == Shape::Diamond)
            return {{{1,0,0},{-1,0,0},{0,1.35f,0},{0,-1.35f,0},{0,0,1},{0,0,-1}},
                    {{0,2,4},{4,2,1},{1,2,5},{5,2,0},{4,3,0},{1,3,4},{5,3,1},{0,3,5}}};
        float const t = 1.618f, k = .72f;  // icosaedro
        Mesh m{{{-1,t,0},{1,t,0},{-1,-t,0},{1,-t,0},{0,-1,t},{0,1,t},{0,-1,-t},{0,1,-t},
                {t,0,-1},{t,0,1},{-t,0,-1},{-t,0,1}},
               {{0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},
                {3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}}};
        for (auto& p : m.v) p = {p.x * k, p.y * k, p.z * k};
        return m;
    }

    int level(int r, int g, int b) { return r * 16 + g * 4 + b; }
    // sombra, medio, luz para cada color
    std::array<std::array<int, 3>, HUES> const SHADES = {{
        {level(1,0,0), level(2,0,1), level(3,1,2)},   // rosa/rojo
        {level(0,1,1), level(0,2,3), level(1,3,3)},   // cian
        {level(1,1,0), level(2,2,0), level(3,3,1)},   // amarillo
        {level(0,1,0), level(0,2,1), level(1,3,1)},   // verde
        {level(1,0,1), level(1,0,2), level(2,1,3)},   // morado
        {level(1,1,1), level(2,2,2), level(3,3,3)},   // gris
    }};
}

Color8 paletteColor(int i) {
    i = std::clamp(i, 0, PALETTE - 1);
    return {(i / 16) * 85, ((i / 4) % 4) * 85, (i % 4) * 85};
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

Raster textRaster(std::string const& text, bool bold, bool italic, int scale, int color) {
    scale = std::clamp(scale, 1, 4);
    std::string s = text.substr(0, 16);
    if (s.empty()) return {};
    int const advance = bold ? 7 : 6;
    int const slant = italic ? 3 : 0;
    Raster base(static_cast<int>(s.size()) * advance + slant, 7);
    for (size_t i = 0; i < s.size(); ++i) {
        char const c = static_cast<char>(std::toupper(static_cast<unsigned char>(s[i])));
        for (auto const& g : FONT) {
            if (g.c != c) continue;
            for (int y = 0; y < 7; ++y)
                for (int x = 0; x < 5; ++x) {
                    if (!(g.rows[y] & (16 >> x))) continue;
                    int const px = static_cast<int>(i) * advance + x + (italic ? (6 - y) / 2 : 0);
                    base.set(px, y, color);
                    if (bold) base.set(px + 1, y, color);
                }
        }
    }
    Raster out(base.w * scale, base.h * scale);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x) out.set(x, y, base.get(x / scale, y / scale));
    return out;
}

std::vector<Raster> render3D(Shape shape, int hue, int size, int frames) {
    auto const m = mesh(shape);
    size = std::clamp(size, 12, 64);
    frames = std::clamp(frames, 1, 16);
    hue = std::clamp(hue, 0, HUES - 1);
    // cubo y piramide se repiten cada 90 grados, la esfera cada 72
    float const period = shape == Shape::Sphere ? 2 * PI / 5 : PI / 2;
    std::vector<Raster> out;
    for (int f = 0; f < frames; ++f) {
        float const a = period * f / frames, tilt = .45f;
        std::vector<Vec> p;
        for (auto v : m.v) {
            float const x = v.x * std::cos(a) + v.z * std::sin(a);
            float const z = -v.x * std::sin(a) + v.z * std::cos(a);
            p.push_back({x, v.y * std::cos(tilt) - z * std::sin(tilt), v.y * std::sin(tilt) + z * std::cos(tilt)});
        }
        struct Face { float depth; int color; std::vector<std::pair<float, float>> pts; };
        std::vector<Face> faces;
        for (auto const& face : m.faces) {
            Vec center{0, 0, 0};
            for (int i : face) { center.x += p[i].x; center.y += p[i].y; center.z += p[i].z; }
            float const n = static_cast<float>(face.size());
            center = {center.x / n, center.y / n, center.z / n};
            Vec const& u = p[face[0]]; Vec const& v = p[face[1]]; Vec const& w = p[face[2]];
            Vec normal{(v.y - u.y) * (w.z - u.z) - (v.z - u.z) * (w.y - u.y),
                       (v.z - u.z) * (w.x - u.x) - (v.x - u.x) * (w.z - u.z),
                       (v.x - u.x) * (w.y - u.y) - (v.y - u.y) * (w.x - u.x)};
            float const len = std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
            // las figuras son convexas: la normal siempre apunta hacia afuera del centro
            float sign = normal.x * center.x + normal.y * center.y + normal.z * center.z < 0 ? -1.f : 1.f;
            float const light = sign * (-.45f * normal.x + .65f * normal.y + .6f * normal.z) / len;
            Face result{center.z, SHADES[hue][light > .6f ? 2 : light > .15f ? 1 : 0], {}};
            for (int i : face)
                result.pts.push_back({size / 2.f + p[i].x * size * .29f, size / 2.f - p[i].y * size * .29f});
            faces.push_back(result);
        }
        std::sort(faces.begin(), faces.end(), [](Face const& a, Face const& b) { return a.depth < b.depth; });
        Raster r(size, size);
        for (auto const& face : faces) {
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size; ++x) {
                    bool inside = false;
                    float const px = x + .5f, py = y + .5f;
                    for (size_t i = 0, j = face.pts.size() - 1; i < face.pts.size(); j = i++) {
                        auto const& [ax, ay] = face.pts[i];
                        auto const& [bx, by] = face.pts[j];
                        if ((ay > py) != (by > py) && px < (bx - ax) * (py - ay) / (by - ay) + ax)
                            inside = !inside;
                    }
                    if (inside) r.set(x, y, face.color);
                }
            }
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
    if (out.w <= 0 || out.h <= 0 || out.w > 1024 || out.h > 1024) return false;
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
    size_t budget = 16u << 20;   // tope de memoria para todos los cuadros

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
        if (w <= 0 || h <= 0 || left < 0 || top < 0 || w > 1024 || h > 1024) break;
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
    std::vector<bool> used(PALETTE, false);
    bool const animated = frames.size() > 1;
    for (size_t f = 0; f < frames.size(); ++f) {
        auto const& r = frames[f];
        squares(r, [&](int x, int y, int n, int c) {
            used[c] = true;
            int const id = n == 4 ? 211 : n == 2 ? 916 : 917;
            std::string extra = kv(121, 1) + kv(21, FIRST_ART_CHANNEL + c) + kv(22, FIRST_ART_CHANNEL + c);
            if (animated) extra += kv(57, p.firstGroup + static_cast<int>(f));
            s += object(id, p.x + (x + n / 2.f) * CELL, p.y + (r.h - y - n / 2.f) * CELL, p.layer, extra);
        });
    }
    if (s.empty()) return s;
    for (int c = 0; c < PALETTE; ++c) {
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
