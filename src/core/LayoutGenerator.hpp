#pragma once

#include <cstdint>
#include <vector>

// Lógica pura, sin Geode: se puede probar fuera del juego.
namespace autolayout {
    constexpr int BLOCK_ID = 1;
    constexpr int SPIKE_ID = 8;
    constexpr int CUBE_PORTAL_ID = 12;
    constexpr int SHIP_PORTAL_ID = 13;
    constexpr int YELLOW_ORB_ID = 36;
    constexpr float CELL = 30.f;
    constexpr float SPEED_1X = 311.58f; // unidades por segundo (aprox.)
    constexpr int SHIP_HEIGHT = 10;     // filas del área de vuelo

    enum class Mode { Cube = 0, Ship = 1, Mixed = 2 };

    struct Item {
        int id;
        int column;
        int row; // 0 = sobre el suelo
    };

    struct Options {
        int difficulty = 1;      // 0 fácil, 1 normal, 2 difícil
        int density = 1;         // 0 pocos, 1 normal, 2 muchos
        int seconds = 30;
        int maxObjects = 5000;     // 0 = sin límite
        std::uint32_t seed = 1;
        Mode mode = Mode::Cube;
    };

    struct Layout {
        std::vector<Item> items;
        bool truncated = false;  // se alcanzó el límite de objetos
        int cubeSections = 0;
        int shipSections = 0;
    };

    Layout generate(Options const& options);
}
