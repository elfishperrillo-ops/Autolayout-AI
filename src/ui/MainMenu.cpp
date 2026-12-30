#include "MainMenu.hpp"
#include "../EditorActions.hpp"
#include "../StyleStore.hpp"

#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/general.hpp>
#include <algorithm>
#include <ctime>

using namespace geode::prelude;

namespace {
    constexpr float W = 460.f;
    constexpr float H = 290.f;
    constexpr float CX = 282.f;  // centro del area de contenido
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
    ccColor3B accent() {
        auto c = alstore::active().channels[al::GLOW];
        return ccc3(c.r, c.g, c.b);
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
    if (!Popup::init(W, H, "GJ_square05.png")) return false;
    s_open = this;
    m_buttonMenu->ignoreAnchorPointForPosition(true);
    m_buttonMenu->setPosition({0.f, 0.f});
    m_tab = saved("tab", Layout, TabCount - 1);
    this->rebuild(false);
    return true;
}

// ---------- piezas visuales ----------

CCNode* MainMenu::panel(CCPoint center, CCSize size, ccColor3B color, int opacity) {
    auto box = CCScale9Sprite::create("square02b_001.png", {0, 0, 80, 80});
    box->setContentSize(size * 2.f);
    box->setScale(.5f);
    box->setColor(color);
    box->setOpacity(opacity);
    box->setPosition(center);
    m_mainLayer->addChild(box, 1);
    m_content.push_back(box);
    return box;
}

void MainMenu::text(char const* value, CCPoint pos, float scale, ccColor3B color, float maxWidth, char const* font) {
    auto label = CCLabelBMFont::create(value, font);
    label->limitLabelWidth(maxWidth, scale, .1f);
    label->setColor(color);
    label->setPosition(pos);
    m_mainLayer->addChild(label, 3);
    m_content.push_back(label);
}

void MainMenu::chip(char const* label, CCPoint center, CCSize size, bool selected, SEL_MenuHandler callback, int tag) {
    auto face = CCNode::create();
    face->setContentSize(size);

    auto box = CCScale9Sprite::create("square02b_001.png", {0, 0, 80, 80});
    box->setContentSize(size * 2.f);
    box->setScale(.5f);
    box->setColor(selected ? accent() : ccc3(30, 30, 55));
    box->setOpacity(selected ? 255 : 210);
    box->setPosition({size.width / 2.f, size.height / 2.f});
    face->addChild(box);

    auto name = CCLabelBMFont::create(label, "bigFont.fnt");
    name->limitLabelWidth(size.width - 8.f, .4f, .1f);
    name->setPosition({size.width / 2.f, size.height / 2.f});
    face->addChild(name);

    auto button = CCMenuItemSpriteExtra::create(face, this, callback);
    button->setTag(tag);
    button->setPosition(center);
    m_buttonMenu->addChild(button);
    m_content.push_back(button);
}

// Barra de niveles: se toca el segmento que quieras
void MainMenu::bar(char const* title, std::vector<char const*> const& names, int value, float y, SEL_MenuHandler callback) {
    constexpr float total = 312.f;
    this->text(title, {CX, y + 18.f}, .35f, accent());
    float const width = total / names.size();
    for (size_t i = 0; i < names.size(); ++i) {
        float const x = CX - total / 2.f + width * (i + .5f);
        this->chip(names[i], {x, y}, {width - 3.f, 21.f}, static_cast<int>(i) == value, callback, static_cast<int>(i));
    }
}

void MainMenu::swatches(std::string const& styleName, CCPoint start) {
    for (auto const& s : alstore::all()) {
        if (s.name != styleName) continue;
        al::Rgb const colors[] = {s.bg, s.channels[0], s.channels[1], s.channels[2], s.line};
        for (int i = 0; i < 5; ++i)
            this->panel({start.x + i * 22.f, start.y}, {19.f, 19.f}, ccc3(colors[i].r, colors[i].g, colors[i].b), 255);
        break;
    }
}

void MainMenu::buildSidebar() {
    char const* names[] = {
        "Layout", tr("Decorar", "Decorate"), tr("Biblioteca", "Library"),
        tr("Mezclar", "Mixer"), tr("Imagen", "Image"), tr("Ajustes", "Settings")
    };
    this->panel({62.f, 130.f}, {100.f, 240.f}, ccc3(12, 12, 30), 220);
    for (int i = 0; i < TabCount; ++i)
        this->chip(names[i], {62.f, 228.f - i * 39.f}, {88.f, 32.f}, i == m_tab, menu_selector(MainMenu::onTab), i);
}

void MainMenu::rebuild(bool animate) {
    for (auto node : m_content) node->removeFromParent();
    m_content.clear();

    this->panel({W / 2.f, H - 22.f}, {W - 24.f, 30.f}, ccc3(12, 12, 30), 230);
    this->text("AutoLayout AI", {W / 2.f, H - 22.f}, .6f, {255, 255, 255}, 200.f, "goldFont.fnt");
    this->text(LevelEditorLayer::get() ? "Editor" : tr("Fuera del editor", "Not in editor"),
               {W - 62.f, H - 22.f}, .3f, accent(), 90.f);
    this->buildSidebar();
    this->panel({CX, 130.f}, {330.f, 240.f}, ccc3(12, 12, 30), 160);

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
    // entrada deslizante del contenido
    for (size_t i = before; i < m_content.size(); ++i) {
        auto node = m_content[i];
        auto target = node->getPosition();
        node->setPosition(target + ccp(24.f, 0.f));
        node->runAction(CCEaseExponentialOut::create(CCMoveTo::create(.3f, target)));
    }
}

// ---------- pestanas ----------

void MainMenu::buildLayout() {
    this->bar(tr("Dificultad", "Difficulty"),
              {"Easy", "Normal", "Hard", "Harder", "Insane", "Demon"},
              saved("difficulty", 1, 5), 216.f, menu_selector(MainMenu::onDifficulty));
    this->bar(tr("Largo", "Length"), {"XS", "S", "M", "L", "XL"},
              saved("length", 2, 4), 172.f, menu_selector(MainMenu::onLength));
    this->bar(tr("Animacion", "Animation"),
              {tr("Nada", "None"), "Fade", tr("Sube", "Up"), tr("Baja", "Down"), tr("Crece", "Grow"),
               tr("Pulso", "Pulse"), tr("Flota", "Float")},
              saved("animation", 0, 6), 128.f, menu_selector(MainMenu::onAnimation));
    this->text(tr("La animacion se aplica al decorar", "Animation is applied when decorating"),
               {CX, 108.f}, .28f, {170, 170, 200});

    bool ship = saved("ship", 0, 1);
    this->chip(ship ? tr("Nave: SI", "Ship: ON") : tr("Nave: NO", "Ship: OFF"), {CX, 84.f}, {120.f, 24.f},
               ship, menu_selector(MainMenu::onShip), 0);
    this->chip(tr("GENERAR", "GENERATE"), {CX - 60.f, 46.f}, {180.f, 34.f}, true,
               menu_selector(MainMenu::onGenerate), 0);
    this->chip(tr("Borrar", "Clear"), {CX + 100.f, 46.f}, {100.f, 34.f}, false,
               menu_selector(MainMenu::onRemoveLayout), 0);
}

void MainMenu::buildDeco() {
    auto style = alstore::active();
    this->text(tr("Estilo activo", "Active style"), {CX, 232.f}, .35f, accent());
    this->text(style.name.c_str(), {CX, 212.f}, .55f);
    this->swatches(style.name, {CX - 44.f, 184.f});
    this->bar(tr("Densidad", "Density"), {tr("Ligera", "Light"), "Normal", tr("Brutal", "Max")},
              saved("density", 1, 2), 136.f, menu_selector(MainMenu::onDensity));
    this->text(tr("Cambia de estilo en Biblioteca", "Change style in Library"),
               {CX, 100.f}, .28f, {170, 170, 200});
    this->chip(tr("DECORAR", "DECORATE"), {CX - 60.f, 46.f}, {180.f, 34.f}, true,
               menu_selector(MainMenu::onDecorate), 0);
    this->chip(tr("Quitar", "Remove"), {CX + 100.f, 46.f}, {100.f, 34.f}, false,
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
        this->chip(list[index].name.c_str(), {CX, 232.f - i * 29.f}, {300.f, 25.f},
                   list[index].name == activeName, menu_selector(MainMenu::onStyle), index);
    }
    if (pages > 1) {
        this->chip("<", {CX - 40.f, 145.f}, {30.f, 18.f}, false, menu_selector(MainMenu::onPage), -1);
        this->text(fmt::format("{}/{}", m_page + 1, pages).c_str(), {CX, 145.f}, .3f);
        this->chip(">", {CX + 40.f, 145.f}, {30.f, 18.f}, false, menu_selector(MainMenu::onPage), 1);
    }
    this->text(tr("Sube tu decoracion", "Upload your decoration"), {CX, 123.f}, .35f, accent());
    this->chip(tr("Archivo .json", ".json file"), {CX - 80.f, 98.f}, {150.f, 26.f}, false,
               menu_selector(MainMenu::onImportFile), 0);
    this->chip(tr("Pegar", "Paste"), {CX + 80.f, 98.f}, {150.f, 26.f}, false,
               menu_selector(MainMenu::onImportClipboard), 0);
    this->chip(tr("Guardar seleccion del editor", "Save editor selection"), {CX, 68.f}, {310.f, 26.f}, false,
               menu_selector(MainMenu::onCapture), 0);
    this->chip(tr("Copiar para compartir", "Copy to share"), {CX - 55.f, 38.f}, {200.f, 26.f}, true,
               menu_selector(MainMenu::onExport), 0);
    if (!alstore::isBuiltin(activeName))
        this->chip(tr("Borrar", "Delete"), {CX + 107.f, 38.f}, {96.f, 26.f}, false,
                   menu_selector(MainMenu::onDelete), 0);
}

void MainMenu::buildMixer() {
    auto list = alstore::all();
    int const count = static_cast<int>(list.size());
    m_mixColors = (m_mixColors % count + count) % count;
    m_mixPieces = (m_mixPieces % count + count) % count;

    auto row = [&](char const* title, int index, float y, int which) {
        this->text(title, {CX, y + 20.f}, .35f, accent());
        this->chip("<", {CX - 135.f, y}, {32.f, 26.f}, false, menu_selector(MainMenu::onMixStep), which * 2);
        this->text(list[index].name.c_str(), {CX, y}, .45f, {255, 255, 255}, 220.f);
        this->chip(">", {CX + 135.f, y}, {32.f, 26.f}, false, menu_selector(MainMenu::onMixStep), which * 2 + 1);
    };
    row(tr("Colores de", "Colors from"), m_mixColors, 208.f, 0);
    this->swatches(list[m_mixColors].name, {CX - 44.f, 178.f});
    row(tr("Formas de", "Shapes from"), m_mixPieces, 122.f, 1);
    this->chip(tr("CREAR MEZCLA", "CREATE MIX"), {CX, 52.f}, {220.f, 34.f}, true,
               menu_selector(MainMenu::onMixSave), 0);
}

void MainMenu::buildImage() {
    this->text(tr("Convierte una foto en pixel art", "Turn a picture into pixel art"), {CX, 222.f}, .4f);
    this->text("PNG / JPG", {CX, 200.f}, .35f, {170, 170, 200});
    this->bar(tr("Detalle (pixeles de ancho)", "Detail (pixels wide)"), {"24", "48", "72", "96"},
              saved("image-width", 1, 3), 140.f, menu_selector(MainMenu::onImageWidth));
    this->text(tr("Mas detalle = mas objetos", "More detail = more objects"), {CX, 112.f}, .28f, {170, 170, 200});
    this->chip(tr("ELEGIR IMAGEN", "PICK IMAGE"), {CX, 56.f}, {220.f, 34.f}, true,
               menu_selector(MainMenu::onPickImage), 0);
}

void MainMenu::buildSettings() {
    this->chip(tr("Idioma", "Language"), {CX, 210.f}, {220.f, 32.f}, false,
               menu_selector(MainMenu::onGeodeSettings), 0);
    this->chip(tr("Informacion del mod", "About"), {CX, 170.f}, {220.f, 32.f}, false,
               menu_selector(MainMenu::onInfo), 0);
    this->text(tr("Arrastra el boton AL para moverlo", "Drag the AL button to move it"), {CX, 120.f}, .35f, accent());
    this->text(tr("Administrador de versiones: pendiente", "Version manager: not done yet"),
               {CX, 60.f}, .3f, {170, 170, 200});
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

void MainMenu::onShip(CCObject*) {
    saveValue("ship", saved("ship", 0, 1) ? 0 : 1);
    AL_REFRESH();
}

void MainMenu::onGenerate(CCObject*) {
    al::LayoutOptions options;
    options.difficulty = saved("difficulty", 1, 5);
    options.length = saved("length", 2, 4);
    options.ship = saved("ship", 0, 1);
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
