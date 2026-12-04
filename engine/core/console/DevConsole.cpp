/*
** R-Type
** File description:
** DevConsole
*/

#include "DevConsole.hpp"
#include <algorithm>
#include <iostream>
#include <thread>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace {
    // Straight from the file descriptor, not through std::cin: a thread blocked in std::getline
    // holds the lock of stdin, and the exit of the program waits for it (until Ctrl+D).
    long readInput(char *buffer, std::size_t size)
    {
#ifdef _WIN32
        return _read(0, buffer, static_cast<unsigned>(size));
#else
        return static_cast<long>(::read(0, buffer, size));
#endif
    }
}

DevConsole::DevConsole(std::string prefix) : _prefix(std::move(prefix))
{
}

void DevConsole::add(const std::string &name, const std::string &usage, const std::string &help, Command command)
{
    _commands[name] = Entry{usage, help, std::move(command)};
}

void DevConsole::start()
{
    std::thread([lines = _lines]() {
        std::string pending;
        char buffer[256];
        long size = 0;

        // End of input (no terminal, Ctrl+D): the console just stops, the program goes on.
        while ((size = readInput(buffer, sizeof(buffer))) > 0) {
            pending.append(buffer, static_cast<std::size_t>(size));
            for (std::size_t end = pending.find('\n'); end != std::string::npos; end = pending.find('\n')) {
                std::lock_guard<std::mutex> lock(lines->mutex);

                lines->lines.push_back(pending.substr(0, end));
                pending.erase(0, end + 1);
            }
        }
        if (!pending.empty()) {
            std::lock_guard<std::mutex> lock(lines->mutex);

            lines->lines.push_back(pending);
        }
    }).detach();
}

void DevConsole::update(Registry &registry, Clock::Duration)
{
    std::deque<std::string> lines;

    {
        std::lock_guard<std::mutex> lock(_lines->mutex);
        lines.swap(_lines->lines);
    }
    for (const std::string &line : lines)
        execute(registry, line);
}

void DevConsole::execute(Registry &registry, const std::string &line)
{
    const std::string text = trim(line);
    const std::size_t space = text.find_first_of(" \t");
    const std::string name = text.substr(0, space);
    const std::string args = space == std::string::npos ? "" : trim(text.substr(space));

    if (name.empty())
        return;
    if (name == "help" && !_commands.count("help")) {
        printHelp();
        return;
    }
    const auto found = _commands.find(name);

    if (found == _commands.end()) {
        print("unknown command '" + name + "', type 'help'");
        return;
    }
    if (_guard) {
        if (std::optional<std::string> refused = _guard(name)) {
            print(*refused);
            return;
        }
    }
    found->second.command(registry, args);
}

std::vector<std::string> DevConsole::run(Registry &registry, const std::string &line)
{
    std::vector<std::string> output;

    _capture = &output;
    execute(registry, line);
    _capture = nullptr;
    return output;
}

void DevConsole::print(const std::string &text)
{
    std::cout << _prefix << " " << text << std::endl;
    if (_capture)
        _capture->push_back(text);
}

std::string DevConsole::trim(const std::string &text)
{
    const std::size_t first = text.find_first_not_of(" \t\r\n");

    if (first == std::string::npos)
        return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

void DevConsole::printHelp()
{
    std::size_t width = 0;

    for (const auto &[name, entry] : _commands)
        width = std::max(width, name.size() + 1 + entry.usage.size());
    print("commands:");
    print("  " + std::string("help").append(width > 4 ? width - 4 : 0, ' ') + "  show this list");
    for (const auto &[name, entry] : _commands) {
        std::string call = entry.usage.empty() ? name : name + " " + entry.usage;

        call.append(width - call.size(), ' ');
        print("  " + call + "  " + entry.help);
    }
    for (const std::string &note : _notes)
        print(note);
}
