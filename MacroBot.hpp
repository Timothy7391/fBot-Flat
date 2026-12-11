#pragma once

#include <Geode/Geode.hpp>

#include <filesystem>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace fbot {

    struct Action {
        int frame = 0;
        int button = 1;      // 1 = jump
        bool player1 = true;
        bool down = false;
    };

    struct Macro {
        std::vector<Action> actions;
        int levelID = 0;
        std::string levelName;
        int endFrame = 0;
        bool complete = false;

        bool empty() const { return actions.empty(); }
        void clear() {
            actions.clear();
            levelID = 0;
            levelName.clear();
            endFrame = 0;
            complete = false;
        }
    };

    enum class Mode { Idle, Recording, Playing };

    class MacroBot {
    public:
        static MacroBot& get();

        Mode mode = Mode::Idle;
        Macro macro;

        int frame = 0;            // physics step counter (reset on respawn)
        size_t playIndex = 0;     // next action to play
        bool injecting = false;   // true while WE are sending inputs
        std::map<int, bool> held; // key = button * 2 + (player1 ? 1 : 0)
        std::unordered_map<cocos2d::CCObject*, int> checkpoints;
        geode::WeakRef<cocos2d::CCLabelBMFont> hud;

        // --- state control ---
        void startRecording(PlayLayer* pl);
        void stopRecording(bool completed);
        void startPlayback(PlayLayer* pl);
        void stopAll();

        // --- hooks call these ---
        void record(int button, bool player1, bool down);
        void applyFrame(GJBaseGameLayer* layer);
        void onReset(PlayLayer* pl);
        void onCheckpoint(cocos2d::CCObject* cp);
        void updateHud();

        // --- files ---
        static std::filesystem::path macrosDir();
        static std::vector<std::filesystem::path> listMacros();
        bool saveToFile(std::filesystem::path& outPath);
        bool loadFromFile(std::filesystem::path const& path, std::string& error);

        static std::string modeName(Mode m);
    };

}
