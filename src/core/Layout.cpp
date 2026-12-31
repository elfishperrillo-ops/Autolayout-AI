// Generador de layouts: arma tramos sobre un relieve y descarta los que la
// simulacion del cubo no logra pasar. Las secciones de vuelo se construyen
// alrededor de la ruta, asi que la ruta siempre queda libre.
#include "Core.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <random>
#include <set>
#include <tuple>

namespace al {
namespace {
    constexpr float B = 30.f;
    constexpr float SPEED = 311.58f, DT = 1.f / 60.f, GRAVITY = 2794.f, JUMP = 603.7f;

    enum { BLOCK = 1, SPIKE = 8, PAD = 35, ORB = 36, GEAR_A = 85, GEAR_B = 86, SAW_BIG = 88, SAW_MID = 89,
           CUBE = 12, SHIP = 13, UFO = 111, WAVE = 660 };

    struct Node { float x, y, vy; bool ground; int orb; int parent; };

    struct Builder {
        LayoutOptions o;
        std::mt19937 g;
        int d;
        float origin;                                   // x de la columna 0
        std::vector<Obj> out;
        std::set<std::tuple<int, int, int>> taken;
        std::map<int, std::vector<size_t>> columns;     // objetos por columna
        std::vector<Node> nodes;
        std::vector<int> frontier;
        std::vector<PathPoint> path;
        int col = 0, base = 0, ceiling = 8, sinceDecor = 0, previous = -1;
        float simX = 0;

        explicit Builder(LayoutOptions const& options) : o(options), g(options.seed) {
            d = std::clamp(o.difficulty, 0, 5);
            origin = std::round(o.startX / B) * B + 15.f;
        }

        int rnd(int a, int b) { return a + static_cast<int>(g() % static_cast<unsigned>(b - a + 1)); }
        float X(int c) const { return origin + c * B; }

        void put(int id, float x, float y, float rot = 0) {
            if (y < 0) return;
            auto key = std::make_tuple(id, static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)));
            if (!taken.insert(key).second) return;
            columns[static_cast<int>(std::floor((x - origin + 15) / B))].push_back(out.size());
            out.push_back({id, x, y, rot});
        }
        void block(int c, int h) { put(BLOCK, X(c), 15 + h * B); }
        void spike(int c, int h, bool down = false) { put(SPIKE, X(c), 15 + h * B, down ? 180.f : 0.f); }
        void column(int c, int from, int to) {
            for (int h = std::max(0, from); h < to; ++h) block(c, h);
        }
        // suelo del relieve: todo lo que queda debajo del nivel base
        void terrain(int from, int to, int height) {
            for (int c = from; c < to; ++c) column(c, 0, height);
        }

        // ---------- simulacion del cubo ----------

        bool hits(Obj const& ob, float x, float y, float hw, float hh) const {
            float const dx = std::abs(ob.x - x), dy = std::abs(ob.y - y);
            if (ob.id == SPIKE) return dx < hw + 4.f && dy < hh + 7.f;
            if (ob.id == SAW_MID || ob.id == SAW_BIG) {
                float const r = ob.id == SAW_BIG ? 30.f : 17.f;
                float const nx = std::max(0.f, dx - hw), ny = std::max(0.f, dy - hh);
                return nx * nx + ny * ny < r * r;
            }
            return false;
        }

        // avanza un paso; false = muerte
        bool step(Node& n, bool jump) const {
            float const before = n.y - 15.f;
            if (jump) n.vy = JUMP;
            n.x += SPEED * DT;
            n.vy = std::max(n.vy - GRAVITY * DT, -810.f);
            n.y += n.vy * DT;
            n.ground = false;
            if (n.y <= 15.f) { n.y = 15.f; n.vy = 0; n.ground = true; }
            int const c = static_cast<int>(std::floor((n.x - origin + 15) / B));
            // primero apoyarse, despues comprobar golpes
            for (int i = c - 1; i <= c + 1; ++i) {
                auto const found = columns.find(i);
                if (found == columns.end()) continue;
                for (size_t index : found->second) {
                    auto const& ob = out[index];
                    if (ob.id != BLOCK || std::abs(ob.x - n.x) >= 30.f || std::abs(ob.y - n.y) >= 30.f) continue;
                    if (n.vy <= 0 && before >= ob.y + 15.f - 10.f) {
                        n.y = ob.y + 30.f;
                        n.vy = 0;
                        n.ground = true;
                    }
                }
            }
            for (int i = c - 2; i <= c + 2; ++i) {
                auto const found = columns.find(i);
                if (found == columns.end()) continue;
                for (size_t index : found->second) {
                    auto const& ob = out[index];
                    if (ob.id == BLOCK) {
                        if (std::abs(ob.x - n.x) < 20.f && std::abs(ob.y - n.y) < 20.f) return false;
                    } else if (ob.id == PAD) {
                        if (std::abs(ob.x - n.x) < 25.f && std::abs(ob.y - (n.y - 13.f)) < 8.f && n.vy <= 0) {
                            n.vy = JUMP * 1.36f;
                            n.ground = false;
                        }
                    } else if (hits(ob, n.x, n.y, 15.f, 15.f)) {
                        return false;
                    }
                }
            }
            return true;
        }

        int orbAt(Node const& n) const {
            int const c = static_cast<int>(std::floor((n.x - origin + 15) / B));
            for (int i = c - 1; i <= c + 1; ++i) {
                auto const found = columns.find(i);
                if (found == columns.end()) continue;
                for (size_t index : found->second) {
                    auto const& ob = out[index];
                    if (ob.id == ORB && std::abs(ob.x - n.x) < 30.f && std::abs(ob.y - n.y) < 30.f)
                        return static_cast<int>(index) + 1;
                }
            }
            return 0;
        }

        // avanza todas las rutas vivas hasta "until"
        bool simulate(float until) {
            int const decide = d >= 5 ? 1 : 2;   // en menor dificultad la ventana de salto es mas ancha
            while (simX < until) {
                std::vector<int> next;
                std::set<std::tuple<int, int, bool, int>> seen;
                int const tick = static_cast<int>(std::lround(simX / (SPEED * DT)));
                for (int index : frontier) {
                    for (int choice = 0; choice < 2; ++choice) {
                        Node n = nodes[index];
                        if (choice == 1) {
                            if (tick % decide) continue;
                            int const orb = n.ground ? 0 : this->orbAt(n);
                            if (!n.ground && (orb == 0 || orb == n.orb)) continue;
                            if (orb) n.orb = orb;
                        }
                        n.parent = index;
                        if (!this->step(n, choice == 1)) continue;
                        auto key = std::make_tuple(static_cast<int>(std::lround(n.y / 2)),
                                                   static_cast<int>(std::lround(n.vy / 25)), n.ground, n.orb);
                        if (next.size() >= 240 || !seen.insert(key).second) continue;
                        next.push_back(static_cast<int>(nodes.size()));
                        nodes.push_back(n);
                    }
                }
                if (next.empty()) return false;
                frontier = std::move(next);
                simX += SPEED * DT;
            }
            return true;
        }

        void restart(float x, float y) {   // empieza una ruta nueva (inicio o salida de vuelo)
            nodes.push_back({x, y, 0, true, 0, -1});
            frontier = {static_cast<int>(nodes.size()) - 1};
            simX = x;
        }

        void flushPath() {
            if (frontier.empty()) return;
            // la ruta que acaba en el suelo es la mas natural
            int best = frontier.front();
            for (int i : frontier)
                if (nodes[i].ground) { best = i; break; }
            std::vector<PathPoint> part;
            for (int i = best; i >= 0; i = nodes[i].parent) part.push_back({nodes[i].x, nodes[i].y});
            path.insert(path.end(), part.rbegin(), part.rend());
            frontier.clear();
        }

        // ---------- adornos del techo y relieve ----------

        void canopy(int from, int to) {
            bool const cave = o.theme == 3;
            for (int c = from; c < to; ++c) {
                if (c % 4 == 0) ceiling = std::clamp(ceiling + rnd(-1, 1), cave ? 6 : 7, cave ? 8 : 9);
                int const low = base + ceiling;
                column(c, low, low + 2);
                if (c % 11 == 3) column(c, low + 2, low + 4);
                if (rnd(0, cave ? 2 : 5) == 0) spike(c, low - 1, true);
                if (++sinceDecor >= (o.theme == 1 ? 7 : 13)) {
                    sinceDecor = 0;
                    put(rnd(0, 1) ? GEAR_A : GEAR_B, X(c), 15 + (low + 1) * B);
                }
            }
        }

        // ---------- tramos ----------

        // devuelve el largo en columnas; new_base = altura a la salida
        int chunk(int kind, int& newBase) {
            int const c = col, h = base;
            switch (kind) {
                case 0: {   // picos
                    int const most = d == 0 ? 1 : d < 3 ? 2 : 3;
                    int const n = rnd(1, most);
                    terrain(c, c + n + 2, h);
                    for (int i = 0; i < n; ++i) spike(c + 1 + i, h);
                    return n + 2;
                }
                case 1: {   // subir un escalon
                    newBase = std::min(4, h + 1);
                    terrain(c, c + 3, h);
                    terrain(c + 3, c + 7, newBase);
                    return 7;
                }
                case 2: {   // bajar
                    newBase = std::max(0, h - rnd(1, 2));
                    terrain(c, c + 2, h);
                    terrain(c + 2, c + 7, newBase);
                    if (d >= 2 && newBase < h) spike(c + 5, newBase);
                    return 7;
                }
                case 3: {   // torres que suben con picos entre ellas
                    int const towers = d >= 3 ? 3 : 2, gap = d >= 2 ? 3 : 2;
                    terrain(c, c + 2, h);
                    int at = c + 2;
                    for (int t = 0; t < towers; ++t) {
                        terrain(at, at + 2, h + 1 + t);
                        at += 2;
                        if (t + 1 < towers) {
                            terrain(at, at + gap, h);
                            for (int i = 0; i < gap; ++i) spike(at + i, h);
                            at += gap;
                        }
                    }
                    terrain(at, at + 5, h);
                    return at + 5 - c;
                }
                case 4: {   // plataformas flotantes sobre un mar de picos
                    int const count = rnd(2, d >= 3 ? 4 : 3);
                    int at = c + 1;
                    terrain(c, c + 1, h);
                    for (int p = 0; p < count; ++p) {
                        int const up = h + 1 + p % 2;
                        for (int i = 0; i < 2; ++i) spike(at + i, h);
                        at += 2;
                        for (int i = 0; i < 3; ++i) {
                            block(at + i, up - 1 + (p % 2 ? 0 : 0));
                        }
                        at += 3;
                    }
                    terrain(c + 1, at + 4, h);
                    return at + 4 - c;
                }
                case 5: {   // orbe sobre un foso de picos
                    int const wide = d >= 3 ? 7 : 6;
                    terrain(c, c + wide + 5, h);
                    for (int i = 0; i < wide; ++i) spike(c + 2 + i, h);
                    put(ORB, X(c + 2 + wide / 2), 15 + (h + 2) * B);
                    return wide + 5;
                }
                case 6: {   // trampolin hacia una repisa alta
                    terrain(c, c + 13, h);
                    put(PAD, X(c + 2), h * B + 2);
                    for (int i = 4; i < 7; ++i) spike(c + i, h);
                    for (int i = 7; i < 11; ++i) column(c + i, h, h + 3);
                    return 14 + (terrain(c + 13, c + 14, h), 0);
                }
                case 7: {   // repisa larga con pico encima
                    int const len = 10 + rnd(0, 3);
                    terrain(c, c + 2, h);
                    terrain(c + 2, c + 2 + len, h + 1);
                    spike(c + 2 + len / 2 + 1, h + 1);
                    if (d >= 3) spike(c + 2 + len / 2 + 2, h + 1);
                    terrain(c + 2 + len, c + len + 6, h);
                    return len + 6;
                }
                case 8: {   // tunel bajo
                    int const len = 11;
                    terrain(c, c + len + 2, h);
                    for (int i = 2; i < len; ++i) {
                        column(c + i, h + 4, h + 6);
                        if (i % 3 == 0) put(GEAR_B, X(c + i), 15 + (h + 6) * B);
                    }
                    spike(c + 6, h);
                    return len + 2;
                }
                default: {  // sierra medio enterrada
                    int const n = d >= 3 ? 2 : 1;
                    terrain(c, c + 3 + n * 6, h);
                    for (int i = 0; i < n; ++i) put(SAW_MID, X(c + 3 + i * 6), h * B + 4);
                    return 3 + n * 6;
                }
            }
        }

        int pick() {
            std::vector<int> bag = {0, 0, 0, 1, 2};
            if (d >= 1) bag.insert(bag.end(), {3, 7, 8});
            if (d >= 1 && o.orbs) bag.insert(bag.end(), {5, 6});
            if (d >= 2) bag.insert(bag.end(), {4, 4, 3, 9});
            if (o.theme == 1) bag.insert(bag.end(), {9, 9, 9});
            if (o.theme == 2) bag.insert(bag.end(), {1, 3, 3, 4, 4});
            if (o.theme == 3) bag.insert(bag.end(), {8, 8, 0});
            int kind = bag[g() % bag.size()];
            if (base >= 3 && (kind == 1 || kind == 3)) kind = 2;
            // en el suelo no se puede bajar, y nunca el mismo tramo dos veces seguidas
            if (base == 0 && kind == 2) kind = 1;
            if (kind == previous) kind = kind == 0 ? 1 : 0;
            previous = kind;
            return kind;
        }

        // Quita lo puesto desde "size" (para reintentar un tramo)
        void rollback(size_t size) {
            for (auto it = columns.begin(); it != columns.end(); ++it) {
                auto& list = it->second;
                list.erase(std::remove_if(list.begin(), list.end(), [&](size_t i) { return i >= size; }), list.end());
            }
            for (size_t i = size; i < out.size(); ++i)
                taken.erase(std::make_tuple(out[i].id, static_cast<int>(std::lround(out[i].x)),
                                            static_cast<int>(std::lround(out[i].y))));
            out.resize(size);
        }

        void flat(int len) {
            terrain(col, col + len, base);
            canopy(col, col + len);
            col += len;
            this->simulate(X(col) - 45);
        }

        void cubeChunk() {
            for (int attempt = 0; attempt < 8; ++attempt) {
                size_t const objects = out.size(), states = nodes.size();
                auto const alive = frontier;
                float const at = simX;
                int const oldCeiling = ceiling, oldDecor = sinceDecor, kind = this->pick();
                int newBase = base;
                int const len = this->chunk(kind, newBase);
                int const oldBase = base;
                base = std::max(base, newBase);      // el techo respeta la parte mas alta
                if (kind == 3) base += d >= 3 ? 2 : 1;
                canopy(col, col + len);
                base = oldBase;
                if (this->simulate(X(col + len) - 45)) {
                    col += len;
                    base = newBase;
                    int const rest[] = {5, 4, 3, 3, 2, 2};
                    this->flat(rest[d] + rnd(0, 1));
                    return;
                }
                this->rollback(objects);
                nodes.resize(states);
                frontier = alive;
                simX = at;
                ceiling = oldCeiling;
                sinceDecor = oldDecor;
            }
            this->flat(6);
        }

        // ---------- vuelo ----------

        void flight(int portal) {
            flat(5);
            put(portal, X(col - 2), base * B + 45);
            this->flushPath();
            bool const wave = portal == WAVE;
            int const gaps[] = {7, 6, 6, 5, 5, 4};
            int const gap = gaps[d] + (wave ? 0 : portal == UFO ? 1 : 0);
            int const len = 40 + d * 4;
            int low = base;                     // primer bloque libre del corredor
            int dir = 1, run = 0;
            std::vector<int> floors;
            for (int i = 0; i < len; ++i) {
                bool const last = i >= len - 8;
                if (i > 4) {
                    if (last) {
                        if (low > base) --low;
                        else if (low < base) ++low;
                    } else if (wave) {          // zigzag a 45 grados
                        if (run-- <= 0) { dir = -dir; run = rnd(3, 5); }
                        low = std::clamp(low + dir, 1, 6);
                    } else if (i % 4 == 0) {
                        low = std::clamp(low + (i < 16 ? 1 : rnd(-1, 1)), 1, 5);
                    }
                }
                floors.push_back(low);
                int const c = col + i;
                column(c, 0, low);
                column(c, low + gap, std::max(low + gap + 2, base + 9));
                // picos en el borde y sierras, siempre fuera de la ruta
                if (i > 6 && !last && !wave) {
                    if (i % 6 == 2 && gap >= 5) spike(c, low);
                    if (i % 6 == 5 && gap >= 5) spike(c, low + gap - 1, true);
                    if (i % 13 == 0) put(GEAR_A, X(c), 15 + (low + gap + 1) * B);
                }
                if (wave && i % 9 == 4) put(GEAR_B, X(c), 15 + (low + gap + 1) * B);
                path.push_back({X(c), low * B + gap * B / 2});
            }
            // pilares centrales con huecos generosos a los lados
            if (!wave && gap >= 7)
                for (int i = 14; i < len - 12; i += 12) put(SAW_MID, X(col + i), (floors[i] + gap) * B - 8);
            col += len;
            put(CUBE, X(col - 3), base * B + gap * B / 2);
            flat(9);
            frontier.clear();
            this->restart(X(col) - 45, base * B + 15);
            for (int i = col - 9; i < col - 1; ++i) path.push_back({X(i), base * B + 15});
        }

        Layout run() {
            float const length = 2700.f + 1500.f * std::clamp(o.length, 0, 4);
            int const total = static_cast<int>(length / B);
            std::vector<std::pair<float, int>> flights;
            std::vector<int> modes;
            if (o.ship) modes.push_back(SHIP);
            if (o.wave) modes.push_back(WAVE);
            if (o.ufo) modes.push_back(UFO);
            for (size_t i = 0; i < modes.size(); ++i)
                flights.push_back({static_cast<float>(i + 1) / (modes.size() + 1), modes[i]});

            this->restart(X(0), 15);
            flat(6);
            size_t next = 0;
            while (col < total) {
                if (next < flights.size() && col > total * flights[next].first * .85f) {
                    flight(flights[next++].second);
                    continue;
                }
                this->cubeChunk();
            }
            while (next < flights.size()) flight(flights[next++].second);
            flat(8);
            this->simulate(X(col) - 15);
            this->flushPath();
            return {std::move(out), std::move(path), X(col)};
        }
    };
}

Layout buildLayout(LayoutOptions const& options) {
    return Builder(options).run();
}

std::vector<Obj> generateLayout(LayoutOptions const& options) {
    return buildLayout(options).objects;
}

}
