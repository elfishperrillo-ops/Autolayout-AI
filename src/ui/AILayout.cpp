#include "AILayout.hpp"
#include "../core/CommandParser.hpp"

#include <algorithm>
#include <random>
#include <sstream>
#include <vector>

using namespace geode::prelude;
using cocos2d::extension::CCScale9Sprite;

namespace {
    constexpr float WIDTH = 420.f;
    constexpr float HEIGHT = 280.f;

    struct ChatLine {
        std::string text;
        bool fromUser;
    };
    // Historial de la sesión
    std::vector<ChatLine> s_history;

    bool isEnglish() {
        return Mod::get()->getSettingValue<std::string>("language") == "English";
    }
    // Sin acentos: las fuentes del juego no siempre los muestran
    char const* tr(char const* es, char const* en) {
        return isEnglish() ? en : es;
    }
    int saved(char const* key, int fallback) {
        return Mod::get()->getSavedValue<int>(key, fallback);
    }
    void save(char const* key, int value) {
        Mod::get()->setSavedValue<int>(key, value);
    }
    char const* modeName() {
        switch (std::clamp(saved("mode", 2), 0, 2)) {
            case 0: return "Cube";
            case 1: return "Ship";
            default: return "Cube + Ship";
        }
    }

    std::vector<std::string> wrap(std::string const& text, size_t limit) {
        std::vector<std::string> lines;
        std::istringstream stream(text);
        std::string word, line;
        while (stream >> word) {
            if (!line.empty() && line.size() + word.size() + 1 > limit) {
                lines.push_back(line);
                line.clear();
            }
            line += (line.empty() ? "" : " ") + word;
        }
        if (!line.empty()) lines.push_back(line);
        return lines;
    }

    CCScale9Sprite* panel(float width, float height, ccColor3B color, GLubyte opacity) {
        auto node = CCScale9Sprite::create("square02b_001.png");
        node->setContentSize({width * 2.f, height * 2.f});
        node->setScale(.5f);
        node->setColor(color);
        node->setOpacity(opacity);
        return node;
    }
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
    if (!Popup::init(WIDTH, HEIGHT)) return false;

    m_ui = ui;
    m_generated = generated;
    m_closeBtn->setVisible(false);

    auto background = panel(WIDTH, HEIGHT, {16, 18, 38}, 250);
    background->setPosition({WIDTH / 2.f, HEIGHT / 2.f});
    m_mainLayer->addChild(background, 0);

    auto logo = CCLabelBMFont::create("AL", "bigFont.fnt");
    logo->setColor({60, 220, 255});
    logo->setScale(.6f);
    logo->setPosition({28.f, HEIGHT - 26.f});
    m_mainLayer->addChild(logo, 2);

    auto title = CCLabelBMFont::create("AutoLayout", "bigFont.fnt");
    title->setScale(.6f);
    title->setAnchorPoint({0.f, .5f});
    title->setPosition({48.f, HEIGHT - 26.f});
    m_mainLayer->addChild(title, 2);

    auto line = CCLayerColor::create(ccc4(90, 90, 140, 160), WIDTH - 30.f, 1.f);
    line->setPosition({15.f, HEIGHT - 48.f});
    m_mainLayer->addChild(line, 2);

    m_chat = CCNode::create();
    m_mainLayer->addChild(m_chat, 3);

    auto menu = CCMenu::create();
    menu->setContentSize({WIDTH, HEIGHT});
    menu->ignoreAnchorPointForPosition(false);
    menu->setAnchorPoint({.5f, .5f});
    menu->setPosition({WIDTH / 2.f, HEIGHT / 2.f});
    m_mainLayer->addChild(menu, 5);

    auto add = [&](ButtonSprite* sprite, CCPoint position, SEL_MenuHandler callback) {
        auto button = CCMenuItemSpriteExtra::create(sprite, this, callback);
        button->setPosition(position);
        menu->addChild(button);
    };
    auto make = [](char const* text, int width, char const* texture) {
        return ButtonSprite::create(text, width, true, "bigFont.fnt", texture, 30.f, .6f);
    };

    m_modeSprite = make("-", 110, "GJ_button_05.png");
    add(m_modeSprite, {WIDTH - 110.f, HEIGHT - 26.f}, menu_selector(AILayout::onMode));
    add(make("X", 24, "GJ_button_06.png"), {WIDTH - 28.f, HEIGHT - 26.f}, menu_selector(AILayout::onExit));
    add(make("+", 24, "GJ_button_04.png"), {30.f, 42.f}, menu_selector(AILayout::onHelp));
    add(make(">", 24, "GJ_button_02.png"), {WIDTH - 30.f, 42.f}, menu_selector(AILayout::onSend));

    m_input = TextInput::create(
        WIDTH - 110.f, tr("Describe el layout que quieres...", "Describe your layout..."), "chatFont.fnt"
    );
    m_input->setFilter("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 +,.");
    m_input->setMaxCharCount(60);
    m_input->setPosition({WIDTH / 2.f, 42.f});
    m_mainLayer->addChild(m_input, 4);

    auto footer = CCLabelBMFont::create(
        tr("Generador por reglas, no es IA. Revisa el layout.",
           "Rule-based generator, not AI. Check the layout."),
        "chatFont.fnt"
    );
    footer->setScale(.55f);
    footer->setPosition({WIDTH / 2.f, 14.f});
    m_mainLayer->addChild(footer, 4);

    if (s_history.empty()) {
        s_history.push_back({tr("Hola. Escribe, por ejemplo: cube y ship dificil 30",
                                "Hi. Try: cube and ship hard 30"), false});
    }
    this->refreshMode();
    this->refreshChat();
    return true;
}

void AILayout::say(std::string const& text, bool fromUser) {
    s_history.push_back({text, fromUser});
    if (s_history.size() > 20) s_history.erase(s_history.begin());
    this->refreshChat();
}

void AILayout::refreshChat() {
    m_chat->removeAllChildren();
    float bottom = 68.f;

    // Del más nuevo al más viejo, hasta llenar el espacio
    for (auto it = s_history.rbegin(); it != s_history.rend(); ++it) {
        auto lines = wrap(it->text, 50);
        float height = 12.f + 12.f * lines.size();
        if (bottom + height > HEIGHT - 52.f) break;

        std::vector<CCLabelBMFont*> labels;
        float width = 0.f;
        for (auto const& text : lines) {
            auto label = CCLabelBMFont::create(text.c_str(), "chatFont.fnt");
            label->setScale(.65f);
            label->setAnchorPoint({0.f, .5f});
            width = std::max(width, label->getScaledContentSize().width);
            labels.push_back(label);
        }
        width += 18.f;
        float left = it->fromUser ? WIDTH - 20.f - width : 48.f;

        auto bubble = panel(
            width, height,
            it->fromUser ? ccColor3B{60, 60, 150} : ccColor3B{42, 40, 72}, 255
        );
        bubble->setPosition({left + width / 2.f, bottom + height / 2.f});
        m_chat->addChild(bubble);

        for (size_t i = 0; i < labels.size(); ++i) {
            labels[i]->setPosition({left + 9.f, bottom + height - 12.f - 12.f * i});
            m_chat->addChild(labels[i]);
        }

        if (!it->fromUser) {
            auto avatar = CCLabelBMFont::create("AL", "bigFont.fnt");
            avatar->setColor({190, 110, 255});
            avatar->setScale(.4f);
            avatar->setPosition({27.f, bottom + height - 10.f});
            m_chat->addChild(avatar);
        }
        bottom += height + 6.f;
    }
}

void AILayout::refreshMode() {
    m_modeSprite->setString(modeName());
}

void AILayout::generate() {
    autolayout::Options options;
    options.difficulty = saved("difficulty", 1);
    options.density = saved("density", 1);
    options.seconds = std::clamp(saved("seconds", 30), 10, 120);
    options.mode = static_cast<autolayout::Mode>(std::clamp(saved("mode", 2), 0, 2));
    options.maxObjects = static_cast<int>(Mod::get()->getSettingValue<int64_t>("max-objects"));
    options.seed = std::random_device{}();

    auto layout = autolayout::generate(options);
    size_t before = m_generated->size();
    autolayout::insertLayout(m_ui, layout, *m_generated);

    std::string message = std::to_string(m_generated->size() - before) +
        tr(" objetos. Secciones: ", " objects. Sections: ") +
        std::to_string(layout.cubeSections) + " cube, " +
        std::to_string(layout.shipSections) + " ship. " +
        tr("Pruebalo a velocidad 1x.", "Test it at 1x speed.");
    if (layout.truncated) message += tr(" Limite de objetos alcanzado.", " Object limit reached.");
    this->say(message);
}

void AILayout::onSend(CCObject*) {
    std::string text = m_input->getString();
    m_input->setString("");

    // Sin texto: genera con las opciones actuales
    if (text.empty()) {
        this->generate();
        return;
    }
    this->say(text, true);
    auto command = autolayout::parseCommand(text);

    if (command.unsupported) {
        this->say(tr("Por ahora solo hay cube y ship.", "Only cube and ship for now."));
        return;
    }
    if (!command.understood) {
        this->say(tr("No entendi. Toca + para ver las palabras que reconozco.",
                     "I did not understand. Tap + to see the words I know."));
        return;
    }

    if (command.difficulty >= 0) save("difficulty", command.difficulty);
    if (command.density >= 0) save("density", command.density);
    if (command.seconds >= 0) save("seconds", command.seconds);
    if (command.mode >= 0) save("mode", command.mode);
    this->refreshMode();

    if (command.remove || command.regenerate) {
        int removed = autolayout::removeGenerated(m_ui, *m_generated);
        if (command.remove) {
            this->say(std::to_string(removed) + tr(" objetos borrados.", " objects removed."));
            return;
        }
    }
    this->generate();
}

void AILayout::onMode(CCObject*) {
    save("mode", (std::clamp(saved("mode", 2), 0, 2) + 1) % 3);
    this->refreshMode();
}

void AILayout::onHelp(CCObject*) {
    this->say(tr(
        "Palabras: cube, ship, facil, normal, dificil, pocos, muchos, un numero de segundos (10-120), regenerar, borrar.",
        "Words: cube, ship, easy, normal, hard, few, many, seconds (10-120), regenerate, delete."
    ));
}

void AILayout::onExit(CCObject* sender) {
    this->onClose(sender);
}
