/*
** Exception
** File description:
** Exception
*/

#ifndef EXCEPTION_HPP_
#define EXCEPTION_HPP_

#include <exception>
#include <string>

/**
 * @brief Base of every error raised by the server. main() catches it, prints it and
 * exits with 84.
 */
class Exception : public std::exception {
    public:
        /// @brief Builds the error.
        /// @param msg Message shown to the user.
        explicit Exception(const std::string &msg) : _msg(msg) {}
        /// @brief Message of the error.
        /// @return The message.
        const char *what() const noexcept override { return _msg.c_str(); }

    protected:
        std::string _msg;
};

/// @brief Wrong command line (invalid port, too many arguments).
class ArgumentException : public Exception {
    public:
        /// @brief Builds the error, prefixed with "Arguments: ".
        /// @param msg What is wrong.
        explicit ArgumentException(const std::string &msg)
            : Exception("Arguments: " + msg) {}
};

/// @brief The network cannot be started (port already in use, thread creation).
class NetworkException : public Exception {
    public:
        /// @brief Builds the error, prefixed with "Network: ".
        /// @param msg What is wrong.
        explicit NetworkException(const std::string &msg)
            : Exception("Network: " + msg) {}
};

/// @brief The account store is unusable (corrupted accounts file, invalid password).
class AccountException : public Exception {
    public:
        /// @brief Builds the error, prefixed with "Accounts: ".
        /// @param msg What is wrong.
        explicit AccountException(const std::string &msg)
            : Exception("Accounts: " + msg) {}
};

#endif /* !EXCEPTION_HPP_ */
