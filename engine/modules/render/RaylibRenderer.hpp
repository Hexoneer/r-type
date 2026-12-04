/*
** R-Type
** File description:
** RaylibRenderer
*/

#pragma once

#include <memory>
#include <string>
#include "IRenderer.hpp"

/**
 * @brief IRenderer implemented with Raylib.
 *
 * The game draws in a fixed virtual size (the one given to the constructor),
 * whatever the window: each frame is scaled to fit the window, aspect ratio
 * kept, with black bars around. The window can be resized and set fullscreen.
 */
class RaylibRenderer : public IRenderer {
public:
    /// @brief Opens the window.
    /// @param width Virtual width the game draws in.
    /// @param height Virtual height the game draws in.
    /// @param title Title of the window.
    RaylibRenderer(int width, int height, const std::string& title);
    /// @brief Releases the textures and closes the window.
    ~RaylibRenderer() override;

    /// @copydoc IRenderer::isOpen
    bool isOpen() const override;
    /// @copydoc IRenderer::loadTexture
    uint32_t loadTexture(const std::string& path) override;
    /// @brief Releases a texture; the sprites using it are no longer drawn.
    /// @param texture Handle returned by loadTexture().
    void unloadTexture(uint32_t texture) override;
    /// @copydoc IRenderer::beginFrame
    void beginFrame() override;
    /// @copydoc IRenderer::drawSprite
    void drawSprite(const Sprite& sprite, float x, float y, float scaleX, float scaleY) override;
    /// @copydoc IRenderer::drawText
    void drawText(const Text& text, const Transform2D& transform) override;
    /// @copydoc IRenderer::drawRect
    void drawRect(const Rect& rect, const Transform2D& transform) override;
    /// @copydoc IRenderer::endFrame
    void endFrame() override;
    /// @brief Switches between windowed and fullscreen.
    void toggleFullscreen() override;
    /// @brief Tells whether the window is fullscreen.
    /// @return true in fullscreen.
    bool isFullscreen() const override;
    /// @brief Sets the size of the window in windowed mode, centered on the screen.
    /// @param width Width in pixels.
    /// @param height Height in pixels.
    void setWindowSize(int width, int height) override;
    /// @copydoc IRenderer::screenSize
    std::pair<int, int> screenSize() const override;
    /// @brief Width of @p text drawn with the font file @p font at @p size, in game units.
    /// @param font Path of the font; empty for the default font.
    /// @param text Text to measure.
    /// @param size Size of the characters.
    /// @return The width.
    float measureText(const std::string& font, const std::string& text, float size) override;
    /// @brief Sets the color correction applied to every frame from the next one.
    /// @param filter Correction to apply.
    void setColorFilter(ColorFilter filter) override;
    /// @brief Color correction applied.
    /// @return The current filter.
    ColorFilter colorFilter() const override;

private:
    class Impl;
    std::unique_ptr<Impl> _impl;
};
