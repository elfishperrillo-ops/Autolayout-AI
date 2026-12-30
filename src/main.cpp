#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>

#include "ui/FloatingButton.hpp"

using namespace geode::prelude;

class $modify(AutoLayoutMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        FloatingButton::ensure();
        return true;
    }
};
