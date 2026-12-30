#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

#include "ui/AILayout.hpp"

using namespace geode::prelude;

class $modify(AutoLayoutEditorUI, EditorUI) {
    struct Fields {
        autolayout::Generated generated;
    };

    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto menu = this->getChildByID("undo-menu");
        if (!menu) {
            log::warn("No se encontró undo-menu; no se agregó el botón GEN");
            return true;
        }

        auto sprite = ButtonSprite::create(
            "GEN", 40, true, "bigFont.fnt", "GJ_button_01.png", 30.f, .6f
        );
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(AutoLayoutEditorUI::onGenerator)
        );
        button->setID("generator-button"_spr);
        menu->addChild(button);
        menu->updateLayout();

        return true;
    }

    void onGenerator(CCObject*) {
        if (auto popup = AILayout::create(this, &m_fields->generated)) popup->show();
    }
};
