/*
** R-Type
** File description:
** test_menu_ui
*/

// The R-Type menu on the screens of the UI module (ui/*.json): what is shown, where the events lead.
#include "Menu/Menu.hpp"
#include "Text.hpp"
#include "TestUtils.hpp"

#include <algorithm>

namespace {
    bool hasText(Registry &r, const std::string &content)
    {
        for (EntityHandle h : r.getEntitiesWith({typeid(Text)}))
            if (r.getComponent<Text>(h)->text == content)
                return true;
        return false;
    }
}

int main()
{
    Registry r;
    Ui ui;
    ui.loadFolder(RTYPE_UI_DIR);
    Menu menu(ui);
    menu.setWindowSizes({{1280, 720}, {1600, 900}});

    // Main screen: drawn by the UI module, PLAY selected.
    menu.showMain(r);
    CHECK(ui.current() == "main" && ui.focusedId() == "play");
    CHECK(hasText(r, "PLAY") && hasText(r, "ONLINE SPACE SHOOTER"));

    // OPTIONS, then BACK: the main screen again, on OPTIONS.
    ui.move(1);
    ui.confirm();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Options && ui.current() == "options" && ui.focusedId() == "music");
    CHECK(hasText(r, "50%") && hasText(r, "WINDOWED"));

    // The volumes and the display: saved, applied by the OptionsSystem.
    menu.takeSettingsChanged();
    ui.adjust(1);
    menu.handleUi(r);
    CHECK(menu.settings().musicVolume == 60 && menu.takeSettingsChanged() && menu.takeSettingsToSave());
    ui.focus("display");
    ui.confirm();
    menu.handleUi(r);
    CHECK(menu.settings().fullscreen && hasText(r, "<  FULLSCREEN  >"));
    ui.focus("window_size");
    ui.adjust(1);   // greyed in fullscreen
    menu.handleUi(r);
    CHECK(menu.settings().windowSize == 0);
    menu.setFullscreen(r, false);
    ui.adjust(1);
    menu.handleUi(r);
    CHECK(menu.settings().windowSize == 1 && hasText(r, "<  1600 x 900  >"));

    // COLOR BLIND: applied by the OptionsSystem, stored in the account.
    menu.takeSettingsToSave();
    ui.focus("colorblind");
    ui.adjust(1);
    menu.handleUi(r);
    CHECK(menu.settings().colorFilter == ColorFilter::Protanopia && menu.storedSettings().colorblind == 1);
    CHECK(menu.takeSettingsChanged() && menu.takeSettingsToSave() && hasText(r, "<  PROTANOPIA  >"));

    // CONTROLS: the key of each action, and its gamepad buttons.
    ui.focus("controls");
    ui.confirm();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Controls && ui.current() == "controls" && ui.focusedId() == "bindings");
    CHECK(hasText(r, "MOVE UP") && hasText(r, "W") && hasText(r, "SPACE") && hasText(r, "A / X / RT"));
    menu.takeControlsChanged();
    ui.confirm();   // MOVE UP waits for its new key
    menu.handleUi(r);
    CHECK(menu.waitingKey() && hasText(r, "PRESS A KEY  -  ESC TO CANCEL"));
    menu.bindKey(r, Keyboard::Enter);   // reserved: still waiting
    CHECK(menu.waitingKey() && menu.settings().keys[0] == Keyboard::W && hasText(r, "ENTER IS RESERVED  -  ESC TO CANCEL"));
    menu.bindKey(r, Keyboard::S);   // the key of MOVE DOWN: the two are swapped
    CHECK(!menu.waitingKey() && menu.settings().keys[0] == Keyboard::S && menu.settings().keys[1] == Keyboard::W);
    CHECK(menu.takeControlsChanged() && menu.takeSettingsToSave());
    CHECK(menu.storedSettings().keys[0] == static_cast<uint16_t>(Keyboard::S));
    ui.move(1);
    ui.confirm();
    menu.handleUi(r);
    menu.cancelBinding(r);   // Escape: nothing changes
    CHECK(!menu.waitingKey() && menu.settings().keys[1] == Keyboard::W && !menu.takeControlsChanged());
    ui.focus("reset_controls");
    ui.confirm();
    menu.handleUi(r);
    CHECK(menu.settings().keys == Menu::DEFAULT_KEYS && menu.takeControlsChanged());

    // The settings of the account: a key 0 (default), unknown or reserved keeps the default, a key
    // given twice brings every default back.
    rtype::protocol::Settings account = menu.storedSettings();
    account.colorblind = 3;
    account.keys = {static_cast<uint16_t>(Keyboard::Up), 0, static_cast<uint16_t>(Keyboard::Count), 0,
                    static_cast<uint16_t>(Keyboard::K), 0};
    menu.takeControlsChanged();
    menu.applySettings(r, account);
    CHECK(menu.settings().colorFilter == ColorFilter::Tritanopia && menu.settings().keys[4] == Keyboard::K);
    CHECK(menu.settings().keys[0] == Keyboard::W && menu.settings().keys[2] == Keyboard::A && menu.takeControlsChanged());
    CHECK(menu.storedSettings().keys[4] == static_cast<uint16_t>(Keyboard::K));
    account.keys = {static_cast<uint16_t>(Keyboard::D), 0, 0, 0, 0, 0};
    menu.applySettings(r, account);
    CHECK(menu.settings().keys == Menu::DEFAULT_KEYS);
    // Saved before the talk key, with V given to SHOOT: TALK takes the first free letter, the rest is kept.
    account.keys = {0, 0, 0, 0, static_cast<uint16_t>(Keyboard::V), 0};
    menu.applySettings(r, account);
    CHECK(menu.settings().keys[4] == Keyboard::V && menu.settings().keys[5] == Keyboard::B);
    CHECK(menu.settings().keys[0] == Keyboard::W);
    account.keys = {};
    account.colorblind = 0;
    menu.applySettings(r, account);
    CHECK(menu.settings().colorFilter == ColorFilter::None);
    ui.back();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Options && ui.current() == "options" && ui.focusedId() == "controls");
    ui.back();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Main && ui.current() == "main" && ui.focusedId() == "options");

    // QUIT.
    ui.move(1);
    ui.confirm();
    menu.handleUi(r);
    CHECK(menu.quitRequested());

    // Pause, over the game: the room and its level.
    menu.setLevels({"LEVEL 1", "LEVEL 2"});
    menu.setRoom(3, 1);
    menu.hide(r);
    CHECK(ui.current() == "ingame" && hasText(r, "ENTER  CHAT     ESC  PAUSE"));
    menu.back(r);   // Escape in game
    CHECK(menu.screen() == Menu::Screen::Pause && ui.current() == "pause" && ui.focusedId() == "resume");
    CHECK(hasText(r, "ROOM 03  -  LEVEL 2"));
    menu.takeSounds();
    ui.takeSounds();

    // RESUME: one back sound (the menu's), the game again.
    ui.confirm();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Hidden && ui.current() == "ingame");
    CHECK(ui.takeSounds().empty() && menu.takeSounds() == std::vector<Menu::Sound>{Menu::Sound::Back});

    // Escape on the pause resumes too.
    menu.back(r);
    ui.back();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Hidden);

    // SCOREBOARD from the pause, then back on it; LEAVE GAME.
    menu.back(r);
    ui.focus("scoreboard");
    ui.confirm();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Scoreboard && menu.inGame());
    menu.back(r);
    CHECK(menu.screen() == Menu::Screen::Pause && ui.focusedId() == "scoreboard");
    ui.focus("leave");
    ui.confirm();
    menu.handleUi(r);
    CHECK(menu.takeLeaveRequest());

    // Login: the fields keep what is typed, the rules of the protocol; the errors are told before the server.
    menu.setUsername("bob");
    menu.showLogin(r);
    CHECK(ui.current() == "login" && ui.focusedId() == "password" && ui.field("username") == "bob");
    CHECK(hasText(r, "3-16 LETTERS, DIGITS, _ -"));
    ui.type("short");
    ui.confirm();   // the password field validates LOGIN
    menu.handleUi(r);
    CHECK(!menu.takeCredentials() && hasText(r, "LOGIN FAILED: WRONG PASSWORD") && ui.focusedId() == "password");
    ui.type("enough!");   // '!' is a valid password character: 12 now
    menu.handleUi(r);
    CHECK(!hasText(r, "LOGIN FAILED: WRONG PASSWORD"));
    ui.focus("register");
    ui.confirm();
    menu.handleUi(r);
    std::optional<Menu::Credentials> credentials = menu.takeCredentials();
    CHECK(credentials && credentials->username == "bob" && credentials->password == "shortenough!" && credentials->registerAccount);

    // Rooms: the fixed rows, then the rooms of the server; the cursor stays on its room when the list changes.
    menu.showRooms(r);
    CHECK(ui.current() == "rooms" && ui.focusedId() == "rooms" && ui.focusedItem() == 0 && hasText(r, "QUICK JOIN"));
    menu.setRooms(r, {{2, 1, 0}, {5, 4, 1}});
    CHECK(hasText(r, "ROOM 02") && hasText(r, "OPEN") && hasText(r, "FULL") && hasText(r, "OPENS ROOM 00"));
    ui.focus("rooms", 5);   // ROOM 05
    menu.setRooms(r, {{1, 1, 0}, {2, 1, 0}, {5, 4, 1}});
    CHECK(ui.focusedItem() == 6);
    ui.confirm();
    menu.handleUi(r);
    CHECK(!menu.takeJoinRequest() && hasText(r, "ROOM 5 IS FULL"));
    ui.focus("rooms", 5);   // ROOM 02
    ui.confirm();
    menu.handleUi(r);
    std::optional<Menu::JoinRequest> join = menu.takeJoinRequest();
    CHECK(join && join->roomId == 2);

    // NEW ROOM: the levels, then back on NEW ROOM.
    ui.focus("rooms", 1);
    ui.confirm();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Levels && ui.focusedId() == "levels" && hasText(r, "LEVEL 2"));
    ui.move(1);
    ui.confirm();
    menu.handleUi(r);
    join = menu.takeJoinRequest();
    CHECK(join && join->roomId == 0 && join->level == 1);
    ui.back();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Rooms && ui.focusedItem() == 1);

    // Scoreboard: the podium, ours highlighted; BACK is the only option.
    ui.focus("rooms", 2);
    ui.confirm();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Scoreboard && menu.takeScoreboardRequest() && ui.focusedId() == "back");
    menu.setScoreboard(r, {});
    CHECK(hasText(r, "NO SCORE YET: FINISH A GAME TO ENTER THE BOARD"));
    menu.setScoreboard(r, {{"alice", 900}, {"bob", 500}});
    CHECK(hasText(r, "#1") && hasText(r, "bob  (YOU)") && !hasText(r, "NO SCORE YET: FINISH A GAME TO ENTER THE BOARD"));
    ui.confirm();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Rooms && ui.focusedItem() == 2);

    // The rules of rules.json: NEW ROOM, a level, then the rules screen. The room list tells the difficulty of each room.
    const rtype::rules::RuleSet rules = rtype::rules::RuleSet::load(RTYPE_RULES_FILE);

    menu.setRules(rules);
    CHECK(menu.ruleValues() == rules.presetValues(1));   // NORMAL
    menu.setRooms(r, {{2, 1, 0, 2}, {5, 1, 1, rtype::protocol::CUSTOM_RULES}});
    CHECK(hasText(r, "HARD") && hasText(r, "CUSTOM"));
    ui.focus("rooms", 1);
    ui.confirm();
    menu.handleUi(r);
    ui.move(1);
    ui.confirm();   // LEVEL 2
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Rules && ui.current() == "rules" && ui.focusedId() == "difficulty");
    CHECK(!menu.takeJoinRequest() && hasText(r, "<  NORMAL  >") && hasText(r, rules.rules()[0].label) && hasText(r, "FRIENDLY FIRE"));
    // The difficulty sets every rule; a rule changed by hand makes them CUSTOM.
    ui.adjust(1);
    menu.handleUi(r);
    CHECK(menu.ruleValues() == rules.presetValues(2) && hasText(r, "<  HARD  >"));
    ui.focus("rule_1");   // FRIENDLY FIRE
    ui.adjust(1);
    menu.handleUi(r);
    CHECK(menu.ruleValues()[1] == 1 && hasText(r, "CUSTOM") && hasText(r, "<  ON  >"));
    // Back: on the level picked; again on the rules, they are kept.
    ui.back();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Levels && ui.focusedItem() == 1);
    ui.confirm();
    menu.handleUi(r);
    CHECK(menu.screen() == Menu::Screen::Rules && menu.ruleValues()[1] == 1);
    ui.focus("start");
    ui.confirm();
    menu.handleUi(r);
    join = menu.takeJoinRequest();
    CHECK(join && join->roomId == 0 && join->level == 1 && join->rules == menu.ruleValues());
    return TEST_MAIN_END();
}
