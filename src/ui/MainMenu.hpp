#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <filesystem>
#include "../core/Core.hpp"

class MainMenu : public geode::Popup {
public:
    static MainMenu* create();
    static bool isOpen();
    ~MainMenu() override;

protected:
    bool init() override;

private:
    enum Tab { Layout, Deco, Library, Mixer, Image, Settings, TabCount };

    void rebuild(bool animate);
    void buildChrome(bool animate);
    void buildLayout();
    void buildDeco();
    void buildLibrary();
    void buildMixer();
    void buildImage();
    void buildSettings();

    void add(cocos2d::CCNode* node, cocos2d::CCPoint position, int z);
    void card(cocos2d::CCPoint center, cocos2d::CCSize size, float radius);
    void text(char const* value, cocos2d::CCPoint pos, float scale, cocos2d::ccColor3B color = {255, 255, 255},
              float maxWidth = 300.f, char const* font = "bigFont.fnt");
    CCMenuItemSpriteExtra* press(cocos2d::CCNode* face, cocos2d::CCPoint center,
                                 cocos2d::SEL_MenuHandler callback, int tag);
    void chip(char const* label, cocos2d::CCPoint center, cocos2d::CCSize size, bool selected,
              cocos2d::SEL_MenuHandler callback, int tag);
    void primary(char const* label, cocos2d::CCPoint center, cocos2d::CCSize size,
                 cocos2d::SEL_MenuHandler callback);
    void toggle(char const* label, cocos2d::CCPoint center, float width, bool on,
                cocos2d::SEL_MenuHandler callback);
    void bar(char const* title, std::vector<char const*> const& names, int value, float y,
             cocos2d::SEL_MenuHandler callback);
    void preview(al::Style const& style, cocos2d::CCPoint center, cocos2d::CCSize size);
    void report(geode::Result<std::string> const& result);

    void onTab(cocos2d::CCObject* sender);
    void onDifficulty(cocos2d::CCObject* sender);
    void onLength(cocos2d::CCObject* sender);
    void onAnimation(cocos2d::CCObject* sender);
    void onDensity(cocos2d::CCObject* sender);
    void onShip(cocos2d::CCObject*);
    void onUfo(cocos2d::CCObject*);
    void onLimit(cocos2d::CCObject* sender);
    void onGlow(cocos2d::CCObject*);
    void onMenuAnim(cocos2d::CCObject*);
    void onResetButton(cocos2d::CCObject*);
    void onGenerate(cocos2d::CCObject*);
    void onRemoveLayout(cocos2d::CCObject*);
    void onDecorate(cocos2d::CCObject*);
    void onRemoveDeco(cocos2d::CCObject*);
    void onStyle(cocos2d::CCObject* sender);
    void onPage(cocos2d::CCObject* sender);
    void onImportFile(cocos2d::CCObject*);
    void onImportClipboard(cocos2d::CCObject*);
    void onCapture(cocos2d::CCObject*);
    void onExport(cocos2d::CCObject*);
    void onDelete(cocos2d::CCObject*);
    void onMixStep(cocos2d::CCObject* sender);
    void onMixSave(cocos2d::CCObject*);
    void onImageWidth(cocos2d::CCObject* sender);
    void onPickImage(cocos2d::CCObject*);
    void onGeodeSettings(cocos2d::CCObject*);
    void onInfo(cocos2d::CCObject*);

    std::vector<cocos2d::CCNode*> m_content;  // se borran al cambiar de pestana
    int m_tab = Layout;
    int m_lastTab = Layout;
    int m_page = 0;
    int m_mixColors = 0;
    int m_mixPieces = 1;
};
