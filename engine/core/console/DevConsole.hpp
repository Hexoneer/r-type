/*
** R-Type
** File description:
** DevConsole
*/

#pragma once

#include "system/ISystem.hpp"
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

/**
 * @brief Developer console: commands typed in the terminal that started the program, run on the
 * engine thread at the next tick (Phase::Logic).
 *
 * The game registers its commands with add(); "help" lists them. A line is a command name then
 * its arguments, given as the rest of the line. A guard (setGuard()) may refuse a command (an
 * account without the rights). The same lines can come from elsewhere (a chat box): run() gives
 * back what they printed.
 */
class DevConsole : public ISystem {
public:
    /// A command: receives the ECS world and the rest of the line (trimmed, maybe empty).
    using Command = std::function<void(Registry &registry, const std::string &args)>;
    /// Returns why a command is refused, nothing to run it.
    using Guard = std::function<std::optional<std::string>(const std::string &command)>;

    /// @brief Builds a console with only "help".
    /// @param prefix Printed before each line in the terminal ("[console]").
    explicit DevConsole(std::string prefix = "[console]");
    ~DevConsole() override = default;

    /**
     * @brief Adds a command (replaces one of the same name).
     *
     * @param name What is typed first on the line.
     * @param usage Its arguments, for "help" ("<name> [x y]").
     * @param help What it does, for "help".
     * @param command Runs it.
     */
    void add(const std::string &name, const std::string &usage, const std::string &help, Command command);

    /// @brief Sets the check run before every command but "help".
    /// @param guard Returns why a command is refused, nothing to run it.
    void setGuard(Guard guard) { _guard = std::move(guard); }

    /// @brief Adds a line printed at the end of "help" (an example...).
    /// @param line The line.
    void addHelpNote(const std::string &line) { _notes.push_back(line); }

    /**
     * @brief Starts the thread reading the terminal, detached: it is almost always blocked in a
     * read, it could not be joined when the program quits. The console stops at the end of input.
     */
    void start();

    /// @brief Runs the lines typed since the last tick.
    /// @param registry ECS world given to the commands.
    /// @param dt Unused.
    void update(Registry &registry, Clock::Duration dt) override;

    /**
     * @brief Runs a command line (guard included); an unknown command prints so.
     *
     * @param registry ECS world given to the command.
     * @param line The command line.
     */
    void execute(Registry &registry, const std::string &line);

    /// @brief Same as execute(), for a line coming from elsewhere (a chat box).
    /// @param registry ECS world given to the command.
    /// @param line The command line.
    /// @return The lines it printed (still printed in the terminal too).
    std::vector<std::string> run(Registry &registry, const std::string &line);

    /// @brief Prints one line of answer: in the terminal, and in the output of run() while it runs.
    /// @param text The line.
    void print(const std::string &text);

    /// @brief Removes the spaces, tabs and carriage returns around a text.
    /// @param text The text.
    /// @return The text trimmed.
    static std::string trim(const std::string &text);

private:
    class Entry {
    public:
        std::string usage;
        std::string help;
        Command command;
    };
    // Lines read by the thread, taken by update(); shared with the thread, which may outlive the console.
    class Lines {
    public:
        std::mutex mutex;
        std::deque<std::string> lines;
    };

    void printHelp();

    std::string _prefix;
    std::map<std::string, Entry> _commands;
    std::vector<std::string> _notes;
    Guard _guard;
    std::shared_ptr<Lines> _lines = std::make_shared<Lines>();
    std::vector<std::string> *_capture = nullptr;   // set by run()
};
