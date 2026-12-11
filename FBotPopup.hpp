#pragma once

#include <Geode/Geode.hpp>

namespace fbot {

    // Main fBOT menu: Record / Save / Load / Playback
    class FBotPopup : public geode::Popup {
    protected:
        ButtonSprite* m_recordSpr = nullptr;
        ButtonSprite* m_playSpr = nullptr;
        cocos2d::CCLabelBMFont* m_status = nullptr;

        bool init();
        void refresh();

        void onRecord(cocos2d::CCObject*);
        void onSave(cocos2d::CCObject*);
        void onLoad(cocos2d::CCObject*);
        void onPlayback(cocos2d::CCObject*);

    public:
        static FBotPopup* create();
    };

    // Lists saved macros so one can be picked
    class FBotLoadPopup : public geode::Popup {
    protected:
        bool init();
        void onPick(cocos2d::CCObject* sender);

    public:
        static FBotLoadPopup* create();
    };

}
