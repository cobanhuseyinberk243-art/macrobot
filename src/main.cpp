#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <fstream>
#include <vector>

using namespace geode::prelude;

struct Action {
    uint32_t frame;
    bool down;
    int button;
    bool p1;
};

static std::vector<Action> g_macro;
static uint32_t g_frame = 0;
static size_t g_idx = 0;

static std::string getMode() {
    return Mod::get()->getSettingValue<std::string>("mode");
}

static std::filesystem::path macroPath() {
    return Mod::get()->getSaveDir() / "macro.txt";
}

static void saveMacro() {
    std::ofstream f(macroPath());
    for (auto& a : g_macro) {
        f << a.frame << " " << a.down << " " << a.button << " " << a.p1 << "\n";
    }
}

static void loadMacro() {
    g_macro.clear();
    std::ifstream f(macroPath());
    uint32_t frame; int down, button, p1;
    while (f >> frame >> down >> button >> p1) {
        g_macro.push_back({frame, (bool)down, button, (bool)p1});
    }
}

class $modify(MyPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        g_frame = 0;
        g_idx = 0;
        if (getMode() == "play") loadMacro();
        else g_macro.clear();
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        g_frame = 0;
        g_idx = 0;
        if (getMode() == "record") g_macro.clear();
    }

    void onQuit() {
        if (getMode() == "record") saveMacro();
        PlayLayer::onQuit();
    }
};

class $modify(MyBaseLayer, GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        if (!isHalfTick && getMode() == "play") {
            while (g_idx < g_macro.size() && g_macro[g_idx].frame <= g_frame) {
                auto& a = g_macro[g_idx++];
                // Orijinal fonksiyonu cagirir, hook'a takilmaz
                GJBaseGameLayer::handleButton(a.down, a.button, a.p1);
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        if (!isHalfTick) g_frame++;
    }

    void handleButton(bool down, int button, bool p1) {
        std::string mode = getMode();
        if (mode == "play") return; // gercek dokunuslari yoksay
        if (mode == "record") g_macro.push_back({g_frame, down, button, p1});
        GJBaseGameLayer::handleButton(down, button, p1);
    }
};
