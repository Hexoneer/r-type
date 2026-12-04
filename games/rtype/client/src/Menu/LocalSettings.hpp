/*
** R-Type
** File description:
** LocalSettings
*/

#ifndef LOCALSETTINGS_HPP_
#define LOCALSETTINGS_HPP_

#include <optional>
#include <string>
#include "../../../shared/protocol/Messages.hpp"

/**
 * @brief What the client keeps between two launches, in a JSON file next to it: the OPTIONS
 * values and the last username that logged in.
 *
 * Before a login they are the only copy; after it, the account settings replace them and
 * the file follows the account.
 */
namespace LocalSettings {
    /// @brief Content of the file.
    class Data {
    public:
        /// @brief Compares two contents field by field.
        /// @return true if every field is equal.
        bool operator==(const Data &) const = default;

        std::optional<rtype::protocol::Settings> settings;   ///< None until the first save.
        std::string username;                                ///< Empty until the first login.
    };

    /// @brief Reads the file; a missing or broken file gives empty data: the defaults of the menu stay.
    /// @param path Path of the file.
    /// @return The content.
    Data load(const std::string &path);
    /// @brief Writes the file, in a temporary file first, so a crash never leaves half a file.
    /// @param path Path of the file.
    /// @param data Content to write.
    /// @return false on failure.
    bool save(const std::string &path, const Data &data);
}

#endif /* !LOCALSETTINGS_HPP_ */
