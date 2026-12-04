/*
** R-Type
** File description:
** Sprite
*/

#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include "IDrawable.hpp"

/// @brief Area of a texture drawn at the position of the entity.
class Sprite : public IDrawable {
public:
    /// @brief Builds a sprite with no texture (not drawn).
    Sprite() = default;
    ~Sprite() override = default;

    /// @brief Builds a sprite.
    /// @param url Texture name registered in the RessourceManager, or path of the image.
    /// @param srcX Left edge of the area in the texture.
    /// @param srcY Top edge of the area in the texture.
    /// @param srcW Width of the area (0: the whole texture).
    /// @param srcH Height of the area (0: the whole texture).
    /// @param layer Draw layer.
    Sprite(std::string url, float srcX = 0, float srcY = 0, float srcW = 0, float srcH = 0,
           int layer = 0)
        : url(std::move(url)), srcX(srcX), srcY(srcY), srcW(srcW), srcH(srcH), layer(layer) {}
    /// @brief Loads the texture of url if it is not loaded yet.
    /// @param renderer Renderer that loads the texture.
    void prepare(IRenderer& renderer) override;
    /// @brief Tells whether the texture is loaded.
    /// @return true if texture is set.
    bool ready() const override { return texture != 0; }
    /// @copydoc IDrawable::drawLayer
    int drawLayer() const override { return layer; }
    /// @copydoc IDrawable::draw
    void draw(IRenderer& renderer, const Transform2D& transform) const override;

    uint32_t texture = 0; ///< Handle of the loaded texture, 0 until prepare().
    std::string url;      ///< Texture name or path of the image.
    /// @{
    float srcX = 0, srcY = 0;   ///< Left and top edges of the area of the texture, in pixels.
    /// @}
    /// @{
    float srcW = 0, srcH = 0;   ///< Width and height of the area; 0 takes the whole texture.
    /// @}
    int   layer = 0;      ///< Draw layer.
    /// @{
    uint8_t r = 255, g = 255, b = 255, a = 255; ///< Tint: red, green, blue and alpha, 0 to 255 (white: no tint).
    /// @}
    bool flipX = false;   ///< drawn mirrored left / right
    bool flipY = false;   ///< drawn upside down
};
