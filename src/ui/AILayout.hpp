#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <string>

#include "../core/EditorInserter.hpp"

// Panel del editor con formato de chat
class AILayout : public geode::Popup {
public:
    static AILayout* create(EditorUI* ui, autolayout::Generated* generated);

protected:
    bool init(EditorUI* ui, autolayout::Generated* generated);

private:
    EditorUI* m_ui = nullptr;
    autolayout::Generated* m_generated = nullptr;
    geode::TextInput* m_input = nullptr;
    cocos2d::CCNode* m_chat = nullptr;
    ButtonSprite* m_modeSprite = nullptr;

    void say(std::string const& text, bool fromUser = false);
    void refreshChat();
    void refreshMode();
    void generate();
    void onSend(cocos2d::CCObject*);
    void onMode(cocos2d::CCObject*);
    void onHelp(cocos2d::CCObject*);
    void onExit(cocos2d::CCObject*);
};
