#pragma once

#include <Geode/Geode.hpp>
#include <cstdlib>

// Animaciones ligeras compartidas por los paneles
namespace effects {
    inline void popIn(cocos2d::CCNode* node, float delay) {
        float target = node->getScale();
        node->setScale(0.f);
        node->runAction(cocos2d::CCSequence::create(
            cocos2d::CCDelayTime::create(delay),
            cocos2d::CCEaseBackOut::create(cocos2d::CCScaleTo::create(.3f, target)),
            nullptr
        ));
    }

    inline void pulse(cocos2d::CCNode* node) {
        float base = node->getScale();
        node->runAction(cocos2d::CCRepeatForever::create(cocos2d::CCSequence::create(
            cocos2d::CCScaleTo::create(.8f, base * 1.1f),
            cocos2d::CCScaleTo::create(.8f, base),
            nullptr
        )));
    }

    // Cuadritos que suben y bajan detrás del contenido
    inline void particles(cocos2d::CCNode* parent, float width, float height, int z) {
        for (int i = 0; i < 18; ++i) {
            float size = 3.f + std::rand() % 6;
            auto square = cocos2d::CCLayerColor::create(
                i % 2 ? cocos2d::ccc4(60, 200, 255, 60) : cocos2d::ccc4(180, 90, 255, 60),
                size, size
            );
            square->setPosition({
                12.f + std::rand() % static_cast<int>(width - 30.f),
                12.f + std::rand() % static_cast<int>(height - 60.f)
            });
            float time = 1.5f + (std::rand() % 20) / 10.f;
            float rise = 10.f + std::rand() % 25;
            square->runAction(cocos2d::CCRepeatForever::create(cocos2d::CCSequence::create(
                cocos2d::CCMoveBy::create(time, {0.f, rise}),
                cocos2d::CCMoveBy::create(time, {0.f, -rise}),
                nullptr
            )));
            parent->addChild(square, z);
        }
    }
}
