/*
** Engine
** File description:
** GameRunner
*/

#include "GameRunner.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <thread>
#include <nlohmann/json.hpp>

#include "AudioSystem.hpp"
#include "CollisionSystem.hpp"
#include "EcsScripting.hpp"
#include "Engine.hpp"
#include "InputSystem.hpp"
#include "Parser.hpp"
#include "PhysicsComponents.hpp"
#include "RaylibAudio.hpp"
#include "RaylibInput.hpp"
#include "RaylibRenderer.hpp"
#include "RenderSystem.hpp"
#include "ScriptSystem.hpp"

using json = nlohmann::json;

namespace runtime {
    namespace {
        json readJson(const std::string &path)
        {
            std::ifstream file(path);

            if (!file)
                throw std::runtime_error(path + ": cannot open the file");
            try {
                return json::parse(file);
            } catch (const json::exception &e) {
                throw std::runtime_error(path + ": " + e.what());
            }
        }

        Phase phase(const std::string &name)
        {
            static const std::map<std::string, Phase> phases{{"Input", Phase::Input}, {"Logic", Phase::Logic},
                                                             {"Physics", Phase::Physics}, {"Render", Phase::Render}};
            const auto it = phases.find(name);

            if (it == phases.end())
                throw std::runtime_error("game.json: unknown phase \"" + name + "\" (Input, Logic, Physics or Render)");
            return it->second;
        }

        AssetType assetType(const std::string &name)
        {
            static const std::map<std::string, AssetType> types{{"texture", AssetType::Texture}, {"font", AssetType::Font},
                                                                {"music", AssetType::Music}, {"sound", AssetType::Sound}};
            const auto it = types.find(name);

            if (it == types.end())
                throw std::runtime_error("game.json: unknown asset type \"" + name + "\" (texture, font, music or sound)");
            return it->second;
        }

        // Stops the game with the window.
        class QuitSystem : public ISystem {
            public:
                QuitSystem(Engine &engine, const RaylibRenderer &renderer) : _engine(engine), _renderer(renderer) {}

                void update(Registry &, Clock::Duration) override
                {
                    if (!_renderer.isOpen())
                        _engine.stop();
                }

            private:
                Engine &_engine;
                const RaylibRenderer &_renderer;
        };

        int play(const Options &options)
        {
            // Every path of game.json is relative to the folder of the game.
            std::filesystem::current_path(options.gameDir);
            const json game = readJson("game.json");
            const bool windowed = game.contains("window") && !options.headless;
            // What needs a window, built only for a game that has one. Declared BEFORE the engine, so that they
            // are destroyed after it: its systems and its textures and sounds are freed through them.
            std::unique_ptr<RaylibRenderer> renderer;
            std::unique_ptr<RaylibInput> rawInput;
            std::unique_ptr<RaylibAudio> rawAudio;
            Engine engine;
            Scheduler &scheduler = engine.scheduler();
            RessourceManager &assets = engine.assets();
            InputSystem *input = nullptr;
            AudioSystem *audio = nullptr;

            if (windowed) {
                const json &window = game.at("window");

                renderer = std::make_unique<RaylibRenderer>(window.at("width").get<int>(), window.at("height").get<int>(),
                                                            window.at("title").get<std::string>());
                if (!renderer->isOpen())
                    throw std::runtime_error("cannot open the window");
                rawInput = std::make_unique<RaylibInput>();
                rawAudio = std::make_unique<RaylibAudio>();
                for (const json &folder : game.value("assets", json::array()))
                    assets.registerDirectory(assetType(folder.at("type")), folder.at("dir"),
                                             folder.at("extensions").get<std::vector<std::string>>());
                input = &scheduler.add<InputSystem>(Phase::Input, *rawInput);
                audio = &scheduler.add<AudioSystem>(Phase::Render, *rawAudio, &assets);
            }
            // Physics: the boxes follow what the scripts moved, then the collisions (the scripts of the phase run after).
            scheduler.add<ecs_scripting::BodySyncSystem>(Phase::Physics);
            CollisionSystem &collisions = scheduler.add<CollisionSystem>(Phase::Physics);

            Parser parser;
            ecs_scripting::Context context;
            context.parser = &parser;
            context.input = input;
            context.audio = audio;
            context.collisions = &collisions;
            context.controls = game.value("controls", std::map<std::string, std::vector<std::string>>());
            context.components = game.value("components", std::map<std::string, json>());
            if (windowed) {
                context.width = static_cast<float>(game["window"].at("width").get<int>());
                context.height = static_cast<float>(game["window"].at("height").get<int>());
            }
            context.quit = [&engine]() { engine.stop(); };
            ecs_scripting::install(context);
            // The entity file: its templates, and the layers and collisions it declares (checked here, not in a play).
            physics::loadEntities(parser, game.at("entities").get<std::string>());
            physics::allowCollisions(collisions, parser);

            // Python: the scripts of the entities (Script component), then the system modules of each phase.
            // The order of the systems of a phase is the order they are added in.
            const json &scripts = game.at("scripts");
            const std::string dir = scripts.at("dir").get<std::string>();
            std::map<Phase, ScriptSystem *> perPhase;

            scheduler.add<ScriptSystem>(Phase::Logic, dir);   // the scripts attached to entities (group "")
            for (const char *name : {"Input", "Logic", "Physics", "Render"})
                perPhase[phase(name)] = &scheduler.add<ScriptSystem>(phase(name), dir, std::string("@") + name);
            for (const json &system : scripts.value("systems", json::array()))
                perPhase.at(phase(system.at("phase").get<std::string>()))->addSystem(system.at("module").get<std::string>());
            if (renderer) {
                scheduler.add<RenderSystem>(Phase::Render, *renderer, &assets);
                scheduler.add<QuitSystem>(Phase::Render, engine, *renderer);
                for (const json &type : game.value("preload", json::array()))
                    assets.preload(assetType(type));   // no delay on the first sprite or sound
            }

            for (const json &name : game.at("start"))
                parser.spawn(name.get<std::string>(), engine.registry());
            for (long frame = 0; engine.running(); ++frame) {
                if (options.maxFrames > 0 && frame >= options.maxFrames)
                    return 3;
                if (rawInput)
                    rawInput->poll();   // every frame, not every tick: a key pressed between two ticks is not lost
                engine.step();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            return 0;
        }
    }

    int run(const Options &options)
    {
        try {
            return play(options);
        } catch (const std::exception &e) {
            std::cerr << "Error: " << e.what() << std::endl;
            return 84;
        }
    }
}
