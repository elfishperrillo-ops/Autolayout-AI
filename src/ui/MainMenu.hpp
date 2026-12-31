#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <filesystem>
#include <map>
#include "../core/Art.hpp"
#include "../core/Core.hpp"

class MainMenu : public geode::Popup {
public:
    static MainMenu* create();
    static bool isOpen();
    ~MainMenu() override;
    void show() override;

    // dibujar con el dedo sobre el lienzo
    bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchMoved(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchEnded(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;

protected:
    bool init() override;

private:
    enum Tab { Design, Draw, Art, Text, Solid, Effects, Settings, TabCount };
    enum Sub { Layout, Deco, Library, Mixer, SubCount };

    void rebuild(bool animate);
    void buildChrome(bool animate);
    void buildLayout();
    void buildDeco();
    void buildLibrary();
    void buildMixer();
    void buildDraw();
    void buildArt();
    void buildText();
    void buildSolid();
    void buildEffects();
    void buildSettings();

    void add(cocos2d::CCNode* node, cocos2d::CCPoint position, int z);
    void text(char const* value, cocos2d::CCPoint pos, float scale, cocos2d::ccColor3B color = {255, 255, 255},
              float maxWidth = 400.f);
    CCMenuItemSpriteExtra* press(cocos2d::CCNode* face, cocos2d::CCPoint center,
                                 cocos2d::SEL_MenuHandler callback, int tag);
    void chip(std::string const& label, cocos2d::CCPoint center, cocos2d::CCSize size, bool selected,
              cocos2d::SEL_MenuHandler callback, int tag);
    void toggle(char const* label, cocos2d::CCPoint center, float width, bool on,
                cocos2d::SEL_MenuHandler callback);
    void segments(char const* title, std::vector<char const*> const& names, int value, cocos2d::CCPoint center,
                  float width, cocos2d::SEL_MenuHandler callback);
    void swatch(int colorIndex, cocos2d::CCPoint center, float size, bool selected,
                cocos2d::SEL_MenuHandler callback);
    void preview(al::Style const& style, cocos2d::CCPoint center, cocos2d::CCSize size);
    void artBox(cocos2d::CCPoint center, cocos2d::CCSize size, bool grid = false);  // caja del arte
    void showRaster(al::Raster const& raster);
    void refreshArt(bool reveal = true);  // recalcula los cuadros de la pestana actual
    void tick(float);           // anima la vista previa
    void frame(float delta);    // luces del borde y aparicion del dibujo
    void sceneCard(al::Style const* style, char const* name, cocos2d::CCPoint center, bool selected,
                   cocos2d::SEL_MenuHandler callback, int tag);
    void sceneSparks(cocos2d::CCPoint center, cocos2d::CCSize size, al::Style const& style);
    void drawSparks();          // particulas encima de la vista previa
    void onScene(cocos2d::CCObject* sender);
    void onClassics(cocos2d::CCObject*);
    void buildBackdrop();
    void buildHeader(bool animate);
    void placeNow(std::vector<al::Raster> const& frames, float fps, float cell);
    cocos2d::ccColor3B accent() const;
    void burst(cocos2d::CCPoint position);
    void onFont(cocos2d::CCObject* sender);
    void onRedo(cocos2d::CCObject*);
    void onSymmetry(cocos2d::CCObject*);
    void onFilled(cocos2d::CCObject*);
    void onColorPage(cocos2d::CCObject*);
    void onAdjust(cocos2d::CCObject* sender);
    void onDither(cocos2d::CCObject*);
    void onOutline(cocos2d::CCObject*);
    void onFlipV(cocos2d::CCObject*);
    void onSpeed(cocos2d::CCObject*);
    void onLook(cocos2d::CCObject* sender);
    void onSpin(cocos2d::CCObject* sender);
    void drawStage();           // pedestal giratorio bajo las figuras 3D
    void applyTool(int x, int y, bool start);
    bool paint(cocos2d::CCTouch* touch, bool start);
    void report(geode::Result<std::string> const& result);
    void loadImage(std::filesystem::path const& path);

    void onTab(cocos2d::CCObject* sender);
    void onSub(cocos2d::CCObject* sender);
    void onDifficulty(cocos2d::CCObject* sender);
    void onLength(cocos2d::CCObject* sender);
    void onAnimation(cocos2d::CCObject* sender);
    void onDensity(cocos2d::CCObject* sender);
    void onShip(cocos2d::CCObject*);
    void onUfo(cocos2d::CCObject*);
    void onGenerate(cocos2d::CCObject*);
    void onNewLayout(cocos2d::CCObject*);
    void onWave(cocos2d::CCObject*);
    void onOrbs(cocos2d::CCObject*);
    void onTheme(cocos2d::CCObject* sender);
    void makeLayout(bool fresh);
    void drawDemo();            // vista previa jugando el layout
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
    void onTool(cocos2d::CCObject* sender);
    void onBrush(cocos2d::CCObject* sender);
    void onColor(cocos2d::CCObject* sender);
    void onPaintAll(cocos2d::CCObject*);
    void onUndo(cocos2d::CCObject*);
    void onClear(cocos2d::CCObject*);
    void onPickImage(cocos2d::CCObject*);
    void onImageMode(cocos2d::CCObject* sender);
    void onImageDetail(cocos2d::CCObject* sender);
    void onRotate(cocos2d::CCObject*);
    void onMirror(cocos2d::CCObject*);
    void onFps(cocos2d::CCObject* sender);
    void onBold(cocos2d::CCObject*);
    void onItalic(cocos2d::CCObject*);
    void onTextSize(cocos2d::CCObject* sender);
    void onShape(cocos2d::CCObject* sender);
    void onHue(cocos2d::CCObject* sender);
    void onSolidSize(cocos2d::CCObject* sender);
    void onPlace(cocos2d::CCObject*);
    void onRemoveArt(cocos2d::CCObject*);
    void onPreset(cocos2d::CCObject* sender);
    void onBpm(cocos2d::CCObject* sender);
    void onPower(cocos2d::CCObject* sender);
    void onApplyEffects(cocos2d::CCObject*);
    void onRemoveEffects(cocos2d::CCObject*);
    void onArtSize(cocos2d::CCObject* sender);
    void onGlow(cocos2d::CCObject*);
    void onMenuAnim(cocos2d::CCObject*);
    void onResetButton(cocos2d::CCObject*);
    void onGeodeSettings(cocos2d::CCObject*);
    void onInfo(cocos2d::CCObject*);

    std::vector<cocos2d::CCNode*> m_content;  // se borran al cambiar de pestana
    int m_tab = Design;
    cocos2d::CCPoint m_offset;                  // zona de contenido dentro del panel
    float m_fit = 1.f;                          // escala para que quepa en la pantalla
    int m_lastTab = Design;
    int m_page = 0;
    int m_mixColors = 0;
    int m_mixPieces = 1;

    std::vector<al::Raster> m_frames;          // lo que se ve y se coloca
    size_t m_frame = 0;
    cocos2d::CCDrawNode* m_artNode = nullptr;
    cocos2d::CCLabelBMFont* m_info = nullptr;
    cocos2d::CCRect m_artRect;                 // en coordenadas de m_mainLayer
    cocos2d::CCPoint m_artOrigin;
    float m_artCell = 1.f;
    int m_lastX = 0, m_lastY = 0;
    bool m_painting = false;
    bool m_grid = false;
    cocos2d::CCDrawNode* m_sparks = nullptr;
    cocos2d::CCRect m_sparkRect;
    cocos2d::ccColor3B m_sparkColor{255, 255, 255};
    cocos2d::CCDrawNode* m_demo = nullptr;
    cocos2d::CCRect m_demoRect;
    float m_demoX = 0.f, m_demoY = 0.f;
    int m_slow = 0;
    int m_startX = 0, m_startY = 0;
    cocos2d::CCDrawNode* m_stage = nullptr;
    std::map<int, float> m_pills;               // donde estaba cada seleccion
    float m_reveal = 1.f;
    float m_time = 0.f;
    int m_slide = 0;                            // direccion de la transicion
    cocos2d::CCDrawNode* m_border = nullptr;    // cometas del borde
};
