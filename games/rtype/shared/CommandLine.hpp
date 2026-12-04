/*
** R-Type
** File description:
** CommandLine
*/

#pragma once

#include <charconv>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace rtype {
    inline constexpr const char *DEFAULT_HOST = "127.0.0.1";   ///< Server the client joins without -h.
    inline constexpr uint16_t DEFAULT_PORT = 4242;             ///< UDP port without -p.

    /// @brief Usage of r-type_server, printed by --help.
    inline constexpr const char *SERVER_USAGE =
        "usage: ./r-type_server [-p <port>] [--cli]\n"
        "  -p <port>  UDP port to listen on, 1 to 65535 (default: 4242)\n"
        "  --cli      command line only, no admin panel window (--nogui works too); the server commands are\n"
        "             typed in the terminal (help lists them). Used by itself when there is no display\n"
        "  --help     shows this help\n"
        "The port alone also works: ./r-type_server 4242";

    /// @brief Usage of r-type_client, printed by --help.
    inline constexpr const char *CLIENT_USAGE =
        "usage: ./r-type_client [-h <host>] [-p <port>]\n"
        "  -h <host>  address or name of the server (default: 127.0.0.1)\n"
        "  -p <port>  UDP port of the server, 1 to 65535 (default: 4242)\n"
        "  --help     shows this help\n"
        "The host and the port alone also work: ./r-type_client 127.0.0.1 4242";

    /// @brief A wrong command line: the message says what, the binary prints it with its usage.
    class CommandLineError : public std::runtime_error {
        public:
            /// @brief Builds the error.
            /// @param message What is wrong.
            explicit CommandLineError(const std::string &message) : std::runtime_error(message) {}
    };

    /// @brief What the command line of the server asks for.
    class ServerArguments {
        public:
            uint16_t port = DEFAULT_PORT;   ///< UDP port to listen on.
            bool gui = true;                ///< false with --cli (or --nogui).
            bool help = false;              ///< --help: print the usage and stop.
    };

    /// @brief What the command line of the client asks for.
    class ClientArguments {
        public:
            std::string host = DEFAULT_HOST;   ///< Server to join.
            uint16_t port = DEFAULT_PORT;      ///< Its UDP port.
            bool help = false;                 ///< --help: print the usage and stop.
    };

    /**
     * @brief Reads a port: digits only, between 1 and 65535.
     *
     * @param text The argument.
     * @return The port.
     * @throws CommandLineError For anything else.
     */
    inline uint16_t parsePort(const std::string &text)
    {
        unsigned long value = 0;
        const char *end = text.data() + text.size();
        auto [ptr, ec] = std::from_chars(text.data(), end, value);

        if (text.empty() || ec != std::errc() || ptr != end || value < 1 || value > 65535)
            throw CommandLineError("invalid port '" + text + "' (expected a number between 1 and 65535)");
        return static_cast<uint16_t>(value);
    }

    namespace detail {
        /// @brief The value after an option (-p 4242): the next argument, which must exist.
        inline const std::string &valueOf(const std::vector<std::string> &args, std::size_t &i)
        {
            if (i + 1 >= args.size())
                throw CommandLineError("missing value after " + args[i]);
            return args[++i];
        }
    }

    /**
     * @brief Reads the command line of the server: [-p <port>] [--cli | --nogui] [--help], or the port alone.
     *
     * @param args The arguments, without the name of the binary.
     * @return What they ask for.
     * @throws CommandLineError For an unknown option, a missing or wrong value, or a port given twice.
     */
    inline ServerArguments parseServerArguments(const std::vector<std::string> &args)
    {
        ServerArguments out;
        bool portGiven = false;
        auto setPort = [&](const std::string &text) {
            if (portGiven)
                throw CommandLineError("the port is given twice");
            out.port = parsePort(text);
            portGiven = true;
        };

        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string &arg = args[i];

            if (arg == "--cli" || arg == "--nogui")
                out.gui = false;
            else if (arg == "--help")
                out.help = true;
            else if (arg == "-p")
                setPort(detail::valueOf(args, i));
            else if (!arg.empty() && arg[0] == '-')
                throw CommandLineError("unknown option " + arg);
            else
                setPort(arg);
        }
        return out;
    }

    /**
     * @brief Reads the command line of the client: [-h <host>] [-p <port>] [--help], or the host then the port alone.
     *
     * @param args The arguments, without the name of the binary.
     * @return What they ask for.
     * @throws CommandLineError For an unknown option, a missing or wrong value, or a value given twice.
     */
    inline ClientArguments parseClientArguments(const std::vector<std::string> &args)
    {
        ClientArguments out;
        bool hostGiven = false;
        bool portGiven = false;
        auto setHost = [&](const std::string &text) {
            if (hostGiven)
                throw CommandLineError("the host is given twice");
            if (text.empty())
                throw CommandLineError("empty host");
            out.host = text;
            hostGiven = true;
        };
        auto setPort = [&](const std::string &text) {
            if (portGiven)
                throw CommandLineError("the port is given twice");
            out.port = parsePort(text);
            portGiven = true;
        };

        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string &arg = args[i];

            if (arg == "--help")
                out.help = true;
            else if (arg == "-h")
                setHost(detail::valueOf(args, i));
            else if (arg == "-p")
                setPort(detail::valueOf(args, i));
            else if (!arg.empty() && arg[0] == '-')
                throw CommandLineError("unknown option " + arg);
            else if (!hostGiven)
                setHost(arg);   // the old form: the host first, then the port
            else
                setPort(arg);
        }
        return out;
    }
}
