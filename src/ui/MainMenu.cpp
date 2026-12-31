#include "MainMenu.hpp"
#include "Draw.hpp"
#include "ScenePreview.hpp"
#include "FloatingButton.hpp"
#include "../EditorActions.hpp"
#include "../StyleStore.hpp"

#include <Geode/binding/LevelEditorLayer.hpp>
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

#define AL_REFRESH() Loader::get()->queueInMainThread([self = Ref(this)] { self->rebuild(false); })

namespace {
    constexpr float W = 552.f;
    constexpr float H = 312.f;
    constexpr float SIDE = 68.f, BOTTOM = 6.f;   // donde empieza el contenido
    constexpr float CX = 240.f;                  // centro del contenido (480 de ancho)
    constexpr int GRID_W = 64, GRID_H = 40;
    MainMenu* s_open = nullptr;

    ccColor3B const SOFT_TEXT = {170, 175, 200};
    // 12 colores de la paleta fija para pintar y escribir
    int const SWATCHES[] = {63, 0, 48, 56, 60, 12, 15, 3, 35, 50, 42, 36};

    // Trabajo del usuario: se conserva aunque cierre el menu
    struct Workspace {
        al::Raster canvas{GRID_W, GRID_H};
        std::vector<al::Raster> undo, redo;
        bool symmetry = false, filled = false;
        int colorPage = 0;
        bool flipV = false;
        int tool = 0, brush = 1, color = 48;

        al::Gif source;              // imagen o GIF original
        std::string sourceName;
        int rotation = 0;
        bool mirror = false;

        std::string text = "GEOMETRY";
        bool bold = true, italic = false;
        int textScale = 2, textColor = 63;

        int shape = 0, hue = 0, solidSize = 1;
        int font = 1;

        al::Layout layout;          // diseno que se ve en la vista previa
        std::string layoutKey;
        unsigned seed = 0;

        int sourceId = 0;           // cambia al cargar otra imagen
        std::string artKey;
        std::vector<al::Raster> artFrames;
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
        s_work.redo.clear();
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

    // Icono de cada pestana, dibujado alrededor de (0, 0)
    void drawIcon(CCDrawNode* d, int icon, ccColor4F c) {
        auto line = [&](float ax, float ay, float bx, float by) { d->drawSegment({ax, ay}, {bx, by}, .75f, c); };
        switch (icon) {
            case 0:
                for (int i = 0; i < 4; ++i)
                    ui::rounded(d, (i % 2) ? 1.f : -6.f, (i / 2) ? 1.f : -6.f, 5.f, 5.f, 1.2f, c);
                break;
            case 1:
                ui::polygon(d, {{-6.f, -6.f}, {-4.5f, -1.f}, {3.f, 6.5f}, {6.5f, 3.f}, {-1.f, -4.5f}}, c);
                break;
            case 2:
                line(-7, -5, 7, -5); line(7, -5, 7, 6); line(7, 6, -7, 6); line(-7, 6, -7, -5);
                ui::polygon(d, {{-5.f, -4.f}, {-1.f, 2.f}, {3.f, -4.f}}, c);
                d->drawDot({3.5f, 2.5f}, 1.6f, c);
                break;
            case 3:
                line(-5, 6, 5, 6); line(0, 6, 0, -6); line(-5, 6, -5, 3); line(5, 6, 5, 3);
                break;
            case 4:
                line(0, 7, 6, 3.5f); line(6, 3.5f, 6, -3.5f); line(6, -3.5f, 0, -7); line(0, -7, -6, -3.5f);
                line(-6, -3.5f, -6, 3.5f); line(-6, 3.5f, 0, 7); line(0, 0, 0, -7); line(0, 0, 6, 3.5f);
                line(0, 0, -6, 3.5f);
                break;
            case 5:
                ui::polygon(d, {{0.f, 7.f}, {2.f, 0.f}, {0.f, -7.f}, {-2.f, 0.f}}, c);
                ui::polygon(d, {{-7.f, 0.f}, {0.f, 2.f}, {7.f, 0.f}, {0.f, -2.f}}, c);
                break;
            default:
                for (int i = 0; i < 8; ++i) {
                    float const a = i * .785398f;
                    d->drawSegment({std::cos(a) * 3.5f, std::sin(a) * 3.5f}, {std::cos(a) * 6.f, std::sin(a) * 6.f}, 1.3f, c);
                }
                for (int i = 0; i < 12; ++i) {
                    float const a = i * .5236f, b = (i + 1) * .5236f;
                    line(std::cos(a) * 3.8f, std::sin(a) * 3.8f, std::cos(b) * 3.8f, std::sin(b) * 3.8f);
                }
        }
    }

    bool menuAnimations() {
        return !Mod::get()->getSavedValue<bool>("no-menu-anim", false);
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
    ui::rounded(back, 0.f, 0.f, W, H, 14.f, ui::color({22, 24, 40}, .97f), .8f, ui::color({90, 96, 140}, .7f));
    ui::rounded(back, 4.f, 4.f, SIDE - 8.f, H - 8.f, 11.f, ui::color({12, 13, 26}, .9f));
    ui::rounded(back, SIDE - 1.f, 4.f, W - SIDE - 3.f, 272.f, 11.f, ui::color({255, 255, 255}, .035f), .5f,
                ui::color({255, 255, 255}, .07f));
    m_mainLayer->addChild(back, 0);
    auto logo = label("AutoLayout", .55f, SIDE - 14.f, {255, 255, 255});
    logo->setPosition({SIDE / 2.f, H - 13.f});
    m_mainLayer->addChild(logo, 6);
    auto logoSub = label("A I", .5f, SIDE - 14.f, {90, 220, 255});
    logoSub->setPosition({SIDE / 2.f, H - 24.f});
    m_mainLayer->addChild(logoSub, 6);
    m_closeBtn->setPosition({W - 15.f, H - 17.f});
    auto const win = CCDirector::get()->getWinSize();
    m_fit = std::min({1.f, (win.width - 6.f) / W, (win.height - 4.f) / H});

    this->buildBackdrop();
    m_tab = m_lastTab = saved("tab2", Design, TabCount - 1);
    this->rebuild(true);
    this->schedule(schedule_selector(MainMenu::tick), .1f);
    this->schedule(schedule_selector(MainMenu::frame));
    return true;
}

void MainMenu::show() {
    bool const animate = menuAnimations();
    if (animate) m_noElasticity = true;
    Popup::show();
    if (!animate) return m_mainLayer->setScale(m_fit);
    m_mainLayer->setScale(.35f);
    m_mainLayer->setRotation(-4.f);
    m_mainLayer->runAction(CCEaseElasticOut::create(CCScaleTo::create(.75f, m_fit), .6f));
    m_mainLayer->runAction(CCEaseBackOut::create(CCRotateTo::create(.45f, 0.f)));
    this->burst({W / 2.f, H / 2.f});
}

// Fondo vivo: manchas de luz y rombos que suben
void MainMenu::buildBackdrop() {
    bool const animate = menuAnimations();
    ccColor3B const glows[] = {{110, 80, 255}, {0, 190, 255}, {255, 60, 150}};
    for (int i = 0; i < 3; ++i) {
        auto blob = ui::canvas();
        for (int k = 7; k > 0; --k) blob->drawDot({0, 0}, k * 9.f, ui::color(glows[i], .016f));
        CCPoint const from = {90.f + i * 150.f, i % 2 ? 190.f : 90.f};
        CCPoint const to = {from.x + (i == 1 ? -80.f : 50.f), H - from.y};
        blob->setPosition(from);
        if (animate)
            blob->runAction(CCRepeatForever::create(CCSequence::create(
                CCEaseSineInOut::create(CCMoveTo::create(4.f + i, to)),
                CCEaseSineInOut::create(CCMoveTo::create(4.f + i, from)), nullptr)));
        m_mainLayer->addChild(blob, 1);
    }
    for (int i = 0; i < 18; ++i) {
        float const x = 12.f + (i * 97) % static_cast<int>(W - 24.f), y = 10.f + (i * 61) % static_cast<int>(H - 20.f);
        float const r = 1.5f + (i % 3);
        auto bit = ui::canvas();
        ui::polygon(bit, {{0.f, r}, {r, 0.f}, {0.f, -r}, {-r, 0.f}}, ui::color(glows[i % 3], .45f));
        bit->setPosition({x, y});
        m_mainLayer->addChild(bit, 1);
        if (!animate) continue;
        float const speed = 9.f + (i % 5) * 3.f;   // puntos por segundo
        bit->runAction(CCRepeatForever::create(CCRotateBy::create(3.f + i % 3, 360.f)));
        bit->runAction(CCRepeatForever::create(CCSequence::create(
            CCMoveTo::create((H - 10.f - y) / speed, {x, H - 10.f}), CCPlace::create({x, 10.f}),
            CCMoveTo::create((y - 10.f) / speed, {x, y}), nullptr)));
    }
    m_border = ui::canvas();
    m_mainLayer->addChild(m_border, 9);
}

// Chispas al hacer algo importante
void MainMenu::burst(CCPoint position) {
    if (!menuAnimations()) return;
    ccColor3B const colors[] = {{255, 255, 255}, {0, 210, 255}, {255, 70, 160}, {255, 205, 40}};
    for (int i = 0; i < 28; ++i) {
        float const a = i * 6.2831853f / 28.f, far = 60.f + (i * 37) % 90, r = 2.f + i % 3;
        auto bit = ui::canvas();
        ui::polygon(bit, {{0.f, r * 2.f}, {r, 0.f}, {0.f, -r * 2.f}, {-r, 0.f}}, ui::color(colors[i % 4]));
        bit->setPosition(position);
        bit->setRotation(90.f - a * 57.29578f);
        m_mainLayer->addChild(bit, 20);
        bit->runAction(CCEaseExponentialOut::create(
            CCMoveBy::create(.7f, {std::cos(a) * far, std::sin(a) * far})));
        bit->runAction(CCSequence::create(CCDelayTime::create(.25f), CCEaseIn::create(CCScaleTo::create(.45f, 0.f), 2.f),
                                          CCRemoveSelf::create(), nullptr));
    }
    auto ring = ui::canvas();
    for (int i = 0; i < 32; ++i) {
        float const a = i * .19635f, b = (i + 1) * .19635f;
        ring->drawSegment({std::cos(a) * 20.f, std::sin(a) * 20.f}, {std::cos(b) * 20.f, std::sin(b) * 20.f}, .5f,
                          ui::color({255, 255, 255}, .7f));
    }
    ring->setPosition(position);
    ring->setScale(.2f);
    m_mainLayer->addChild(ring, 20);
    ring->runAction(CCSequence::create(CCEaseExponentialOut::create(CCScaleTo::create(.55f, 5.f)),
                                       CCRemoveSelf::create(), nullptr));
}

void MainMenu::frame(float delta) {
    m_time += delta;
    this->drawStage();
    this->drawSparks();
    if (m_demo && !s_work.layout.path.empty()) {
        if (menuAnimations()) m_demoX += std::min(delta, .1f) * 311.58f;
        this->drawDemo();
    }
    if (m_reveal < 1.f && m_artNode && !m_frames.empty()) {
        m_reveal = std::min(1.f, m_reveal + delta / .45f);
        this->showRaster(m_frames[m_frame % m_frames.size()]);
    }
    if (!m_border) return;
    m_border->clear();
    if (!menuAnimations()) return;
    float const length = 2.f * (W + H);
    auto point = [&](float d) -> CCPoint {   // recorre el borde del panel
        d = std::fmod(std::fmod(d, length) + length, length);
        if (d < W) return {d, H - .5f};
        if (d < W + H) return {W - .5f, H - (d - W)};
        if (d < 2.f * W + H) return {W - (d - W - H), .5f};
        return {.5f, d - 2.f * W - H};
    };
    ccColor3B const colors[] = {this->accent(), {255, 255, 255}};
    for (int comet = 0; comet < 2; ++comet) {
        float const head = m_time * 190.f + comet * length / 2.f;
        for (int i = 0; i < 40; ++i) {
            float const fade = 1.f - i / 40.f;
            m_border->drawDot(point(head - i * 3.f), .4f + 1.5f * fade, ui::color(colors[comet], fade * .9f));
        }
    }
}

// ---------- piezas visuales ----------

void MainMenu::add(CCNode* node, CCPoint position, int z) {
    node->setPosition(position + m_offset);
    m_mainLayer->addChild(node, z);
    m_content.push_back(node);
}

void MainMenu::text(char const* value, CCPoint pos, float scale, ccColor3B color, float maxWidth) {
    this->add(label(value, scale, maxWidth, color), pos, 6);
}

CCMenuItemSpriteExtra* MainMenu::press(CCNode* face, CCPoint center, SEL_MenuHandler callback, int tag) {
    auto button = CCMenuItemSpriteExtra::create(face, this, callback);
    button->setTag(tag);
    button->setPosition(center + m_offset);
    m_buttonMenu->addChild(button);
    m_content.push_back(button);
    return button;
}

// Seleccionado = pastilla blanca con texto oscuro
void MainMenu::chip(std::string const& title, CCPoint center, CCSize size, bool selected, SEL_MenuHandler callback, int tag) {
    auto const tone = this->accent();
    auto face = ui::box(size, 7.f, selected ? ui::color(tone) : ui::color({255, 255, 255}, .09f),
                        selected ? .6f : .4f, ui::color({255, 255, 255}, selected ? .55f : .10f));
    auto depth = ui::canvas();
    ui::rounded(depth, 1.f, -2.f, size.width - 2.f, 8.f, 4.f, ui::color({0, 0, 0}, .28f));
    face->addChild(depth, -1);
    auto gloss = ui::canvas();
    ui::rounded(gloss, 3.f, size.height * .52f, size.width - 6.f, size.height * .42f, 5.f,
                ui::color({255, 255, 255}, selected ? .22f : .06f));
    face->addChild(gloss);
    auto name = label(title.c_str(), .62f, size.width - 8.f, selected ? ccc3(255, 255, 255) : ccc3(215, 220, 238));
    name->setPosition({size.width / 2.f, size.height / 2.f});
    face->addChild(name, 1);
    // los botones grandes principales laten y tienen un destello que pasa
    if (selected && size.height >= 26.f && size.width >= 120.f && menuAnimations()) {
        auto halo = ui::box({size.width + 8.f, size.height + 8.f}, 11.f, ui::color(tone, .30f));
        halo->setPosition({size.width / 2.f, size.height / 2.f});
        face->addChild(halo, -1);
        halo->runAction(CCRepeatForever::create(CCSequence::create(
            CCEaseSineInOut::create(CCScaleTo::create(.8f, 1.025f, 1.16f)),
            CCEaseSineInOut::create(CCScaleTo::create(.8f, .98f, .94f)), nullptr)));
        auto shine = ui::canvas();
        ui::polygon(shine, {{0.f, 2.f}, {9.f, 2.f}, {18.f, size.height - 2.f}, {9.f, size.height - 2.f}},
                    ui::color({255, 255, 255}, .35f));
        shine->setPosition({4.f, 0.f});
        face->addChild(shine, 2);
        shine->runAction(CCRepeatForever::create(CCSequence::create(
            CCShow::create(), CCEaseSineInOut::create(CCMoveTo::create(.7f, {size.width - 22.f, 0.f})),
            CCHide::create(), CCDelayTime::create(1.6f), CCPlace::create({4.f, 0.f}), nullptr)));
    }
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
    auto xOf = [&](int i) { return center.x - width / 2.f + each * (i + .5f); };
    value = std::clamp(value, 0, static_cast<int>(names.size()) - 1);

    // la seleccion se desliza desde donde estaba antes
    int const key = m_tab * 1000000 + static_cast<int>(center.y) * 1000 + static_cast<int>(center.x);
    auto const before = m_pills.find(key);
    float const from = before != m_pills.end() ? before->second : xOf(value);
    m_pills[key] = xOf(value);
    auto pill = ui::box({each - 2.f, 20.f}, 7.f, ui::color(this->accent()), .6f, ui::color({255, 255, 255}, .55f));
    this->add(pill, {from, center.y}, 4);
    if (menuAnimations() && std::abs(from - xOf(value)) > 1.f)
        pill->runAction(CCEaseBackOut::create(CCMoveTo::create(.28f, {xOf(value), center.y})));
    else
        pill->setPosition({xOf(value), center.y});

    for (size_t i = 0; i < names.size(); ++i) {
        auto face = CCNode::create();
        face->setContentSize({each - 2.f, 20.f});
        bool const here = static_cast<int>(i) == value;
        auto name = label(names[i], .62f, each - 8.f, here ? ccc3(255, 255, 255) : ccc3(215, 220, 238));
        name->setPosition({each / 2.f - 1.f, 10.f});
        face->addChild(name);
        this->press(face, {xOf(static_cast<int>(i)), center.y}, callback, static_cast<int>(i));
    }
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
    if (s.scene > 0) {   // escenarios: se dibujan los objetos de verdad
        auto scene = CCNode::create();
        scene->setContentSize(size);
        scene->setAnchorPoint({.5f, .5f});
        scene->addChild(ui::scenePreview(s, size, saved("density", 1, 2) + 1));
        auto edge = ui::canvas();
        ui::rounded(edge, 0.f, 0.f, w, h, 1.f, ui::color({0, 0, 0}, 0.f), 1.f, ui::color(this->accent(), .9f));
        ui::rounded(edge, 4.f, h - 19.f, std::min(w * .45f, 150.f), 15.f, 6.f, ui::color({0, 0, 0}, .65f));
        scene->addChild(edge, 1);
        auto name = label(s.name.c_str(), .55f, std::min(w * .45f, 150.f) - 10.f, {255, 255, 255});
        name->setPosition({4.f + std::min(w * .45f, 150.f) / 2.f, h - 11.5f});
        scene->addChild(name, 2);
        this->add(scene, center, 4);
        this->sceneSparks(center, size, s);
        return;
    }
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

// Tarjeta tocable con la miniatura de un escenario (style nulo = estilos clasicos)
void MainMenu::sceneCard(al::Style const* style, char const* name, CCPoint center, bool selected,
                         SEL_MenuHandler callback, int tag) {
    CCSize const size = {80.f, 34.f};
    auto face = CCNode::create();
    face->setContentSize(size);
    face->setAnchorPoint({.5f, .5f});
    if (style) face->addChild(ui::scenePreview(*style, size, 1));
    else {
        auto d = ui::canvas();
        ccColor3B const colors[] = {{200, 30, 30}, {40, 170, 255}, {60, 255, 140}};
        for (int i = 0; i < 3; ++i)
            ui::rounded(d, i * size.width / 3.f, 0.f, size.width / 3.f, size.height, 1.f, ui::color(colors[i], .55f));
        face->addChild(d);
    }
    auto top = ui::canvas();
    ui::rounded(top, 0.f, 0.f, size.width, 12.f, 1.f, ui::color({0, 0, 0}, .72f));
    ui::rounded(top, 0.f, 0.f, size.width, size.height, 1.f, ui::color({0, 0, 0}, selected ? 0.f : .18f),
                selected ? 1.6f : .5f, ui::color({255, 255, 255}, selected ? 1.f : .35f));
    face->addChild(top, 1);
    auto title = label(name, .42f, size.width - 6.f, {255, 255, 255});
    title->setPosition({size.width / 2.f, 6.f});
    face->addChild(title, 2);
    if (selected && menuAnimations())
        face->runAction(CCRepeatForever::create(CCSequence::create(
            CCEaseSineInOut::create(CCScaleTo::create(.7f, 1.06f)),
            CCEaseSineInOut::create(CCScaleTo::create(.7f, 1.f)), nullptr)));
    this->press(face, center, callback, tag);
}

void MainMenu::sceneSparks(CCPoint center, CCSize size, al::Style const& style) {
    m_sparkRect = {center.x + m_offset.x - size.width / 2.f, center.y + m_offset.y - size.height / 2.f,
                   size.width, size.height};
    auto const tone = style.channels[al::GLOW];
    m_sparkColor = ccc3(tone.r, tone.g, tone.b);
    m_sparks = ui::canvas();
    this->add(m_sparks, {-m_offset.x, -m_offset.y}, 7);
    this->drawSparks();
}

void MainMenu::drawSparks() {
    if (!m_sparks) return;
    m_sparks->clear();
    if (!menuAnimations()) return;
    auto const& box = m_sparkRect;
    for (int i = 0; i < 22; ++i) {
        float const speed = 9.f + (i * 7) % 17;
        float const x = box.origin.x + 4.f + std::fmod(i * 61.f + m_time * speed, box.size.width - 8.f);
        float const y = box.origin.y + 5.f + (i * 29) % static_cast<int>(box.size.height - 28.f) +
                        std::sin(m_time * 1.7f + i) * 3.f;
        float const twinkle = .35f + .5f * std::abs(std::sin(m_time * 2.f + i * 1.3f));
        m_sparks->drawDot({x, y}, .5f + (i % 3) * .35f,
                          ui::color(i % 3 ? m_sparkColor : ccc3(255, 255, 255), twinkle));
    }
}

// ---------- lienzo y vista previa del arte ----------

void MainMenu::artBox(CCPoint center, CCSize size, bool grid) {
    m_grid = grid;
    auto frame = ui::box(size, 9.f, ui::color({14, 16, 32}), 1.f, ui::color({120, 140, 255}, .7f));
    auto back = ui::canvas();
    // degradado de fondo y estrellas
    for (int i = 0; i < 10; ++i) {
        float const h = (size.height - 8.f) / 10.f, y = 4.f + i * h;
        ui::polygon(back, {{4.f, y}, {size.width - 4.f, y}, {size.width - 4.f, y + h}, {4.f, y + h}},
                    ui::color({70, 50, 160}, .30f * (1.f - i / 10.f)));
    }
    for (int i = 0; i < 40; ++i)
        back->drawDot({8.f + (i * 83) % static_cast<int>(size.width - 16.f),
                       8.f + (i * 47) % static_cast<int>(size.height - 16.f)},
                      .4f + (i % 3) * .25f, ui::color({200, 210, 255}, .35f));
    frame->addChild(back);
    this->add(frame, center, 3);
    m_artRect = {center.x + m_offset.x - size.width / 2.f, center.y + m_offset.y - size.height / 2.f,
                 size.width, size.height};
    m_artNode = ui::canvas();
    this->add(m_artNode, {-m_offset.x, -m_offset.y}, 5);   // dibuja en coordenadas del panel
}

void MainMenu::drawStage() {
    if (!m_stage) return;
    m_stage->clear();
    float const cx = m_artRect.getMidX(), cy = m_artRect.origin.y + 24.f, t = menuAnimations() ? m_time : 0.f;
    auto const tone = paletteRgb(al::rampColor(s_work.hue, 5));
    for (int ring = 0; ring < 3; ++ring) {
        float const grow = ring == 2 ? std::fmod(t * .6f, 1.f) : 0.f;
        float const rx = ring == 2 ? 50.f + grow * 70.f : 70.f + ring * 28.f, ry = rx * .16f;
        float const alpha = ring == 2 ? (1.f - grow) * .7f : .45f - ring * .15f;
        for (int i = 0; i < 40; ++i) {
            float const a = i * .15708f, b = (i + 1) * .15708f;
            m_stage->drawSegment({cx + std::cos(a) * rx, cy + std::sin(a) * ry},
                                 {cx + std::cos(b) * rx, cy + std::sin(b) * ry}, .6f, ui::color(tone, alpha));
        }
    }
    for (int i = 0; i < 12; ++i) {   // chispas en orbita
        float const a = t * 1.3f + i * .5236f, lift = std::fmod(t * 22.f + i * 17.f, 90.f);
        m_stage->drawDot({cx + std::cos(a) * 92.f, cy + std::sin(a) * 15.f + lift}, 1.3f,
                         ui::color(tone, 1.f - lift / 90.f));
    }
}

void MainMenu::showRaster(al::Raster const& r) {
    if (!m_artNode) return;
    m_artNode->clear();
    if (r.w <= 0 || r.h <= 0) return;
    if (std::max(r.w, r.h) > 160) {   // solo la vista previa; se coloca completo
        int const step = (std::max(r.w, r.h) + 159) / 160;
        al::Raster small((r.w + step - 1) / step, (r.h + step - 1) / step);
        for (int y = 0; y < small.h; ++y)
            for (int x = 0; x < small.w; ++x) small.set(x, y, r.get(x * step, y * step));
        return this->showRaster(small);
    }
    m_artCell = std::min((m_artRect.size.width - 10.f) / r.w, (m_artRect.size.height - 10.f) / r.h);
    if (!m_grid) m_artCell = std::min(m_artCell, 7.f);
    // m_artOrigin es la esquina superior izquierda
    m_artOrigin = ccp(m_artRect.origin.x + (m_artRect.size.width - r.w * m_artCell) / 2.f,
                      m_artRect.origin.y + (m_artRect.size.height + r.h * m_artCell) / 2.f);
    float const c = m_artCell;
    auto quad = [&](float x0, float y0, float x1, float y1, ccColor4F color) {
        ui::polygon(m_artNode, {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, color);
    };
    if (m_grid) {   // una linea por casilla para dibujar con precision
        for (int x = 0; x <= r.w; ++x)
            quad(m_artOrigin.x + x * c - .2f, m_artOrigin.y - r.h * c, m_artOrigin.x + x * c + .2f, m_artOrigin.y,
                 ui::color({150, 170, 255}, x % 8 ? .10f : .28f));
        for (int y = 0; y <= r.h; ++y)
            quad(m_artOrigin.x, m_artOrigin.y - y * c - .2f, m_artOrigin.x + r.w * c, m_artOrigin.y - y * c + .2f,
                 ui::color({150, 170, 255}, y % 8 ? .10f : .28f));
    }
    int const shown = static_cast<int>(std::ceil(r.w * m_reveal));
    // recorre tramos horizontales de celdas iguales
    auto runs = [&](auto&& emit) {
        for (int y = 0; y < r.h; ++y)
            for (int x = 0; x < shown;) {
                int const color = r.get(x, y);
                int end = x + 1;
                while (end < shown && r.get(end, y) == color) ++end;
                if (color != al::EMPTY)
                    emit(x, end, y, color, m_artOrigin.x + x * c, m_artOrigin.x + end * c, m_artOrigin.y - y * c);
                x = end;
            }
    };
    // 1) sombra y resplandor por debajo
    bool const light = r.w * r.h <= 6000;   // en imagenes grandes se omiten sombra y brillo
    if (light) runs([&](int, int, int, int color, float left, float right, float top) {
        float const glow = c * .9f;
        quad(left - glow, top - c - glow, right + glow, top + glow, ui::color(paletteRgb(color), .07f));
    });
    if (light) runs([&](int, int, int, int, float left, float right, float top) {
        quad(left + c * .7f, top - c * 1.7f, right + c * .7f, top - c * .7f, ui::color({0, 0, 0}, .35f));
    });
    // 2) bloques con relieve y borde, como se veran en el nivel
    float const edge = std::clamp(c * .18f, .35f, 1.f);
    runs([&](int x0, int x1, int y, int color, float left, float right, float top) {
        float const bottom = top - c;
        quad(left, bottom, right, top, ui::color(paletteRgb(color)));
        auto line = ui::color({255, 255, 255}, .8f);
        if (r.get(x0 - 1, y) == al::EMPTY) quad(left, bottom, left + edge, top, line);
        if (r.get(x1, y) == al::EMPTY) quad(right - edge, bottom, right, top, line);
        for (int x = x0; x < x1; ++x) {
            float const l = m_artOrigin.x + x * c;
            int const above = r.get(x, y - 1), below = r.get(x, y + 1);
            if (above == al::EMPTY) quad(l, top - edge, l + c, top, line);
            else if (above != color) quad(l, top - edge, l + c, top, ui::color({255, 255, 255}, .25f));
            if (below == al::EMPTY) quad(l, bottom, l + c, bottom + edge, line);
            else if (below != color) quad(l, bottom, l + c, bottom + edge, ui::color({0, 0, 0}, .3f));
        }
    });
    if (m_reveal < 1.f) {   // linea de escaneo
        float const x = m_artOrigin.x + shown * c;
        quad(x - 6.f, m_artRect.origin.y + 4.f, x, m_artRect.getMaxY() - 4.f, ui::color({0, 220, 255}, .18f));
        quad(x, m_artRect.origin.y + 4.f, x + 1.5f, m_artRect.getMaxY() - 4.f, ui::color({190, 250, 255}, .95f));
    }
}

void MainMenu::refreshArt(bool reveal) {
    m_frames.clear();
    m_frame = 0;
    m_reveal = reveal && menuAnimations() ? 0.f : 1.f;
    if (m_tab == Draw) {
        m_frames.push_back(s_work.canvas);
    } else if (m_tab == Art && !s_work.source.frames.empty()) {
        auto key = fmt::format("{} {} {} {}", s_work.sourceId, s_work.rotation, s_work.mirror, s_work.flipV);
        for (auto name : {"image-mode", "detail2", "dither", "bright", "contrast", "saturation", "outline"})
            key += fmt::format(" {}", Mod::get()->getSavedValue<int64_t>(name, -1));
        if (key != s_work.artKey) {
        int const widths[] = {48, 96, 160, 256, 320};
        int const mode = saved("image-mode", 0, 3);
        al::ImageOptions options;
        options.width = widths[saved("detail2", 1, 4)];
        options.maxH = options.width;
        options.dither = mode < 2 && saved("dither", 0, 1);
        options.removeBg = mode == 1;
        options.brightness = saved("bright", 2, 4) - 2;
        options.contrast = saved("contrast", 2, 4) - 2;
        options.saturation = saved("saturation", 2, 4) - 2;
        size_t const total = s_work.source.frames.size();
        size_t const count = std::min<size_t>(total, 8);   // hasta 8 cuadros del GIF
        for (size_t i = 0; i < count; ++i) {
            auto const& data = s_work.source.frames[i * total / count].rgba;
            auto r = al::fromImage(data.data(), s_work.source.w, s_work.source.h, options);
            if (mode == 2) r = al::sketch(r);
            if (mode == 3) r = al::neonEdges(r);
            if (saved("outline", 0, 1)) al::outline(r, al::PALETTE - 1);
            for (int k = 0; k < s_work.rotation; ++k) r = al::rotate90(r);
            if (s_work.mirror) r = al::mirror(r);
            if (s_work.flipV) r = al::flipVertical(r);
            m_frames.push_back(std::move(r));
        }
            s_work.artKey = key;
            s_work.artFrames = m_frames;
        } else {
            m_frames = s_work.artFrames;
        }
    } else if (m_tab == Text) {
        m_frames.push_back(al::textRaster(s_work.text, s_work.bold, s_work.italic, s_work.textScale, s_work.textColor,
                                          static_cast<al::Font>(s_work.font)));
    } else if (m_tab == Solid) {
        int const sizes[] = {24, 36, 52};
        m_frames = al::render3D(static_cast<al::Shape>(s_work.shape), s_work.hue, sizes[s_work.solidSize],
                                s_work.solidSize == 2 ? 8 : 12,
                                static_cast<al::Look>(saved("look", 0, 2)), static_cast<al::Spin>(saved("spin", 0, 2)));
    }

    // en imagenes grandes no se anima la aparicion: trababa el menu
    if (!m_frames.empty() && m_frames.front().w * m_frames.front().h > 12000) m_reveal = 1.f;
    if (!m_frames.empty()) this->showRaster(m_frames.front());
    else if (m_artNode) m_artNode->clear();

    if (m_info) {
        size_t pieces = 0;
        for (auto const& f : m_frames) pieces += al::countPieces(f);
        auto info = fmt::format("{} {} | {} {}", pieces, tr("piezas", "pieces"), m_frames.size(),
                                tr("cuadros", "frames"));
        m_info->setString(info.c_str());
        if (m_tab == Art && !m_frames.empty()) {
            float const cells[] = {1.875f, 3.75f, 7.5f};
            float const cell = cells[saved("art-size", 1, 2)];
            auto extra = fmt::format("{} | {}x{} | {:.0f}x{:.0f} {}", info, m_frames.front().w, m_frames.front().h,
                                     m_frames.front().w * cell / 30.f, m_frames.front().h * cell / 30.f,
                                     tr("bloques", "blocks"));
            m_info->setString(extra.c_str());
            m_info->limitLabelWidth(296.f, .5f, .1f);
        }
        // sin limite: solo avisa en naranja que puede dar lag
        m_info->setColor(pieces > 10000 ? ccc3(255, 170, 60) : SOFT_TEXT);
    }
}

void MainMenu::tick(float) {
    if (m_frames.size() < 2 || !m_artNode || m_reveal < 1.f) return;
    // los GIF grandes se previsualizan mas lento para no dar lag
    if (m_frames.front().w * m_frames.front().h > 12000 && ++m_slow % 4) return;
    m_frame = (m_frame + 1) % m_frames.size();
    this->showRaster(m_frames[m_frame]);
}

void MainMenu::applyTool(int x, int y, bool start) {
    auto& canvas = s_work.canvas;
    int const color = s_work.tool == 1 ? al::EMPTY : s_work.color;
    int const copies = s_work.symmetry ? 2 : 1;
    // las figuras se redibujan desde la copia guardada al empezar
    if (s_work.tool >= 3 && !start) canvas = s_work.undo.back();
    for (int i = 0; i < copies; ++i) {
        auto flip = [&](int v) { return i ? canvas.w - 1 - v : v; };
        switch (s_work.tool) {
            case 2: if (start) al::floodFill(canvas, flip(x), y, color); break;
            case 3: al::brushLine(canvas, flip(m_startX), m_startY, flip(x), y, color, s_work.brush); break;
            case 4: al::drawRect(canvas, flip(m_startX), m_startY, flip(x), y, color, s_work.brush, s_work.filled); break;
            case 5: al::drawEllipse(canvas, flip(m_startX), m_startY, flip(x), y, color, s_work.brush, s_work.filled); break;
            default: al::brushLine(canvas, flip(m_lastX), m_lastY, flip(x), y, color, s_work.brush); break;
        }
    }
}

bool MainMenu::paint(CCTouch* touch, bool start) {
    if (m_tab != Draw || !m_artNode) return false;
    auto const p = m_mainLayer->convertTouchToNodeSpace(touch);
    if (start && !m_artRect.containsPoint(p)) return false;
    int x = static_cast<int>(std::floor((p.x - m_artOrigin.x) / m_artCell));
    int y = static_cast<int>(std::floor((m_artOrigin.y - p.y) / m_artCell));
    if (start) {
        if (!s_work.canvas.inside(x, y)) return false;
        pushUndo();
        m_startX = m_lastX = x;
        m_startY = m_lastY = y;
    }
    x = std::clamp(x, 0, s_work.canvas.w - 1);
    y = std::clamp(y, 0, s_work.canvas.h - 1);
    this->applyTool(x, y, start);
    m_lastX = x;
    m_lastY = y;
    m_reveal = 1.f;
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
    this->refreshArt(false);   // actualiza la cuenta de piezas
}

// ---------- estructura ----------

ccColor3B MainMenu::accent() const {
    static ccColor3B const tones[TabCount] = {
        {0, 150, 255}, {235, 60, 145}, {240, 140, 20}, {130, 90, 255}, {20, 175, 120}, {235, 60, 75}, {95, 115, 165}
    };
    return tones[std::clamp(m_tab, 0, TabCount - 1)];
}

// Barra lateral: el recuadro de color se desliza hasta la seccion elegida
void MainMenu::buildChrome(bool animate) {
    char const* names[] = {
        tr("Diseno", "Design"), tr("Dibujo", "Draw"), tr("Arte", "Art"), tr("Texto", "Text"), "3D",
        tr("Efectos", "Effects"), tr("Ajustes", "Settings")
    };
    auto tabY = [](int i) { return H - 50.f - i * 39.f; };
    float const x = SIDE / 2.f;
    auto pill = ui::box({SIDE - 14.f, 36.f}, 9.f, ui::color(this->accent(), .30f), .8f, ui::color(this->accent()));
    auto mark = ui::canvas();
    ui::rounded(mark, -4.f, 8.f, 3.5f, 20.f, 1.7f, ui::color({255, 255, 255}));
    pill->addChild(mark);
    this->add(pill, {x, tabY(animate ? m_lastTab : m_tab)}, 4);
    if (animate) pill->runAction(CCEaseBackOut::create(CCMoveTo::create(.35f, {x, tabY(m_tab)})));
    for (int i = 0; i < TabCount; ++i) {
        auto face = CCNode::create();
        face->setContentSize({SIDE - 14.f, 36.f});
        bool const here = i == m_tab;
        float const mid = (SIDE - 14.f) / 2.f;
        auto icon = ui::canvas();
        drawIcon(icon, i, here ? ui::color({255, 255, 255}) : ui::color(SOFT_TEXT, .75f));
        icon->setPosition({mid, 23.f});
        face->addChild(icon);
        if (here && menuAnimations()) {
            if (animate) {
                icon->setScale(.2f);
                icon->runAction(CCEaseElasticOut::create(CCScaleTo::create(.6f, 1.2f), .5f));
            }
            icon->runAction(CCRepeatForever::create(CCSequence::create(
                CCEaseSineInOut::create(CCMoveTo::create(.7f, {mid, 25.f})),
                CCEaseSineInOut::create(CCMoveTo::create(.7f, {mid, 23.f})), nullptr)));
        }
        auto name = label(names[i], .48f, SIDE - 18.f, here ? ccc3(255, 255, 255) : SOFT_TEXT);
        name->setPosition({mid, 8.f});
        face->addChild(name);
        this->press(face, {x, tabY(i)}, menu_selector(MainMenu::onTab), i);
    }
}

// Cabecera con el nombre de la seccion y cuantos objetos lleva el nivel
void MainMenu::buildHeader(bool animate) {
    char const* titles[] = {
        tr("Diseno de nivel", "Level design"), tr("Estudio de dibujo", "Drawing studio"),
        tr("Importar arte", "Import art"), tr("Letras", "Lettering"), tr("Figuras 3D", "3D shapes"),
        tr("Efectos epicos", "Epic effects"), tr("Ajustes", "Settings")
    };
    char const* notes[] = {
        tr("Genera, decora y mezcla estilos", "Generate, decorate and mix"),
        tr("Pinta con el dedo y colocalo", "Paint with your finger"),
        tr("Imagenes y GIF en alta resolucion", "High resolution images and GIF"),
        tr("10 tipos de letra para tu nivel", "10 fonts for your level"),
        tr("Figuras que giran dentro del nivel", "Shapes that spin in your level"),
        tr("Triggers al ritmo de tu cancion", "Triggers on the beat"),
        tr("A tu gusto", "Make it yours")
    };
    auto title = label(titles[m_tab], .95f, 220.f, {255, 255, 255});
    title->setAnchorPoint({0.f, .5f});
    this->add(title, {SIDE + 8.f, H - 14.f}, 6);
    auto note = label(notes[m_tab], .45f, 220.f, SOFT_TEXT);
    note->setAnchorPoint({0.f, .5f});
    this->add(note, {SIDE + 8.f, H - 28.f}, 6);
    auto line = ui::box({104.f, 2.f}, 1.f, ui::color(this->accent()));
    line->setAnchorPoint({0.f, .5f});
    this->add(line, {SIDE + 238.f, H - 22.f}, 4);
    if (animate) {
        title->setPosition({SIDE + 40.f, H - 14.f});
        title->runAction(CCEaseExponentialOut::create(CCMoveTo::create(.4f, {SIDE + 8.f, H - 14.f})));
        line->setScaleX(0.f);
        line->runAction(CCEaseExponentialOut::create(CCScaleTo::create(.6f, 1.f, 1.f)));
    }
    if (auto lel = LevelEditorLayer::get()) {
        auto count = fmt::format("{} {}", lel->m_objects->count(), tr("objetos", "objects"));
        this->add(ui::box({94.f, 18.f}, 9.f, ui::color({255, 255, 255}, .08f)), {W - 80.f, H - 17.f}, 4);
        auto name = label(count.c_str(), .48f, 86.f, {225, 230, 245});
        this->add(name, {W - 80.f, H - 17.f}, 6);
    }
}

void MainMenu::rebuild(bool animate) {
    for (auto node : m_content) node->removeFromParent();
    m_content.clear();
    m_artNode = nullptr;
    m_stage = nullptr;
    m_demo = nullptr;
    m_sparks = nullptr;
    m_info = nullptr;
    m_frames.clear();
    if (!menuAnimations()) animate = false;

    m_offset = ccp(0.f, 0.f);   // barra y cabecera usan coordenadas del panel
    this->buildChrome(animate);
    this->buildHeader(animate);
    m_offset = ccp(SIDE, BOTTOM);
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
    // el contenido entra desde el lado de la pestana, uno detras de otro
    CCPoint const from = m_slide == 0 ? ccp(0.f, -22.f) : ccp(0.f, m_slide * -45.f);
    for (size_t i = before; i < m_content.size(); ++i) {
        auto node = m_content[i];
        if (node == m_artNode || node == m_stage || node == m_demo || node == m_sparks) continue;
        auto const target = node->getPosition();
        node->setPosition(target + from);
        float const delay = std::min(.22f, (i - before) * .008f);
        node->runAction(CCSequence::create(
            CCDelayTime::create(delay), CCEaseBackOut::create(CCMoveTo::create(.32f, target)), nullptr));
    }
}

// ---------- Diseno ----------

void MainMenu::makeLayout(bool fresh) {
    al::LayoutOptions options;
    options.difficulty = saved("difficulty", 1, 5);
    options.length = saved("length", 2, 4);
    options.ship = !saved("no-ship", 0, 1);
    options.ufo = !saved("no-ufo", 0, 1);
    options.wave = !saved("no-wave", 0, 1);
    options.orbs = !saved("no-orbs", 0, 1);
    options.theme = saved("theme", 0, 3);
    if (fresh || !s_work.seed) s_work.seed = newSeed();
    options.seed = s_work.seed;
    auto key = fmt::format("{} {} {} {} {} {} {} {}", options.difficulty, options.length, options.ship, options.ufo,
                           options.wave, options.orbs, options.theme, options.seed);
    if (key == s_work.layoutKey) return;
    s_work.layoutKey = key;
    s_work.layout = al::buildLayout(options);
    std::stable_sort(s_work.layout.objects.begin(), s_work.layout.objects.end(),
                     [](al::Obj const& a, al::Obj const& b) { return a.x < b.x; });
    m_demoX = 0.f;
}

// Dibuja la parte del layout que se ve y al jugador siguiendo la ruta
void MainMenu::drawDemo() {
    auto const& layout = s_work.layout;
    auto const& path = layout.path;
    m_demo->clear();
    if (path.empty()) return;
    float const scale = m_demoRect.size.height / 420.f;          // 14 bloques de alto
    float const view = m_demoRect.size.width / scale;
    if (m_demoX > layout.end - path.front().x) m_demoX = 0.f;
    float const playerX = path.front().x + m_demoX;
    auto after = std::lower_bound(path.begin(), path.end(), playerX,
                                  [](al::PathPoint const& p, float x) { return p.x < x; });
    auto const at = after == path.end() ? path.back() : *after;
    float const camera = playerX - view * .25f;
    m_demoY += (std::max(0.f, at.y - 140.f) - m_demoY) * .08f;    // la camara sube suave

    float const left = m_demoRect.origin.x, bottom = m_demoRect.origin.y + 3.f;
    float const right = m_demoRect.getMaxX(), top = m_demoRect.getMaxY() - 2.f;
    auto map = [&](float x, float y) { return ccp(left + (x - camera) * scale, bottom + (y - m_demoY) * scale); };
    auto const tone = this->accent();
    // todo se recorta a la caja
    auto rect = [&](float x0, float y0, float x1, float y1, ccColor4F color) {
        x0 = std::max(x0, left + 2.f);
        x1 = std::min(x1, right - 2.f);
        y0 = std::max(y0, bottom - 1.f);
        y1 = std::min(y1, top);
        if (x1 > x0 && y1 > y0) ui::polygon(m_demo, {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, color);
    };
    float const half = 15.f * scale;
    auto first = std::lower_bound(layout.objects.begin(), layout.objects.end(), camera - 40.f,
                                  [](al::Obj const& o, float x) { return o.x < x; });
    for (auto it = first; it != layout.objects.end() && it->x < camera + view + 40.f; ++it) {
        auto const p = map(it->x, it->y);
        bool const inside = p.x > left + half + 1.f && p.x < right - half - 1.f && p.y > bottom + half - 2.f &&
                            p.y < top - half;
        if (it->id == 1) {
            rect(p.x - half, p.y - half, p.x + half, p.y + half, ui::color({235, 240, 255}));
            rect(p.x - half + .6f, p.y - half + .6f, p.x + half - .6f, p.y + half - .6f, ui::color({8, 9, 18}));
            continue;
        }
        if (!inside) continue;
        if (it->id == 8) {
            float const up = it->rot == 0 ? half : -half;
            ui::polygon(m_demo, {{p.x - half, p.y - up}, {p.x + half, p.y - up}, {p.x, p.y + up}},
                        ui::color({255, 70, 100}), .4f, ui::color({255, 190, 200}));
        } else if (it->id == 88 || it->id == 89 || it->id == 85 || it->id == 86) {
            bool const saw = it->id >= 88;
            float const radius = half * (saw ? 1.2f : 1.5f), spin = m_time * (saw ? 5.f : 1.5f);
            auto const color = saw ? ui::color({255, 70, 100}) : ui::color({130, 145, 200}, .7f);
            for (int i = 0; i < 8; ++i) {
                float const a = spin + i * .785398f;
                m_demo->drawSegment(p, {p.x + std::cos(a) * radius, p.y + std::sin(a) * radius}, .8f, color);
            }
            m_demo->drawDot(p, radius * .45f, color);
        } else if (it->id == 36) {
            m_demo->drawDot(p, half * 1.1f, ui::color({255, 220, 40}, .35f));
            m_demo->drawDot(p, half * .65f, ui::color({255, 225, 60}));
        } else if (it->id == 35) {
            rect(p.x - half, p.y - 1.f, p.x + half, p.y + 1.5f, ui::color({255, 225, 60}));
        } else {   // portales
            auto const color = it->id == 13 ? ccc3(255, 90, 220) : it->id == 111 ? ccc3(255, 165, 40)
                             : it->id == 660 ? ccc3(40, 200, 255) : ccc3(70, 255, 110);
            float const reach = std::min(half * 2.6f, std::min(top - p.y, p.y - bottom));
            rect(p.x - half * .8f, p.y - reach, p.x + half * .8f, p.y + reach, ui::color(color, .35f));
            rect(p.x - half * .25f, p.y - reach, p.x + half * .25f, p.y + reach, ui::color(color));
        }
    }
    // estela y jugador
    for (int i = 1; i <= 14; ++i) {
        float const x = playerX - i * 9.f;
        auto point = std::lower_bound(path.begin(), path.end(), x,
                                      [](al::PathPoint const& p, float v) { return p.x < v; });
        if (x < path.front().x || point == path.end()) continue;
        auto const p = map(point->x, point->y);
        if (p.x > left + 4.f && p.y > bottom && p.y < top)
            m_demo->drawDot(p, half * .5f * (1.f - i / 16.f), ui::color(tone, .6f * (1.f - i / 15.f)));
    }
    auto const me = map(playerX, at.y);
    rect(me.x - half, me.y - half, me.x + half, me.y + half, ui::color({255, 255, 255}));
    rect(me.x - half * .7f, me.y - half * .7f, me.x + half * .7f, me.y + half * .7f, ui::color(tone));
    // barra de avance
    float const done = std::clamp(m_demoX / (layout.end - path.front().x), 0.f, 1.f);
    rect(left + 4.f, top - 3.f, left + 4.f + (m_demoRect.size.width - 8.f) * done, top - 1.f, ui::color(tone));
}

void MainMenu::buildLayout() {
    CCPoint const center = {CX, 180.f};
    CCSize const size = {440.f, 94.f};
    this->add(ui::box(size, 9.f, ui::color({8, 9, 20}), 1.f, ui::color(this->accent(), .8f)), center, 3);
    m_demoRect = {center.x + m_offset.x - size.width / 2.f, center.y + m_offset.y - size.height / 2.f,
                  size.width, size.height};
    m_demo = ui::canvas();
    this->add(m_demo, {-m_offset.x, -m_offset.y}, 5);
    this->makeLayout(false);
    this->drawDemo();

    this->segments(nullptr, {"Easy", "Normal", "Hard", "Harder", "Insane", "Demon"},
                   saved("difficulty", 1, 5), {CX, 119.f}, 440.f, menu_selector(MainMenu::onDifficulty));
    this->segments(nullptr, {tr("Mixto", "Mixed"), tr("Sierras", "Saws"), tr("Torres", "Towers"), tr("Cueva", "Cave")},
                   saved("theme", 0, 3), {CX - 92.f, 94.f}, 256.f, menu_selector(MainMenu::onTheme));
    this->segments(nullptr, {"XS", "S", "M", "L", "XL"},
                   saved("length", 2, 4), {CX + 134.f, 94.f}, 172.f, menu_selector(MainMenu::onLength));
    this->toggle(tr("Nave", "Ship"), {CX - 165.f, 68.f}, 100.f, !saved("no-ship", 0, 1), menu_selector(MainMenu::onShip));
    this->toggle(tr("Ovni", "UFO"), {CX - 55.f, 68.f}, 100.f, !saved("no-ufo", 0, 1), menu_selector(MainMenu::onUfo));
    this->toggle("Wave", {CX + 55.f, 68.f}, 100.f, !saved("no-wave", 0, 1), menu_selector(MainMenu::onWave));
    this->toggle(tr("Orbes", "Orbs"), {CX + 165.f, 68.f}, 100.f, !saved("no-orbs", 0, 1), menu_selector(MainMenu::onOrbs));
    this->text(fmt::format("{} {} | {}", s_work.layout.objects.size(), tr("objetos", "objects"),
                           tr("tramos de cubo probados en simulacion", "cube parts tested in simulation")).c_str(),
               {CX, 48.f}, .45f, SOFT_TEXT, 440.f);
    this->chip(tr("Otro diseno", "New design"), {CX - 155.f, 23.f}, {130.f, 30.f}, false, menu_selector(MainMenu::onNewLayout), 0);
    this->chip(tr("Colocar layout", "Place layout"), {CX + 2.f, 23.f}, {176.f, 30.f}, true, menu_selector(MainMenu::onGenerate), 0);
    this->chip(tr("Borrar", "Clear"), {CX + 157.f, 23.f}, {126.f, 30.f}, false, menu_selector(MainMenu::onRemoveLayout), 0);
}

void MainMenu::buildDeco() {
    auto const active = alstore::active();
    this->preview(active, {CX, 181.f}, {420.f, 92.f});

    // galeria: los cuatro escenarios y el acceso a los estilos clasicos
    char const* names[] = {tr("Cristal", "Crystal"), tr("Maquina", "Machine"), tr("Espinas", "Thorns"),
                           tr("Abismo", "Abyss")};
    auto const builtin = al::builtinStyles();
    for (int i = 0; i < 4; ++i)
        for (auto const& style : builtin)
            if (style.scene == i + 1) {
                this->sceneCard(&style, names[i], {CX - 170.f + i * 85.f, 112.f}, active.name == style.name,
                                menu_selector(MainMenu::onScene), style.scene);
                break;
            }
    this->sceneCard(nullptr, tr("Mas estilos", "More styles"), {CX + 170.f, 112.f}, active.scene == 0,
                    menu_selector(MainMenu::onClassics), 0);

    this->segments(nullptr,
                   {tr("Quieto", "Still"), "Fade", tr("Sube", "Up"), tr("Baja", "Down"), tr("Crece", "Grow"),
                    tr("Pulso", "Pulse"), tr("Flota", "Float")},
                   saved("animation", 0, 6), {CX, 80.f}, 420.f, menu_selector(MainMenu::onAnimation));
    this->segments(nullptr, {tr("Fondo ligero", "Light"), tr("Fondo normal", "Normal"), tr("Fondo brutal", "Max")},
                   saved("density", 1, 2), {CX, 53.f}, 420.f, menu_selector(MainMenu::onDensity));
    this->chip(tr("Decorar mi nivel", "Decorate my level"), {CX - 62.f, 22.f}, {270.f, 28.f}, true,
               menu_selector(MainMenu::onDecorate), 0);
    this->chip(tr("Quitar", "Remove"), {CX + 147.f, 22.f}, {130.f, 28.f}, false,
               menu_selector(MainMenu::onRemoveDeco), 0);
}

void MainMenu::onScene(CCObject* sender) {
    for (auto const& style : al::builtinStyles())
        if (style.scene == sender->getTag()) {
            alstore::setActive(style.name);
            break;
        }
    AL_REFRESH();
}

void MainMenu::onClassics(CCObject*) {
    saveValue("sub", Library);
    AL_REFRESH();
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
    this->artBox({172.f, 140.f}, {320.f, 204.f}, true);
    constexpr float x = 408.f;
    char const* tools[] = {tr("Pincel", "Brush"), tr("Borrar", "Erase"), tr("Bote", "Fill"),
                           tr("Linea", "Line"), tr("Caja", "Box"), tr("Circulo", "Circle")};
    for (int i = 0; i < 6; ++i)
        this->chip(tools[i], {x - 44.f + (i % 3) * 44.f, 248.f - (i / 3) * 22.f}, {42.f, 20.f}, s_work.tool == i,
                   menu_selector(MainMenu::onTool), i);
    int const brushes[] = {1, 2, 4};
    char const* brushNames[] = {"S", "M", "L"};
    for (int i = 0; i < 3; ++i)
        this->chip(brushNames[i], {x - 49.f + i * 30.f, 203.f}, {28.f, 19.f}, s_work.brush == brushes[i],
                   menu_selector(MainMenu::onBrush), brushes[i]);
    this->chip(tr("Simet", "Mirror"), {x + 45.f, 203.f}, {38.f, 19.f}, s_work.symmetry, menu_selector(MainMenu::onSymmetry), 0);

    // paleta: la primera pagina son los basicos, las demas recorren los 112 colores
    int const pages = 1 + (al::COLORS + 11) / 12;
    s_work.colorPage %= pages;
    for (int i = 0; i < 12; ++i) {
        int const index = s_work.colorPage == 0 ? SWATCHES[i] : (s_work.colorPage - 1) * 12 + i;
        if (index >= al::COLORS) break;
        this->swatch(index, {x - 45.f + (i % 4) * 30.f, 181.f - (i / 4) * 22.f}, 19.f, s_work.color == index,
                     menu_selector(MainMenu::onColor));
    }
    this->chip(fmt::format("{} {}/{} >", tr("Colores", "Colors"), s_work.colorPage + 1, pages), {x, 113.f},
               {128.f, 18.f}, false, menu_selector(MainMenu::onColorPage), 0);
    this->chip(tr("Relleno", "Filled"), {x - 33.f, 91.f}, {62.f, 20.f}, s_work.filled, menu_selector(MainMenu::onFilled), 0);
    this->chip(tr("Pintar todo", "Paint all"), {x + 33.f, 91.f}, {62.f, 20.f}, false, menu_selector(MainMenu::onPaintAll), 0);
    this->chip(tr("Atras", "Undo"), {x - 44.f, 68.f}, {42.f, 20.f}, false, menu_selector(MainMenu::onUndo), 0);
    this->chip(tr("Rehacer", "Redo"), {x, 68.f}, {42.f, 20.f}, false, menu_selector(MainMenu::onRedo), 0);
    this->chip(tr("Limpiar", "Clear"), {x + 44.f, 68.f}, {42.f, 20.f}, false, menu_selector(MainMenu::onClear), 0);
    this->chip(tr("Colocar", "Place"), {x, 40.f}, {128.f, 27.f}, true, menu_selector(MainMenu::onPlace), 0);
    this->chip(tr("Quitar arte", "Remove art"), {x, 14.f}, {128.f, 18.f}, false, menu_selector(MainMenu::onRemoveArt), 0);
    m_info = label("", .5f, 310.f, SOFT_TEXT);
    this->add(m_info, {172.f, 20.f}, 6);
    this->refreshArt();
}

// ---------- Arte: imagenes y GIF ----------

void MainMenu::buildArt() {
    this->artBox({160.f, 150.f}, {296.f, 184.f});
    if (s_work.source.frames.empty())
        this->text(tr("Elige una imagen PNG, JPG o GIF", "Pick a PNG, JPG or GIF"), {160.f, 150.f}, .65f, {255, 255, 255}, 270.f);
    constexpr float x = 394.f;
    this->chip(tr("Elegir imagen o GIF", "Pick image or GIF"), {x, 248.f}, {150.f, 26.f}, true,
               menu_selector(MainMenu::onPickImage), 0);
    this->segments(nullptr, {tr("Llenar", "Fill"), tr("Sin fondo", "No bg"), tr("Boceto", "Sketch"), "Neon"},
                   saved("image-mode", 0, 3), {x, 221.f}, 156.f, menu_selector(MainMenu::onImageMode));
    this->segments(tr("Detalle", "Detail"), {"48", "96", "160", "256", "320"}, saved("detail2", 1, 4), {x, 187.f}, 156.f,
                   menu_selector(MainMenu::onImageDetail));
    char const* adjust[] = {tr("Brillo", "Brightness"), tr("Contraste", "Contrast"), tr("Color", "Saturation")};
    char const* keys[] = {"bright", "contrast", "saturation"};
    for (int i = 0; i < 3; ++i) {
        float const y = 163.f - i * 22.f;
        this->chip("-", {x - 62.f, y}, {28.f, 19.f}, false, menu_selector(MainMenu::onAdjust), i * 2);
        this->text(fmt::format("{} {:+}", adjust[i], saved(keys[i], 2, 4) - 2).c_str(), {x, y}, .55f, {225, 228, 240}, 90.f);
        this->chip("+", {x + 62.f, y}, {28.f, 19.f}, false, menu_selector(MainMenu::onAdjust), i * 2 + 1);
    }
    int const speeds[] = {4, 8, 12};
    this->chip(tr("Tramado", "Dither"), {x - 52.f, 95.f}, {50.f, 20.f}, saved("dither", 0, 1),
               menu_selector(MainMenu::onDither), 0);
    this->chip(tr("Borde", "Outline"), {x, 95.f}, {50.f, 20.f}, saved("outline", 0, 1), menu_selector(MainMenu::onOutline), 0);
    this->chip(fmt::format("{} fps", speeds[saved("fps", 1, 2)]), {x + 52.f, 95.f}, {50.f, 20.f}, false,
               menu_selector(MainMenu::onSpeed), 0);
    this->chip(tr("Rotar", "Rotate"), {x - 52.f, 72.f}, {50.f, 20.f}, false, menu_selector(MainMenu::onRotate), 0);
    this->chip(tr("Espejo", "Mirror"), {x, 72.f}, {50.f, 20.f}, s_work.mirror, menu_selector(MainMenu::onMirror), 0);
    this->chip(tr("Voltear", "Flip"), {x + 52.f, 72.f}, {50.f, 20.f}, s_work.flipV, menu_selector(MainMenu::onFlipV), 0);
    this->chip(tr("Colocar", "Place"), {x, 43.f}, {150.f, 28.f}, true, menu_selector(MainMenu::onPlace), 0);
    this->chip(tr("Quitar arte", "Remove art"), {x, 16.f}, {150.f, 19.f}, false, menu_selector(MainMenu::onRemoveArt), 0);
    this->text(tr("Tamano", "Size"), {42.f, 44.f}, .5f, SOFT_TEXT, 56.f);
    this->segments(nullptr, {"x0.25", "x0.5", "x1"}, saved("art-size", 1, 2), {190.f, 44.f}, 220.f,
                   menu_selector(MainMenu::onArtSize));
    m_info = label("", .5f, 296.f, SOFT_TEXT);
    this->add(m_info, {160.f, 19.f}, 6);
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
    this->add(input, {CX, 240.f}, 8);
    this->artBox({CX, 180.f}, {440.f, 84.f});
    m_info = label("", .42f, 200.f, SOFT_TEXT);
    this->add(m_info, {CX, 144.f}, 6);
    char const* fonts[] = {"Pixel", tr("Redonda", "Round"), tr("Bloque", "Block"), "Digital", tr("Contorno", "Outline"),
                           "3D", "Neon", tr("Fuego", "Fire"), tr("Cromo", "Chrome"), tr("Puntos", "Dots")};
    for (int i = 0; i < static_cast<int>(al::Font::Count); ++i)
        this->chip(fonts[i], {CX - 176.f + (i % 5) * 88.f, 124.f - (i / 5) * 23.f}, {84.f, 20.f}, s_work.font == i,
                   menu_selector(MainMenu::onFont), i);
    this->chip(tr("Negrita", "Bold"), {CX - 164.f, 76.f}, {100.f, 20.f}, s_work.bold, menu_selector(MainMenu::onBold), 0);
    this->chip(tr("Cursiva", "Italic"), {CX - 58.f, 76.f}, {100.f, 20.f}, s_work.italic, menu_selector(MainMenu::onItalic), 0);
    this->segments(nullptr, {"x1", "x2", "x3", "x4"}, s_work.textScale - 1, {CX + 110.f, 76.f}, 200.f,
                   menu_selector(MainMenu::onTextSize));
    for (int i = 0; i < 12; ++i)
        this->swatch(SWATCHES[i], {CX - 187.f + i * 34.f, 52.f}, 20.f, s_work.textColor == SWATCHES[i],
                     menu_selector(MainMenu::onColor));
    this->chip(tr("Colocar", "Place"), {CX - 62.f, 22.f}, {270.f, 28.f}, true, menu_selector(MainMenu::onPlace), 0);
    this->chip(tr("Quitar arte", "Remove art"), {CX + 147.f, 22.f}, {130.f, 28.f}, false,
               menu_selector(MainMenu::onRemoveArt), 0);
    this->refreshArt();
}

// ---------- 3D ----------

void MainMenu::buildSolid() {
    this->artBox({160.f, 140.f}, {296.f, 208.f});
    m_stage = ui::canvas();
    this->add(m_stage, {-m_offset.x, -m_offset.y}, 4);
    constexpr float x = 394.f;
    char const* shapes[] = {tr("Cubo", "Cube"), tr("Piramide", "Pyramid"), tr("Esfera", "Sphere"),
                            tr("Diamante", "Diamond"), tr("Gema", "Gem"), tr("Estrella", "Star"), tr("Dona", "Torus"),
                            tr("Corazon", "Heart"), tr("Cristal", "Crystal"), tr("Planeta", "Planet"), tr("Nudo", "Knot")};
    for (int i = 0; i < static_cast<int>(al::Shape::Count); ++i)
        this->chip(shapes[i], {x - 52.f + (i % 3) * 52.f, 248.f - (i / 3) * 21.f}, {50.f, 19.f}, s_work.shape == i,
                   menu_selector(MainMenu::onShape), i);
    int const hues[] = {50, 11, 60, 8, 34, 42};
    for (int i = 0; i < al::HUES; ++i)
        this->swatch(hues[i], {x - 65.f + i * 26.f, 162.f}, 20.f, s_work.hue == i, menu_selector(MainMenu::onColor));
    this->segments(nullptr, {tr("Solido", "Solid"), tr("Alambre", "Wire"), "Neon"}, saved("look", 0, 2),
                   {x, 138.f}, 156.f, menu_selector(MainMenu::onLook));
    this->segments(nullptr, {tr("Giro", "Turn"), tr("Voltea", "Flip"), tr("Libre", "Free")}, saved("spin", 0, 2),
                   {x, 112.f}, 156.f, menu_selector(MainMenu::onSpin));
    this->segments(nullptr, {"S", "M", "L"}, s_work.solidSize, {x - 27.f, 86.f}, 102.f,
                   menu_selector(MainMenu::onSolidSize));
    int const speeds[] = {4, 8, 12};
    this->chip(fmt::format("{} fps", speeds[saved("fps", 1, 2)]), {x + 54.f, 86.f}, {46.f, 20.f}, false,
               menu_selector(MainMenu::onSpeed), 0);
    this->chip(tr("Colocar 3D", "Place 3D"), {x, 52.f}, {150.f, 30.f}, true, menu_selector(MainMenu::onPlace), 0);
    this->chip(tr("Quitar arte", "Remove art"), {x, 19.f}, {150.f, 20.f}, false, menu_selector(MainMenu::onRemoveArt), 0);
    m_info = label("", .5f, 290.f, SOFT_TEXT);
    this->add(m_info, {160.f, 16.f}, 6);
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
    this->text(tr("Sin limite de objetos. Niveles muy grandes pueden dar lag.",
                  "No object limit. Very big levels may lag."), {CX, 222.f}, .55f, SOFT_TEXT);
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
    if (result) {
        this->burst({W / 2.f, H / 2.f});
        notify(result.unwrap(), true);
    }
    else notify(result.unwrapErr(), false);
}

// diferido: no borrar el boton mientras procesa su propio toque
#define AL_BAR(name, key) \
    void MainMenu::name(CCObject* sender) { saveValue(key, sender->getTag()); AL_REFRESH(); }
#define AL_FLIP(name, key) \
    void MainMenu::name(CCObject*) { saveValue(key, saved(key, 0, 1) ? 0 : 1); AL_REFRESH(); }
#define AL_WORK(name, change) \
    void MainMenu::name([[maybe_unused]] CCObject* sender) { change; AL_REFRESH(); }

void MainMenu::onTab(CCObject* sender) {
    m_slide = sender->getTag() > m_tab ? 1 : sender->getTag() < m_tab ? -1 : 0;
    m_tab = sender->getTag();
    saveValue("tab2", m_tab);
    Loader::get()->queueInMainThread([self = Ref(this)] { self->rebuild(true); });
}

void MainMenu::onSub(CCObject* sender) {
    m_slide = 0;
    saveValue("sub", sender->getTag());
    Loader::get()->queueInMainThread([self = Ref(this)] { self->rebuild(true); });
}

AL_BAR(onDifficulty, "difficulty")
AL_BAR(onLength, "length")
AL_BAR(onAnimation, "animation")
AL_BAR(onDensity, "density")
AL_BAR(onImageMode, "image-mode")
AL_BAR(onImageDetail, "detail2")
AL_BAR(onArtSize, "art-size")
AL_BAR(onFps, "fps")
AL_BAR(onPreset, "preset")
AL_BAR(onBpm, "bpm")
AL_BAR(onPower, "power")
AL_FLIP(onShip, "no-ship")
AL_FLIP(onUfo, "no-ufo")
AL_FLIP(onWave, "no-wave")
AL_FLIP(onOrbs, "no-orbs")
AL_BAR(onTheme, "theme")
AL_FLIP(onGlow, "no-glow")
AL_FLIP(onDither, "dither")
AL_FLIP(onOutline, "outline")
AL_BAR(onLook, "look")
AL_BAR(onSpin, "spin")
AL_WORK(onSymmetry, s_work.symmetry = !s_work.symmetry)
AL_WORK(onFilled, s_work.filled = !s_work.filled)
AL_WORK(onColorPage, ++s_work.colorPage)
AL_WORK(onFlipV, s_work.flipV = !s_work.flipV)
AL_WORK(onSpeed, saveValue("fps", (saved("fps", 1, 2) + 1) % 3))
AL_WORK(onTool, s_work.tool = sender->getTag())
AL_WORK(onBrush, s_work.brush = sender->getTag())
AL_WORK(onRotate, s_work.rotation = (s_work.rotation + 1) % 4)
AL_WORK(onMirror, s_work.mirror = !s_work.mirror)
AL_WORK(onBold, s_work.bold = !s_work.bold)
AL_WORK(onItalic, s_work.italic = !s_work.italic)
AL_WORK(onTextSize, s_work.textScale = sender->getTag() + 1)
AL_WORK(onShape, s_work.shape = sender->getTag())
AL_WORK(onSolidSize, s_work.solidSize = sender->getTag())
AL_WORK(onFont, s_work.font = sender->getTag())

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
    this->refreshArt(false);
}

void MainMenu::onUndo(CCObject*) {
    if (s_work.undo.empty()) return;
    s_work.redo.push_back(s_work.canvas);
    s_work.canvas = s_work.undo.back();
    s_work.undo.pop_back();
    this->refreshArt(false);
}

void MainMenu::onRedo(CCObject*) {
    if (s_work.redo.empty()) return;
    s_work.undo.push_back(s_work.canvas);
    s_work.canvas = s_work.redo.back();
    s_work.redo.pop_back();
    this->refreshArt(false);
}

void MainMenu::onAdjust(CCObject* sender) {
    char const* keys[] = {"bright", "contrast", "saturation"};
    int const tag = sender->getTag();
    saveValue(keys[tag / 2], std::clamp(saved(keys[tag / 2], 2, 4) + (tag % 2 ? 1 : -1), 0, 4));
    AL_REFRESH();
}

void MainMenu::onClear(CCObject*) {
    if (s_work.canvas.blank()) return;
    pushUndo();
    s_work.canvas = al::Raster(GRID_W, GRID_H);
    this->refreshArt(false);
}

void MainMenu::loadImage(std::filesystem::path const& path) {
    std::error_code ec;
    auto const size = std::filesystem::file_size(path, ec);
    if (ec || size > 32u << 20) return notify("El archivo pasa de 32 MB o no se puede leer", false);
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
    s_work.flipV = false;
    ++s_work.sourceId;
    this->rebuild(false);
}

void MainMenu::onPickImage(CCObject*) {
    pickFile("Imagen o GIF", {"*.png", "*.jpg", "*.jpeg", "*.gif"}, [self = Ref(this)](std::filesystem::path path) {
        self->loadImage(path);
    });
}

void MainMenu::placeNow(std::vector<al::Raster> const& frames, float fps, float cell) {
    this->report(aleditor::placeArt(frames, fps, cell));
}

void MainMenu::onPlace(CCObject*) {
    float const speeds[] = {4.f, 8.f, 12.f};
    float const cells[] = {1.875f, 3.75f, 7.5f};
    float const fps = m_tab == Art || m_tab == Solid ? speeds[saved("fps", 1, 2)] : 8.f;
    float const cell = m_tab == Art ? cells[saved("art-size", 1, 2)] : 7.5f;
    size_t pieces = 0;
    for (auto const& f : m_frames) pieces += al::countPieces(f);
    if (pieces <= 20000) return this->placeNow(m_frames, fps, cell);
    createQuickPopup(
        tr("Muchos objetos", "Lots of objects"),
        fmt::format("{} {}", pieces, tr("objetos. Puede tardar, dar lag o cerrar el juego. Guarda tu nivel antes.",
                                        "objects. It may freeze or crash the game. Save your level first.")),
        tr("Cancelar", "Cancel"), tr("Colocar", "Place"),
        [self = Ref(this), frames = m_frames, fps, cell](auto, bool yes) {
            if (yes) self->placeNow(frames, fps, cell);
        });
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
    this->makeLayout(false);
    this->report(aleditor::placeLayout(s_work.layout));
}

void MainMenu::onNewLayout(CCObject*) {
    this->makeLayout(true);
    AL_REFRESH();
}

void MainMenu::onRemoveLayout(CCObject*) {
    this->report(aleditor::removeLayer(aleditor::LAYOUT_LAYER));
}

void MainMenu::onDecorate(CCObject*) {
    al::DecoOptions options;
    options.animation = static_cast<al::Animation>(saved("animation", 0, 6));
    options.density = saved("density", 1, 2) + 1;
    options.maxObjects = 0;   // sin limite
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
