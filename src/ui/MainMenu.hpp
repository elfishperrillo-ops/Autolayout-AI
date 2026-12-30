#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

class MainMenu : public geode::Popup {
public:
    static MainMenu* create();

protected:
    bool init();

private:
    void addButton(
        cocos2d::CCMenu* menu, char const* text, char const* texture,
        cocos2d::CCPoint position, int tag, cocos2d::SEL_MenuHandler callback
    );
    void onPending(cocos2d::CCObject* sender);
    void onSettings(cocos2d::CCObject* sender);
    void onInfo(cocos2d::CCObject* sender);
    void onBack(cocos2d::CCObject* sender);
};
