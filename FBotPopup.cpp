#include "FBotPopup.hpp"
#include "MacroBot.hpp"

using namespace geode::prelude;

namespace fbot {

    // Closes the pause menu and restarts the level from the start.
    static void restartFromPause() {
        if (auto scene = CCScene::get()) {
            if (auto pause = scene->getChildByType<PauseLayer>(0)) {
                pause->onRestart(nullptr);
            }
        }
    }

    static void notify(std::string const& text, NotificationIcon icon) {
        Notification::create(text, icon)->show();
    }

    // ======================================================================
    // Main popup
    // ======================================================================

    FBotPopup* FBotPopup::create() {
        auto ret = new FBotPopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool FBotPopup::init() {
        if (!Popup::init(290.f, 230.f)) return false;

        this->setTitle("fBOT");

        auto size = m_mainLayer->getContentSize();

        // dark inner panel for a cleaner look
        auto panel = CCScale9Sprite::create("square02b_001.png", { 0, 0, 80, 80 });
        panel->setColor({ 0, 0, 0 });
        panel->setOpacity(110);
        panel->setContentSize({ size.width - 30.f, size.height - 70.f });
        m_mainLayer->addChildAtPosition(panel, Anchor::Center, { 0, -10 });

        m_status = CCLabelBMFont::create("", "bigFont.fnt");
        m_status->setScale(0.4f);
        m_mainLayer->addChildAtPosition(m_status, Anchor::Center, { 0, 58 });

        // Row 1: Record | Save
        m_recordSpr = ButtonSprite::create("Record", 110, true, "goldFont.fnt", "GJ_button_02.png", 34.f, 0.8f);
        auto recordBtn = CCMenuItemSpriteExtra::create(m_recordSpr, this, menu_selector(FBotPopup::onRecord));
        m_buttonMenu->addChildAtPosition(recordBtn, Anchor::Center, { -68, 16 });

        auto saveSpr = ButtonSprite::create("Save", 110, true, "goldFont.fnt", "GJ_button_01.png", 34.f, 0.8f);
        auto saveBtn = CCMenuItemSpriteExtra::create(saveSpr, this, menu_selector(FBotPopup::onSave));
        m_buttonMenu->addChildAtPosition(saveBtn, Anchor::Center, { 68, 16 });

        // Row 2: Load | Playback
        auto loadSpr = ButtonSprite::create("Load", 110, true, "goldFont.fnt", "GJ_button_04.png", 34.f, 0.8f);
        auto loadBtn = CCMenuItemSpriteExtra::create(loadSpr, this, menu_selector(FBotPopup::onLoad));
        m_buttonMenu->addChildAtPosition(loadBtn, Anchor::Center, { -68, -28 });

        m_playSpr = ButtonSprite::create("Playback", 110, true, "goldFont.fnt", "GJ_button_03.png", 34.f, 0.8f);
        auto playBtn = CCMenuItemSpriteExtra::create(m_playSpr, this, menu_selector(FBotPopup::onPlayback));
        m_buttonMenu->addChildAtPosition(playBtn, Anchor::Center, { 68, -28 });

        // Settings hint
        auto mod = Mod::get();
        auto info = CCLabelBMFont::create(
            fmt::format(
                "Record speed: {:.2f}x   Playback: {:.2f}x",
                mod->getSettingValue<double>("record-speed"),
                mod->getSettingValue<double>("playback-speed")
            ).c_str(),
            "chatFont.fnt"
        );
        info->setOpacity(170);
        info->setScale(0.7f);
        m_mainLayer->addChildAtPosition(info, Anchor::Center, { 0, -62 });

        this->refresh();
        return true;
    }

    void FBotPopup::refresh() {
        auto& bot = MacroBot::get();

        std::string text = fmt::format("{}  -  {} inputs", MacroBot::modeName(bot.mode), bot.macro.actions.size());
        m_status->setString(text.c_str());

        m_recordSpr->setString(bot.mode == Mode::Recording ? "Stop" : "Record");
        m_playSpr->setString(bot.mode == Mode::Playing ? "Stop" : "Playback");
    }

    void FBotPopup::onRecord(CCObject*) {
        auto& bot = MacroBot::get();
        auto pl = PlayLayer::get();
        if (!pl) return;

        if (bot.mode == Mode::Recording) {
            bot.stopRecording(false);
            notify(fmt::format("Recording stopped ({} inputs)", bot.macro.actions.size()), NotificationIcon::Info);
            this->refresh();
            return;
        }

        bot.stopAll();
        bot.startRecording(pl);

        notify("Recording! Beat the level in practice mode.", NotificationIcon::Success);
        this->onClose(nullptr);
        restartFromPause();
    }

    void FBotPopup::onSave(CCObject*) {
        auto& bot = MacroBot::get();
        if (bot.macro.empty()) {
            FLAlertLayer::create("fBOT", "There is no macro to save yet.\nRecord one first!", "OK")->show();
            return;
        }

        std::filesystem::path out;
        if (bot.saveToFile(out)) {
            FLAlertLayer::create(
                "fBOT",
                fmt::format("Macro saved to:\n{}", out.string()).c_str(),
                "OK"
            )->show();
        } else {
            FLAlertLayer::create("fBOT", "Failed to save the macro.", "OK")->show();
        }
    }

    void FBotPopup::onLoad(CCObject*) {
        if (auto p = FBotLoadPopup::create()) p->show();
    }

    void FBotPopup::onPlayback(CCObject*) {
        auto& bot = MacroBot::get();
        auto pl = PlayLayer::get();
        if (!pl) return;

        if (bot.mode == Mode::Playing) {
            bot.stopAll();
            notify("Playback stopped", NotificationIcon::Info);
            this->refresh();
            return;
        }

        if (bot.macro.empty()) {
            FLAlertLayer::create("fBOT", "No macro loaded.\nRecord one or use Load.", "OK")->show();
            return;
        }

        int thisLevel = pl->m_level->m_levelID.value();
        if (bot.macro.levelID != 0 && bot.macro.levelID != thisLevel) {
            notify("Warning: this macro was recorded on a different level", NotificationIcon::Warning);
        }

        bot.stopAll();
        bot.startPlayback(pl);

        notify("Playing macro (practice mode)", NotificationIcon::Success);
        this->onClose(nullptr);
        restartFromPause();
    }

    // ======================================================================
    // Load popup
    // ======================================================================

    FBotLoadPopup* FBotLoadPopup::create() {
        auto ret = new FBotLoadPopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool FBotLoadPopup::init() {
        if (!Popup::init(300.f, 230.f)) return false;

        this->setTitle("Load Macro");

        auto size = m_mainLayer->getContentSize();
        CCSize listSize { 260.f, 150.f };

        auto bg = CCScale9Sprite::create("square02b_001.png", { 0, 0, 80, 80 });
        bg->setColor({ 0, 0, 0 });
        bg->setOpacity(110);
        bg->setContentSize(listSize);
        m_mainLayer->addChildAtPosition(bg, Anchor::Center, { 0, -10 });

        auto files = MacroBot::listMacros();
        if (files.empty()) {
            auto lbl = CCLabelBMFont::create("No saved macros yet.\nRecord one and press Save!", "chatFont.fnt");
            lbl->setAlignment(kCCTextAlignmentCenter);
            m_mainLayer->addChildAtPosition(lbl, Anchor::Center, { 0, -10 });
            return true;
        }

        auto scroll = ScrollLayer::create(listSize);
        scroll->setPosition({ (size.width - listSize.width) / 2.f, (size.height - listSize.height) / 2.f - 10.f });
        scroll->m_contentLayer->setLayout(
            ColumnLayout::create()
                ->setAxisReverse(true)
                ->setAutoGrowAxis(listSize.height)
                ->setGap(4.f)
        );

        for (auto const& file : files) {
            auto row = CCMenu::create();
            row->setContentSize({ listSize.width, 32.f });

            std::string name = file.stem().string();
            auto spr = ButtonSprite::create(name.c_str(), 240, true, "bigFont.fnt", "GJ_button_04.png", 28.f, 0.5f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(FBotLoadPopup::onPick));
            btn->setUserObject("path", CCString::create(file.string()));
            row->addChildAtPosition(btn, Anchor::Center);

            scroll->m_contentLayer->addChild(row);
        }
        scroll->m_contentLayer->updateLayout();
        scroll->moveToTop();
        m_mainLayer->addChild(scroll);

        return true;
    }

    void FBotLoadPopup::onPick(CCObject* sender) {
        auto node = static_cast<CCNode*>(sender);
        auto str = static_cast<CCString*>(node->getUserObject("path"));
        if (!str) return;

        std::string error;
        auto& bot = MacroBot::get();
        bot.stopAll();

        if (bot.loadFromFile(std::filesystem::path(std::string(str->getCString())), error)) {
            notify(fmt::format("Loaded macro ({} inputs)", bot.macro.actions.size()), NotificationIcon::Success);
            this->onClose(nullptr);
        } else {
            FLAlertLayer::create("fBOT", error.c_str(), "OK")->show();
        }
    }

}
