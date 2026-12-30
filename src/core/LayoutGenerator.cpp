#include "LayoutGenerator.hpp"

#include <algorithm>
#include <random>

namespace autolayout {
    namespace {
        struct Builder {
            Options options;
            std::mt19937 rng;
            Layout layout;
            int difficulty;
            int density;

            explicit Builder(Options const& o)
              : options(o), rng(o.seed),
                difficulty(std::clamp(o.difficulty, 0, 2)),
                density(std::clamp(o.density, 0, 2)) {}

            int range(int min, int max) {
                return min + static_cast<int>(rng() % static_cast<std::uint32_t>(max - min + 1));
            }

            // Agrega la pieza completa solo si cabe, dejando "reserve" libres
            bool add(std::vector<Item> const& part, int reserve = 0) {
                if (options.maxObjects > 0 &&
                    static_cast<int>(layout.items.size() + part.size()) + reserve > options.maxObjects) {
                    layout.truncated = true;
                    return false;
                }
                layout.items.insert(layout.items.end(), part.begin(), part.end());
                return true;
            }

            // Construye una figura a partir de "column" y devuelve su ancho
            int pattern(int type, int column, std::vector<Item>& part) {
                auto block = [&](int x, int row) { part.push_back({BLOCK_ID, column + x, row}); };
                auto spike = [&](int x, int row) { part.push_back({SPIKE_ID, column + x, row}); };

                if (type == 0) { // grupo de pinchos
                    int count = range(1, difficulty + 1);
                    for (int i = 0; i < count; ++i) spike(i, 0);
                    return count;
                }
                if (type == 1) { // plataforma, con pincho en difícil
                    bool onTop = difficulty == 2 && range(0, 1) == 1;
                    int width = onTop ? range(11, 13) : range(5, 8);
                    for (int i = 0; i < width; ++i) block(i, 0);
                    if (onTop) spike(6, 1);
                    return width;
                }
                if (type == 2) { // escalera de dos o tres niveles
                    int levels = difficulty == 0 ? 2 : 3;
                    int step = 4;
                    for (int level = 0; level < levels; ++level) {
                        for (int i = 0; i < step; ++i) {
                            for (int row = 0; row <= level; ++row) block(level * step + i, row);
                        }
                    }
                    return levels * step;
                }
                if (type == 3) { // islas con pinchos entre ellas
                    int islands = range(3, 4);
                    int hole = difficulty == 0 ? 2 : 3;
                    int x = 0;
                    for (int n = 0; n < islands; ++n) {
                        for (int i = 0; i < 4; ++i) block(x + i, 0);
                        x += 4;
                        if (n + 1 < islands) {
                            for (int i = 0; i < hole; ++i) spike(x + i, 0);
                            x += hole;
                        }
                    }
                    return x;
                }
                // foso de pinchos con orbe amarillo
                int width = difficulty == 2 ? 7 : 6;
                for (int i = 0; i < width; ++i) spike(i, 0);
                part.push_back({YELLOW_ORB_ID, column + width / 2, 2});
                return width;
            }

            void cube(int column, int end) {
                constexpr int gapMin[3] = {8, 7, 5};
                constexpr int gapMax[3] = {10, 8, 7};
                constexpr int extraGap[3] = {3, 1, 0};
                bool counted = false;

                // Frases A B A C: se repite un motivo para que tenga estructura
                int types = difficulty == 0 ? 3 : 4;
                int phrase[4] = {};
                int index = 4;

                while (column < end) {
                    if (index == 4) {
                        phrase[0] = phrase[2] = range(0, types);
                        phrase[1] = (phrase[0] + range(1, types)) % (types + 1);
                        phrase[3] = (phrase[1] + range(1, types)) % (types + 1);
                        index = 0;
                    }
                    std::vector<Item> part;
                    int width = this->pattern(phrase[index++], column, part);

                    if (column + width > end || !add(part)) break;
                    if (!counted) { ++layout.cubeSections; counted = true; }
                    column += width + range(gapMin[difficulty], gapMax[difficulty]) + extraGap[density];
                }
            }

            // Túnel continuo: solo se colocan los bordes para ahorrar objetos
            int ship(int column, int end) {
                constexpr int gapSize[3] = {6, 5, 4};
                constexpr int hold[3] = {6, 4, 3};
                constexpr int spikeEvery[3] = {0, 11, 7};
                // Muro de salida (7 bloques) + portal de cube
                constexpr int exitObjects = 8;

                if (!add({{SHIP_PORTAL_ID, column, 1}}, exitObjects)) return column;
                ++layout.shipSections;

                int gap = gapSize[difficulty];
                int bottom = 2;
                int x = column + 8;
                int last = column + 6;
                int wait = hold[difficulty];
                int sinceSpike = 0;

                while (x <= end - 9) {
                    std::vector<Item> part;
                    bool changed = false;
                    int previous = bottom;
                    if (--wait <= 0) {
                        bottom = std::clamp(bottom + range(-1, 1), 1, SHIP_HEIGHT - gap - 1);
                        changed = bottom != previous;
                        wait = hold[difficulty] + density % 2 + range(0, 1);
                    }
                    part.push_back({BLOCK_ID, x, bottom - 1});
                    part.push_back({BLOCK_ID, x, bottom + gap});

                    int every = spikeEvery[difficulty];
                    if (every && ++sinceSpike >= every + (1 - density) * 3 && !changed) {
                        part.push_back({SPIKE_ID, x, bottom});
                        sinceSpike = 0;
                    }
                    if (!add(part, exitObjects)) break;
                    last = x++;
                }

                int exit = last + 9;
                std::vector<Item> wall;
                for (int row = 0; row < SHIP_HEIGHT; ++row) {
                    if (row < 3 || row > 5) wall.push_back({BLOCK_ID, exit, row});
                }
                wall.push_back({CUBE_PORTAL_ID, exit, 4});
                add(wall);
                return exit;
            }
        };
    }

    Layout generate(Options const& options) {
        Builder builder(options);
        int end = static_cast<int>(options.seconds * SPEED_1X / CELL);
        int column = 12; // zona libre al inicio

        if (options.mode == Mode::Cube) {
            builder.cube(column, end);
        }
        else if (options.mode == Mode::Ship) {
            builder.ship(column, std::max(end, column + 30));
        }
        else {
            // Alterna cube y ship; siempre hay al menos una de cada una
            do {
                int cubeEnd = column + builder.range(35, 50);
                builder.cube(column, cubeEnd);
                if (builder.layout.truncated) break;
                int shipStart = cubeEnd + 4;
                int shipEnd = shipStart + builder.range(45, 60);
                column = builder.ship(shipStart, shipEnd) + 12; // aterrizaje
            } while (column + 80 < end && !builder.layout.truncated);
            if (!builder.layout.truncated && column + 12 < end) builder.cube(column, end);
        }
        return builder.layout;
    }
}
