/*
** R-Type
** File description:
** Animation
*/

#pragma once

#include <cstddef>
#include <utility>
#include <vector>
#include "ecs/IComponents.hpp"

/// @brief Area of a sprite sheet shown for one frame, in pixels.
class AnimationFrame {
public:
    float x = 0; ///< Left edge in the sheet.
    float y = 0; ///< Top edge in the sheet.
    float w = 0; ///< Width.
    float h = 0; ///< Height.
};

/// @brief Plays a list of frames on the Sprite of the same entity (see AnimationSystem).
class Animation : public IComponents {
public:
    /// @brief Builds an animation with no frame.
    Animation() = default;
    ~Animation() override = default;

    /// @brief Builds an animation from its frames.
    /// @param frames Areas of the sheet, in the order they are shown.
    /// @param frameTime Seconds per frame.
    /// @param loop true to start again after the last frame.
    Animation(std::vector<AnimationFrame> frames, float frameTime, bool loop = true)
        : frames(std::move(frames)), frameTime(frameTime), loop(loop) {}

    /**
     * @brief Builds an animation of @p count frames of size w x h laid side by side, starting at (x, y).
     *
     * @param x Left edge of the first frame.
     * @param y Top edge of the frames.
     * @param w Width of a frame.
     * @param h Height of a frame.
     * @param count Number of frames.
     * @param frameTime Seconds per frame.
     * @param loop true to start again after the last frame.
     * @return The animation.
     */
    static Animation strip(float x, float y, float w, float h, std::size_t count, float frameTime,
                           bool loop = true)
    {
        std::vector<AnimationFrame> frames;

        for (std::size_t i = 0; i < count; ++i)
            frames.push_back({x + w * static_cast<float>(i), y, w, h});
        return Animation(std::move(frames), frameTime, loop);
    }

    std::vector<AnimationFrame> frames; ///< Frames, in the order they are shown.
    float frameTime = 0.1f;          ///< Seconds per frame.
    bool loop = true;                ///< Starts again after the last frame.
    bool destroyOnEnd = false;       ///< Destroys the entity once a non-looping animation ends.
    std::size_t current = 0;         ///< Index of the frame shown.
    float elapsed = 0;               ///< Time spent on the current frame.
    bool finished = false;           ///< A non-looping animation reached its last frame.
};
