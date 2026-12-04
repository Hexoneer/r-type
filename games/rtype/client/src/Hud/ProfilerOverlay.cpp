/*
** R-Type
** File description:
** ProfilerOverlay
*/

#include "ProfilerOverlay.hpp"
#include "Rect.hpp"
#include "Text.hpp"
#include "Transform2D.hpp"
#include <algorithm>
#include <cstdio>
#include <memory>

namespace {
    constexpr int OVERLAY_LAYER = 10;   // above the HUD
    constexpr float X = 16.f;
    constexpr float Y = 70.f;
    constexpr float LINE_H = 20.f;
    constexpr int TEXT_SIZE = 16;
    constexpr float WIDTH = 520.f;
    constexpr uint8_t BACKGROUND_ALPHA = 80;   // light: the level stays visible behind
    constexpr std::size_t MAX_LINES = 14;
    constexpr double WINDOW_SECONDS = 0.5;
    const char *const RENDER_SYSTEM = "RenderSystem";

    // "rtype::client::ClientNetSystem" -> "ClientNetSystem"
    std::string shortName(const std::string &name)
    {
        const std::size_t sep = name.rfind("::");

        return sep == std::string::npos ? name : name.substr(sep + 2);
    }
}

void ProfilerOverlay::update(Registry &registry, Clock::Duration)
{
    if (_input.isKeyPressed(Keyboard::F3)) {
        _visible = !_visible;
        _profiler.setEnabled(_visible);
        _profiler.reset();
        _windowStart = Profiler::Clock::now();
        // Nothing measured yet: the first table comes on the next frame, not after a whole window.
        _firstWindow = _visible;
        if (!_visible)
            hide(registry);
        return;
    }
    if (!_visible)
        return;
    const double elapsed = std::chrono::duration<double>(Profiler::Clock::now() - _windowStart).count();

    if (!_firstWindow && elapsed < WINDOW_SECONDS)
        return;
    _firstWindow = false;
    show(registry, elapsed);
    _profiler.reset();
    _windowStart = Profiler::Clock::now();
}

void ProfilerOverlay::hide(Registry &registry)
{
    for (EntityHandle entity : _entities)
        registry.destroyEntity(entity);
    _entities.clear();
}

void ProfilerOverlay::addText(Registry &registry, const std::string &content, float y, uint8_t r, uint8_t g, uint8_t b)
{
    EntityHandle entity = registry.createEntity();
    auto text = std::make_unique<Text>(content, TEXT_SIZE, OVERLAY_LAYER + 1);

    text->font = "Audiowide-Regular";
    text->r = r;
    text->g = g;
    text->b = b;
    registry.addComponent(entity, std::make_unique<Transform2D>(X + 8.f, y));
    registry.addComponent(entity, std::move(text));
    _entities.push_back(entity);
}

void ProfilerOverlay::show(Registry &registry, double elapsed)
{
    const std::vector<Profiler::Stat> stats = _profiler.stats();
    const std::size_t lines = std::min(stats.size(), MAX_LINES);
    char line[160];

    hide(registry);
    EntityHandle background = registry.createEntity();
    auto rect = std::make_unique<Rect>(WIDTH, LINE_H * static_cast<float>(lines + 2) + 12.f, OVERLAY_LAYER);

    rect->r = 0;
    rect->g = 0;
    rect->b = 0;
    rect->a = BACKGROUND_ALPHA;
    registry.addComponent(background, std::make_unique<Transform2D>(X, Y - 6.f));
    registry.addComponent(background, std::move(rect));
    _entities.push_back(background);

    // Divided by the time really measured: the first window is a single frame.
    const double fps = elapsed > 0.0 ? static_cast<double>(_profiler.stat(RENDER_SYSTEM).calls) / elapsed : 0.0;

    std::snprintf(line, sizeof(line), "PROFILER (F3)    %.0f fps", fps);
    addText(registry, line, Y, 255, 220, 60);
    float y = Y + LINE_H;
    for (std::size_t i = 0; i < lines; ++i, y += LINE_H) {
        const Profiler::Stat &s = stats[i];

        std::snprintf(line, sizeof(line), "%-26.26s avg %6.3f  max %6.3f ms", shortName(s.name).c_str(), s.averageMs(), s.maxMs);
        // red when a system alone takes more than a quarter of a 60 fps frame
        const bool slow = s.averageMs() > 4.0;

        addText(registry, line, y, slow ? 240 : 200, slow ? 80 : 210, slow ? 80 : 230);
    }
}
