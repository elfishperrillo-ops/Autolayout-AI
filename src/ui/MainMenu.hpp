#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <filesystem>

class MainMenu : public geode::Popup {
public:
    static MainMenu* create();
    static bool isOpen();
    ~MainMenu() override;

protected:
    bool init();

private:
    enum Tab { Layout, Deco, Library, Mixer, Image, Settings, TabCount };

    void rebuild(bool animate);
    void buildSidebar();
    void buildLayout();
    void buildDeco();
    void buildLibrary();
    void buildMixer();
    void buildImage();
    void buildSettings();

    cocos2d::CCNode* panel(cocos2d::CCPoint center, cocos2d::CCSize size, cocos2d::ccColor3B color, int opacity);
    void text(char const* value, cocos2d::CCPoint pos, float scale, cocos2d::ccColor3B color = {255, 255, 255},
              float maxWidth = 280.f, char const* font = "bigFont.fnt");
    void chip(char const* label, cocos2d::CCPoint center, cocos2d::CCSize size, bool selected,
              cocos2d::SEL_MenuHandler callback, int tag);
    void bar(char const* title, std::vector<char const*> const& names, int value, float y,
             cocos2d::SEL_MenuHandler callback);
    void swatches(std::string const& styleName, cocos2d::CCPoint start);
    void report(geode::Result<std::string> const& result);

    void onTab(cocos2d::CCObject* sender);
    void onDifficulty(cocos2d::CCObject* sender);
    void onLength(cocos2d::CCObject* sender);
    void onAnimation(cocos2d::CCObject* sender);
    void onDensity(cocos2d::CCObject* sender);
    void onShip(cocos2d::CCObject*);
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
    int m_page = 0;
    int m_mixColors = 0;
    int m_mixPieces = 1;
};
