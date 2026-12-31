#pragma once
// Dibujo, imagenes, GIF, texto, 3D y efectos. Sin Geode: se prueba en PC.
#include <cstdint>
#include <string>
#include <vector>

namespace al {

// Paleta fija: 64 colores (4 niveles por canal) + 6 rampas de 8 tonos para sombrear.
// Cada color usa siempre el mismo canal de GD, asi un arte nuevo no repinta los anteriores.
constexpr int PALETTE = 64;
constexpr int RAMP = 8;
constexpr int HUES = 6;
constexpr int COLORS = PALETTE + HUES * RAMP;
constexpr int FIRST_ART_CHANNEL = 780;
constexpr int rampColor(int hue, int shade) { return PALETTE + hue * RAMP + shade; }
constexpr int EMPTY = -1;

struct Color8 { int r, g, b; };
Color8 paletteColor(int index);
int nearestColor(int r, int g, int b);

struct Raster {
    int w = 0, h = 0;
    std::vector<int8_t> cells;  // fila 0 = arriba
    Raster() = default;
    Raster(int width, int height) : w(width), h(height), cells(width * height, EMPTY) {}
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    int get(int x, int y) const { return inside(x, y) ? cells[y * w + x] : EMPTY; }
    void set(int x, int y, int c) { if (inside(x, y)) cells[y * w + x] = static_cast<int8_t>(c); }
    bool blank() const;
};

void brushLine(Raster&, int x0, int y0, int x1, int y1, int color, int size);
void floodFill(Raster&, int x, int y, int color);
int fillHoles(Raster&, int color);                 // pinta todos los huecos cerrados
void drawRect(Raster&, int x0, int y0, int x1, int y1, int color, int size, bool filled);
void drawEllipse(Raster&, int x0, int y0, int x1, int y1, int color, int size, bool filled);

struct ImageOptions {
    int width = 48, maxH = 96;
    bool dither = true;          // mezcla puntos para imitar mas colores
    bool removeBg = false;       // quita el color de la esquina (con tolerancia)
    int brightness = 0, contrast = 0, saturation = 0;   // -2..2
};
Raster fromImage(uint8_t const* rgba, int w, int h, ImageOptions const&);
Raster neonEdges(Raster const&);                   // bordes con su color sobre vacio
void outline(Raster&, int color);                  // contorno alrededor de la figura
Raster flipVertical(Raster const&);
Raster fromRGBA(uint8_t const* data, int w, int h, int channels, int targetW, int maxH);
void removeBackground(Raster&);
Raster sketch(Raster const&);
Raster rotate90(Raster const&);
Raster mirror(Raster const&);
enum class Font { Pixel, Round, Block, Digital, Outline, Depth, Neon, Fire, Chrome, Dots, Count };
Raster textRaster(std::string const& text, bool bold, bool italic, int scale, int color, Font font = Font::Pixel);

enum class Shape { Cube, Pyramid, Sphere, Diamond, Gem, Star, Torus, Heart, Crystal, Planet, Knot, Count };
enum class Look { Solid, Wire, Neon, Count };
enum class Spin { Turn, Flip, Free, Count };
// giro completo en bucle
std::vector<Raster> render3D(Shape, int hue, int size, int frames, Look look = Look::Solid, Spin spin = Spin::Turn);

struct Frame { std::vector<uint8_t> rgba; };
struct Gif { int w = 0, h = 0; std::vector<Frame> frames; };
bool decodeGif(uint8_t const* data, size_t size, Gif& out);

struct Placement {
    float x = 465, y = 45;   // esquina inferior izquierda
    int layer = 97;
    int firstGroup = 9000;   // solo para animaciones
    float fps = 8;
    float cell = 7.5f;       // tamano de cada punto en el nivel
};
// Objetos de GD para uno o varios cuadros (varios = animacion con Toggle)
std::string artString(std::vector<Raster> const& frames, Placement const&);
int countPieces(Raster const&);

enum class Preset { Epic, Neon, Confetti, Calm, Count };
struct EffectOptions {
    Preset preset = Preset::Epic;
    float bpm = 140;
    int intensity = 2;       // 1..3
    float startX = 0, endX = 4000;
    int layer = 96;
    unsigned seed = 1;
};
std::string effectString(EffectOptions const&);

}
