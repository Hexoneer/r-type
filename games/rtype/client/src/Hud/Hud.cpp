/*
** Hud
** File description:
** Hud
*/

#include "Hud.hpp"
#include "Rect.hpp"
#include "Sprite.hpp"
#include "Text.hpp"
#include "Transform2D.hpp"
#include <memory>
#include <string>

namespace {
    // Above the game (sprites 1, explosions 2) and its game over dimming,
    // under the pause screen.
    constexpr int DIM_LAYER = 3;
    constexpr int HUD_LAYER = 4;

    void paint(Text *text, const rtype::client::Color &color)
    {
        text->r = color[0];
        text->g = color[1];
        text->b = color[2];
    }

    std::string padded(uint32_t score, int width)
    {
        std::string digits = std::to_string(score);
        const auto size = static_cast<std::size_t>(width);

        if (digits.size() < size)
            digits.insert(0, size - digits.size(), '0');
        return digits;
    }
}

void Hud::setStatus(Registry &registry, const rtype::protocol::GameStatusMsg &status, std::optional<uint8_t> self)
{
    // Sent again every second: rebuilt only on a change.
    if (_status && *_status == status && _self == self)
        return;
    _status = status;
    _self = self;
    render(registry);
}

void Hud::clear(Registry &registry)
{
    for (EntityHandle entity : _entities)
        registry.destroyEntity(entity);
    _entities.clear();
    _status.reset();
    _self.reset();
}

EntityHandle Hud::addText(Registry &registry, const std::string &content, float x, float y, int size, bool centered)
{
    EntityHandle entity = registry.createEntity();
    auto text = std::make_unique<Text>(content, size, HUD_LAYER);

    text->font = _visuals.font;
    if (centered)
        text->align = Text::Align::Center;
    registry.addComponent(entity, std::make_unique<Transform2D>(x, y));
    registry.addComponent(entity, std::move(text));
    _entities.push_back(entity);
    return entity;
}

void Hud::addPlayer(Registry &registry, const rtype::protocol::PlayerStatus &player, float x)
{
    const rtype::client::HudVisual &hud = _visuals.hud;

    const rtype::client::Color &color = player.playerId == _self ? _visuals.self : _visuals.other;

    if (_ship) {
        EntityHandle ship = registry.createEntity();
        const float row = static_cast<float>(player.playerId % _ship->rows);
        auto sprite = std::make_unique<Sprite>(_ship->sheet, _ship->x, _ship->y + _ship->rowStep * row, _ship->w, _ship->h,
                                               HUD_LAYER);

        if (player.lives == 0)
            sprite->a = hud.outAlpha;
        registry.addComponent(ship, std::make_unique<Transform2D>(x, hud.barY, hud.shipScale, hud.shipScale));
        registry.addComponent(ship, std::move(sprite));
        _entities.push_back(ship);
    }

    const float textY = hud.barY + hud.textY;

    paint(registry.getComponent<Text>(addText(registry, "x" + std::to_string(player.lives), x + hud.livesX, textY, hud.textSize)), color);
    paint(registry.getComponent<Text>(addText(registry, padded(player.score, hud.scoreDigits), x + hud.scoreX, textY, hud.textSize)),
          color);
}

void Hud::render(Registry &registry)
{
    const rtype::client::HudVisual &hud = _visuals.hud;

    for (EntityHandle entity : _entities)
        registry.destroyEntity(entity);
    _entities.clear();
    if (!_status)
        return;
    // Same place for a player during the whole game: its seat gives its block.
    const float blockWidth = static_cast<float>(_visuals.screenWidth) / 4.f - hud.blockMargin;
    const float centerX = static_cast<float>(_visuals.screenWidth) / 2.f;
    const float centerY = static_cast<float>(_visuals.screenHeight) / 2.f;

    for (const rtype::protocol::PlayerStatus &player : _status->players)
        addPlayer(registry, player, hud.barX + blockWidth * static_cast<float>(player.playerId));
    if (_status->boss > 0 && !_status->gameOver)
        addBossBar(registry, _status->boss);
    if (_status->gameOver) {
        // The game goes on behind (monsters leaving): dimmed, the scores stay readable.
        addDim(registry, hud.gameOverDim);
        paint(registry.getComponent<Text>(addText(registry, hud.gameOverText, centerX, centerY + hud.gameOverY, hud.gameOverSize, true)),
              _visuals.gameOver);
        return;
    }
    // Our own pause has its screen (the Menu): only the pause of the others is told here.
    std::string pausedBy;

    for (const rtype::protocol::PlayerStatus &player : _status->players)
        if (player.paused && player.playerId != _self)
            pausedBy += (pausedBy.empty() ? "" : ", ") + player.username;
    if (pausedBy.empty())
        return;
    addDim(registry, hud.pausedDim);
    paint(registry.getComponent<Text>(addText(registry, hud.pausedText, centerX, centerY + hud.pausedY, hud.pausedSize, true)), _visuals.paused);
    paint(registry.getComponent<Text>(addText(registry, hud.pausedByText + pausedBy, centerX, centerY + hud.pausedByY, hud.pausedBySize,
                                              true)), _visuals.other);
}

void Hud::addRect(Registry &registry, float x, float y, float w, float h, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    EntityHandle entity = registry.createEntity();
    auto rect = std::make_unique<Rect>(w, h, HUD_LAYER);

    rect->r = r;
    rect->g = g;
    rect->b = b;
    rect->a = a;
    registry.addComponent(entity, std::make_unique<Transform2D>(x, y));
    registry.addComponent(entity, std::move(rect));
    _entities.push_back(entity);
}

void Hud::addBossBar(Registry &registry, uint8_t life)
{
    const rtype::client::HudVisual &hud = _visuals.hud;

    const float filled = (hud.bossBarW - 2.f * hud.bossBorder) * static_cast<float>(life) / 100.f;
    const float barX = (static_cast<float>(_visuals.screenWidth) - hud.bossBarW) / 2.f;
    const float barY = static_cast<float>(_visuals.screenHeight) - hud.bossBarBottom;

    paint(registry.getComponent<Text>(addText(registry, hud.bossText, barX - hud.bossTextGap, barY - 3.f, hud.bossTextSize)),
          _visuals.boss);
    const rtype::client::Color &frame = _visuals.frame;
    const rtype::client::Color &boss = _visuals.boss;
    const float inner = hud.bossBarH - 2.f * hud.bossBorder;

    // The frame is only a border, the life and the empty part side by side: nothing overlaps, so the
    // drawing order inside the layer (the registry slots) does not matter.
    addRect(registry, barX, barY, hud.bossBarW, hud.bossBorder, frame[0], frame[1], frame[2], 255);
    addRect(registry, barX, barY + hud.bossBarH - hud.bossBorder, hud.bossBarW, hud.bossBorder,
            frame[0], frame[1], frame[2], 255);
    addRect(registry, barX, barY + hud.bossBorder, hud.bossBorder, inner, frame[0], frame[1], frame[2], 255);
    addRect(registry, barX + hud.bossBarW - hud.bossBorder, barY + hud.bossBorder, hud.bossBorder, inner,
            frame[0], frame[1], frame[2], 255);
    addRect(registry, barX + hud.bossBorder, barY + hud.bossBorder, filled, inner, boss[0], boss[1], boss[2], 255);
    addRect(registry, barX + hud.bossBorder + filled, barY + hud.bossBorder, hud.bossBarW - 2.f * hud.bossBorder - filled, inner,
            10, 12, 30, 220);
}

void Hud::addDim(Registry &registry, uint8_t alpha)
{
    EntityHandle dim = registry.createEntity();
    auto rect = std::make_unique<Rect>(static_cast<float>(_visuals.screenWidth), static_cast<float>(_visuals.screenHeight),
                                       DIM_LAYER);

    rect->r = 0;
    rect->g = 0;
    rect->b = 0;
    rect->a = alpha;
    registry.addComponent(dim, std::make_unique<Transform2D>(0.f, 0.f));
    registry.addComponent(dim, std::move(rect));
    _entities.push_back(dim);
}
