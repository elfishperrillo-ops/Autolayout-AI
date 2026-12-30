#pragma once
#include <Geode/Geode.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

// Formas dibujadas por codigo (no dependen de texturas del juego)
namespace ui {
    inline cocos2d::ccColor4F color(cocos2d::ccColor3B c, float alpha = 1.f) {
        return {c.r / 255.f, c.g / 255.f, c.b / 255.f, alpha};
    }

    inline cocos2d::CCDrawNode* canvas() {
        auto node = cocos2d::CCDrawNode::create();
        node->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
        return node;
    }

    inline void polygon(cocos2d::CCDrawNode* d, std::vector<cocos2d::CCPoint> points,
                        cocos2d::ccColor4F fill, float border = 0.f, cocos2d::ccColor4F line = {0, 0, 0, 0}) {
        d->drawPolygon(points.data(), static_cast<unsigned int>(points.size()), fill, border, line);
    }

    // Rectangulo con esquinas redondeadas; (x, y) es la esquina inferior izquierda
    inline void rounded(cocos2d::CCDrawNode* d, float x, float y, float w, float h, float r,
                        cocos2d::ccColor4F fill, float border = 0.f, cocos2d::ccColor4F line = {0, 0, 0, 0}) {
        r = std::min({r, w / 2.f, h / 2.f});
        std::vector<cocos2d::CCPoint> points;
        float const cx[] = {x + w - r, x + r, x + r, x + w - r};
        float const cy[] = {y + h - r, y + h - r, y + r, y + r};
        for (int corner = 0; corner < 4; ++corner) {
            for (int i = 0; i <= 5; ++i) {
                float a = (corner + i / 5.f) * 1.5707963f;
                points.push_back({cx[corner] + std::cos(a) * r, cy[corner] + std::sin(a) * r});
            }
        }
        polygon(d, points, fill, border, line);
    }

    // Caja centrada con su propio tamano, para que las animaciones de escala funcionen
    inline cocos2d::CCNode* box(cocos2d::CCSize size, float radius, cocos2d::ccColor4F fill,
                                float border = 0.f, cocos2d::ccColor4F line = {0, 0, 0, 0}) {
        auto node = cocos2d::CCNode::create();
        node->setContentSize(size);
        node->setAnchorPoint({.5f, .5f});
        auto d = canvas();
        rounded(d, 0, 0, size.width, size.height, radius, fill, border, line);
        node->addChild(d);
        return node;
    }
}
