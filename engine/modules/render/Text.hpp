/*
** R-Type
** File description:
** Text
*/

#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include "IDrawable.hpp"

/// @brief Line of text drawn at the position of the entity.
class Text : public IDrawable {
public:
    /// @brief Meaning of transform.x.
    enum class Align {
        Left,   ///< transform.x is the left edge.
        Center  ///< transform.x is the middle of the text.
    };

    /// @brief Builds an empty text (not drawn).
    Text() = default;
    ~Text() override = default;

    /// @brief Builds a white text.
    /// @param text Characters to draw.
    /// @param size Size of the characters.
    /// @param layer Draw layer.
    Text(std::string text, int size = 20, int layer = 0)
        : text(std::move(text)), size(size), layer(layer) {}
    /// @brief Nothing to load for a text.
    void prepare(IRenderer&) override {}
    /// @brief Tells whether there is something to draw.
    /// @return true if text is not empty.
    bool ready() const override { return !text.empty(); }
    /// @copydoc IDrawable::drawLayer
    int drawLayer() const override { return layer; }
    /// @copydoc IDrawable::draw
    void draw(IRenderer& renderer, const Transform2D& transform) const override;

    std::string text;   ///< Characters to draw.
    int size = 20;      ///< Size of the characters.
    int layer = 0;      ///< Draw layer.
    /// @{
    uint8_t r = 255, g = 255, b = 255, a = 255; ///< Color: red, green, blue and alpha, 0 to 255.
    /// @}
    std::string font;   ///< Path of a .ttf (or a registered font name); empty = the renderer's default font.
    Align align = Align::Left; ///< Meaning of transform.x.
};
