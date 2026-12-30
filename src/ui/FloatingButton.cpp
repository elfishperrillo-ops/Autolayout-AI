#include "FloatingButton.hpp"
#include "MainMenu.hpp"

#include <Geode/binding/PlayLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/ui/OverlayManager.hpp>
#include <algorithm>

using namespace geode::prelude;

void FloatingButton::ensure() {
    auto overlay = OverlayManager::get();
    if (overlay->getChildByID("floating-button"_spr)) return;
    auto button = new FloatingButton();
    if (!button->init()) {
        delete button;
        return;
    }
    button->autorelease();
    button->setID("floating-button"_spr);
    overlay->addChild(button);
}

bool FloatingButton::init() {
    if (!CCLayer::init()) return false;

    auto label = CCLabelBMFont::create("AL", "goldFont.fnt");
    m_icon = CircleButtonSprite::create(label, CircleBaseColor::DarkPurple, CircleBaseSize::Medium);
    m_icon->setScale(.85f);
    this->addChild(m_icon);

    auto size = CCDirector::get()->getWinSize();
    this->place({
        static_cast<float>(Mod::get()->getSavedValue<double>("button-x", 30.0)),
        static_cast<float>(Mod::get()->getSavedValue<double>("button-y", size.height * .6))
    });

    // latido suave para que se vea vivo
    m_icon->runAction(CCRepeatForever::create(CCSequence::create(
        CCEaseSineInOut::create(CCScaleTo::create(.9f, .93f)),
        CCEaseSineInOut::create(CCScaleTo::create(.9f, .85f)),
        nullptr
    )));

    this->setTouchEnabled(true);
    this->schedule(schedule_selector(FloatingButton::refresh), .2f);
    return true;
}

void FloatingButton::registerWithTouchDispatcher() {
    CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, -500, true);
}

void FloatingButton::place(CCPoint p) {
    auto size = CCDirector::get()->getWinSize();
    m_icon->setPosition({
        std::clamp(p.x, 20.f, size.width - 20.f),
        std::clamp(p.y, 20.f, size.height - 20.f)
    });
}

void FloatingButton::refresh(float) {
    // Oculto mientras se juega (no en el editor) y con el menu abierto
    bool playing = PlayLayer::get() != nullptr;
    this->setVisible(!playing && !MainMenu::isOpen());
}

bool FloatingButton::ccTouchBegan(CCTouch* touch, CCEvent*) {
    if (!this->isVisible() || PlayLayer::get() || MainMenu::isOpen()) return false;
    if (ccpDistance(touch->getLocation(), m_icon->getPosition()) > 24.f) return false;
    m_start = touch->getLocation();
    m_dragged = false;
    return true;
}

void FloatingButton::ccTouchMoved(CCTouch* touch, CCEvent*) {
    if (ccpDistance(touch->getLocation(), m_start) > 8.f) m_dragged = true;
    if (m_dragged) this->place(touch->getLocation());
}

void FloatingButton::ccTouchEnded(CCTouch*, CCEvent*) {
    if (m_dragged) {
        Mod::get()->setSavedValue<double>("button-x", m_icon->getPositionX());
        Mod::get()->setSavedValue<double>("button-y", m_icon->getPositionY());
    } else if (auto menu = MainMenu::create()) {
        menu->show();
    }
}

void FloatingButton::ccTouchCancelled(CCTouch*, CCEvent*) {}
