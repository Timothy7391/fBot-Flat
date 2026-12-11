#include "MacroBot.hpp"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <system_error>

using namespace geode::prelude;

namespace fbot {

    MacroBot& MacroBot::get() {
        static MacroBot instance;
        return instance;
    }

    std::string MacroBot::modeName(Mode m) {
        switch (m) {
            case Mode::Recording: return "Recording";
            case Mode::Playing: return "Playing";
            default: return "Idle";
        }
    }

    static int keyFor(int button, bool p1) { return button * 2 + (p1 ? 1 : 0); }

    // ------------------------------------------------------------------
    // State control
    // ------------------------------------------------------------------

    void MacroBot::startRecording(PlayLayer* pl) {
        macro.clear();
        macro.levelID = pl->m_level->m_levelID.value();
        macro.levelName = std::string(pl->m_level->m_levelName);
        frame = 0;
        playIndex = 0;
        held.clear();
        checkpoints.clear();
        mode = Mode::Recording;

        // Recording must be done in practice mode.
        if (!pl->m_isPracticeMode) pl->togglePracticeMode(true);
        pl->removeAllCheckpoints();
    }

    void MacroBot::stopRecording(bool completed) {
        if (mode != Mode::Recording) return;
        macro.endFrame = frame;
        macro.complete = completed;
        mode = Mode::Idle;
        held.clear();
        checkpoints.clear();
    }

    void MacroBot::startPlayback(PlayLayer* pl) {
        frame = 0;
        playIndex = 0;
        held.clear();
        checkpoints.clear();
        mode = Mode::Playing;

        // Playback always runs in practice mode so nothing gets submitted.
        if (!pl->m_isPracticeMode) pl->togglePracticeMode(true);
        pl->removeAllCheckpoints();
    }

    void MacroBot::stopAll() {
        if (mode == Mode::Recording) {
            stopRecording(false);
        }
        mode = Mode::Idle;
        held.clear();
        checkpoints.clear();
    }

    // ------------------------------------------------------------------
    // Hook callbacks
    // ------------------------------------------------------------------

    void MacroBot::record(int button, bool player1, bool down) {
        int key = keyFor(button, player1);
        bool cur = held.count(key) ? held[key] : false;
        if (cur == down) return;
        held[key] = down;

        Action a;
        a.frame = frame;
        a.button = button;
        a.player1 = player1;
        a.down = down;
        macro.actions.push_back(a);
    }

    void MacroBot::applyFrame(GJBaseGameLayer* layer) {
        while (playIndex < macro.actions.size() && macro.actions[playIndex].frame <= frame) {
            auto const a = macro.actions[playIndex++];
            injecting = true;
            layer->handleButton(a.down, a.button, a.player1);
            injecting = false;
        }
    }

    void MacroBot::onCheckpoint(cocos2d::CCObject* cp) {
        if (mode == Mode::Recording && cp) {
            checkpoints[cp] = frame;
        }
    }

    void MacroBot::onReset(PlayLayer* pl) {
        if (mode == Mode::Recording) {
            // Find the frame we rewound to (checkpoint frame, or 0 for level start).
            int f = 0;
            if (pl->m_checkpointArray && pl->m_checkpointArray->count() > 0) {
                auto* cp = pl->m_checkpointArray->lastObject();
                auto it = checkpoints.find(cp);
                if (it != checkpoints.end()) f = it->second;
            }
            frame = f;

            // Throw away everything recorded after that point.
            while (!macro.actions.empty() && macro.actions.back().frame >= f) {
                macro.actions.pop_back();
            }

            // Rebuild which buttons are considered held at that point.
            held.clear();
            for (auto const& a : macro.actions) {
                held[keyFor(a.button, a.player1)] = a.down;
            }

            // Anything still "held" gets released on respawn (recorded as a release).
            std::vector<int> toRelease;
            for (auto const& [key, isDown] : held) {
                if (isDown) toRelease.push_back(key);
            }
            for (int key : toRelease) {
                pl->handleButton(false, key / 2, (key % 2) == 1);
            }
        }
        else if (mode == Mode::Playing) {
            frame = 0;
            playIndex = 0;
            held.clear();

            // If a checkpoint exists the game respawned there; restart from the beginning.
            if (pl->m_checkpointArray && pl->m_checkpointArray->count() > 0) {
                pl->removeAllCheckpoints();
                pl->resetLevel();
            }
        }
    }

    void MacroBot::updateHud() {
        auto label = hud.lock();
        if (!label) return;

        if (mode == Mode::Idle || !Mod::get()->getSettingValue<bool>("show-hud")) {
            label->setVisible(false);
            return;
        }
        label->setVisible(true);
        label->setString(
            fmt::format("fBOT | {} | frame {} | {} inputs", modeName(mode), frame, macro.actions.size()).c_str()
        );
    }

    // ------------------------------------------------------------------
    // Files
    // ------------------------------------------------------------------

    std::filesystem::path MacroBot::macrosDir() {
        // Saved next to the game: <Geometry Dash folder>/fbot_macros
        std::error_code ec;
        return std::filesystem::current_path(ec) / "fbot_macros";
    }

    std::vector<std::filesystem::path> MacroBot::listMacros() {
        std::vector<std::filesystem::path> files;
        std::error_code ec;
        auto dir = macrosDir();
        if (!std::filesystem::exists(dir, ec)) return files;

        for (auto const& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (entry.is_regular_file(ec) && entry.path().extension() == ".fbot") {
                files.push_back(entry.path());
            }
        }

        std::sort(files.begin(), files.end(), [](auto const& a, auto const& b) {
            std::error_code e1, e2;
            return std::filesystem::last_write_time(a, e1) > std::filesystem::last_write_time(b, e2);
        });
        return files;
    }

    static std::string sanitize(std::string const& in) {
        std::string out;
        for (char c : in) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_') {
                out.push_back(c);
            } else if (c == ' ') {
                out.push_back('_');
            }
        }
        if (out.empty()) out = "level";
        return out;
    }

    bool MacroBot::saveToFile(std::filesystem::path& outPath) {
        if (macro.empty()) return false;

        std::error_code ec;
        auto dir = macrosDir();
        std::filesystem::create_directories(dir, ec);

        std::time_t now = std::time(nullptr);
        std::tm tmv{};
#ifdef _WIN32
        localtime_s(&tmv, &now);
#else
        localtime_r(&now, &tmv);
#endif
        char stamp[32];
        std::strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", &tmv);

        std::string fileName = fmt::format("{}_{}_{}.fbot", sanitize(macro.levelName), macro.levelID, stamp);
        outPath = dir / fileName;

        std::ofstream out(outPath, std::ios::trunc);
        if (!out) return false;

        out << "FBOT 1\n";
        out << "level=" << macro.levelID << "\n";
        out << "name=" << macro.levelName << "\n";
        out << "end=" << macro.endFrame << "\n";
        out << "complete=" << (macro.complete ? 1 : 0) << "\n";
        out << "actions\n";
        for (auto const& a : macro.actions) {
            out << a.frame << " " << a.button << " " << (a.player1 ? 1 : 0) << " " << (a.down ? 1 : 0) << "\n";
        }
        return static_cast<bool>(out);
    }

    bool MacroBot::loadFromFile(std::filesystem::path const& path, std::string& error) {
        std::ifstream in(path);
        if (!in) {
            error = "Could not open the file.";
            return false;
        }

        std::string magic;
        int version = 0;
        in >> magic >> version;
        if (magic != "FBOT") {
            error = "Not a valid fBOT macro file.";
            return false;
        }

        Macro m;
        std::string line;
        std::getline(in, line); // rest of first line
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("level=", 0) == 0) m.levelID = std::atoi(line.c_str() + 6);
            else if (line.rfind("name=", 0) == 0) m.levelName = line.substr(5);
            else if (line.rfind("end=", 0) == 0) m.endFrame = std::atoi(line.c_str() + 4);
            else if (line.rfind("complete=", 0) == 0) m.complete = std::atoi(line.c_str() + 9) != 0;
            else if (line == "actions") break;
        }

        int frame, button, p1, down;
        while (in >> frame >> button >> p1 >> down) {
            Action a;
            a.frame = frame;
            a.button = button;
            a.player1 = p1 != 0;
            a.down = down != 0;
            m.actions.push_back(a);
        }

        if (m.actions.empty()) {
            error = "The macro file has no inputs.";
            return false;
        }

        std::stable_sort(m.actions.begin(), m.actions.end(), [](Action const& a, Action const& b) {
            return a.frame < b.frame;
        });

        macro = std::move(m);
        return true;
    }

}
