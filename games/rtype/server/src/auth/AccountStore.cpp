/*
** AccountStore
** File description:
** AccountStore
*/

#include "AccountStore.hpp"
#include "../Log.hpp"

namespace rtype::server {

    namespace {

        bool isValidUsername(const std::string &username)
        {
            if (username.size() < protocol::MIN_USERNAME_LENGTH || username.size() > protocol::MAX_USERNAME_LENGTH)
                return false;
            return std::all_of(username.begin(), username.end(), protocol::isValidUsernameChar);
        }

        std::optional<protocol::Settings> readSettings(const nlohmann::json &entry)
        {
            auto isByte = [&entry](const char *key) {
                return entry.contains(key) && entry[key].is_number_unsigned() && entry[key].get<uint64_t>() <= UINT8_MAX;
            };
            auto isU16 = [&entry](const char *key) {
                return entry.contains(key) && entry[key].is_number_unsigned() && entry[key].get<uint64_t>() <= UINT16_MAX;
            };

            if (!entry.is_object() || !isByte("master_volume") || !isByte("music_volume") || !isByte("effects_volume")
                || !isU16("width") || !isU16("height") || !entry.contains("fullscreen") || !entry["fullscreen"].is_boolean())
                return std::nullopt;

            protocol::Settings settings;
            settings.masterVolume = entry["master_volume"].get<uint8_t>();
            settings.musicVolume = entry["music_volume"].get<uint8_t>();
            settings.effectsVolume = entry["effects_volume"].get<uint8_t>();
            settings.width = entry["width"].get<uint16_t>();
            settings.height = entry["height"].get<uint16_t>();
            settings.fullscreen = entry["fullscreen"].get<bool>();
            // Saved before the color blind mode and the keys: their defaults.
            if (entry.contains("colorblind")) {
                if (!isByte("colorblind"))
                    return std::nullopt;
                settings.colorblind = entry["colorblind"].get<uint8_t>();
            }
            if (entry.contains("keys")) {
                const nlohmann::json &keys = entry["keys"];

                // One key less: saved before the talk key, which keeps its default.
                if (!keys.is_array() || (keys.size() != settings.keys.size() && keys.size() != settings.keys.size() - 1))
                    return std::nullopt;
                for (std::size_t i = 0; i < keys.size(); ++i) {
                    if (!keys[i].is_number_unsigned() || keys[i].get<uint64_t>() > UINT16_MAX)
                        return std::nullopt;
                    settings.keys[i] = keys[i].get<uint16_t>();
                }
            }
            // Saved before the voice volume: its default.
            if (entry.contains("voice_volume")) {
                if (!isByte("voice_volume"))
                    return std::nullopt;
                settings.voiceVolume = entry["voice_volume"].get<uint8_t>();
            }
            if (!protocol::isValidSettings(settings))
                return std::nullopt;
            return settings;
        }

        bool isHex(const std::string &text)
        {
            return std::all_of(text.begin(), text.end(), [](char c) {
                return std::isxdigit(static_cast<unsigned char>(c)) != 0;
            });
        }
    }

    AccountStore::AccountStore(std::string path) : _path(std::move(path))
    {
    }

    void AccountStore::load()
    {
        std::ifstream file(_path);

        _accounts.clear();
        if (!file) {
            LogLine() << "[accounts] " << _path << " not found, starting with no account";
            return;
        }
        std::stringstream content;
        content << file.rdbuf();

        nlohmann::json root;
        try {
            root = nlohmann::json::parse(content.str());
        } catch (const nlohmann::json::parse_error &e) {
            throw std::runtime_error(_path + ": invalid JSON: " + e.what());
        }
        if (!root.is_object() || !root.contains("accounts") || !root["accounts"].is_array())
            throw std::runtime_error(_path + ": expected an object with an \"accounts\" array");

        for (const nlohmann::json &entry : root["accounts"]) {
            if (!entry.is_object()
                || !entry.contains("username") || !entry["username"].is_string()
                || !entry.contains("salt") || !entry["salt"].is_string()
                || !entry.contains("hash") || !entry["hash"].is_string()) {
                LogLine(LogLine::Level::Error) << "[accounts] " << _path << ": skipped an account without string \"username\", \"salt\" and \"hash\"";
                continue;
            }
            const std::string username = entry["username"];
            const std::string salt = entry["salt"];
            const std::string hash = entry["hash"];

            if (!isValidUsername(username)) {
                LogLine(LogLine::Level::Error) << "[accounts] " << _path << ": skipped invalid username \"" << username << "\"";
                continue;
            }
            if (salt.empty() || !isHex(salt) || hash.size() != SHA256_HEX_LENGTH || !isHex(hash)) {
                LogLine(LogLine::Level::Error) << "[accounts] " << _path << ": skipped \"" << username << "\": invalid salt or hash";
                continue;
            }
            if (_accounts.count(username)) {
                LogLine(LogLine::Level::Error) << "[accounts] " << _path << ": skipped duplicate \"" << username << "\"";
                continue;
            }
            bool banned = false;
            if (entry.contains("banned")) {
                if (entry["banned"].is_boolean())
                    banned = entry["banned"];
                else
                    LogLine(LogLine::Level::Error) << "[accounts] " << _path << ": \"" << username << "\": \"banned\" is not a boolean, ignored";
            }
            bool admin = false;
            if (entry.contains("admin")) {
                if (entry["admin"].is_boolean())
                    admin = entry["admin"];
                else
                    std::cerr << "[accounts] " << _path << ": \"" << username << "\": \"admin\" is not a boolean, ignored" << std::endl;
            }
            uint32_t bestScore = 0;
            if (entry.contains("best_score")) {
                if (entry["best_score"].is_number_unsigned() && entry["best_score"].get<uint64_t>() <= UINT32_MAX)
                    bestScore = entry["best_score"].get<uint32_t>();
                else
                    LogLine(LogLine::Level::Error) << "[accounts] " << _path << ": \"" << username << "\": \"best_score\" is not a valid score, ignored";
            }
            // Accounts written before the settings have none: they stay empty.
            std::optional<protocol::Settings> settings;
            if (entry.contains("settings")) {
                settings = readSettings(entry["settings"]);
                if (!settings)
                    LogLine(LogLine::Level::Error) << "[accounts] " << _path << ": \"" << username << "\": invalid \"settings\", ignored";
            }
            _accounts[username] = Account{salt, hash, banned, admin, bestScore, settings};
        }
        LogLine() << "[accounts] " << _accounts.size() << " account(s) loaded from " << _path;
    }

    protocol::AuthResult AccountStore::registerAccount(const std::string &username, const std::string &password)
    {
        if (!isValidUsername(username))
            return protocol::AuthResult::InvalidName;
        if (password.size() < protocol::MIN_PASSWORD_LENGTH || password.size() > protocol::MAX_PASSWORD_LENGTH)
            return protocol::AuthResult::InvalidPassword;
        if (_accounts.count(username))
            return protocol::AuthResult::NameTaken;

        const std::string salt = makeSalt();

        _accounts[username] = Account{salt, hash(salt, password)};
        save();
        LogLine() << "[accounts] registered \"" << username << "\"";
        return protocol::AuthResult::Ok;
    }

    rtype::protocol::AuthResult AccountStore::checkLogin(const std::string &username, const std::string &password) const
    {
        const auto it = _accounts.find(username);
        if (it == _accounts.end())
            return protocol::AuthResult::UnknownUser;

        const Account &account = it->second;
        if (hash(account.salt, password) != account.hash)
            return protocol::AuthResult::WrongPassword;
        // Checked after the password: only the owner of the account learns it is banned.
        if (account.banned)
            return protocol::AuthResult::Banned;

        return protocol::AuthResult::Ok;
    }

    bool AccountStore::ban(const std::string &username)
    {
        const auto it = _accounts.find(username);
        if (it == _accounts.end())
            return false;

        it->second.banned = true;
        save();
        LogLine() << "[accounts] banned \"" << username << "\"";
        return true;
    }

    bool AccountStore::unban(const std::string &username)
    {
        const auto it = _accounts.find(username);
        if (it == _accounts.end())
            return false;

        it->second.banned = false;
        save();
        LogLine() << "[accounts] unbanned \"" << username << "\"";
        return true;
    }

    bool AccountStore::isAdmin(const std::string &username) const
    {
        const auto it = _accounts.find(username);

        return it != _accounts.end() && it->second.admin;
    }

    bool AccountStore::submitScore(const std::string &username, uint32_t score)
    {
        const auto it = _accounts.find(username);
        if (it == _accounts.end() || score <= it->second.bestScore)
            return false;

        it->second.bestScore = score;
        save();
        LogLine() << "[accounts] new record for \"" << username << "\": " << score;
        return true;
    }

    std::vector<std::pair<std::string, uint32_t>> AccountStore::topScores(std::size_t count) const
    {
        std::vector<std::pair<std::string, uint32_t>> scores;

        for (const auto &[username, account] : _accounts) {
            if (!account.banned && account.bestScore > 0)
                scores.emplace_back(username, account.bestScore);
        }
        // Same score: by username, so that the order does not change between two requests.
        std::sort(scores.begin(), scores.end(), [](const auto &a, const auto &b) {
            if (a.second != b.second)
                return a.second > b.second;
            return a.first < b.first;
        });
        if (scores.size() > count)
            scores.resize(count);
        return scores;
    }

    bool AccountStore::setSettings(const std::string &username, const protocol::Settings &settings)
    {
        const auto it = _accounts.find(username);
        if (it == _accounts.end() || !protocol::isValidSettings(settings) || it->second.settings == settings)
            return false;

        it->second.settings = settings;
        save();
        LogLine() << "[accounts] settings saved for \"" << username << "\"";
        return true;
    }

    std::optional<protocol::Settings> AccountStore::getSettings(const std::string &username) const
    {
        const auto it = _accounts.find(username);

        if (it == _accounts.end())
            return std::nullopt;
        return it->second.settings;
    }

    void AccountStore::save() const
    {
        nlohmann::json root;

        root["accounts"] = nlohmann::json::array();
        for (const auto &[username, account] : _accounts) {
            nlohmann::json entry = {{"username", username}, {"salt", account.salt}, {"hash", account.hash}, {"banned", account.banned}, {"admin", account.admin}, {"best_score", account.bestScore}};

            if (account.settings) {
                const protocol::Settings &settings = *account.settings;

                entry["settings"] = {{"master_volume", settings.masterVolume}, {"music_volume", settings.musicVolume},
                    {"effects_volume", settings.effectsVolume}, {"width", settings.width}, {"height", settings.height},
                    {"fullscreen", settings.fullscreen}, {"colorblind", settings.colorblind}, {"keys", settings.keys},
                    {"voice_volume", settings.voiceVolume}};
            }
            root["accounts"].push_back(std::move(entry));
        }

        const std::string tmpPath = _path + ".tmp";
        {
            std::ofstream file(tmpPath, std::ios::trunc);

            if (!file) {
                LogLine(LogLine::Level::Error) << "[accounts] cannot write " << tmpPath << ", accounts not saved";
                return;
            }
            file << root.dump(4) << std::endl;
            if (!file) {
                LogLine(LogLine::Level::Error) << "[accounts] error while writing " << tmpPath << ", accounts not saved";
                return;
            }
        }
        std::error_code ec;
        std::filesystem::rename(tmpPath, _path, ec);
        if (ec)
            LogLine(LogLine::Level::Error) << "[accounts] cannot replace " << _path << ": " << ec.message();
    }

    std::string AccountStore::makeSalt()
    {
        std::random_device random;
        std::ostringstream out;

        for (std::size_t i = 0; i < SALT_BYTES; i++) {
            const unsigned int byte = random() % 256;

            out << std::hex << std::setw(2) << std::setfill('0') << byte;
        }
        return out.str();
    }

    std::string AccountStore::hash(const std::string &salt, const std::string &password)
    {
        return picosha2::hash256_hex_string(salt + password);
    }
}