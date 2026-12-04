/*
** R-Type
** File description:
** RuleSet
*/

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace rtype::rules {

    /// Rules of a room read by the client and the server: rules.json, in the game folder.
    inline constexpr const char *RULES_FILE = "rules.json";

    /**
     * @brief One rule of rules.json: a name read by the scripts (game.rule("lives")) and the values it can take.
     *
     * A rule is either a choice ("choices": ["OFF", "ON"], values 0, 1...) or a number from "min" to "max" by "step"
     * (shown with its "suffix", "%").
     */
    class Rule {
    public:
        std::string name;    ///< Read by the scripts: game.rule(name).
        std::string label;   ///< Shown on the rules screen of the client.
        std::vector<uint16_t> values;   ///< The values it can take, in order.
        std::vector<std::string> texts; ///< How each value is shown ("ON", "150%"), in the same order.
        uint16_t defaultValue = 0;      ///< Its value when nothing else is asked; one of values.

        /// @brief Index of a value in values.
        /// @param value A value.
        /// @return Its index, nullopt if the rule cannot take it.
        std::optional<std::size_t> indexOf(uint16_t value) const;
    };

    /// @brief A difficulty of rules.json ("presets"): a name, and the rules it changes from their defaults.
    class Preset {
    public:
        std::string name;                                   ///< "EASY", "NORMAL", "HARD".
        std::unordered_map<std::string, uint16_t> values;   ///< Rule name -> its value; the others keep their default.
    };

    /**
     * @brief Every rule a room can be opened with, and the difficulties (presets) that set several at once.
     *
     * The values of a room travel as a list in the order of the rules (ConnectMsg::rules): the same rules.json
     * on the client and the server gives them their meaning.
     */
    class RuleSet {
    public:
        /**
         * @brief Reads a rules.json.
         *
         * @param path Path of the file.
         * @return The rules.
         * @throws std::runtime_error Naming the file and what is wrong: unreadable, a rule without values,
         * a default or a preset value the rule cannot take, an unknown rule in a preset, too many rules or presets.
         */
        static RuleSet load(const std::string &path);

        /// @brief The rules, in the order of the file.
        /// @return The rules.
        const std::vector<Rule> &rules() const { return _rules; }
        /// @brief The difficulties, in the order of the file.
        /// @return The presets.
        const std::vector<Preset> &presets() const { return _presets; }

        /// @brief The default value of every rule.
        /// @return One value per rule.
        std::vector<uint16_t> defaults() const;
        /// @brief The values of a difficulty: its own, the defaults for the other rules.
        /// @param preset Index in presets().
        /// @return One value per rule (the defaults for an unknown index).
        std::vector<uint16_t> presetValues(std::size_t preset) const;
        /// @brief The values sent by a client made valid: a missing or impossible value takes the default.
        /// @param values Values in the order of the rules (extra ones are dropped).
        /// @return One valid value per rule.
        std::vector<uint16_t> sanitize(const std::vector<uint16_t> &values) const;
        /// @brief The difficulty these values are.
        /// @param values One value per rule.
        /// @return Its index in presets(), nullopt for a custom set of rules.
        std::optional<std::size_t> presetOf(const std::vector<uint16_t> &values) const;
        /// @brief The difficulty these values are, as sent in a RoomInfo.
        /// @param values One value per rule.
        /// @return Its index in presets(), or protocol::CUSTOM_RULES.
        uint8_t presetByte(const std::vector<uint16_t> &values) const;
        /// @brief The values by rule name, as the scripts read them.
        /// @param values One value per rule.
        /// @return Name -> value.
        std::unordered_map<std::string, int> named(const std::vector<uint16_t> &values) const;
        /// @brief The values for the logs: "HARD" or "CUSTOM (lives 5, friendly_fire ON...)".
        /// @param values One value per rule.
        /// @return The line.
        std::string describe(const std::vector<uint16_t> &values) const;
        /// @brief Name of a difficulty shown to the players.
        /// @param preset Index in presets(), or protocol::CUSTOM_RULES.
        /// @return Its name, "CUSTOM" for the custom rules.
        std::string presetName(uint8_t preset) const;

    private:
        std::vector<Rule> _rules;
        std::vector<Preset> _presets;
    };
}
