#include "AILayout.hpp"

#include <algorithm>
#include <random>
#include <string>

using namespace geode::prelude;

namespace {
    bool isEnglish() {
        return Mod::get()->getSettingValue<std::string>("language") == "English";
    }
    char const* tr(char const* es, char const* en) {
        return isEnglish() ? en : es;
    }
    int saved(char const* key, int fallback) {
        return Mod::get()->getSavedValue<int>(key, fallback);
    }
    // Recorre 0..count-1 y lo guarda
    void cycle(char const* key, int fallback, int count) {
        Mod::get()->setSavedValue<int>(key, (saved(key, fallback) + 1) % count);
    }
    constexpr int DURATIONS[4] = {15, 30, 45, 60};
}

AILayout* AILayout::create(EditorUI* ui, autolayout::Generated* generated) {
    auto ret = new AILayout();
    if (ret->init(ui, generated)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool AILayout::init(EditorUI* ui, autolayout::Generated* generated) {
    if (!Popup::init(380.f, 260.f)) return false;

    m_ui = ui;
    m_generated = generated;
    this->setTitle(tr("Generador de cube", "Cube generator"));

    auto menu = CCMenu::create();
    menu->setContentSize({380.f, 260.f});
    menu->ignoreAnchorPointForPosition(false);
    menu->setAnchorPoint({.5f, .5f});
    menu->setPosition({190.f, 130.f});
    m_mainLayer->addChild(menu, 5);

    auto add = [&](ButtonSprite* sprite, CCPoint position, SEL_MenuHandler callback) {
        auto button = CCMenuItemSpriteExtra::create(sprite, this, callback);
        button->setPosition(position);
        menu->addChild(button);
    };
    auto make = [](char const* text, int width, char const* texture) {
        return ButtonSprite::create(text, width, true, "bigFont.fnt", texture, 30.f, .55f);
    };

    m_difficultySprite = make("-", 230, "GJ_button_04.png");
    m_durationSprite = make("-", 230, "GJ_button_04.png");
    m_densitySprite = make("-", 230, "GJ_button_04.png");
    add(m_difficultySprite, {190.f, 195.f}, menu_selector(AILayout::onDifficulty));
    add(m_durationSprite, {190.f, 158.f}, menu_selector(AILayout::onDuration));
    add(m_densitySprite, {190.f, 121.f}, menu_selector(AILayout::onDensity));

    add(make(tr("Generar", "Generate"), 100, "GJ_button_01.png"),
        {70.f, 70.f}, menu_selector(AILayout::onGenerate));
    add(make(tr("Regenerar", "Regenerate"), 100, "GJ_button_02.png"),
        {190.f, 70.f}, menu_selector(AILayout::onRegenerate));
    add(make(tr("Borrar", "Delete"), 100, "GJ_button_06.png"),
        {310.f, 70.f}, menu_selector(AILayout::onDelete));

    auto note = CCLabelBMFont::create(
        tr("Toca una opción para cambiarla. Usa velocidad 1x.",
           "Tap an option to change it. Use 1x speed."),
        "chatFont.fnt"
    );
    note->setScale(.6f);
    note->setPosition({190.f, 30.f});
    m_mainLayer->addChild(note, 5);

    this->refreshLabels();
    return true;
}

void AILayout::refreshLabels() {
    char const* levels[3] = {
        tr("Fácil", "Easy"), "Normal", tr("Difícil", "Hard")
    };
    char const* amounts[3] = {
        tr("Pocos", "Few"), "Normal", tr("Muchos", "Many")
    };
    int difficulty = std::clamp(saved("difficulty", 1), 0, 2);
    int duration = std::clamp(saved("duration", 1), 0, 3);
    int density = std::clamp(saved("density", 1), 0, 2);

    m_difficultySprite->setString(
        (std::string(tr("Dificultad: ", "Difficulty: ")) + levels[difficulty]).c_str()
    );
    m_durationSprite->setString(
        (std::string(tr("Duración: ", "Length: ")) + std::to_string(DURATIONS[duration]) + " s").c_str()
    );
    m_densitySprite->setString(
        (std::string(tr("Obstáculos: ", "Obstacles: ")) + amounts[density]).c_str()
    );
}

void AILayout::generate() {
    autolayout::Options options;
    options.difficulty = saved("difficulty", 1);
    options.density = saved("density", 1);
    options.seconds = DURATIONS[std::clamp(saved("duration", 1), 0, 3)];
    options.maxObjects = static_cast<int>(Mod::get()->getSettingValue<int64_t>("max-objects"));
    options.seed = std::random_device{}();

    auto layout = autolayout::generateCube(options);
    size_t before = m_generated->size();
    autolayout::insertLayout(m_ui, layout, *m_generated);
    size_t count = m_generated->size() - before;

    std::string message = std::to_string(count) +
        tr(" objetos insertados", " objects inserted");
    if (layout.truncated) message += tr(" (límite alcanzado)", " (limit reached)");
    Notification::create(message, NotificationIcon::Success)->show();
}

void AILayout::onDifficulty(CCObject*) {
    cycle("difficulty", 1, 3);
    this->refreshLabels();
}

void AILayout::onDuration(CCObject*) {
    cycle("duration", 1, 4);
    this->refreshLabels();
}

void AILayout::onDensity(CCObject*) {
    cycle("density", 1, 3);
    this->refreshLabels();
}

void AILayout::onGenerate(CCObject*) {
    this->generate();
}

void AILayout::onRegenerate(CCObject*) {
    autolayout::removeGenerated(m_ui, *m_generated);
    this->generate();
}

void AILayout::onDelete(CCObject*) {
    int removed = autolayout::removeGenerated(m_ui, *m_generated);
    Notification::create(
        std::to_string(removed) + tr(" objetos borrados", " objects removed"),
        NotificationIcon::Info
    )->show();
}
