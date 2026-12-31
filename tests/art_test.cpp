#include "../src/core/Art.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <fstream>
using namespace al;

static void ppm(char const* path, std::vector<Raster> const& list) {
    int w = 0, h = 0;
    for (auto const& r : list) { w += r.w + 4; h = std::max(h, r.h); }
    std::ofstream f(path, std::ios::binary);
    f << "P6 " << w << " " << h << " 255\n";
    for (int y = 0; y < h; ++y)
        for (auto const& r : list)
            for (int x = 0; x < r.w + 4; ++x) {
                int c = r.get(x, y);
                Color8 rgb = c < 0 ? Color8{40, 40, 60} : paletteColor(c);
                f.put(rgb.r).put(rgb.g).put(rgb.b);
            }
}

int main(int argc, char** argv) {
    Raster r(20, 20);
    brushLine(r, 3, 3, 16, 3, 5, 1); brushLine(r, 16, 3, 16, 16, 5, 1);
    brushLine(r, 16, 16, 3, 16, 5, 1); brushLine(r, 3, 16, 3, 3, 5, 1);
    assert(fillHoles(r, 7) == 12 * 12);
    assert(r.get(0, 0) == EMPTY && r.get(10, 10) == 7);
    floodFill(r, 0, 0, 1); assert(r.get(19, 19) == 1 && r.get(10, 10) == 7);
    removeBackground(r); assert(r.get(0, 0) == EMPTY && r.get(3, 3) == 5);
    assert(rotate90(rotate90(rotate90(rotate90(r)))).cells == r.cells);
    assert(mirror(mirror(r)).cells == r.cells);
    assert(nearestColor(255, 255, 255) == 63 && nearestColor(0, 0, 0) == 0);
    Raster full(8, 8); floodFill(full, 0, 0, 3); assert(countPieces(full) == 1);

    auto text = textRaster("AutoLayout!", true, true, 2, 63);
    assert(!text.blank() && text.h == 14);
    assert(textRaster("", false, false, 1, 1).blank());

    for (int f = 0; f < int(Font::Count); ++f)
        for (int scale = 1; scale <= 4; ++scale) {
            assert(!textRaster("AZ09!?.,-:", false, false, scale, 11, Font(f)).blank());
            assert(!textRaster("WWWWWWWWWWWWWWWW", true, true, scale, 63, Font(f)).blank());
        }

    for (int s = 0; s < int(Shape::Count); ++s)
        for (int look = 0; look < int(Look::Count); ++look)
            for (int spin = 0; spin < int(Spin::Count); ++spin)
                for (int size : {24, 52})
                    for (auto const& fr : render3D(Shape(s), 0, size, 8, Look(look), Spin(spin))) assert(!fr.blank());

    std::vector<uint8_t> rgba(200 * 150 * 4);
    for (size_t i = 0; i < rgba.size(); ++i) rgba[i] = i % 4 == 3 ? 255 : static_cast<uint8_t>(i * 7 / 13);
    for (int adjust = -2; adjust <= 2; ++adjust) {
        ImageOptions o;
        o.width = 128;
        o.maxH = 128;
        o.removeBg = adjust > 0;
        o.brightness = o.contrast = o.saturation = adjust;
        auto img = fromImage(rgba.data(), 200, 150, o);
        assert(img.w == 128 && img.h == 96);
        outline(img, 63);
        neonEdges(img);
        assert(flipVertical(flipVertical(img)).cells == img.cells);
    }
    Raster shape(30, 30);
    drawRect(shape, 25, 25, 2, 2, 5, 1, false);
    drawEllipse(shape, -5, -5, 40, 40, 5, 4, false);
    drawEllipse(shape, 10, 10, 10, 10, 6, 1, true);
    assert(shape.get(10, 10) == 6);

    Raster big(32, 32);
    floodFill(big, 0, 0, 3);
    assert(countPieces(big) == 4);   // 16x16 cada uno
    Placement small;
    small.cell = 3.75f;
    auto placed = artString({big}, small);
    assert(placed.find(",32,2.00") != std::string::npos);   // 211 de 16 celdas a x0.5 = escala 2

    std::vector<Raster> shapes{text};
    for (int s = 0; s < int(Shape::Count); ++s) {
        auto frames = render3D(Shape(s), s, 40, 8);
        assert(frames.size() == 8 && !frames[0].blank());
        shapes.push_back(frames[1]);
        auto str = artString(frames, {});
        std::printf("3D %d: %ld objetos\n", s, (long)std::count(str.begin(), str.end(), ';'));
    }
    ppm("/tmp/shapes.ppm", shapes);
    for (int p = 0; p < int(Preset::Count); ++p) {
        EffectOptions o; o.preset = Preset(p); o.intensity = 3;
        auto s = effectString(o);
        assert(!s.empty());
        std::printf("efecto %d: %ld objetos\n", p, (long)std::count(s.begin(), s.end(), ';'));
    }
    // GIF: compara contra los cuadros originales generados con PIL
    for (int a = 1; a + 1 < argc; a += 2) {
        std::ifstream f(argv[a], std::ios::binary);
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), {});
        std::ifstream ref(argv[a + 1], std::ios::binary);
        std::vector<uint8_t> want((std::istreambuf_iterator<char>(ref)), {});
        Gif gif;
        assert(decodeGif(bytes.data(), bytes.size(), gif));
        std::vector<uint8_t> got;
        for (auto const& fr : gif.frames) got.insert(got.end(), fr.rgba.begin(), fr.rgba.end());
        assert(got == want);
        std::printf("gif %s: %zu cuadros correctos\n", argv[a], gif.frames.size());
        for (size_t cut = 0; cut < bytes.size(); cut += 37) decodeGif(bytes.data(), cut, gif);
        for (size_t i = 6; i < bytes.size(); i += 11) {   // archivos dañados no deben romper
            auto bad = bytes; bad[i] ^= 0x5a; decodeGif(bad.data(), bad.size(), gif);
        }
    }
    puts("OK");
}
