/*
** R-Type
** File description:
** RuleSet
*/

#include "RuleSet.hpp"
#include "protocol/Messages.hpp"

#include <algorithm>
#include <fstream>
#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace rtype::rules {

    namespace {
        constexpr int MAX_VALUE = std::numeric_limits<uint16_t>::max();

        Rule readRule(const nlohmann::json &json)
        {
            Rule rule;

            rule.name = json.at("name").get<std::string>();
            rule.label = json.value("label", rule.name);
            if (json.contains("choices")) {
                rule.texts = json["choices"].get<std::vector<std::string>>();
                for (std::size_t i = 0; i < rule.texts.size(); ++i)
                    rule.values.push_back(static_cast<uint16_t>(i));
            } else {
                const int min = json.at("min").get<int>();
                const int max = json.at("max").get<int>();
                const int step = json.value("step", 1);
                const std::string suffix = json.value("suffix", "");

                if (min < 0 || max > MAX_VALUE || min > max || step <= 0)
                    throw std::runtime_error("rule \"" + rule.name + "\": needs 0 <= min <= max <= 65535 and a step above 0");
                for (int value = min; value <= max; value += step) {
                    rule.values.push_back(static_cast<uint16_t>(value));
                    rule.texts.push_back(std::to_string(value) + suffix);
                }
            }
            if (rule.values.empty())
                throw std::runtime_error("rule \"" + rule.name + "\": no value");
            const int def = json.value("default", static_cast<int>(rule.values.front()));

            if (def < 0 || def > MAX_VALUE || !rule.indexOf(static_cast<uint16_t>(def)))
                throw std::runtime_error("rule \"" + rule.name + "\": its default " + std::to_string(def) + " is not one of its values");
            rule.defaultValue = static_cast<uint16_t>(def);
            return rule;
        }
    }

    std::optional<std::size_t> Rule::indexOf(uint16_t value) const
    {
        auto it = std::find(values.begin(), values.end(), value);

        return it == values.end() ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(it - values.begin()));
    }

    RuleSet RuleSet::load(const std::string &path)
    {
        std::ifstream file(path);

        if (!file)
            throw std::runtime_error(path + ": cannot open the rules");
        RuleSet set;

        try {
            const nlohmann::json root = nlohmann::json::parse(file);

            for (const nlohmann::json &json : root.at("rules")) {
                Rule rule = readRule(json);
                const bool twice = std::any_of(set._rules.begin(), set._rules.end(),
                    [&rule](const Rule &other) { return other.name == rule.name; });

                if (twice)
                    throw std::runtime_error("rule \"" + rule.name + "\" given twice");
                set._rules.push_back(std::move(rule));
            }
            for (const nlohmann::json &json : root.value("presets", nlohmann::json::array())) {
                Preset preset;

                preset.name = json.at("name").get<std::string>();
                // Kept in a variable: items() of a temporary would outlive it.
                const nlohmann::json values = json.value("values", nlohmann::json::object());

                for (const auto &[name, value] : values.items()) {
                    auto rule = std::find_if(set._rules.begin(), set._rules.end(), [&name](const Rule &r) { return r.name == name; });
                    const int number = value.get<int>();

                    if (rule == set._rules.end())
                        throw std::runtime_error("preset \"" + preset.name + "\": no rule \"" + name + "\"");
                    if (number < 0 || number > MAX_VALUE || !rule->indexOf(static_cast<uint16_t>(number)))
                        throw std::runtime_error("preset \"" + preset.name + "\": " + std::to_string(number)
                                                 + " is not a value of \"" + name + "\"");
                    preset.values[name] = static_cast<uint16_t>(number);
                }
                set._presets.push_back(std::move(preset));
            }
        } catch (const std::exception &e) {
            throw std::runtime_error(path + ": " + e.what());
        }
        if (set._rules.size() > protocol::MAX_RULES)
            throw std::runtime_error(path + ": more than " + std::to_string(protocol::MAX_RULES) + " rules");
        if (set._presets.size() > protocol::MAX_PRESETS)
            throw std::runtime_error(path + ": more than " + std::to_string(protocol::MAX_PRESETS) + " presets");
        return set;
    }

    std::vector<uint16_t> RuleSet::defaults() const
    {
        std::vector<uint16_t> values;

        for (const Rule &rule : _rules)
            values.push_back(rule.defaultValue);
        return values;
    }

    std::vector<uint16_t> RuleSet::presetValues(std::size_t preset) const
    {
        std::vector<uint16_t> values = defaults();

        if (preset >= _presets.size())
            return values;
        for (std::size_t i = 0; i < _rules.size(); ++i) {
            auto it = _presets[preset].values.find(_rules[i].name);

            if (it != _presets[preset].values.end())
                values[i] = it->second;
        }
        return values;
    }

    std::vector<uint16_t> RuleSet::sanitize(const std::vector<uint16_t> &values) const
    {
        std::vector<uint16_t> out = defaults();

        for (std::size_t i = 0; i < _rules.size() && i < values.size(); ++i)
            if (_rules[i].indexOf(values[i]))
                out[i] = values[i];
        return out;
    }

    std::optional<std::size_t> RuleSet::presetOf(const std::vector<uint16_t> &values) const
    {
        for (std::size_t i = 0; i < _presets.size(); ++i)
            if (presetValues(i) == values)
                return i;
        return std::nullopt;
    }

    uint8_t RuleSet::presetByte(const std::vector<uint16_t> &values) const
    {
        const std::optional<std::size_t> preset = presetOf(values);

        return preset ? static_cast<uint8_t>(*preset) : protocol::CUSTOM_RULES;
    }

    std::unordered_map<std::string, int> RuleSet::named(const std::vector<uint16_t> &values) const
    {
        std::unordered_map<std::string, int> out;
        const std::vector<uint16_t> valid = sanitize(values);

        for (std::size_t i = 0; i < _rules.size(); ++i)
            out[_rules[i].name] = valid[i];
        return out;
    }

    std::string RuleSet::describe(const std::vector<uint16_t> &values) const
    {
        const std::vector<uint16_t> valid = sanitize(values);
        const std::optional<std::size_t> preset = presetOf(valid);

        if (preset)
            return _presets[*preset].name;
        std::string line = "CUSTOM (";

        for (std::size_t i = 0; i < _rules.size(); ++i)
            line += (i ? ", " : "") + _rules[i].name + " " + _rules[i].texts[*_rules[i].indexOf(valid[i])];
        return line + ")";
    }

    std::string RuleSet::presetName(uint8_t preset) const
    {
        return preset < _presets.size() ? _presets[preset].name : "CUSTOM";
    }
}
