#pragma once
// Lógica pura (sin Geode): se puede probar en PC. Coordenadas = las del string de nivel.
#include <array>
#include <string>
#include <vector>

namespace al {

struct Obj { int id; float x, y; float rot = 0; };
struct Rgb { int r, g, b; };

// Dónde se repite una pieza de decoración
enum class Anchor { Block, Top, Bottom, Spike, Repeat };
// Canal de color que usa: -1 = color original del objeto
constexpr int KEEP = -1, DARK = 0, ACCENT = 1, GLOW = 2, MID = 3;
constexpr int CHANNELS = 4;

struct Piece {
    Anchor anchor = Anchor::Block;
    int id = 1;
    float dx = 0, dy = 0;       // relativo al bloque (en Repeat: dy es la altura)
    float scale = 1, rot = 0;
    int z = -1;                 // capa Z: -3 fondo lejano, -1 fondo, 3 delante
    int channel = DARK;
    float every = 120;          // solo Repeat: separación horizontal
    float jitter = 0;           // variación aleatoria
};

struct Style {
    std::string name;
    Rgb bg{20, 0, 0}, ground{40, 0, 0}, line{255, 255, 255}, obj{255, 255, 255};
    std::array<Rgb, CHANNELS> channels{{{20, 0, 0}, {200, 0, 0}, {255, 40, 20}, {60, 0, 0}}};
    std::vector<Piece> pieces;
    int scene = 0;      // 1..4 = escenario generado; 0 = piezas repetidas
};

enum class Animation { None, Fade, FromBottom, FromTop, Grow, Pulse, Float, Count };

struct LayoutOptions {
    int difficulty = 1;     // 0..5
    int length = 2;         // 0..4
    bool ship = true;
    bool ufo = true;
    unsigned seed = 1;
    float startX = 465;
    bool wave = true;
    bool orbs = true;       // orbes y trampolines
    int theme = 0;          // 0 equilibrado, 1 sierras, 2 torres, 3 caverna
};

struct PathPoint { float x, y; };
struct Layout {
    std::vector<Obj> objects;
    std::vector<PathPoint> path;    // ruta de ejemplo del jugador
    float end = 0;
};

Layout buildLayout(LayoutOptions const&);
std::vector<Obj> generateLayout(LayoutOptions const&);

struct DecoOptions {
    Animation animation = Animation::None;
    int density = 2;        // 1..3
    unsigned seed = 1;
    int editorLayer = 99;
    int maxObjects = 0;     // 0 = sin limite
    bool glow = true;
};

// Devuelve un string de objetos de GD listo para insertar en el editor
std::string decorate(std::vector<Obj> const& layout, Style const&, DecoOptions const&);
std::string layoutString(std::vector<Obj> const&, int editorLayer);

bool isHazard(int id);
bool isSolid(int id);

// Escenarios: figuras estiradas y giradas; "ink" indica su color
struct Prim { int id; float x, y, sx, sy, rot; int ink, z, order; };
struct Ink { Rgb color; float opacity; bool blend; };
constexpr int FIRST_SCENE_CHANNEL = 910;
std::vector<Ink> sceneInks(Style const&);
std::vector<Prim> buildScene(std::vector<Obj> const& layout, int scene, unsigned seed, int density);

std::vector<Style> builtinStyles();
Style mixStyles(Style const& colors, Style const& pieces);

}
