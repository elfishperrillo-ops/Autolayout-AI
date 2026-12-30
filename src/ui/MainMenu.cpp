#include "MainMenu.hpp"
#include "Effects.hpp"

#include <Geode/ui/GeodeUI.hpp>

#include <array>

using namespace geode::prelude;

namespace {
    struct Module {
        char const* es;
        char const* en;
    };

    constexpr std::array<Module, 6> MODULES = {{
        {"Generador de layouts", "Layout generator"},
        {"Decoración", "Decoration"},
        {"Biblioteca de estilos", "Style library"},
        {"Mezclador de estilos", "Style mixer"},
        {"Imagen a arte", "Image to art"},
        {"Versiones", "Versions"},
    }};

    bool isEnglish() {
        return Mod::get()->getSettingValue<std::string>("language") == "English";
    }

    char const* tr(char const* es, char const* en) {
        return isEnglish() ? en : es;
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

bool MainMenu::init() {
    constexpr float width = 420.f;
    constexpr float height = 270.f;

    if (!Popup::init(width, height)) return false;

    this->setTitle("AutoLayout AI");

    // Fondo oscuro con degradado azul -> morado
    auto gradient = CCLayerGradient::create(
        ccc4(8, 16, 48, 255), ccc4(48, 12, 72, 255), ccp(1.f, -1.f)
    );
    gradient->setContentSize({width - 16.f, height - 16.f});
    gradient->setPosition({8.f, 8.f});
    m_mainLayer->addChild(gradient, 0);
    m_title->setZOrder(5);
    effects::particles(m_mainLayer, width, height, 1);
    m_buttonMenu->setZOrder(10);

    auto menu = CCMenu::create();
    menu->setContentSize({width, height});
    menu->ignoreAnchorPointForPosition(false);
    menu->setAnchorPoint({.5f, .5f});
    menu->setPosition({width / 2.f, height / 2.f});
    m_mainLayer->addChild(menu, 5);

    for (int i = 0; i < static_cast<int>(MODULES.size()); ++i) {
        float x = width / 2.f + (i % 2 == 0 ? -100.f : 100.f);
        float y = height - 75.f - static_cast<float>(i / 2) * 42.f;
        this->addButton(
            menu, tr(MODULES[i].es, MODULES[i].en),
            i == 0 ? "GJ_button_01.png" : "GJ_button_04.png",
            {x, y}, i, menu_selector(MainMenu::onPending)
        );
    }

    auto note = CCLabelBMFont::create(
        tr("Los botones grises aún no están implementados",
           "Grey buttons are not implemented yet"),
        "chatFont.fnt"
    );
    note->setScale(.6f);
    note->setPosition({width / 2.f, 75.f});
    m_mainLayer->addChild(note, 5);

    this->addButton(
        menu, tr("Ajustes", "Settings"), "GJ_button_01.png",
        {width / 2.f - 130.f, 38.f}, 0, menu_selector(MainMenu::onSettings)
    );
    this->addButton(
        menu, tr("Información", "About"), "GJ_button_02.png",
        {width / 2.f, 38.f}, 0, menu_selector(MainMenu::onInfo)
    );
    this->addButton(
        menu, tr("Volver", "Back"), "GJ_button_06.png",
        {width / 2.f + 130.f, 38.f}, 0, menu_selector(MainMenu::onBack)
    );

    return true;
}

void MainMenu::addButton(
    CCMenu* menu, char const* text, char const* texture,
    CCPoint position, int tag, SEL_MenuHandler callback
) {
    // Los módulos van en 2 columnas; la fila inferior en 3
    int buttonWidth = position.y < 50.f ? 110 : 180;
    auto sprite = ButtonSprite::create(
        text, buttonWidth, true, "bigFont.fnt", texture, 30.f, .55f
    );
    auto button = CCMenuItemSpriteExtra::create(sprite, this, callback);
    button->setTag(tag);
    button->setPosition(position);
    menu->addChild(button);
    // Cada botón aparece un poco después que el anterior
    effects::popIn(button, .05f * menu->getChildrenCount());
}

void MainMenu::onPending(CCObject* sender) {
    int index = sender->getTag();
    if (index < 0 || index >= static_cast<int>(MODULES.size())) return;

    if (index == 0) {
        FLAlertLayer::create(
            tr(MODULES[0].es, MODULES[0].en),
            tr("Abre un nivel en el editor y toca <cg>GEN</c>. Genera cube y ship.",
               "Open a level in the editor and tap <cg>GEN</c>. Makes cube and ship."),
            "OK"
        )->show();
        return;
    }

    FLAlertLayer::create(
        tr(MODULES[index].es, MODULES[index].en),
        tr("Este módulo todavía <cr>no está implementado</c>.",
           "This module is <cr>not implemented</c> yet."),
        "OK"
    )->show();
}

void MainMenu::onSettings(CCObject*) {
    openSettingsPopup(Mod::get());
}

void MainMenu::onInfo(CCObject*) {
    openInfoPopup(Mod::get());
}

void MainMenu::onBack(CCObject* sender) {
    this->onClose(sender);
}
