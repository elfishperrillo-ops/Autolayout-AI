#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>

#include "ui/MainMenu.hpp"

using namespace geode::prelude;

class $modify(AutoLayoutMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto menu = this->getChildByID("bottom-menu");
        if (!menu) {
            log::warn("No se encontró bottom-menu; no se agregó el botón");
            return true;
        }

        auto label = CCLabelBMFont::create("AI", "bigFont.fnt");
        auto sprite = CircleButtonSprite::create(
            label, CircleBaseColor::Cyan, CircleBaseSize::MediumAlt
        );
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(AutoLayoutMenuLayer::onAutoLayout)
        );
        button->setID("autolayout-button"_spr);

        if (auto settings = menu->getChildByID("settings-button")) {
            menu->insertAfter(button, settings);
        } else {
            menu->addChild(button);
        }
        menu->updateLayout();

        return true;
    }

    void onAutoLayout(CCObject*) {
        if (auto popup = MainMenu::create()) popup->show();
    }
};
