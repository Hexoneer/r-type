/*
** Menu
** File description:
** Menu
*/

#ifndef MENU_HPP_
#define MENU_HPP_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "../Controls/Controls.hpp"
#include "ColorFilter.hpp"
#include "Keyboard.hpp"
#include "Registry.hpp"
#include "Ui.hpp"
#include "../../../shared/protocol/Messages.hpp"
#include "../../../shared/rules/RuleSet.hpp"

/**
 * @brief Every menu screen of the client, built on the UI module.
 *
 * Main screen (Play, Options, Quit), login screen (username, password, login,
 * create account, back), room screen (quick join, new room, scoreboard, options,
 * the open rooms with their level, back), level screen (the levels a new room can
 * play, back), rules screen (the difficulty and each rule of rules.json for the new room, start, back), pause screen over the game (resume, scoreboard, options,
 * leave game), options screen (volumes, display, color blind mode), opened from the main screen,
 * the room screen or the pause, controls screen (the key of each action), opened from the
 * options, and scoreboard screen (best scores of the
 * accounts), opened from the room screen or the pause.
 * The room list and the scores come from the server through setRooms() and setScoreboard().
 * Every screen is a screen of the UI module (ui/&lt;name&gt;.json): the menu fills it, acts on its events
 * and keeps what the rest of the client reads (requests, settings, credentials).
 */
class Menu {
    public:
        /// @brief Screen shown.
        enum class Screen {
            Main,       ///< Play, Options, Quit.
            Login,      ///< Username, password, login or create an account.
            Rooms,      ///< Quick join, new room, the open rooms.
            Levels,     ///< The levels a new room can play.
            Rules,      ///< The difficulty and the rules of a new room (rules.json).
            Pause,      ///< Drawn over the game.
            Options,    ///< Volumes, display, color blind mode.
            Controls,   ///< The key of each action.
            Scoreboard, ///< Best scores of the accounts.
            Hidden      ///< In game: only the "ESC  PAUSE" footer.
        };

        /// Number of actions whose key the player picks on the CONTROLS screen.
        static constexpr std::size_t CONTROL_COUNT = 6;
        /// Actions whose key the player picks; the arrows always move as well (the subject asks for them).
        static constexpr std::array<Action, CONTROL_COUNT> CONTROL_ACTIONS = {
            Action::MoveUp, Action::MoveDown, Action::MoveLeft, Action::MoveRight, Action::Shoot, Action::Talk};
        static_assert(CONTROL_ACTIONS[CONTROL_COUNT - 1] == Action::Talk, "applySettings() expects the talk key last");
        /// Names of these actions in the settings file.
        static constexpr std::array<const char *, CONTROL_COUNT> CONTROL_NAMES = {
            "move_up", "move_down", "move_left", "move_right", "shoot", "talk"};
        /// Default key of each of these actions.
        static constexpr std::array<Keyboard, CONTROL_COUNT> DEFAULT_KEYS = {
            Keyboard::W, Keyboard::S, Keyboard::A, Keyboard::D, Keyboard::Space, Keyboard::V};

        /// @brief Sound to play for what just happened in the menu (played by the MenuSystem).
        /// Moving and validating play the sounds of the UI theme.
        enum class Sound {
            Back,  ///< Went back to the previous screen (or closed the pause).
            Pause  ///< Opened the pause.
        };

        /// @brief What the player typed on the login screen, checked against the protocol rules.
        class Credentials {
        public:
            std::string username;          ///< Account name.
            std::string password;          ///< Password.
            bool registerAccount = false;  ///< true for CREATE ACCOUNT, false for LOGIN.
        };

        /// @brief Room picked by the player: the level only counts for a room this connection opens.
        class JoinRequest {
        public:
            uint32_t roomId;     ///< Room picked, or protocol::ANY_ROOM for a quick join.
            uint8_t level = 0;   ///< Level of a new room.
            std::vector<uint16_t> rules;   ///< Rules of a new room, one value per rule of rules.json (empty: the defaults).
        };

        /// @brief Values of the OPTIONS screen, applied by the OptionsSystem.
        class Settings {
        public:
            int musicVolume = 50;         ///< Percent.
            int soundVolume = 100;        ///< Percent.
            int voiceVolume = 100;        ///< Percent, the voices of the other players.
            bool fullscreen = false;      ///< Fullscreen instead of a window.
            std::size_t windowSize = 0;   ///< Index in the sizes given to setWindowSizes().
            ColorFilter colorFilter = ColorFilter::None;   ///< Color blind mode.
            std::array<Keyboard, CONTROL_COUNT> keys = DEFAULT_KEYS;   ///< In the order of CONTROL_ACTIONS.
        };

        /// @brief Builds the menu.
        /// @param ui The UI module that shows the screens.
        explicit Menu(Ui &ui);
        ~Menu() = default;

        /// @brief Acts on what happened on the screen (UiSystem, this tick).
        /// @param registry ECS world of the client.
        void handleUi(Registry &registry);

        /// @brief Shows the main screen.
        /// @param registry ECS world of the client.
        void showMain(Registry &registry);
        /// @brief Shows the login screen; keeps what was typed before, to fix a wrong password
        /// without typing it all again.
        /// @param registry ECS world of the client.
        /// @param status Line shown under the fields (an error...).
        void showLogin(Registry &registry, const std::string &status = "");
        /// @brief Shows the room screen.
        /// @param registry ECS world of the client.
        /// @param status Line shown under the list (an error...).
        void showRooms(Registry &registry, const std::string &status = "");
        /// @brief Shows the pause screen over the game.
        /// @param registry ECS world of the client.
        void showPause(Registry &registry);
        /// @brief Shows the options screen.
        /// @param registry ECS world of the client.
        void showOptions(Registry &registry);
        /// @brief Shows the scoreboard screen.
        /// @param registry ECS world of the client.
        void showScoreboard(Registry &registry);
        /// @brief Sets the room and level shown on the pause screen, to tell a friend where to join.
        /// @param roomId Room played, nullopt outside of a room.
        /// @param level Level played.
        void setRoom(std::optional<uint32_t> roomId, std::optional<uint8_t> level = std::nullopt)
        {
            _roomId = roomId;
            _level = level;
        }
        /// @brief Sets the name of each level, in the order of their number: the LEVEL screen and the LEVEL column.
        /// @param titles Names of the levels.
        void setLevels(std::vector<std::string> titles) { _levelTitles = std::move(titles); }
        /**
         * @brief Sets the rules a new room can be opened with (rules.json): after its level, NEW ROOM shows them.
         *
         * Without rules (never called, or a file without any), a new room opens with the defaults of the server
         * as soon as its level is picked. The values start at the first difficulty named NORMAL, else the defaults.
         *
         * @param rules The rules.
         */
        void setRules(rtype::rules::RuleSet rules);
        /// @brief The rules picked on the rules screen, kept for the next new room.
        /// @return One value per rule.
        const std::vector<uint16_t> &ruleValues() const { return _ruleValues; }
        /// @brief Hides the menu (in game).
        /// @param registry ECS world of the client.
        void hide(Registry &registry);
        /// @brief Replaces the open rooms of the room screen.
        /// @param registry ECS world of the client.
        /// @param rooms Rooms sent by the server.
        void setRooms(Registry &registry, std::vector<rtype::protocol::RoomInfo> rooms);
        /// @brief Replaces the status line of the screen.
        /// @param registry ECS world of the client.
        /// @param status The line.
        void setStatus(Registry &registry, const std::string &status);
        /// @brief Sets the best scores sent by the server, highest first.
        /// @param registry ECS world of the client.
        /// @param scores (username, score) pairs.
        void setScoreboard(Registry &registry, std::vector<rtype::protocol::ScoreEntry> scores);
        /// @brief Tells whether the scoreboard screen was just opened: ask the server for the scores, once.
        /// @return true once per opening.
        bool takeScoreboardRequest();

        /// @brief Escape: back to the previous screen, opens or closes the pause in game.
        /// @param registry ECS world of the client.
        void back(Registry &registry);
        /// @brief Sets the window sizes offered on the OPTIONS screen (those that fit the screen).
        /// @param sizes (width, height) pairs.
        void setWindowSizes(std::vector<std::pair<int, int>> sizes) { _windowSizes = std::move(sizes); }
        /// @brief Window sizes offered on the OPTIONS screen.
        /// @return (width, height) pairs.
        const std::vector<std::pair<int, int>> &windowSizes() const { return _windowSizes; }
        /// @brief The fullscreen changed without the menu (F11): shown as it is.
        /// @param registry ECS world of the client.
        /// @param fullscreen true in fullscreen.
        void setFullscreen(Registry &registry, bool fullscreen);
        /// @brief Values of the OPTIONS screen.
        /// @return The settings.
        const Settings &settings() const { return _settings; }
        /// @brief Tells whether a setting changed since the last call.
        /// @return true once per change.
        bool takeSettingsChanged();
        /// @brief Tells whether the player changed a setting since the last call: to store in the account.
        /// @return true once per change made by the player.
        bool takeSettingsToSave();
        /**
         * @brief Shows and applies the settings stored in the account, as if picked on the OPTIONS screen.
         *
         * A key that is 0 (default), unknown or reserved keeps its default; keys given twice
         * all go back to the defaults.
         *
         * @param registry ECS world of the client.
         * @param settings Settings of the account.
         */
        void applySettings(Registry &registry, const rtype::protocol::Settings &settings);
        /// @brief The OPTIONS values in the stored form.
        /// @param base Gives the fields the menu does not show.
        /// @return The settings to send to the server.
        rtype::protocol::Settings storedSettings(rtype::protocol::Settings base = {}) const;
        /// @brief Tells whether the CONTROLS screen waits for the new key of an action: the keys are for it, not for the screen.
        /// @return true while waiting.
        bool waitingKey() const { return _waitingKey.has_value(); }
        /// @brief Gives the key pressed while waiting.
        ///
        /// A reserved key (Escape, Enter, the arrows...) is refused and the screen keeps waiting;
        /// a key of another action is swapped with it.
        /// @param registry ECS world of the client.
        /// @param key The key pressed.
        void bindKey(Registry &registry, Keyboard key);
        /// @brief Stops waiting for a key, the action keeps its key.
        /// @param registry ECS world of the client.
        void cancelBinding(Registry &registry);
        /// @brief Tells whether a key cannot be given to an action: it already does something everywhere.
        /// @param key The key.
        /// @return true for a reserved key.
        static bool isReservedKey(Keyboard key);
        /// @brief Tells whether the keys changed since the last call: to give them to the InputSystem.
        /// @return true once per change.
        bool takeControlsChanged();
        /// @brief Prefills the username of the login screen (the last one that logged in).
        /// @param username Account name.
        void setUsername(const std::string &username);

        /// @brief Screen shown.
        /// @return The screen.
        Screen screen() const { return _screen; }
        /// @brief Tells whether the player is in a game: playing, paused, or on the options opened from the pause.
        /// @return true in game.
        bool inGame() const;
        /// @brief Tells whether the room screen, or a screen opened from it (levels, options, scoreboard), is shown.
        /// @return true on the room menus.
        bool onRoomsMenu() const;
        /// @brief Tells whether QUIT was picked.
        /// @return true once QUIT was picked.
        bool quitRequested() const { return _quitRequested; }
        /// @brief Room picked by the player (protocol::ANY_ROOM for a quick join), once.
        /// @return The request, or nullopt.
        std::optional<JoinRequest> takeJoinRequest();
        /// @brief Credentials submitted on the login screen, once.
        ///
        /// The screen stays until the server answers: showRooms() on success, setStatus() with the error otherwise.
        /// @return The credentials, or nullopt.
        std::optional<Credentials> takeCredentials();
        /// @brief Tells whether LEAVE GAME was picked on the pause screen, once.
        /// @return true once per pick.
        bool takeLeaveRequest();
        /// @brief Sounds asked since the last call.
        /// @return The sounds, in order.
        std::vector<Sound> takeSounds();

    private:
        enum class Kind { Play, Quit, Username, Password, Login, Register, QuickJoin, NewRoom, Room, Back,
                          Resume, Leave, Options, MusicVolume, SoundVolume, Display, WindowSize, Scoreboard, Level,
                          Colorblind, Controls, Bind, ResetControls, VoiceVolume, Difficulty, Rule, Start };

        // What can be picked on the screen, in the order of the screen.
        class Option {
        public:
            Kind kind;
            uint32_t roomId = 0;
            uint8_t players = 0;
            uint8_t level = 0;   // of the room (Room), or the one to open (Level)
            std::size_t control = 0;   // index in CONTROL_ACTIONS (Bind), or in the rules (Rule)
            uint8_t preset = 0;        // difficulty of the room (Room): index in the presets, or CUSTOM_RULES
        };

        void show(Registry &registry, Screen screen, const std::string &status);
        void buildOptions();
        // What a validated option does.
        void activate(Registry &registry, const Option &option);
        void changeSetting(Registry &registry, const std::string &id, int value);
        void submit(Registry &registry, bool registerAccount);
        void selectKind(Kind kind);
        std::optional<uint32_t> freeRoomId() const;
        std::string levelTitle(uint8_t level) const;

        // Fills the screen of the UI module and shows it.
        void render(Registry &registry);
        void fillRooms();
        void fillLevels();
        void fillScores();
        void fillControls();
        void fillRules();
        // The id of the choice of a rule in ui/rules.json: "rule_0"...
        static std::string ruleId(std::size_t rule);
        // The values of the rules changed from the rules screen.
        void changeRule(Registry &registry, const std::string &id, int value);
        // The lists whose rows are options (rooms, levels, bindings).
        static bool isRowList(const std::string &id);
        // The option under the cursor of the UI, and the other way around.
        std::optional<std::size_t> optionOf(const std::string &id, int item) const;
        void focusOption(std::size_t index);
        // The action name of an option in ui/*.json.
        static const char *actionOf(Kind kind);

        Ui &_ui;
        Screen _screen = Screen::Hidden;
        std::vector<Option> _options;
        std::size_t _selected = 0;
        bool _focusPending = true;   // show the selected option, not the one of the UI
        std::vector<rtype::protocol::RoomInfo> _rooms;
        std::string _status;
        bool _quitRequested = false;
        std::optional<JoinRequest> _joinRequest;
        std::string _username;
        std::string _password;
        std::optional<Credentials> _credentials;
        bool _leaveRequested = false;
        std::optional<uint32_t> _roomId;
        std::optional<uint8_t> _level;
        std::vector<std::string> _levelTitles;
        rtype::rules::RuleSet _ruleSet;
        std::vector<uint16_t> _ruleValues;   // of the next new room
        uint8_t _newLevel = 0;               // the level picked for it
        std::vector<Sound> _sounds;
        Settings _settings;
        bool _settingsChanged = false;
        bool _settingsToSave = false;
        std::vector<std::pair<int, int>> _windowSizes;
        Screen _optionsFrom = Screen::Main;   // where BACK goes from the options
        Screen _scoreboardFrom = Screen::Rooms;   // where BACK goes from the scoreboard
        std::vector<rtype::protocol::ScoreEntry> _scores;
        bool _scoresLoaded = false;   // an answer came: an empty list means nobody scored yet
        bool _scoreboardRequested = false;
        std::optional<std::size_t> _waitingKey;   // the control whose key is awaited
        bool _controlsChanged = true;             // the first call gives the keys to the InputSystem
};

#endif /* !MENU_HPP_ */
