#pragma once
#include <Geode/Geode.hpp>
#include "../core/Core.hpp"

// Dibuja en el menu los mismos objetos que se colocan en el nivel (aproximado)
namespace ui {
    cocos2d::CCDrawNode* scenePreview(al::Style const& style, cocos2d::CCSize size, int density);
}
