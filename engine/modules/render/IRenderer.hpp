/*
** R-Type
** File description:
** IRenderer
*/

#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include "ColorFilter.hpp"
#include "Rect.hpp"
#include "Sprite.hpp"
#include "Text.hpp"

/**
 * @brief Interface of a graphics backend: window, textures and 2D drawing.
 *
 * The engine only talks to this interface; RaylibRenderer is the implementation
 * used by the client. The optional features have a default that does nothing.
 */
class IRenderer {
public:
    virtual ~IRenderer() = default;

    /// @brief Tells whether the window is still open.
    /// @return false once the player closed the window.
    virtual bool isOpen() const = 0;

    /// @brief Loads an image file, on every call, without cache: the RessourceManager (RenderSystem) avoids doubles.
    /// @param path Path of the image.
    /// @return Handle of the texture, 0 on failure.
    virtual uint32_t loadTexture(const std::string& path) = 0;

    /// @brief Releases a texture (a handle returned by loadTexture()); the sprites using it
    /// are no longer drawn. Does nothing by default.
    virtual void unloadTexture(uint32_t) {}

    /// @brief Starts a frame (clears the screen).
    virtual void beginFrame() = 0;

    /// @brief Draws the area of a sprite sheet described by @p sprite.
    /// @param sprite Texture, area, color and flips.
    /// @param x Left edge on screen.
    /// @param y Top edge on screen.
    /// @param scaleX Horizontal scale.
    /// @param scaleY Vertical scale.
    virtual void drawSprite(const Sprite& sprite, float x, float y, float scaleX, float scaleY) = 0;

    /// @brief Draws a text.
    /// @param text Text, size, color, font and alignment.
    /// @param transform Position and scale.
    virtual void drawText(const Text& text, const Transform2D& transform) = 0;

    /// @brief Draws a plain colored rectangle.
    /// @param rect Size and color.
    /// @param transform Position and scale.
    virtual void drawRect(const Rect& rect, const Transform2D& transform) = 0;

    /// @brief Ends the frame and shows it.
    virtual void endFrame() = 0;

    /// @brief Switches between windowed and fullscreen. Does nothing by default.
    virtual void toggleFullscreen() {}

    /// @brief Tells whether the window is fullscreen.
    /// @return true in fullscreen; false by default.
    virtual bool isFullscreen() const { return false; }

    /// @brief Sets the size of the window in windowed mode (width, height in pixels), centered on the screen.
    /// Does nothing by default.
    virtual void setWindowSize(int, int) {}

    /// @brief Size of the screen showing the window.
    /// @return Width and height in pixels; 0 x 0 if unknown.
    virtual std::pair<int, int> screenSize() const { return {0, 0}; }

    /// @brief Sets the color correction for color blind players, applied to every frame from the next one.
    /// Does nothing by default.
    virtual void setColorFilter(ColorFilter) {}

    /// @brief Color correction applied.
    /// @return The current filter; ColorFilter::None by default.
    virtual ColorFilter colorFilter() const { return ColorFilter::None; }

    /**
     * @brief Width of @p text drawn with the font file @p font at @p size, in game units like drawText().
     *
     * By default an estimate from an average glyph.
     *
     * @param font Path of the font; empty for the default font.
     * @param text Text to measure.
     * @param size Size of the characters.
     * @return The width.
     */
    virtual float measureText(const std::string& font, const std::string& text, float size)
    {
        (void)font;
        return static_cast<float>(text.size()) * size * 0.6f;
    }
};
