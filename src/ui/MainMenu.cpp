#include "MainMenu.hpp"
#include "Draw.hpp"
#include "FloatingButton.hpp"
#include "../EditorActions.hpp"
#include "../StyleStore.hpp"

#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/general.hpp>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <memory>

using namespace geode::prelude;

namespace {
    constexpr float W = 480.f;
    constexpr float H = 296.f;
    constexpr float CX = W / 2.f;
    constexpr int GRID_W = 64, GRID_H = 40;
    MainMenu* s_open = nullptr;

    ccColor3B const DARK_TEXT = {28, 30, 48};
    ccColor3B const SOFT_TEXT = {170, 175, 200};
    // 12 colores de la paleta fija para pintar y escribir
    int const SWATCHES[] = {63, 0, 48, 56, 60, 12, 15, 3, 35, 50, 42, 36};

    // Trabajo del usuario: se conserva aunque cierre el menu
    struct Workspace {
        al::Raster canvas{GRID_W, GRID_H};
        std::vector<al::Raster> undo;
        int tool = 0, brush = 1, color = 48;

        al::Gif source;              // imagen o GIF original
        std::string sourceName;
        int rotation = 0;
        bool mirror = false;

        std::string text = "GEOMETRY";
        bool bold = true, italic = false;
        int textScale = 2, textColor = 63;

        int shape = 0, hue = 0, solidSize = 1;
    } s_work;

    char const* tr(char const* es, char const* en) {
        return Mod::get()->getSettingValue<std::string>("language") == "English" ? en : es;
    }

    int saved(char const* key, int fallback, int max) {
        return std::clamp(static_cast<int>(Mod::get()->getSavedValue<int64_t>(key, fallback)), 0, max);
    }

    void saveValue(char const* key, int value) {
        Mod::get()->setSavedValue<int64_t>(key, value);
    }

    ccColor3B paletteRgb(int index) {
        auto c = al::paletteColor(index);
        return ccc3(c.r, c.g, c.b);
    }

    unsigned newSeed() {
        static unsigned n = 0;
        return static_cast<unsigned>(std::time(nullptr)) + ++n * 7919u;
    }

    void pushUndo() {
        s_work.undo.push_back(s_work.canvas);
        if (s_work.undo.size() > 20) s_work.undo.erase(s_work.undo.begin());
    }

    // Abre el selector de archivos del telefono
    void pickFile(char const* description, geode::utils::StringSet extensions,
                  geode::Function<void(std::filesystem::path)> done) {
        file::FilePickOptions options;
        options.filters.push_back({description, std::move(extensions)});
        async::spawn(
            file::pick(file::PickMode::OpenFile, options),
            [done = std::move(done)](file::PickResult result) mutable {
                if (!result) return;
                auto path = result.unwrap();
                if (path) done(std::filesystem::path(path->string()));
            }
        );
    }

    void notify(std::string const& message, bool ok) {
        Notification::create(message, ok ? NotificationIcon::Success : NotificationIcon::Error, 2.5f)->show();
    }

    CCLabelBMFont* label(char const* value, float scale, float maxWidth, ccColor3B color) {
        auto node = CCLabelBMFont::create(value, "chatFont.fnt");
        node->limitLabelWidth(maxWidth, scale, .1f);
        node->setColor(color);
        return node;
    }
}

MainMenu* MainMenu::create() {
    auto ret = new MainMenu();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool MainMenu::isOpen() {
    return s_open != nullptr;
}

MainMenu::~MainMenu() {
    if (s_open == this) s_open = nullptr;
}

bool MainMenu::init() {
    if (!Popup::init(W, H)) return false;
    s_open = this;
    m_buttonMenu->ignoreAnchorPointForPosition(true);
    m_buttonMenu->setPosition({0.f, 0.f});
    m_bgSprite->setVisible(false);   // el fondo se dibuja por codigo

    // panel plano y translucido
    auto back = ui::canvas();
    ui::rounded(back, 0.f, 0.f, W, H, 12.f, ui::color({30, 32, 52}, .96f), .6f, ui::color({90, 96, 140}, .6f));
    m_mainLayer->addChild(back, 0);

    m_tab = m_lastTab = saved("tab2", Design, TabCount - 1);
    this->rebuild(true);
    this->schedule(schedule_selector(MainMenu::tick), .12f);
    return true;
}

// ---------- piezas visuales ----------

void MainMenu::add(CCNode* node, CCPoint position, int z) {
    node->setPosition(position);
    m_mainLayer->addChild(node, z);
    m_content.push_back(node);
}

void MainMenu::text(char const* value, CCPoint pos, float scale, ccColor3B color, float maxWidth) {
    this->add(label(value, scale, maxWidth, color), pos, 6);
}

CCMenuItemSpriteExtra* MainMenu::press(CCNode* face, CCPoint center, SEL_MenuHandler callback, int tag) {
    auto button = CCMenuItemSpriteExtra::create(face, this, callback);
    button->setTag(tag);
    button->setPosition(center);
    m_buttonMenu->addChild(button);
    m_content.push_back(button);
    return button;
}

// Seleccionado = pastilla blanca con texto oscuro
void MainMenu::chip(std::string const& title, CCPoint center, CCSize size, bool selected, SEL_MenuHandler callback, int tag) {
    auto face = ui::box(size, 7.f, selected ? ui::color({238, 240, 248}) : ui::color({255, 255, 255}, .09f));
    auto name = label(title.c_str(), .62f, size.width - 8.f, selected ? DARK_TEXT : ccc3(225, 228, 240));
    name->setPosition({size.width / 2.f, size.height / 2.f});
    face->addChild(name, 1);
    this->press(face, center, callback, tag);
}

void MainMenu::toggle(char const* title, CCPoint center, float width, bool on, SEL_MenuHandler callback) {
    auto face = ui::box({width, 22.f}, 7.f, ui::color({255, 255, 255}, 0.f));
    auto d = ui::canvas();
    ui::rounded(d, 0.f, 2.f, 34.f, 18.f, 9.f, on ? ui::color({52, 199, 105}) : ui::color({95, 98, 120}));
    d->drawDot({on ? 25.f : 9.f, 11.f}, 7.5f, ui::color({255, 255, 255}));
    face->addChild(d);
    auto name = label(title, .55f, width - 42.f, {225, 228, 240});
    name->setAnchorPoint({0.f, .5f});
    name->setPosition({40.f, 11.f});
    face->addChild(name, 1);
    this->press(face, center, callback, 0);
}

void MainMenu::segments(char const* title, std::vector<char const*> const& names, int value, CCPoint center,
                        float width, SEL_MenuHandler callback) {
    if (title) this->text(title, {center.x, center.y + 17.f}, .5f, SOFT_TEXT, width);
    this->add(ui::box({width + 4.f, 24.f}, 9.f, ui::color({255, 255, 255}, .07f)), center, 3);
    float const each = width / names.size();
    for (size_t i = 0; i < names.size(); ++i)
        this->chip(names[i], {center.x - width / 2.f + each * (i + .5f), center.y}, {each - 2.f, 20.f},
                   static_cast<int>(i) == value, callback, static_cast<int>(i));
}

void MainMenu::swatch(int index, CCPoint center, float size, bool selected, SEL_MenuHandler callback) {
    auto face = ui::box({size, size}, 5.f, ui::color(paletteRgb(index)), selected ? 2.f : .5f,
                        selected ? ui::color({255, 255, 255}) : ui::color({255, 255, 255}, .25f));
    this->press(face, center, callback, index);
}

// Vista previa animada con los colores del estilo
void MainMenu::preview(al::Style const& s, CCPoint center, CCSize size) {
    auto rgb = [](al::Rgb c) { return ccc3(c.r, c.g, c.b); };
    float const w = size.width, h = size.height;
    auto node = ui::box(size, 9.f, ui::color(rgb(s.bg)));
    auto d = ui::canvas();
    for (int i = 0; i < 8; ++i) {
        float const x = 8.f + i * (w - 40.f) / 8.f;
        ui::polygon(d, {{x, 4.f}, {x + 20.f, 4.f}, {x + 32.f, h - 8.f}, {x + 16.f, h - 8.f}},
                    ui::color(rgb(s.channels[al::MID]), .85f));
    }
    for (float x = 4.f; x < w - 16.f; x += 14.f) {
        float const tall = 7.f + (static_cast<int>(x) % 3) * 3.f;
        ui::polygon(d, {{x, h - 2.f}, {x + 14.f, h - 2.f}, {x + 7.f, h - 2.f - tall}},
                    ui::color(rgb(s.channels[al::DARK])));
        ui::polygon(d, {{x, 2.f}, {x + 14.f, 2.f}, {x + 7.f, 2.f + tall * .7f}},
                    ui::color(rgb(s.channels[al::ACCENT]), .8f));
    }
    for (int i = 0; i < 4; ++i) {
        float const x = w * .12f + i * 18.f;
        ui::rounded(d, x - 2.f, 10.f, 21.f, 21.f, 3.f, ui::color(rgb(s.channels[al::GLOW]), .35f));
        ui::rounded(d, x, 12.f, 17.f, 17.f, 1.f, ui::color(rgb(s.channels[al::DARK])), .9f, ui::color(rgb(s.line)));
    }
    node->addChild(d);
    auto saw = ui::canvas();
    std::vector<CCPoint> teeth;
    for (int i = 0; i < 24; ++i) {
        float const a = i * 3.14159265f / 12.f, r = i % 2 ? 14.f : 20.f;
        teeth.push_back({std::cos(a) * r, std::sin(a) * r});
    }
    saw->drawDot({0, 0}, 25.f, ui::color(rgb(s.channels[al::GLOW]), .25f));
    for (int i = 0; i < 24; ++i)
        ui::polygon(saw, {{0, 0}, teeth[i], teeth[(i + 1) % 24]}, ui::color(rgb(s.channels[al::DARK])));
    saw->drawDot({0, 0}, 5.f, ui::color(rgb(s.channels[al::GLOW])));
    saw->setPosition({w * .8f, h * .5f});
    saw->runAction(CCRepeatForever::create(CCRotateBy::create(3.f, 360.f)));
    node->addChild(saw);
    auto name = label(s.name.c_str(), .75f, w * .55f, {255, 255, 255});
    name->setPosition({w * .34f, h - 22.f});
    node->addChild(name, 2);
    this->add(node, center, 4);
}

// ---------- lienzo y vista previa del arte ----------

void MainMenu::artBox(CCPoint center, CCSize size) {
    auto frame = ui::box(size, 8.f, ui::color({32, 74, 150}), 1.f, ui::color({120, 180, 255}, .6f));
    auto grid = ui::canvas();
    for (float x = 20.f; x < size.width; x += 20.f)
        grid->drawSegment({x, 2.f}, {x, size.height - 2.f}, .3f, ui::color({255, 255, 255}, .12f));
    for (float y = 20.f; y < size.height; y += 20.f)
        grid->drawSegment({2.f, y}, {size.width - 2.f, y}, .3f, ui::color({255, 255, 255}, .12f));
    frame->addChild(grid);
    this->add(frame, center, 3);
    m_artRect = {center.x - size.width / 2.f, center.y - size.height / 2.f, size.width, size.height};
    m_artNode = ui::canvas();
    this->add(m_artNode, {0.f, 0.f}, 5);
}

void MainMenu::showRaster(al::Raster const& r) {
    if (!m_artNode) return;
    m_artNode->clear();
    if (r.w <= 0 || r.h <= 0) return;
    m_artCell = std::min((m_artRect.size.width - 8.f) / r.w, (m_artRect.size.height - 8.f) / r.h);
    // m_artOrigin es la esquina superior izquierda
    m_artOrigin = ccp(m_artRect.origin.x + (m_artRect.size.width - r.w * m_artCell) / 2.f,
                   m_artRect.origin.y + (m_artRect.size.height + r.h * m_artCell) / 2.f);
    for (int y = 0; y < r.h; ++y) {
        for (int x = 0; x < r.w;) {
            int const c = r.get(x, y);
            int end = x + 1;
            while (end < r.w && r.get(end, y) == c) ++end;
            if (c != al::EMPTY) {
                float const left = m_artOrigin.x + x * m_artCell, right = m_artOrigin.x + end * m_artCell;
                float const top = m_artOrigin.y - y * m_artCell, bottom = top - m_artCell;
                ui::polygon(m_artNode, {{left, bottom}, {right, bottom}, {right, top}, {left, top}},
                            ui::color(paletteRgb(c)));
            }
            x = end;
        }
    }
}

void MainMenu::refreshArt() {
    m_frames.clear();
    m_frame = 0;
    if (m_tab == Draw) {
        m_frames.push_back(s_work.canvas);
    } else if (m_tab == Art && !s_work.source.frames.empty()) {
        int const widths[] = {32, 48, 64, 96};
        int const width = widths[saved("detail", 1, 3)];
        int const mode = saved("image-mode", 0, 2);
        size_t const total = s_work.source.frames.size();
        size_t const count = std::min<size_t>(total, 8);   // hasta 8 cuadros del GIF
        for (size_t i = 0; i < count; ++i) {
            auto const& data = s_work.source.frames[i * total / count].rgba;
            auto r = al::fromRGBA(data.data(), s_work.source.w, s_work.source.h, 4, width, 96);
            if (mode == 1) al::removeBackground(r);
            if (mode == 2) r = al::sketch(r);
            for (int k = 0; k < s_work.rotation; ++k) r = al::rotate90(r);
            if (s_work.mirror) r = al::mirror(r);
            m_frames.push_back(std::move(r));
        }
    } else if (m_tab == Text) {
        m_frames.push_back(al::textRaster(s_work.text, s_work.bold, s_work.italic, s_work.textScale, s_work.textColor));
    } else if (m_tab == Solid) {
        int const sizes[] = {24, 36, 52};
        m_frames = al::render3D(static_cast<al::Shape>(s_work.shape), s_work.hue, sizes[s_work.solidSize], 8);
    }

    if (!m_frames.empty()) this->showRaster(m_frames.front());
    else if (m_artNode) m_artNode->clear();

    if (m_info) {
        size_t pieces = 0;
        for (auto const& f : m_frames) pieces += al::countPieces(f);
        auto info = fmt::format("{} {} | {} {}", pieces, tr("piezas", "pieces"), m_frames.size(),
                                tr("cuadros", "frames"));
        m_info->setString(info.c_str());
    }
}

void MainMenu::tick(float) {
    if (m_frames.size() < 2 || !m_artNode) return;
    m_frame = (m_frame + 1) % m_frames.size();
    this->showRaster(m_frames[m_frame]);
}

bool MainMenu::paint(CCTouch* touch, bool start) {
    if (m_tab != Draw || !m_artNode) return false;
    auto const p = m_mainLayer->convertTouchToNodeSpace(touch);
    if (start && !m_artRect.containsPoint(p)) return false;
    int const x = static_cast<int>(std::floor((p.x - m_artOrigin.x) / m_artCell));
    int const y = static_cast<int>(std::floor((m_artOrigin.y - p.y) / m_artCell));
    if (start) {
        if (!s_work.canvas.inside(x, y)) return false;
        pushUndo();
        m_lastX = x;
        m_lastY = y;
    }
    if (s_work.tool == 2) {          // bote de pintura
        if (start) al::floodFill(s_work.canvas, x, y, s_work.color);
    } else {
        int const color = s_work.tool == 1 ? al::EMPTY : s_work.color;
        al::brushLine(s_work.canvas, m_lastX, m_lastY, x, y, color, s_work.brush);
    }
    m_lastX = x;
    m_lastY = y;
    this->showRaster(s_work.canvas);
    return true;
}

bool MainMenu::ccTouchBegan(CCTouch* touch, CCEvent* event) {
    m_painting = this->paint(touch, true);
    if (m_painting) return true;
    return Popup::ccTouchBegan(touch, event);
}

void MainMenu::ccTouchMoved(CCTouch* touch, CCEvent* event) {
    if (m_painting) this->paint(touch, false);
    else Popup::ccTouchMoved(touch, event);
}

void MainMenu::ccTouchEnded(CCTouch* touch, CCEvent* event) {
    if (!m_painting) return Popup::ccTouchEnded(touch, event);
    m_painting = false;
    this->refreshArt();   // actualiza la cuenta de piezas
}

// ---------- estructura ----------

void MainMenu::buildChrome(bool animate) {
    char const* names[] = {
        tr("Diseno", "Design"), tr("Dibujo", "Draw"), tr("Arte", "Art"), tr("Texto", "Text"), "3D",
        tr("Efectos", "Effects"), tr("Ajustes", "Settings")
    };
    // pestanas arriba con linea blanca que se desliza
    constexpr float left = 30.f, each = (W - 42.f) / TabCount;
    auto tabX = [&](int i) { return left + each * (i + .5f); };
    for (int i = 0; i < TabCount; ++i) {
        auto face = CCNode::create();
        face->setContentSize({each, 28.f});
        auto name = label(names[i], .7f, each - 6.f, i == m_tab ? ccc3(255, 255, 255) : SOFT_TEXT);
        name->setPosition({each / 2.f, 15.f});
        face->addChild(name);
        this->press(face, {tabX(i), H - 19.f}, menu_selector(MainMenu::onTab), i);
    }
    this->add(ui::box({W - 24.f, 1.f}, 0.f, ui::color({255, 255, 255}, .12f)), {CX, H - 36.f}, 2);
    auto line = ui::box({each - 14.f, 3.f}, 1.5f, ui::color({255, 255, 255}));
    this->add(line, {tabX(animate ? m_lastTab : m_tab), H - 35.f}, 4);
    if (animate) line->runAction(CCEaseExponentialOut::create(CCMoveTo::create(.35f, {tabX(m_tab), H - 35.f})));
}

void MainMenu::rebuild(bool animate) {
    for (auto node : m_content) node->removeFromParent();
    m_content.clear();
    m_artNode = nullptr;
    m_info = nullptr;
    m_frames.clear();
    if (Mod::get()->getSavedValue<bool>("no-menu-anim", false)) animate = false;

    this->buildChrome(animate);
    m_lastTab = m_tab;

    size_t const before = m_content.size();
    switch (m_tab) {
        case Design: {
            int const sub = saved("sub", Layout, SubCount - 1);
            this->segments(nullptr, {"Layout", tr("Decorar", "Decorate"), tr("Estilos", "Styles"),
                           tr("Mezclar", "Mix")}, sub, {CX, 242.f}, 400.f, menu_selector(MainMenu::onSub));
            if (sub == Layout) this->buildLayout();
            else if (sub == Deco) this->buildDeco();
            else if (sub == Library) this->buildLibrary();
            else this->buildMixer();
            break;
        }
        case Draw: this->buildDraw(); break;
        case Art: this->buildArt(); break;
        case Text: this->buildText(); break;
        case Solid: this->buildSolid(); break;
        case Effects: this->buildEffects(); break;
        default: this->buildSettings(); break;
    }

    if (!animate) return;
    // el contenido entra subiendo, uno detras de otro
    for (size_t i = before; i < m_content.size(); ++i) {
        auto node = m_content[i];
        if (node == m_artNode) continue;
        auto const target = node->getPosition();
        node->setPosition(target - ccp(0.f, 14.f));
        node->runAction(CCSequence::create(
            CCDelayTime::create(std::min(.2f, (i - before) * .006f)),
            CCEaseBackOut::create(CCMoveTo::create(.25f, target)), nullptr));
    }
}

// ---------- Diseno ----------

void MainMenu::buildLayout() {
    this->segments(tr("Dificultad", "Difficulty"), {"Easy", "Normal", "Hard", "Harder", "Insane", "Demon"},
                   saved("difficulty", 1, 5), {CX, 200.f}, 420.f, menu_selector(MainMenu::onDifficulty));
    this->segments(tr("Largo", "Length"), {"XS", "S", "M", "L", "XL"},
                   saved("length", 2, 4), {CX, 157.f}, 420.f, menu_selector(MainMenu::onLength));
    this->segments(tr("Animacion al decorar", "Animation when decorating"),
                   {tr("Nada", "None"), "Fade", tr("Sube", "Up"), tr("Baja", "Down"), tr("Crece", "Grow"),
                    tr("Pulso", "Pulse"), tr("Flota", "Float")},
                   saved("animation", 0, 6), {CX, 114.f}, 420.f, menu_selector(MainMenu::onAnimation));
    this->toggle(tr("Nave", "Ship"), {CX - 80.f, 78.f}, 110.f, !saved("no-ship", 0, 1), menu_selector(MainMenu::onShip));
    this->toggle(tr("Ovni", "UFO"), {CX + 80.f, 78.f}, 110.f, !saved("no-ufo", 0, 1), menu_selector(MainMenu::onUfo));
    this->chip(tr("Generar", "Generate"), {CX - 62.f, 34.f}, {270.f, 32.f}, true, menu_selector(MainMenu::onGenerate), 0);
    this->chip(tr("Borrar", "Clear"), {CX + 147.f, 34.f}, {130.f, 32.f}, false, menu_selector(MainMenu::onRemoveLayout), 0);
}

void MainMenu::buildDeco() {
    this->preview(alstore::active(), {CX, 163.f}, {420.f, 112.f});
    this->segments(tr("Densidad del fondo", "Background density"), {tr("Ligera", "Light"), "Normal", tr("Brutal", "Max")},
                   saved("density", 1, 2), {CX, 80.f}, 420.f, menu_selector(MainMenu::onDensity));
    this->chip(tr("Decorar", "Decorate"), {CX - 62.f, 34.f}, {270.f, 32.f}, true, menu_selector(MainMenu::onDecorate), 0);
    this->chip(tr("Quitar", "Remove"), {CX + 147.f, 34.f}, {130.f, 32.f}, false, menu_selector(MainMenu::onRemoveDeco), 0);
}

void MainMenu::buildLibrary() {
    constexpr int perPage = 3;
    auto list = alstore::all();
    auto activeName = alstore::active().name;
    int const pages = std::max(1, (static_cast<int>(list.size()) + perPage - 1) / perPage);
    m_page = std::clamp(m_page, 0, pages - 1);
    for (int i = 0; i < perPage; ++i) {
        int const index = m_page * perPage + i;
        if (index >= static_cast<int>(list.size())) break;
        this->chip(list[index].name, {CX, 210.f - i * 30.f}, {420.f, 26.f}, list[index].name == activeName,
                   menu_selector(MainMenu::onStyle), index);
    }
    if (pages > 1) {
        this->chip("<", {CX - 50.f, 121.f}, {34.f, 18.f}, false, menu_selector(MainMenu::onPage), -1);
        this->text(fmt::format("{}/{}", m_page + 1, pages).c_str(), {CX, 121.f}, .5f);
        this->chip(">", {CX + 50.f, 121.f}, {34.f, 18.f}, false, menu_selector(MainMenu::onPage), 1);
    }
    this->text(tr("Sube tu decoracion", "Upload your decoration"), {CX, 101.f}, .5f, SOFT_TEXT);
    this->chip(tr("Archivo .json", ".json file"), {CX - 143.f, 78.f}, {134.f, 25.f}, false,
               menu_selector(MainMenu::onImportFile), 0);
    this->chip(tr("Pegar", "Paste"), {CX, 78.f}, {134.f, 25.f}, false, menu_selector(MainMenu::onImportClipboard), 0);
    this->chip(tr("Del editor", "From editor"), {CX + 143.f, 78.f}, {134.f, 25.f}, false,
               menu_selector(MainMenu::onCapture), 0);
    this->chip(tr("Copiar para compartir", "Copy to share"), {CX - 62.f, 34.f}, {270.f, 30.f}, true,
               menu_selector(MainMenu::onExport), 0);
    if (!alstore::isBuiltin(activeName))
        this->chip(tr("Borrar", "Delete"), {CX + 147.f, 34.f}, {130.f, 30.f}, false, menu_selector(MainMenu::onDelete), 0);
}

void MainMenu::buildMixer() {
    auto list = alstore::all();
    int const count = static_cast<int>(list.size());
    m_mixColors = (m_mixColors % count + count) % count;
    m_mixPieces = (m_mixPieces % count + count) % count;
    auto row = [&](char const* title, int index, float y, int which) {
        this->text(title, {CX, y + 18.f}, .5f, SOFT_TEXT);
        this->chip("<", {CX - 190.f, y}, {40.f, 23.f}, false, menu_selector(MainMenu::onMixStep), which * 2);
        this->text(list[index].name.c_str(), {CX, y}, .7f, {255, 255, 255}, 320.f);
        this->chip(">", {CX + 190.f, y}, {40.f, 23.f}, false, menu_selector(MainMenu::onMixStep), which * 2 + 1);
    };
    row(tr("Colores de", "Colors from"), m_mixColors, 200.f, 0);
    row(tr("Formas de", "Shapes from"), m_mixPieces, 156.f, 1);
    this->preview(al::mixStyles(list[m_mixColors], list[m_mixPieces]), {CX, 98.f}, {420.f, 76.f});
    this->chip(tr("Crear mezcla", "Create mix"), {CX, 34.f}, {270.f, 32.f}, true, menu_selector(MainMenu::onMixSave), 0);
}

// ---------- Dibujo ----------

void MainMenu::buildDraw() {
    this->artBox({172.f, 138.f}, {320.f, 200.f});
    constexpr float x = 408.f;
    char const* tools[] = {tr("Pincel", "Brush"), tr("Borrar", "Erase"), tr("Bote", "Fill")};
    for (int i = 0; i < 3; ++i)
        this->chip(tools[i], {x - 44.f + i * 44.f, 228.f}, {42.f, 22.f}, s_work.tool == i, menu_selector(MainMenu::onTool), i);
    int const brushes[] = {1, 2, 4};
    char const* brushNames[] = {"S", "M", "L"};
    for (int i = 0; i < 3; ++i)
        this->chip(brushNames[i], {x - 44.f + i * 44.f, 203.f}, {42.f, 20.f}, s_work.brush == brushes[i],
                   menu_selector(MainMenu::onBrush), brushes[i]);
    for (int i = 0; i < 12; ++i)
        this->swatch(SWATCHES[i], {x - 48.f + (i % 4) * 32.f, 177.f - (i / 4) * 25.f}, 22.f,
                     s_work.color == SWATCHES[i], menu_selector(MainMenu::onColor));
    this->chip(tr("Pintar todo", "Paint all"), {x, 99.f}, {128.f, 21.f}, false, menu_selector(MainMenu::onPaintAll), 0);
    this->chip(tr("Deshacer", "Undo"), {x - 33.f, 74.f}, {62.f, 21.f}, false, menu_selector(MainMenu::onUndo), 0);
    this->chip(tr("Limpiar", "Clear"), {x + 33.f, 74.f}, {62.f, 21.f}, false, menu_selector(MainMenu::onClear), 0);
    this->chip(tr("Colocar", "Place"), {x, 44.f}, {128.f, 28.f}, true, menu_selector(MainMenu::onPlace), 0);
    this->chip(tr("Quitar arte", "Remove art"), {x, 17.f}, {128.f, 20.f}, false, menu_selector(MainMenu::onRemoveArt), 0);
    m_info = label("", .5f, 310.f, SOFT_TEXT);
    this->add(m_info, {172.f, 20.f}, 6);
    this->refreshArt();
}

// ---------- Arte: imagenes y GIF ----------

void MainMenu::buildArt() {
    this->artBox({160.f, 138.f}, {296.f, 200.f});
    if (s_work.source.frames.empty())
        this->text(tr("Elige una imagen PNG, JPG o GIF", "Pick a PNG, JPG or GIF"), {160.f, 138.f}, .65f, {255, 255, 255}, 270.f);
    constexpr float x = 394.f;
    this->chip(tr("Elegir imagen o GIF", "Pick image or GIF"), {x, 230.f}, {150.f, 26.f}, true,
               menu_selector(MainMenu::onPickImage), 0);
    this->segments(nullptr, {tr("Llenar", "Fill"), tr("Sin fondo", "No bg"), tr("Boceto", "Sketch")},
                   saved("image-mode", 0, 2), {x, 200.f}, 156.f, menu_selector(MainMenu::onImageMode));
    this->segments(tr("Detalle", "Detail"), {"32", "48", "64", "96"}, saved("detail", 1, 3), {x, 162.f}, 156.f,
                   menu_selector(MainMenu::onImageDetail));
    this->chip(tr("Rotar", "Rotate"), {x - 39.f, 130.f}, {74.f, 23.f}, false, menu_selector(MainMenu::onRotate), 0);
    this->chip(tr("Espejo", "Mirror"), {x + 39.f, 130.f}, {74.f, 23.f}, s_work.mirror, menu_selector(MainMenu::onMirror), 0);
    this->segments(tr("Velocidad del GIF (fps)", "GIF speed (fps)"), {"4", "8", "12"}, saved("fps", 1, 2),
                   {x, 90.f}, 156.f, menu_selector(MainMenu::onFps));
    this->chip(tr("Colocar", "Place"), {x, 46.f}, {150.f, 30.f}, true, menu_selector(MainMenu::onPlace), 0);
    this->chip(tr("Quitar arte", "Remove art"), {x, 17.f}, {150.f, 20.f}, false, menu_selector(MainMenu::onRemoveArt), 0);
    m_info = label("", .5f, 290.f, SOFT_TEXT);
    this->add(m_info, {160.f, 20.f}, 6);
    this->refreshArt();
}

// ---------- Texto ----------

void MainMenu::buildText() {
    auto input = TextInput::create(400.f, tr("Escribe aqui", "Type here"), "chatFont.fnt");
    input->setCommonFilter(CommonFilter::Any);
    input->setMaxCharCount(16);
    input->setString(s_work.text);
    input->setCallback([this](std::string const& value) {
        s_work.text = value;
        this->refreshArt();
    });
    this->add(input, {CX, 236.f}, 8);
    this->artBox({CX, 169.f}, {440.f, 92.f});
    m_info = label("", .5f, 300.f, SOFT_TEXT);
    this->add(m_info, {CX, 114.f}, 6);
    this->chip(tr("Negrita", "Bold"), {CX - 164.f, 92.f}, {100.f, 23.f}, s_work.bold, menu_selector(MainMenu::onBold), 0);
    this->chip(tr("Cursiva", "Italic"), {CX - 58.f, 92.f}, {100.f, 23.f}, s_work.italic, menu_selector(MainMenu::onItalic), 0);
    this->segments(nullptr, {"x1", "x2", "x3", "x4"}, s_work.textScale - 1, {CX + 110.f, 92.f}, 200.f,
                   menu_selector(MainMenu::onTextSize));
    for (int i = 0; i < 12; ++i)
        this->swatch(SWATCHES[i], {CX - 187.f + i * 34.f, 64.f}, 24.f, s_work.textColor == SWATCHES[i],
                     menu_selector(MainMenu::onColor));
    this->chip(tr("Colocar", "Place"), {CX - 62.f, 28.f}, {270.f, 30.f}, true, menu_selector(MainMenu::onPlace), 0);
    this->chip(tr("Quitar arte", "Remove art"), {CX + 147.f, 28.f}, {130.f, 30.f}, false,
               menu_selector(MainMenu::onRemoveArt), 0);
    this->refreshArt();
}

// ---------- 3D ----------

void MainMenu::buildSolid() {
    this->artBox({160.f, 138.f}, {296.f, 200.f});
    constexpr float x = 394.f;
    char const* shapes[] = {tr("Cubo", "Cube"), tr("Piramide", "Pyramid"), tr("Esfera", "Sphere"), tr("Diamante", "Diamond")};
    for (int i = 0; i < 4; ++i)
        this->chip(shapes[i], {x - 39.f + (i % 2) * 78.f, 228.f - (i / 2) * 28.f}, {74.f, 24.f}, s_work.shape == i,
                   menu_selector(MainMenu::onShape), i);
    int const hues[] = {50, 11, 60, 8, 34, 42};
    for (int i = 0; i < al::HUES; ++i)
        this->swatch(hues[i], {x - 52.f + (i % 3) * 52.f, 166.f - (i / 3) * 28.f}, 23.f, s_work.hue == i,
                     menu_selector(MainMenu::onColor));
    this->segments(tr("Tamano", "Size"), {"S", "M", "L"}, s_work.solidSize, {x, 94.f}, 156.f,
                   menu_selector(MainMenu::onSolidSize));
    this->chip(tr("Colocar 3D", "Place 3D"), {x, 50.f}, {150.f, 30.f}, true, menu_selector(MainMenu::onPlace), 0);
    this->chip(tr("Quitar arte", "Remove art"), {x, 19.f}, {150.f, 20.f}, false, menu_selector(MainMenu::onRemoveArt), 0);
    m_info = label("", .5f, 290.f, SOFT_TEXT);
    this->add(m_info, {160.f, 20.f}, 6);
    this->refreshArt();
}

// ---------- Efectos ----------

void MainMenu::buildEffects() {
    char const* names[] = {tr("Epico", "Epic"), "Neon", tr("Confeti", "Confetti"), tr("Calma", "Calm")};
    char const* notes[] = {
        tr("Destellos, temblor y cambios de color", "Flashes, shake and color changes"),
        tr("Lineas y bloques que laten", "Pulsing lines and blocks"),
        tr("Lluvia de piezas de colores", "Colorful falling pieces"),
        tr("Cambios suaves de color", "Soft color fades")
    };
    int const preset = saved("preset", 0, 3);
    for (int i = 0; i < 4; ++i)
        this->chip(names[i], {CX - 159.f + i * 106.f, 224.f}, {102.f, 40.f}, preset == i, menu_selector(MainMenu::onPreset), i);
    this->text(notes[preset], {CX, 192.f}, .6f);
    this->segments(tr("Ritmo de la cancion (BPM)", "Song tempo (BPM)"), {"100", "120", "140", "160", "180"},
                   saved("bpm", 2, 4), {CX, 148.f}, 420.f, menu_selector(MainMenu::onBpm));
    this->segments(tr("Intensidad", "Intensity"), {tr("Suave", "Low"), "Normal", tr("Brutal", "Max")},
                   saved("power", 1, 2), {CX, 100.f}, 420.f, menu_selector(MainMenu::onPower));
    this->text(tr("Los triggers van en la capa 96 a lo largo de tu nivel", "Triggers go on layer 96 along your level"),
               {CX, 68.f}, .48f, SOFT_TEXT);
    this->chip(tr("Aplicar efectos", "Apply effects"), {CX - 62.f, 34.f}, {270.f, 32.f}, true,
               menu_selector(MainMenu::onApplyEffects), 0);
    this->chip(tr("Quitar", "Remove"), {CX + 147.f, 34.f}, {130.f, 32.f}, false, menu_selector(MainMenu::onRemoveEffects), 0);
}

// ---------- Ajustes ----------

void MainMenu::buildSettings() {
    this->segments(tr("Limite de objetos al decorar", "Decoration object limit"),
                   {tr("Sin limite", "No limit"), "2000", "5000", "10000"},
                   saved("limit", 0, 3), {CX, 222.f}, 420.f, menu_selector(MainMenu::onLimit));
    this->toggle(tr("Brillos al decorar", "Decoration glow"), {CX, 182.f}, 220.f, !saved("no-glow", 0, 1),
                 menu_selector(MainMenu::onGlow));
    this->toggle(tr("Animaciones del menu", "Menu animations"), {CX, 152.f}, 220.f,
                 !Mod::get()->getSavedValue<bool>("no-menu-anim", false), menu_selector(MainMenu::onMenuAnim));
    this->chip(tr("Recolocar boton AL", "Reset AL button"), {CX, 116.f}, {420.f, 26.f}, false,
               menu_selector(MainMenu::onResetButton), 0);
    this->chip(tr("Idioma", "Language"), {CX - 107.f, 82.f}, {206.f, 27.f}, false, menu_selector(MainMenu::onGeodeSettings), 0);
    this->chip(tr("Informacion", "About"), {CX + 107.f, 82.f}, {206.f, 27.f}, false, menu_selector(MainMenu::onInfo), 0);
    this->text(tr("Administrador de versiones: pendiente", "Version manager: not done yet"), {CX, 36.f}, .5f, SOFT_TEXT);
}

// ---------- acciones ----------

void MainMenu::report(Result<std::string> const& result) {
    if (result) notify(result.unwrap(), true);
    else notify(result.unwrapErr(), false);
}

// diferido: no borrar el boton mientras procesa su propio toque
#define AL_REFRESH() Loader::get()->queueInMainThread([self = Ref(this)] { self->rebuild(false); })
#define AL_BAR(name, key) \
    void MainMenu::name(CCObject* sender) { saveValue(key, sender->getTag()); AL_REFRESH(); }
#define AL_FLIP(name, key) \
    void MainMenu::name(CCObject*) { saveValue(key, saved(key, 0, 1) ? 0 : 1); AL_REFRESH(); }
#define AL_WORK(name, change) \
    void MainMenu::name([[maybe_unused]] CCObject* sender) { change; AL_REFRESH(); }

void MainMenu::onTab(CCObject* sender) {
    m_tab = sender->getTag();
    saveValue("tab2", m_tab);
    Loader::get()->queueInMainThread([self = Ref(this)] { self->rebuild(true); });
}

void MainMenu::onSub(CCObject* sender) {
    saveValue("sub", sender->getTag());
    Loader::get()->queueInMainThread([self = Ref(this)] { self->rebuild(true); });
}

AL_BAR(onDifficulty, "difficulty")
AL_BAR(onLength, "length")
AL_BAR(onAnimation, "animation")
AL_BAR(onDensity, "density")
AL_BAR(onLimit, "limit")
AL_BAR(onImageMode, "image-mode")
AL_BAR(onImageDetail, "detail")
AL_BAR(onFps, "fps")
AL_BAR(onPreset, "preset")
AL_BAR(onBpm, "bpm")
AL_BAR(onPower, "power")
AL_FLIP(onShip, "no-ship")
AL_FLIP(onUfo, "no-ufo")
AL_FLIP(onGlow, "no-glow")
AL_WORK(onTool, s_work.tool = sender->getTag())
AL_WORK(onBrush, s_work.brush = sender->getTag())
AL_WORK(onRotate, s_work.rotation = (s_work.rotation + 1) % 4)
AL_WORK(onMirror, s_work.mirror = !s_work.mirror)
AL_WORK(onBold, s_work.bold = !s_work.bold)
AL_WORK(onItalic, s_work.italic = !s_work.italic)
AL_WORK(onTextSize, s_work.textScale = sender->getTag() + 1)
AL_WORK(onShape, s_work.shape = sender->getTag())
AL_WORK(onSolidSize, s_work.solidSize = sender->getTag())

void MainMenu::onColor(CCObject* sender) {
    int const index = sender->getTag();
    if (m_tab == Text) s_work.textColor = index;
    else if (m_tab == Solid) {
        int const hues[] = {50, 11, 60, 8, 34, 42};
        for (int i = 0; i < al::HUES; ++i)
            if (hues[i] == index) s_work.hue = i;
    } else {
        s_work.color = index;
        if (s_work.tool == 1) s_work.tool = 0;
    }
    AL_REFRESH();
}

void MainMenu::onPaintAll(CCObject*) {
    pushUndo();
    int const filled = al::fillHoles(s_work.canvas, s_work.color);
    if (!filled) {
        s_work.undo.pop_back();
        return notify("Cierra una figura para poder rellenarla", false);
    }
    this->refreshArt();
}

void MainMenu::onUndo(CCObject*) {
    if (s_work.undo.empty()) return;
    s_work.canvas = s_work.undo.back();
    s_work.undo.pop_back();
    this->refreshArt();
}

void MainMenu::onClear(CCObject*) {
    if (s_work.canvas.blank()) return;
    pushUndo();
    s_work.canvas = al::Raster(GRID_W, GRID_H);
    this->refreshArt();
}

void MainMenu::loadImage(std::filesystem::path const& path) {
    std::error_code ec;
    auto const size = std::filesystem::file_size(path, ec);
    if (ec || size > 8u << 20) return notify("El archivo pasa de 8 MB o no se puede leer", false);
    auto ext = utils::string::toLower(path.extension().string());
    al::Gif loaded;
    if (ext == ".gif") {
        auto bytes = file::readBinary(path.string());
        if (!bytes) return notify("No se pudo leer el GIF", false);
        auto const data = bytes.unwrap();
        if (!al::decodeGif(data.data(), data.size(), loaded)) return notify("GIF no valido o muy grande", false);
    } else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") {
        auto image = new CCImage();
        auto const format = ext == ".png" ? CCImage::kFmtPng : CCImage::kFmtJpg;
        if (!image->initWithImageFile(path.string().c_str(), format) || !image->getData()) {
            image->release();
            return notify("No se pudo leer la imagen", false);
        }
        loaded.w = image->getWidth();
        loaded.h = image->getHeight();
        int const step = image->hasAlpha() ? 4 : 3;
        auto const data = image->getData();
        al::Frame frame;
        frame.rgba.resize(static_cast<size_t>(loaded.w) * loaded.h * 4, 255);
        for (size_t i = 0; i < static_cast<size_t>(loaded.w) * loaded.h; ++i)
            for (int c = 0; c < step; ++c) frame.rgba[i * 4 + c] = data[i * step + c];
        loaded.frames.push_back(std::move(frame));
        image->release();
    } else {
        return notify("Usa una imagen PNG, JPG o GIF", false);
    }
    s_work.source = std::move(loaded);
    s_work.rotation = 0;
    s_work.mirror = false;
    this->rebuild(false);
}

void MainMenu::onPickImage(CCObject*) {
    pickFile("Imagen o GIF", {"*.png", "*.jpg", "*.jpeg", "*.gif"}, [self = Ref(this)](std::filesystem::path path) {
        self->loadImage(path);
    });
}

void MainMenu::onPlace(CCObject*) {
    float const speeds[] = {4.f, 8.f, 12.f};
    float const fps = m_tab == Art ? speeds[saved("fps", 1, 2)] : 8.f;
    this->report(aleditor::placeArt(m_frames, fps));
}

void MainMenu::onRemoveArt(CCObject*) {
    this->report(aleditor::removeLayer(aleditor::ART_LAYER));
}

void MainMenu::onApplyEffects(CCObject*) {
    al::EffectOptions options;
    float const tempos[] = {100, 120, 140, 160, 180};
    options.preset = static_cast<al::Preset>(saved("preset", 0, 3));
    options.bpm = tempos[saved("bpm", 2, 4)];
    options.intensity = saved("power", 1, 2) + 1;
    options.seed = newSeed();
    this->report(aleditor::addEffects(options));
}

void MainMenu::onRemoveEffects(CCObject*) {
    this->report(aleditor::removeLayer(aleditor::EFFECT_LAYER));
}

void MainMenu::onMenuAnim(CCObject*) {
    bool const off = Mod::get()->getSavedValue<bool>("no-menu-anim", false);
    Mod::get()->setSavedValue<bool>("no-menu-anim", !off);
    AL_REFRESH();
}

void MainMenu::onResetButton(CCObject*) {
    FloatingButton::reset();
    notify("Boton recolocado", true);
}

void MainMenu::onGenerate(CCObject*) {
    al::LayoutOptions options;
    options.difficulty = saved("difficulty", 1, 5);
    options.length = saved("length", 2, 4);
    options.ship = !saved("no-ship", 0, 1);
    options.ufo = !saved("no-ufo", 0, 1);
    options.seed = newSeed();
    this->report(aleditor::generate(options));
}

void MainMenu::onRemoveLayout(CCObject*) {
    this->report(aleditor::removeLayer(aleditor::LAYOUT_LAYER));
}

void MainMenu::onDecorate(CCObject*) {
    al::DecoOptions options;
    options.animation = static_cast<al::Animation>(saved("animation", 0, 6));
    options.density = saved("density", 1, 2) + 1;
    int const limits[] = {0, 2000, 5000, 10000};
    options.maxObjects = limits[saved("limit", 0, 3)];
    options.glow = !saved("no-glow", 0, 1);
    options.seed = newSeed();
    this->report(aleditor::decorate(alstore::active(), options));
}

void MainMenu::onRemoveDeco(CCObject*) {
    this->report(aleditor::removeLayer(aleditor::DECO_LAYER));
}

void MainMenu::onStyle(CCObject* sender) {
    auto list = alstore::all();
    int const index = sender->getTag();
    if (index >= 0 && index < static_cast<int>(list.size())) alstore::setActive(list[index].name);
    AL_REFRESH();
}

void MainMenu::onPage(CCObject* sender) {
    m_page += sender->getTag();
    AL_REFRESH();
}

void MainMenu::onImportFile(CCObject*) {
    pickFile("Estilo AutoLayout", {"*.json"}, [self = Ref(this)](std::filesystem::path path) {
        std::error_code ec;
        if (std::filesystem::file_size(path, ec) > 200000 || ec) return notify("Archivo no valido", false);
        auto content = file::readString(path.string());
        if (!content) return notify("No se pudo leer el archivo", false);
        auto name = alstore::importJson(content.unwrap());
        if (!name) return notify(name.unwrapErr(), false);
        alstore::setActive(name.unwrap());
        notify("Estilo importado", true);
        self->rebuild(false);
    });
}

void MainMenu::onImportClipboard(CCObject*) {
    auto name = alstore::importJson(utils::clipboard::read());
    if (!name) return notify(name.unwrapErr(), false);
    alstore::setActive(name.unwrap());
    notify("Estilo importado", true);
    AL_REFRESH();
}

void MainMenu::onCapture(CCObject*) {
    this->report(aleditor::captureStyle());
    AL_REFRESH();
}

void MainMenu::onExport(CCObject*) {
    bool ok = utils::clipboard::write(alstore::toJson(alstore::active()));
    notify(ok ? "Copiado al portapapeles" : "No se pudo copiar", ok);
}

void MainMenu::onDelete(CCObject*) {
    auto name = alstore::active().name;
    createQuickPopup(
        "Borrar", "Borrar este estilo?", "No", "Si",
        [self = Ref(this), name](auto, bool yes) {
            if (!yes) return;
            alstore::remove(name);
            self->rebuild(false);
        }
    );
}

void MainMenu::onMixStep(CCObject* sender) {
    int const tag = sender->getTag();
    (tag / 2 == 0 ? m_mixColors : m_mixPieces) += tag % 2 ? 1 : -1;
    AL_REFRESH();
}

void MainMenu::onMixSave(CCObject*) {
    auto list = alstore::all();
    int const count = static_cast<int>(list.size());
    if (m_mixColors >= count || m_mixPieces >= count) return;
    auto mix = al::mixStyles(list[m_mixColors], list[m_mixPieces]);
    auto result = alstore::save(mix);
    if (!result) return notify(result.unwrapErr(), false);
    alstore::setActive(mix.name);
    notify("Mezcla guardada y activada", true);
    AL_REFRESH();
}

void MainMenu::onGeodeSettings(CCObject*) {
    openSettingsPopup(Mod::get());
}

void MainMenu::onInfo(CCObject*) {
    openInfoPopup(Mod::get());
}
