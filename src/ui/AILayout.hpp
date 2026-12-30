#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include "../core/EditorInserter.hpp"

class AILayout : public geode::Popup {
public:
    static AILayout* create(EditorUI* ui, autolayout::Generated* generated);

protected:
    bool init(EditorUI* ui, autolayout::Generated* generated);

private:
    EditorUI* m_ui = nullptr;
    autolayout::Generated* m_generated = nullptr;
    ButtonSprite* m_difficultySprite = nullptr;
    ButtonSprite* m_durationSprite = nullptr;
    ButtonSprite* m_densitySprite = nullptr;

    void refreshLabels();
    void generate();
    void onDifficulty(cocos2d::CCObject*);
    void onDuration(cocos2d::CCObject*);
    void onDensity(cocos2d::CCObject*);
    void onGenerate(cocos2d::CCObject*);
    void onRegenerate(cocos2d::CCObject*);
    void onDelete(cocos2d::CCObject*);
};
