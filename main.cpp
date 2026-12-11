#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "FBotPopup.hpp"
#include "MacroBot.hpp"

using namespace geode::prelude;
using namespace fbot;

static bool isPlayLayerInstance(GJBaseGameLayer* layer) {
    auto pl = PlayLayer::get();
    return pl && static_cast<GJBaseGameLayer*>(pl) == layer;
}

// ----------------------------------------------------------------------
// Pause menu: add the fBOT button
// ----------------------------------------------------------------------
class $modify(FBotPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto label = CCLabelBMFont::create("fBOT", "bigFont.fnt");
        label->limitLabelWidth(34.f, 0.5f, 0.1f);

        auto spr = CircleButtonSprite::create(label, CircleBaseColor::Blue, CircleBaseSize::Medium);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(FBotPauseLayer::onFBot));
        btn->setID("fbot-button");

        if (auto menu = this->getChildByID("left-button-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            // fallback: our own menu on the left side
            auto winSize = CCDirector::get()->getWinSize();
            auto fallbackMenu = CCMenu::create();
            fallbackMenu->setPosition({ 35.f, winSize.height / 2.f });
            fallbackMenu->addChild(btn);
            this->addChild(fallbackMenu);
        }
    }

    void onFBot(CCObject*) {
        if (auto popup = FBotPopup::create()) popup->show();
    }
};

// ----------------------------------------------------------------------
// Game layer: speed control, frame counting, input recording / playback
// ----------------------------------------------------------------------
class $modify(FBotGameLayer, GJBaseGameLayer) {
    void update(float dt) {
        auto& bot = MacroBot::get();
        bool isPL = isPlayLayerInstance(this);

        if (isPL) {
            if (bot.mode == Mode::Recording) {
                dt *= static_cast<float>(Mod::get()->getSettingValue<double>("record-speed"));
            } else if (bot.mode == Mode::Playing) {
                dt *= static_cast<float>(Mod::get()->getSettingValue<double>("playback-speed"));
            }
        }

        GJBaseGameLayer::update(dt);

        if (isPL) bot.updateHud();
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        auto& bot = MacroBot::get();
        bool active = bot.mode != Mode::Idle && isPlayLayerInstance(this);
        bool alive = active && m_player1 && !m_player1->m_isDead;

        // Playback: send this frame's inputs before the physics step runs.
        if (alive && bot.mode == Mode::Playing) {
            bot.applyFrame(this);
        }

        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);

        if (alive) bot.frame++;
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        auto& bot = MacroBot::get();

        if (isPlayLayerInstance(this)) {
            // While a macro plays, ignore the real player's presses.
            if (bot.mode == Mode::Playing && !bot.injecting && down) {
                return;
            }
            if (bot.mode == Mode::Recording && m_player1 && !m_player1->m_isDead) {
                bot.record(button, isPlayer1, down);
            }
        }

        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};

// ----------------------------------------------------------------------
// PlayLayer: checkpoints, respawns, level end, HUD
// ----------------------------------------------------------------------
class $modify(FBotPlayLayer, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        auto label = CCLabelBMFont::create("", "bigFont.fnt");
        label->setScale(0.3f);
        label->setAnchorPoint({ 0.f, 1.f });
        label->setOpacity(160);
        label->setVisible(false);
        auto winSize = CCDirector::get()->getWinSize();
        label->setPosition({ 6.f, winSize.height - 6.f });
        label->setZOrder(100);
        m_uiLayer->addChild(label);

        MacroBot::get().hud = label;
    }

    CheckpointObject* createCheckpoint() {
        auto cp = PlayLayer::createCheckpoint();
        MacroBot::get().onCheckpoint(cp);
        return cp;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        MacroBot::get().onReset(this);
    }

    void levelComplete() {
        auto& bot = MacroBot::get();
        if (bot.mode == Mode::Recording) {
            bot.stopRecording(true);
            Notification::create(
                fmt::format("fBOT: macro recorded ({} inputs). Open fBOT > Playback!", bot.macro.actions.size()),
                NotificationIcon::Success
            )->show();
        } else if (bot.mode == Mode::Playing) {
            bot.stopAll();
            Notification::create("fBOT: playback finished", NotificationIcon::Success)->show();
        }
        PlayLayer::levelComplete();
    }

    void onQuit() {
        auto& bot = MacroBot::get();
        if (bot.mode != Mode::Idle) bot.stopAll();
        PlayLayer::onQuit();
    }
};
