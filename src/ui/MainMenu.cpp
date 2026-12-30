#include "MainMenu.hpp"
#include "Draw.hpp"
#include "../EditorActions.hpp"
#include "../StyleStore.hpp"
#include "FloatingButton.hpp"

#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/general.hpp>
#include <algorithm>
#include <ctime>

using namespace geode::prelude;

namespace {
    constexpr float W = 470.f;
    constexpr float H = 290.f;
    constexpr float CX = 288.f;  // centro del area de contenido
    MainMenu* s_open = nullptr;

    char const* tr(char const* es, char const* en) {
        return Mod::get()->getSettingValue<std::string>("language") == "English" ? en : es;
    }

    int saved(char const* key, int fallback, int max) {
        return std::clamp(static_cast<int>(Mod::get()->getSavedValue<int64_t>(key, fallback)), 0, max);
    }

    void saveValue(char const* key, int value) {
        Mod::get()->setSavedValue<int64_t>(key, value);
    }

    // Color de acento segun el estilo activo: el menu cambia con tu decoracion
    ccColor3B s_accent = {150, 90, 255};   // se actualiza al redibujar

    ccColor3B accent() {
        return s_accent;
    }

    unsigned newSeed() {
        static unsigned n = 0;
        return static_cast<unsigned>(std::time(nullptr)) + ++n * 7919u;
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

    // fondo persistente con particulas flotando
    auto back = ui::canvas();
    ui::rounded(back, -3.f, -3.f, W + 6.f, H + 6.f, 17.f, ui::color({150, 90, 255}, .35f));
    ui::rounded(back, 0.f, 0.f, W, H, 14.f, ui::color({20, 12, 44}, .97f), 1.f, ui::color({170, 130, 255}, .9f));
    m_mainLayer->addChild(back, 0);

    for (int i = 0; i < 16; ++i) {
        float const radius = 1.5f + (i * 7 % 11) * .7f;
        auto orb = ui::canvas();
        orb->drawDot({0, 0}, radius * 2.2f, ui::color(i % 2 ? ccc3(120, 90, 255) : ccc3(0, 200, 255), .08f));
        orb->drawDot({0, 0}, radius, ui::color(i % 2 ? ccc3(190, 150, 255) : ccc3(110, 230, 255), .35f));
        orb->setPosition({20.f + (i * 97) % 430, 20.f + (i * 53) % 215});
        float const time = 2.f + (i % 5) * .6f;
        auto up = CCEaseSineInOut::create(CCMoveBy::create(time, {(i % 3 - 1) * 14.f, 30.f}));
        auto down = CCEaseSineInOut::create(CCMoveBy::create(time, {(1 - i % 3) * 14.f, -30.f}));
        orb->runAction(CCRepeatForever::create(CCSequence::create(up, down, nullptr)));
        m_mainLayer->addChild(orb, 1);
    }

    m_tab = m_lastTab = saved("tab", Layout, TabCount - 1);
    this->rebuild(true);
    return true;
}

// ---------- piezas visuales ----------

void MainMenu::add(CCNode* node, CCPoint position, int z) {
    node->setPosition(position);
    m_mainLayer->addChild(node, z);
    m_content.push_back(node);
}

void MainMenu::card(CCPoint center, CCSize size, float radius) {
    this->add(ui::box(size, radius, ui::color({255, 255, 255}, .055f), .6f, ui::color({200, 180, 255}, .28f)),
              center, 2);
}

void MainMenu::text(char const* value, CCPoint pos, float scale, ccColor3B color, float maxWidth, char const* font) {
    auto label = CCLabelBMFont::create(value, font);
    label->limitLabelWidth(maxWidth, scale, .1f);
    label->setColor(color);
    this->add(label, pos, 6);
}

CCMenuItemSpriteExtra* MainMenu::press(CCNode* face, CCPoint center, SEL_MenuHandler callback, int tag) {
    auto button = CCMenuItemSpriteExtra::create(face, this, callback);
    button->setTag(tag);
    button->setPosition(center);
    m_buttonMenu->addChild(button);
    m_content.push_back(button);
    return button;
}

void MainMenu::chip(char const* label, CCPoint center, CCSize size, bool selected, SEL_MenuHandler callback, int tag) {
    auto face = ui::box(size, 7.f,
        selected ? ui::color(accent(), .55f) : ui::color({255, 255, 255}, .09f),
        selected ? 1.f : .5f,
        selected ? ui::color({255, 255, 255}, .95f) : ui::color({200, 180, 255}, .25f));
    auto name = CCLabelBMFont::create(label, "bigFont.fnt");
    name->limitLabelWidth(size.width - 9.f, .4f, .1f);
    name->setPosition({size.width / 2.f, size.height / 2.f});
    face->addChild(name, 1);
    this->press(face, center, callback, tag);
}

// Boton principal con halo que late
void MainMenu::primary(char const* label, CCPoint center, CCSize size, SEL_MenuHandler callback) {
    auto halo = ui::box({size.width + 8.f, size.height + 8.f}, 14.f, ui::color(accent(), .35f));
    halo->runAction(CCRepeatForever::create(CCSequence::create(
        CCEaseSineInOut::create(CCScaleTo::create(.7f, 1.05f)),
        CCEaseSineInOut::create(CCScaleTo::create(.7f, .97f)), nullptr)));
    this->add(halo, center, 3);

    auto face = ui::box(size, 11.f, ui::color(accent(), .92f), 1.2f, ui::color({255, 255, 255}));
    auto shine = ui::canvas();
    ui::rounded(shine, 5.f, size.height * .52f, size.width - 10.f, size.height * .36f, 6.f,
                ui::color({255, 255, 255}, .18f));
    face->addChild(shine);
    auto name = CCLabelBMFont::create(label, "goldFont.fnt");
    name->limitLabelWidth(size.width - 14.f, .7f, .1f);
    name->setPosition({size.width / 2.f, size.height / 2.f + 1.f});
    face->addChild(name, 1);
    this->press(face, center, callback, 0);
}

// Fila con interruptor
void MainMenu::toggle(char const* label, CCPoint center, float width, bool on, SEL_MenuHandler callback) {
    auto face = ui::box({width, 26.f}, 8.f, ui::color({255, 255, 255}, .07f), .5f, ui::color({200, 180, 255}, .22f));
    auto d = ui::canvas();
    float const x = width - 40.f;
    ui::rounded(d, x, 5.f, 32.f, 16.f, 8.f, on ? ui::color(accent(), .95f) : ui::color({70, 65, 100}));
    d->drawDot({on ? x + 24.f : x + 8.f, 13.f}, 6.f, ui::color({255, 255, 255}));
    face->addChild(d);
    auto name = CCLabelBMFont::create(label, "bigFont.fnt");
    name->limitLabelWidth(width - 52.f, .38f, .1f);
    name->setAnchorPoint({0.f, .5f});
    name->setPosition({9.f, 13.f});
    face->addChild(name, 1);
    this->press(face, center, callback, 0);
}

// Barra de niveles: se toca el segmento que quieras
void MainMenu::bar(char const* title, std::vector<char const*> const& names, int value, float y, SEL_MenuHandler callback) {
    constexpr float total = 326.f;
    this->text(title, {CX, y + 19.f}, .34f, accent());
    this->add(ui::box({total + 4.f, 25.f}, 10.f, ui::color({0, 0, 0}, .4f)), {CX, y}, 3);
    float const width = total / names.size();
    for (size_t i = 0; i < names.size(); ++i) {
        float const x = CX - total / 2.f + width * (i + .5f);
        this->chip(names[i], {x, y}, {width - 2.f, 21.f}, static_cast<int>(i) == value, callback, static_cast<int>(i));
    }
}

// Vista previa animada con los colores del estilo
void MainMenu::preview(al::Style const& s, CCPoint center, CCSize size) {
    auto rgb = [](al::Rgb c) { return ccc3(c.r, c.g, c.b); };
    float const w = size.width, h = size.height;
    auto node = ui::box(size, 9.f, ui::color(rgb(s.bg)), 1.f, ui::color(accent(), .8f));
    auto d = ui::canvas();

    for (int i = 0; i < 6; ++i) {                     // pilares inclinados al fondo
        float const x = 12.f + i * w / 6.f;
        ui::polygon(d, {{x, 4.f}, {x + 20.f, 4.f}, {x + 36.f, h - 8.f}, {x + 18.f, h - 8.f}},
                    ui::color(rgb(s.channels[al::MID]), .85f));
    }
    for (float x = 4.f; x < w - 16.f; x += 14.f) {    // dientes arriba y abajo
        float const tall = 8.f + (static_cast<int>(x) % 3) * 4.f;
        ui::polygon(d, {{x, h - 2.f}, {x + 14.f, h - 2.f}, {x + 7.f, h - 2.f - tall}},
                    ui::color(rgb(s.channels[al::DARK])));
        ui::polygon(d, {{x, 2.f}, {x + 14.f, 2.f}, {x + 7.f, 2.f + tall * .7f}},
                    ui::color(rgb(s.channels[al::ACCENT]), .8f));
    }
    for (int i = 0; i < 4; ++i) {                     // bloques con borde de neon
        float const x = w * .12f + i * 18.f, y = 12.f;
        ui::rounded(d, x - 2.f, y - 2.f, 21.f, 21.f, 3.f, ui::color(rgb(s.channels[al::GLOW]), .35f));
        ui::rounded(d, x, y, 17.f, 17.f, 1.f, ui::color(rgb(s.channels[al::DARK])), .9f, ui::color(rgb(s.line)));
    }
    node->addChild(d);

    auto saw = ui::canvas();                          // sierra girando
    std::vector<CCPoint> teeth;
    for (int i = 0; i < 24; ++i) {
        float const a = i * 3.14159265f / 12.f, r = i % 2 ? 15.f : 22.f;
        teeth.push_back({std::cos(a) * r, std::sin(a) * r});
    }
    saw->drawDot({0, 0}, 28.f, ui::color(rgb(s.channels[al::GLOW]), .25f));
    for (int i = 0; i < 24; ++i)
        ui::polygon(saw, {{0, 0}, teeth[i], teeth[(i + 1) % 24]}, ui::color(rgb(s.channels[al::DARK])));
    saw->drawDot({0, 0}, 6.f, ui::color(rgb(s.channels[al::GLOW])));
    saw->setPosition({w * .76f, h * .5f});
    saw->runAction(CCRepeatForever::create(CCRotateBy::create(3.f, 360.f)));
    node->addChild(saw);

    auto name = CCLabelBMFont::create(s.name.c_str(), "bigFont.fnt");
    name->limitLabelWidth(w * .6f, .42f, .1f);
    name->setPosition({w * .36f, h - 24.f});
    node->addChild(name, 2);
    this->add(node, center, 4);
}

void MainMenu::buildChrome(bool animate) {
    char const* names[] = {
        "Layout", tr("Decorar", "Decorate"), tr("Biblioteca", "Library"),
        tr("Mezclar", "Mixer"), tr("Imagen", "Image"), tr("Ajustes", "Settings")
    };

    // encabezado
    this->card({W / 2.f, H - 25.f}, {444.f, 32.f}, 11.f);
    if (auto gear = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png")) {
        gear->setScale(.3f);
        gear->runAction(CCRepeatForever::create(CCRotateBy::create(6.f, 360.f)));
        this->add(gear, {42.f, H - 25.f}, 6);
    }
    this->text("AutoLayout AI", {128.f, H - 25.f}, .62f, {255, 255, 255}, 140.f, "goldFont.fnt");
    bool const inEditor = LevelEditorLayer::get() != nullptr;
    auto const dot = inEditor ? ccc3(70, 255, 130) : ccc3(255, 180, 60);
    this->add(ui::box({118.f, 19.f}, 9.f, ui::color(dot, .2f), .7f, ui::color(dot, .8f)), {W - 82.f, H - 25.f}, 3);
    this->text(inEditor ? tr("Editor listo", "Editor ready") : tr("Abre el editor", "Open the editor"),
               {W - 82.f, H - 25.f}, .3f, dot, 108.f);

    // barra lateral con indicador que se desliza
    this->card({62.f, 128.f}, {100.f, 236.f}, 12.f);
    auto tabY = [](int i) { return 222.f - i * 37.6f; };
    auto pill = ui::box({92.f, 33.f}, 10.f, ui::color(accent(), .5f), 1.f, ui::color({255, 255, 255}, .9f));
    this->add(pill, {62.f, tabY(animate ? m_lastTab : m_tab)}, 3);
    if (animate) pill->runAction(CCEaseExponentialOut::create(CCMoveTo::create(.4f, {62.f, tabY(m_tab)})));
    for (int i = 0; i < TabCount; ++i) {
        auto face = CCNode::create();
        face->setContentSize({92.f, 33.f});
        auto name = CCLabelBMFont::create(names[i], "bigFont.fnt");
        name->limitLabelWidth(78.f, .42f, .1f);
        name->setColor(i == m_tab ? ccc3(255, 255, 255) : ccc3(185, 175, 225));
        name->setPosition({46.f, 16.5f});
        face->addChild(name);
        this->press(face, {62.f, tabY(i)}, menu_selector(MainMenu::onTab), i);
    }

    this->card({CX, 128.f}, {344.f, 236.f}, 12.f);
}

void MainMenu::rebuild(bool animate) {
    for (auto node : m_content) node->removeFromParent();
    m_content.clear();
    if (Mod::get()->getSavedValue<bool>("no-menu-anim", false)) animate = false;

    auto glow = alstore::active().channels[al::GLOW];
    s_accent = ccc3(glow.r, glow.g, glow.b);
    this->buildChrome(animate);
    m_lastTab = m_tab;

    size_t const before = m_content.size();
    switch (m_tab) {
        case Layout: this->buildLayout(); break;
        case Deco: this->buildDeco(); break;
        case Library: this->buildLibrary(); break;
        case Mixer: this->buildMixer(); break;
        case Image: this->buildImage(); break;
        default: this->buildSettings(); break;
    }

    if (!animate) return;
    // cada elemento entra con un pequeno rebote, uno detras de otro
    for (size_t i = before; i < m_content.size(); ++i) {
        auto node = m_content[i];
        float const target = node->getScale();
        // los halos ya tienen su propia animacion de escala
        if (node->numberOfRunningActions() > 0) continue;
        node->setScale(target * .4f);
        node->runAction(CCSequence::create(
            CCDelayTime::create((i - before) * .012f),
            CCEaseBackOut::create(CCScaleTo::create(.28f, target)), nullptr));
    }
}

// ---------- pestanas ----------

void MainMenu::buildLayout() {
    this->bar(tr("Dificultad", "Difficulty"),
              {"Easy", "Normal", "Hard", "Harder", "Insane", "Demon"},
              saved("difficulty", 1, 5), 208.f, menu_selector(MainMenu::onDifficulty));
    this->bar(tr("Largo", "Length"), {"XS", "S", "M", "L", "XL"},
              saved("length", 2, 4), 167.f, menu_selector(MainMenu::onLength));
    this->bar(tr("Animacion de tu nivel", "Level animation"),
              {tr("Nada", "None"), "Fade", tr("Sube", "Up"), tr("Baja", "Down"), tr("Crece", "Grow"),
               tr("Pulso", "Pulse"), tr("Flota", "Float")},
              saved("animation", 0, 6), 126.f, menu_selector(MainMenu::onAnimation));
    this->toggle(tr("Nave", "Ship"), {CX - 84.f, 89.f}, 158.f, !saved("no-ship", 0, 1),
                 menu_selector(MainMenu::onShip));
    this->toggle(tr("Ovni", "UFO"), {CX + 84.f, 89.f}, 158.f, !saved("no-ufo", 0, 1),
                 menu_selector(MainMenu::onUfo));
    this->primary(tr("GENERAR", "GENERATE"), {CX - 55.f, 42.f}, {210.f, 36.f}, menu_selector(MainMenu::onGenerate));
    this->chip(tr("Borrar", "Clear"), {CX + 113.f, 42.f}, {96.f, 34.f}, false,
               menu_selector(MainMenu::onRemoveLayout), 0);
}

void MainMenu::buildDeco() {
    this->preview(alstore::active(), {CX, 184.f}, {326.f, 104.f});
    this->bar(tr("Densidad del fondo", "Background density"), {tr("Ligera", "Light"), "Normal", tr("Brutal", "Max")},
              saved("density", 1, 2), 98.f, menu_selector(MainMenu::onDensity));
    this->primary(tr("DECORAR", "DECORATE"), {CX - 55.f, 42.f}, {210.f, 36.f}, menu_selector(MainMenu::onDecorate));
    this->chip(tr("Quitar", "Remove"), {CX + 113.f, 42.f}, {96.f, 34.f}, false,
               menu_selector(MainMenu::onRemoveDeco), 0);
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
        auto const& s = list[index];
        bool const on = s.name == activeName;
        auto face = ui::box({326.f, 27.f}, 8.f,
            on ? ui::color(accent(), .4f) : ui::color({255, 255, 255}, .07f),
            on ? 1.f : .5f, ui::color({255, 255, 255}, on ? .9f : .2f));
        auto dots = ui::canvas();
        al::Rgb const colors[] = {s.bg, s.channels[al::ACCENT], s.channels[al::GLOW], s.line};
        for (int c = 0; c < 4; ++c)
            dots->drawDot({250.f + c * 19.f, 13.5f}, 7.5f, ui::color(ccc3(colors[c].r, colors[c].g, colors[c].b)));
        face->addChild(dots);
        auto name = CCLabelBMFont::create(s.name.c_str(), "bigFont.fnt");
        name->limitLabelWidth(220.f, .42f, .1f);
        name->setAnchorPoint({0.f, .5f});
        name->setPosition({11.f, 13.5f});
        face->addChild(name, 1);
        this->press(face, {CX, 224.f - i * 30.f}, menu_selector(MainMenu::onStyle), index);
    }
    if (pages > 1) {
        this->chip("<", {CX - 40.f, 138.f}, {30.f, 17.f}, false, menu_selector(MainMenu::onPage), -1);
        this->text(fmt::format("{}/{}", m_page + 1, pages).c_str(), {CX, 138.f}, .3f);
        this->chip(">", {CX + 40.f, 138.f}, {30.f, 17.f}, false, menu_selector(MainMenu::onPage), 1);
    }
    this->text(tr("Sube tu decoracion", "Upload your decoration"), {CX, 118.f}, .34f, accent());
    this->chip(tr("Archivo .json", ".json file"), {CX - 83.f, 95.f}, {160.f, 25.f}, false,
               menu_selector(MainMenu::onImportFile), 0);
    this->chip(tr("Pegar", "Paste"), {CX + 83.f, 95.f}, {160.f, 25.f}, false,
               menu_selector(MainMenu::onImportClipboard), 0);
    this->chip(tr("Guardar seleccion del editor", "Save editor selection"), {CX, 66.f}, {326.f, 25.f}, false,
               menu_selector(MainMenu::onCapture), 0);
    this->chip(tr("Copiar para compartir", "Copy to share"), {CX - 55.f, 34.f}, {214.f, 28.f}, true,
               menu_selector(MainMenu::onExport), 0);
    if (!alstore::isBuiltin(activeName))
        this->chip(tr("Borrar", "Delete"), {CX + 113.f, 34.f}, {100.f, 28.f}, false,
                   menu_selector(MainMenu::onDelete), 0);
}

void MainMenu::buildMixer() {
    auto list = alstore::all();
    int const count = static_cast<int>(list.size());
    m_mixColors = (m_mixColors % count + count) % count;
    m_mixPieces = (m_mixPieces % count + count) % count;

    auto row = [&](char const* title, int index, float y, int which) {
        this->text(title, {CX, y + 19.f}, .34f, accent());
        this->chip("<", {CX - 145.f, y}, {34.f, 25.f}, false, menu_selector(MainMenu::onMixStep), which * 2);
        this->text(list[index].name.c_str(), {CX, y}, .44f, {255, 255, 255}, 230.f);
        this->chip(">", {CX + 145.f, y}, {34.f, 25.f}, false, menu_selector(MainMenu::onMixStep), which * 2 + 1);
    };
    row(tr("Colores de", "Colors from"), m_mixColors, 209.f, 0);
    row(tr("Formas de", "Shapes from"), m_mixPieces, 163.f, 1);
    this->preview(al::mixStyles(list[m_mixColors], list[m_mixPieces]), {CX, 108.f}, {326.f, 70.f});
    this->primary(tr("CREAR MEZCLA", "CREATE MIX"), {CX, 42.f}, {240.f, 36.f}, menu_selector(MainMenu::onMixSave));
}

void MainMenu::buildImage() {
    this->text(tr("Convierte una foto en pixel art", "Turn a picture into pixel art"), {CX, 218.f}, .42f);
    this->text("PNG / JPG", {CX, 196.f}, .35f, {185, 175, 225});
    this->bar(tr("Detalle (pixeles de ancho)", "Detail (pixels wide)"), {"24", "48", "72", "96"},
              saved("image-width", 1, 3), 140.f, menu_selector(MainMenu::onImageWidth));
    this->text(tr("Mas detalle = mas objetos", "More detail = more objects"), {CX, 108.f}, .28f, {185, 175, 225});
    this->primary(tr("ELEGIR IMAGEN", "PICK IMAGE"), {CX, 56.f}, {240.f, 38.f}, menu_selector(MainMenu::onPickImage));
}

void MainMenu::buildSettings() {
    this->bar(tr("Limite de objetos al decorar", "Decoration object limit"),
              {tr("Sin limite", "No limit"), "2000", "5000", "10000"},
              saved("limit", 0, 3), 207.f, menu_selector(MainMenu::onLimit));
    this->toggle(tr("Brillos (glow)", "Glow"), {CX, 169.f}, 326.f, !saved("no-glow", 0, 1),
                 menu_selector(MainMenu::onGlow));
    this->toggle(tr("Animaciones del menu", "Menu animations"), {CX, 138.f}, 326.f,
                 !Mod::get()->getSavedValue<bool>("no-menu-anim", false), menu_selector(MainMenu::onMenuAnim));
    this->chip(tr("Recolocar boton AL", "Reset AL button"), {CX, 105.f}, {326.f, 26.f}, false,
               menu_selector(MainMenu::onResetButton), 0);
    this->chip(tr("Idioma", "Language"), {CX - 83.f, 73.f}, {160.f, 27.f}, false,
               menu_selector(MainMenu::onGeodeSettings), 0);
    this->chip(tr("Informacion", "About"), {CX + 83.f, 73.f}, {160.f, 27.f}, false,
               menu_selector(MainMenu::onInfo), 0);
    this->text(tr("Administrador de versiones: pendiente", "Version manager: not done yet"),
               {CX, 32.f}, .28f, {185, 175, 225});
}

// ---------- acciones ----------

void MainMenu::report(Result<std::string> const& result) {
    if (result) notify(result.unwrap(), true);
    else notify(result.unwrapErr(), false);
}

void MainMenu::onTab(CCObject* sender) {
    m_tab = sender->getTag();
    saveValue("tab", m_tab);
    // diferido: no borrar el boton mientras procesa su propio toque
    Loader::get()->queueInMainThread([self = Ref(this)] { self->rebuild(true); });
}

#define AL_REFRESH() Loader::get()->queueInMainThread([self = Ref(this)] { self->rebuild(false); })
#define AL_BAR(name, key) \
    void MainMenu::name(CCObject* sender) { saveValue(key, sender->getTag()); AL_REFRESH(); }

AL_BAR(onDifficulty, "difficulty")
AL_BAR(onLength, "length")
AL_BAR(onAnimation, "animation")
AL_BAR(onDensity, "density")
AL_BAR(onImageWidth, "image-width")
AL_BAR(onLimit, "limit")

#define AL_FLIP(name, key) \
    void MainMenu::name(CCObject*) { saveValue(key, saved(key, 0, 1) ? 0 : 1); AL_REFRESH(); }

AL_FLIP(onShip, "no-ship")
AL_FLIP(onUfo, "no-ufo")
AL_FLIP(onGlow, "no-glow")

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

void MainMenu::onPickImage(CCObject*) {
    if (!LevelEditorLayer::get()) return notify("Abre un nivel en el editor primero", false);
    int const widths[] = {24, 48, 72, 96};
    int const width = widths[saved("image-width", 1, 3)];
    pickFile("Imagen", {"*.png", "*.jpg", "*.jpeg"}, [width](std::filesystem::path path) {
        auto result = aleditor::imageToArt(path, width);
        if (result) notify(result.unwrap(), true);
        else notify(result.unwrapErr(), false);
    });
}

void MainMenu::onGeodeSettings(CCObject*) {
    openSettingsPopup(Mod::get());
}

void MainMenu::onInfo(CCObject*) {
    openInfoPopup(Mod::get());
}
