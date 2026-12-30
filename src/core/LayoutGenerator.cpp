#include "LayoutGenerator.hpp"

#include <algorithm>
#include <random>

namespace autolayout {

    Layout generateCube(Options const& options) {
        std::mt19937 rng(options.seed);
        auto range = [&rng](int min, int max) {
            return min + static_cast<int>(rng() % static_cast<std::uint32_t>(max - min + 1));
        };

        int difficulty = std::clamp(options.difficulty, 0, 2);
        int density = std::clamp(options.density, 0, 2);
        int endColumn = static_cast<int>(options.seconds * SPEED_1X / CELL);

        constexpr int gapMin[3] = {8, 6, 5};
        constexpr int gapMax[3] = {11, 8, 6};
        constexpr int extraGap[3] = {4, 1, 0};

        Layout layout;
        int column = 12; // zona libre al inicio

        while (column < endColumn) {
            std::vector<Item> part;
            int width = 0;
            int type = range(0, difficulty == 0 ? 1 : 2);

            if (type == 0) {
                // Grupo de pinchos: 1, hasta 2 o hasta 3 según dificultad
                width = range(1, difficulty + 1);
                for (int i = 0; i < width; ++i) {
                    part.push_back({SPIKE_ID, column + i, 0});
                }
            }
            else if (type == 1) {
                // Plataforma baja; en difícil puede llevar un pincho encima
                bool spikeOnTop = difficulty == 2 && range(0, 1) == 1;
                width = spikeOnTop ? range(11, 13) : range(4, 8);
                for (int i = 0; i < width; ++i) {
                    part.push_back({BLOCK_ID, column + i, 0});
                }
                if (spikeOnTop) part.push_back({SPIKE_ID, column + 6, 1});
            }
            else {
                // Escalera de dos niveles
                int step = range(4, 5);
                width = step * 2;
                for (int i = 0; i < width; ++i) {
                    part.push_back({BLOCK_ID, column + i, 0});
                    if (i >= step) part.push_back({BLOCK_ID, column + i, 1});
                }
            }

            if (column + width > endColumn) break;

            if (static_cast<int>(layout.items.size() + part.size()) > options.maxObjects) {
                layout.truncated = true;
                break;
            }
            layout.items.insert(layout.items.end(), part.begin(), part.end());

            column += width + range(gapMin[difficulty], gapMax[difficulty]) + extraGap[density];
        }

        return layout;
    }
}
