// DockView Go in the overlay menu: the switches of the app, without leaving the game.
//
// It only changes the settings file. The module looks at that file all the time, so Discord follows a moment later.
// What needs a phone or a big screen (login, icons, updates) stays in the app.
#define TESLA_INIT_IMPL
#include <tesla.hpp>

#include <array>
#include <string>

#include "config.h"
#include "settings.h"

namespace {

constexpr int EveryFrames = 60;          // how often the files are read again
int lang = 0;                            // 0 English, 1 Japanese

const char *say(const char *english, const char *japanese) { return lang ? japanese : english; }

// The line `row` of a small text file
std::string line(const char *path, int row) {
    char text[200] = "";
    if (FILE *f = std::fopen(path, "r")) {
        while (row-- >= 0) if (!std::fgets(text, sizeof(text), f)) { text[0] = 0; break; }
        std::fclose(f);
    }
    std::string s = text;
    s.erase(s.find_last_not_of("\r\n") + 1);
    return s;
}

// What Discord shows, in two lines: who, and what
struct Now {
    std::string who, what;
    bool good = false;

    void look() {
        u64 pid;
        const std::string state = line(STATUS_PATH, 1);
        const std::string user = line(USER_PATH, 0);
        const bool runs = R_SUCCEEDED(pmdmntGetProcessId(&pid, SYSMODULE_TID));
        good = runs && state == "live";
        who = user.empty() ? say("Not logged in", "未ログイン") : user;
        if (!runs) what = say("Not running. Restart the console.", "停止中です。本体を再起動してください。");
        else if (user.empty()) what = say("Log in with the DockView Go app.", "DockView Goアプリでログインしてください。");
        else what = line(STATUS_PATH, 2);
    }
};

class Switches final : public tsl::Gui {
    Settings settings = settings_read();
    std::array<tsl::elm::ToggleListItem *, Set_Count> items{};
    Now now;
    int frame = 0;

    void add(tsl::elm::List *list, int which) {
        auto *item = new tsl::elm::ToggleListItem(setting_label(which, lang), settings.on[which], say("On", "オン"), say("Off", "オフ"));
        item->setStateChangedListener([this, which](bool on) {
            settings = settings_read();                   // the app may have changed another one
            settings.on[which] = on;
            settings_write(&settings);
        });
        items[which] = item;
        list->addItem(item);
    }

public:
    tsl::elm::Element *createUI() override {
        now.look();
        auto *list = new tsl::elm::List();
        list->addItem(new tsl::elm::CustomDrawer([this](tsl::gfx::Renderer *r, s32 x, s32 y, s32 w, s32) {
            const auto text = r->a(tsl::style::color::ColorText), soft = r->a(tsl::style::color::ColorDescription);
            r->drawString(now.who.c_str(), false, x + 4, y + 30, 21, text, w - 8);
            r->drawString(now.what.c_str(), false, x + 4, y + 58, 16, now.good ? r->a(tsl::style::color::ColorHighlight) : soft, w - 8);
        }), 78);
        add(list, Set_Enabled);
        add(list, Set_BatterySaver);
        list->addItem(new tsl::elm::CategoryHeader(say("What to show", "表示内容")));
        for (int i = 0; i < Set_Count; i++) if (!items[i]) add(list, i);

        auto *page = new tsl::elm::OverlayFrame("DockView Go", GO_VERSION);
        page->setContent(list);
        return page;
    }

    void update() override {
        if (++frame % EveryFrames) return;
        now.look();
        settings = settings_read();
        for (int i = 0; i < Set_Count; i++) if (items[i] && items[i]->getState() != settings.on[i]) items[i]->setState(settings.on[i]);
    }
};

class Go final : public tsl::Overlay {
public:
    void initServices() override {
        fsdevMountSdmc();
        pmdmntInitialize();
        lang = settings_read().lang;
        if (lang < 0) {
            u64 code = 0;
            if (R_SUCCEEDED(setInitialize())) { setGetSystemLanguage(&code); setExit(); }
            lang = !std::strcmp(reinterpret_cast<const char *>(&code), "ja");
        }
    }
    void exitServices() override {
        pmdmntExit();
        fsdevUnmountAll();
    }
    std::unique_ptr<tsl::Gui> loadInitialGui() override { return initially<Switches>(); }
};

}  // namespace

int main(int argc, char **argv) { return tsl::loop<Go>(argc, argv); }
