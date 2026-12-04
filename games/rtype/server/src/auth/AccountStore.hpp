/*
** AccountStore
** File description:
** AccountStore
*/

#pragma once

#include "../../../shared/protocol/Messages.hpp"
#include "../../../shared/protocol/ProtocolError.hpp"
#include <map>
#include <optional>
#include <string>
#include <picosha2.h>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>

namespace rtype::server {

    constexpr std::size_t SHA256_HEX_LENGTH = 64;   ///< Characters of a SHA-256 hash written in hexadecimal.
    constexpr std::size_t SALT_BYTES = 16;          ///< Random bytes of the salt of a password.

    /**
     * @brief Accounts of the players, kept in a JSON file: name, salted SHA-256 hash of the
     * password, ban, admin flag, best score and settings.
     *
     * Only used by the network thread.
     */
    class AccountStore {
        public:
            /// @brief Builds an empty store; load() reads the file.
            /// @param path Path of the JSON database.
            explicit AccountStore(std::string path);

            /// @brief Reads the database; a missing file starts with no account.
            /// @throws std::runtime_error If the file is not valid JSON or has a wrong structure.
            void load();
            /// @brief Creates an account and writes the database.
            /// @param username Account name.
            /// @param password Password, stored salted and hashed.
            /// @return Ok, NameTaken, InvalidName or InvalidPassword.
            rtype::protocol::AuthResult registerAccount(const std::string &username, const std::string &password);
            /// @brief Checks a login.
            /// @param username Account name.
            /// @param password Password typed.
            /// @return Ok, UnknownUser, WrongPassword or Banned.
            rtype::protocol::AuthResult checkLogin(const std::string &username, const std::string &password) const;
            /// @brief Bans an account and writes the database.
            /// @param username Account name.
            /// @return false for an unknown account.
            bool ban(const std::string &username);
            /// @brief Lifts the ban of an account and writes the database.
            /// @param username Account name.
            /// @return false for an unknown account.
            bool unban(const std::string &username);

            /**
             * @brief Tells whether the account has `"admin": true` in the database.
             *
             * The flag is only written by hand in the file: nothing in the server grants it.
             *
             * @param username Account name.
             * @return true for an admin account.
             */
            bool isAdmin(const std::string &username) const;

            /**
             * @brief Keeps the score if it beats the best score of the account.
             *
             * The database is only written for a new record, not after every game.
             *
             * @param username Account name.
             * @param score Score of the game.
             * @return true if it is a new record, false for an unknown account or a lower score.
             */
            bool submitScore(const std::string &username, uint32_t score);

            /**
             * @brief Best scores of the accounts that are not banned and scored at least once:
             * highest first, then by username for the same score.
             *
             * @param count Number of entries kept at most.
             * @return (username, score) pairs.
             */
            std::vector<std::pair<std::string, uint32_t>> topScores(std::size_t count) const;

            /**
             * @brief Stores the settings of the account. The server never uses them.
             *
             * The database is only written when they change: a resent or
             * repeated SettingsSave costs nothing.
             *
             * @param username Account name.
             * @param settings Settings to store.
             * @return true if they were stored, false for an unknown account,
             * invalid settings or the same settings as before.
             */
            bool setSettings(const std::string &username, const rtype::protocol::Settings &settings);

            /**
             * @brief Settings stored in an account.
             *
             * @param username Account name.
             * @return The settings of the account, nullopt if it never saved any or is unknown.
             */
            std::optional<rtype::protocol::Settings> getSettings(const std::string &username) const;

        private:
            void save() const;
            static std::string makeSalt();
            static std::string hash(const std::string &salt, const std::string &password);

            class Account {
                public:
                    std::string salt;
                    std::string hash;
                    bool banned = false;
                    bool admin = false;
                    uint32_t bestScore = 0;
                    std::optional<rtype::protocol::Settings> settings{};   ///< Empty until the first SettingsSave.
            };

            std::string _path;
            std::map<std::string, Account> _accounts;
    };
}
