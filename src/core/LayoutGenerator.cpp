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
                if (static_cast<int>(layout.items.size() + part.size()) + reserve > options.maxObjects) {
                    layout.truncated = true;
                    return false;
                }
                layout.items.insert(layout.items.end(), part.begin(), part.end());
                return true;
            }

            void cube(int column, int end) {
                constexpr int gapMin[3] = {8, 6, 5};
                constexpr int gapMax[3] = {11, 8, 6};
                constexpr int extraGap[3] = {4, 1, 0};
                bool counted = false;

                while (column < end) {
                    std::vector<Item> part;
                    int width = 0;
                    int type = range(0, difficulty == 0 ? 1 : 2);

                    if (type == 0) {
                        width = range(1, difficulty + 1);
                        for (int i = 0; i < width; ++i) {
                            part.push_back({SPIKE_ID, column + i, 0});
                        }
                    }
                    else if (type == 1) {
                        bool spikeOnTop = difficulty == 2 && range(0, 1) == 1;
                        width = spikeOnTop ? range(11, 13) : range(4, 8);
                        for (int i = 0; i < width; ++i) {
                            part.push_back({BLOCK_ID, column + i, 0});
                        }
                        if (spikeOnTop) part.push_back({SPIKE_ID, column + 6, 1});
                    }
                    else {
                        int step = range(4, 5);
                        width = step * 2;
                        for (int i = 0; i < width; ++i) {
                            part.push_back({BLOCK_ID, column + i, 0});
                            if (i >= step) part.push_back({BLOCK_ID, column + i, 1});
                        }
                    }

                    if (column + width > end || !add(part)) break;
                    if (!counted) { ++layout.cubeSections; counted = true; }
                    column += width + range(gapMin[difficulty], gapMax[difficulty]) + extraGap[density];
                }
            }

            // Devuelve la columna donde termina la sección
            int ship(int column, int end) {
                constexpr int gapSize[3] = {5, 4, 3};
                constexpr int spacing[3] = {7, 6, 5};
                constexpr int extra[3] = {3, 1, 0};
                constexpr int maxStep[3] = {1, 1, 2};
                // Muro de salida (7 bloques) + portal de cube
                constexpr int exitObjects = 8;

                if (!add({{SHIP_PORTAL_ID, column, 1}}, exitObjects)) return column;
                ++layout.shipSections;

                int gap = gapSize[difficulty];
                int bottom = 2;
                int x = column + 9;
                int last = column;

                while (x <= end - 9) {
                    std::vector<Item> pillar;
                    for (int row = 0; row < SHIP_HEIGHT; ++row) {
                        if (row < bottom || row >= bottom + gap) pillar.push_back({BLOCK_ID, x, row});
                    }
                    if (!add(pillar, exitObjects)) break;
                    last = x;
                    x += spacing[difficulty] + extra[density];
                    bottom = std::clamp(
                        bottom + range(-maxStep[difficulty], maxStep[difficulty]),
                        0, SHIP_HEIGHT - gap
                    );
                }

                // Salida: hueco en las filas 3-5 con el portal en medio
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
