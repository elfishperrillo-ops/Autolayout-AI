#pragma once
#include <Geode/Geode.hpp>

// Boton arrastrable que vive sobre todas las escenas. Un toque abre el menu.
class FloatingButton : public cocos2d::CCLayer {
public:
    static void ensure();
    static void reset();

    bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent*) override;
    void ccTouchMoved(cocos2d::CCTouch* touch, cocos2d::CCEvent*) override;
    void ccTouchEnded(cocos2d::CCTouch* touch, cocos2d::CCEvent*) override;
    void ccTouchCancelled(cocos2d::CCTouch* touch, cocos2d::CCEvent*) override;
    void registerWithTouchDispatcher() override;

private:
    bool init() override;
    void refresh(float);
    void place(cocos2d::CCPoint position);

    cocos2d::CCNode* m_icon = nullptr;
    cocos2d::CCPoint m_start;
    bool m_dragged = false;
};
