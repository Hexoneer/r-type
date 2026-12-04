/*
** R-Type
** File description:
** ConsoleSystem
*/

#include "ConsoleSystem.hpp"
#include "Sprite.hpp"
#include "Transform2D.hpp"
#ifdef RTYPE_SCRIPTING
#include "Script.hpp"
#endif
#include <algorithm>
#include <filesystem>
#include <memory>
#include <sstream>
#include <stdexcept>

namespace rtype::client {

    namespace {
        ConsoleSystem *g_current = nullptr;

        // A script name becomes the name of a Python module and of a file: nothing else than [A-Za-z0-9_].
        bool isValidScriptName(const std::string &name)
        {
            return !name.empty() && std::all_of(name.begin(), name.end(), [](char c) {
                return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
            });
        }
    }

    ConsoleSystem::ConsoleSystem(AudioSystem &audio, RessourceManager &assets, NetClient &net)
        : _audio(audio), _assets(assets), _net(net)
    {
        g_current = this;
        setGuard([this](const std::string &command) { return check(command); });
        // The name of a sound may hold spaces: the rest of the line.
        add("sound", "<name>", "play assets/sounds/<name> once (replaces the music in progress)",
            [this](Registry &, const std::string &name) {
                if (name.empty())
                    print("usage: sound <name>");
                else if (playSound(name))
                    print("playing sound '" + name + "'");
            });
        add("sprite", "<name> [x y]", "show assets/sprites/<name> at (x, y) for a few seconds",
            [this](Registry &registry, const std::string &args) {
                std::istringstream input(args);
                std::string name;
                float x = 0.f;
                float y = 0.f;

                if (!(input >> name) || (input >> x && !(input >> y)))
                    print("usage: sprite <name> [x y]");
                else if (showSprite(registry, name, x, y))
                    print("showing sprite '" + name + "' at " + std::to_string(static_cast<int>(x)) + " "
                          + std::to_string(static_cast<int>(y)));
            });
        add("script", "<name>", "run scripts/client/<name>.py", [this](Registry &registry, const std::string &name) {
            if (name.empty())
                print("usage: script <name>");
            else if (loadScript(registry, name))
                print("script '" + name + "' started");
        });
        // The cheats belong to the server: it checks the admin flag, runs them and answers in
        // the chat, the usage too ("help" for an empty line). Only sent from here.
        add("cheat", "[name] [args]", "run a cheat on the server (cheat alone lists them)",
            [this](Registry &, const std::string &text) {
                if (!_net.sendCheat(text.empty() ? "help" : text))
                    print("cheat not sent: not in a room, or invalid text (printable ASCII only)");
            });
        addHelpNote("sound, sprite and script: admin accounts only, in game");
        addHelpNote("names without the extension nor quotes, e.g. sound Title Screen");
        addHelpNote("in the chat, the same commands after a '/', e.g. /sound Title Screen");
    }

    ConsoleSystem::~ConsoleSystem()
    {
        if (g_current == this)
            g_current = nullptr;
    }

    ConsoleSystem &ConsoleSystem::current()
    {
        if (!g_current)
            throw std::runtime_error("no console on this client");
        return *g_current;
    }

    std::optional<std::string> ConsoleSystem::check(const std::string &command) const
    {
        if (command == "cheat" || _net.isAdmin())
            return std::nullopt;
        // The admin flag comes with the login of a game: unknown in the menus.
        if (_net.getState() != NetClient::State::Connected)
            return "refused: the commands only work in game, join a room first";
        return "refused: the account you are logged in with is not an admin";
    }

    void ConsoleSystem::update(Registry &registry, Clock::Duration dt)
    {
        DevConsole::update(registry, dt);
        // Snapshot: destroying while iterating the component arrays would skip entities.
        for (EntityHandle h : registry.getEntitiesWith({typeid(Lifetime)})) {
            Lifetime *life = registry.getComponent<Lifetime>(h);

            if (!life)
                continue;
            life->seconds -= dt.count();
            if (life->seconds <= 0.f)
                registry.destroyEntity(h);
        }
    }

    void ConsoleSystem::report(const char *what, const std::string &name, const char *why)
    {
        print(std::string(what) + " '" + name + "': " + why);
    }

    bool ConsoleSystem::playSound(const std::string &name)
    {
        // assets/sounds is registered as Music: a sound plays once, through the music stream.
        if (!_assets.has(AssetType::Music, name)) {
            report("sound", name, "not found in assets/sounds");
            return false;
        }
        _audio.playMusic(name, false);
        return true;
    }

    bool ConsoleSystem::showSprite(Registry &registry, const std::string &name, float x, float y, float seconds)
    {
        if (!_assets.has(AssetType::Texture, name)) {
            report("sprite", name, "not found in assets/sprites");
            return false;
        }
        EntityHandle entity = registry.createEntity();

        registry.addComponent(entity, std::make_unique<Sprite>(name, 0.f, 0.f, 0.f, 0.f, SPRITE_LAYER));
        registry.addComponent(entity, std::make_unique<Transform2D>(x, y, SPRITE_SCALE, SPRITE_SCALE));
        registry.addComponent(entity, std::make_unique<Lifetime>(seconds));
        return true;
    }

    bool ConsoleSystem::loadScript(Registry &registry, const std::string &name)
    {
#ifdef RTYPE_SCRIPTING
        if (!isValidScriptName(name)) {
            report("script", name, "invalid name (letters, digits and '_' only)");
            return false;
        }
        if (!std::filesystem::is_regular_file(std::filesystem::path(SCRIPTS_DIR) / (name + ".py"))) {
            report("script", name, "not found in scripts/client");
            return false;
        }
        registry.emplaceComponent<Script>(registry.createEntity(), name);
        return true;
#else
        (void)registry;
        report("script", name, "this client is built without scripting");
        return false;
#endif
    }
}
