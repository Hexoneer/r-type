/*
** Exception
** File description:
** Exception
*/

#ifndef EXCEPTION_HPP_
#define EXCEPTION_HPP_

#include <exception>
#include <string>

/// @brief Base of every error raised by the client.
class Exception : public std::exception {
    public:
        /// @brief Builds the error.
        /// @param msg Message shown to the user.
        explicit Exception(const std::string &msg) : _msg(msg) {}
        /// @brief Message of the error.
        /// @return The message.
        const char *what() const noexcept override { return _msg.c_str(); }

    protected:
        std::string _msg;   ///< Message of the error.
};

/// @brief The client cannot start (the window cannot be opened...).
class CoreException : public Exception {
    public:
        /// @brief Builds the error, prefixed with "Core: ".
        /// @param msg What is wrong.
        explicit CoreException(const std::string &msg)
            : Exception("Core: " + msg) {}
};

#endif /* !EXCEPTION_HPP_ */
