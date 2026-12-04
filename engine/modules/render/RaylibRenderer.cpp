/*
** R-Type
** File description:
** RaylibRenderer
*/

#include "RaylibRenderer.hpp"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <raylib.h>

// Raylib's types (Texture2D, Color...) stay confined to this file.
class RaylibRenderer::Impl {
public:
    std::unordered_map<uint32_t, Texture2D> textures;
    std::unordered_map<std::string, Font> fonts;        // "path@size" -> font; a failed load caches the default font
    uint32_t nextId = 1;
    bool windowOpen = false;
    // Virtual size the game draws in, and how it maps to the window this frame.
    float virtualWidth = 0.f;
    float virtualHeight = 0.f;
    float scale = 1.f;
    Vector2 offset{0.f, 0.f};
    // Color blindness: the shader is loaded the first time a filter is set.
    ColorFilter filter = ColorFilter::None;
    Shader filterShader{};
    int filterModeLoc = -1;
    bool filterLoaded = false;
    bool filterActive = false;   // the shader of this frame, ended with it even if the filter changed meanwhile

    void unloadFonts();
    // The font @p path rasterized for @p size on screen (cached); the default font if it cannot be loaded.
    Font font(const std::string& path, float size);
};

Font RaylibRenderer::Impl::font(const std::string& path, float size)
{
    if (path.empty())
        return GetFontDefault();
    // One copy per size on screen: glyphs rasterized at the size they are
    // shown (after the window scale) stay sharp, never stretched.
    const int pixels = std::max(1, static_cast<int>(std::lround(size * scale)));
    const std::string key = path + "@" + std::to_string(pixels);
    auto cached = fonts.find(key);

    if (cached == fonts.end()) {
        Font loaded = LoadFontEx(path.c_str(), pixels, nullptr, 0);

        if (loaded.texture.id == 0)
            loaded = GetFontDefault();
        else
            SetTextureFilter(loaded.texture, TEXTURE_FILTER_POINT);
        cached = fonts.emplace(key, loaded).first;
    }
    return cached->second;
}

namespace {
    // Same spacing as DrawText() for the default font, none for the others.
    float spacingOf(const Font& font, float size)
    {
        return font.texture.id == GetFontDefault().texture.id ? size / 10.f : 0.f;
    }
}

namespace {
    // Daltonization: the color is converted to the LMS space of the cone cells, the missing cone
    // is simulated, and the part of the color lost that way is moved to the channels still seen.
    // Matrices of Fidaner, Lin and Ozguven (the usual "daltonize" filter).
    const char* const COLOR_FILTER_SHADER = R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform int mode;
out vec4 finalColor;

void main()
{
    vec4 color = texture(texture0, fragTexCoord) * colDiffuse * fragColor;
    vec3 rgb = color.rgb;
    float L = 17.8824 * rgb.r + 43.5161 * rgb.g + 4.11935 * rgb.b;
    float M = 3.45565 * rgb.r + 27.1554 * rgb.g + 3.86714 * rgb.b;
    float S = 0.0299566 * rgb.r + 0.184309 * rgb.g + 1.46709 * rgb.b;
    float l = L;
    float m = M;
    float s = S;

    if (mode == 1)
        l = 2.02344 * M - 2.52581 * S;
    else if (mode == 2)
        m = 0.494207 * L + 1.24827 * S;
    else if (mode == 3)
        s = -0.395913 * L + 0.801109 * M;
    vec3 seen = vec3(0.0809444479 * l - 0.130504409 * m + 0.116721066 * s,
                     -0.0102485335 * l + 0.0540193266 * m - 0.113614708 * s,
                     -0.000365296938 * l - 0.00412161469 * m + 0.693511405 * s);
    vec3 error = rgb - seen;
    vec3 shift = vec3(0.0, 0.7 * error.r + error.g, 0.7 * error.r + error.b);

    finalColor = vec4(clamp(rgb + shift, 0.0, 1.0), color.a);
}
)";

    const Color BACKGROUND{6, 6, 12, 255};
    const Color BARS{0, 0, 0, 255};
    // Below that, the window is too small to read anything.
    constexpr int MIN_WINDOW_DIVISOR = 2;
}

void RaylibRenderer::Impl::unloadFonts()
{
    for (auto& [path, font] : fonts) {
        if (font.texture.id != GetFontDefault().texture.id)
            UnloadFont(font);
    }
    fonts.clear();
}

RaylibRenderer::RaylibRenderer(int width, int height, const std::string& title)
    : _impl(std::make_unique<Impl>())
{
    _impl->virtualWidth = static_cast<float>(width);
    _impl->virtualHeight = static_cast<float>(height);
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(width, height, title.c_str());
    if (!IsWindowReady())
        return;
    SetWindowMinSize(width / MIN_WINDOW_DIVISOR, height / MIN_WINDOW_DIVISOR);
    SetExitKey(KEY_NULL);
    _impl->windowOpen = true;
}

RaylibRenderer::~RaylibRenderer()
{
    if (!_impl->windowOpen)
        return;
    for (auto& [id, texture] : _impl->textures)
        UnloadTexture(texture);
    _impl->unloadFonts();
    if (_impl->filterLoaded)
        UnloadShader(_impl->filterShader);
    CloseWindow();
}

bool RaylibRenderer::isOpen() const
{
    return _impl->windowOpen && !WindowShouldClose();
}

uint32_t RaylibRenderer::loadTexture(const std::string& path)
{
    if (!_impl->windowOpen)
        return 0;
    Texture2D texture = LoadTexture(path.c_str());

    if (texture.id == 0)
        return 0;
    uint32_t id = _impl->nextId++;

    _impl->textures[id] = texture;
    return id;
}

void RaylibRenderer::unloadTexture(uint32_t texture)
{
    auto it = _impl->textures.find(texture);

    if (it == _impl->textures.end())
        return;
    UnloadTexture(it->second);
    _impl->textures.erase(it);
}

// Fits the virtual size in the window: biggest scale that shows all of it,
// centered. Everything is then drawn through a camera with that scale, and
// clipped so nothing shows in the bars.
void RaylibRenderer::beginFrame()
{
    const float windowWidth = static_cast<float>(GetScreenWidth());
    const float windowHeight = static_cast<float>(GetScreenHeight());
    const float scale = std::min(windowWidth / _impl->virtualWidth, windowHeight / _impl->virtualHeight);

    // The fonts are rasterized for one scale: reloaded at the new one.
    if (scale != _impl->scale)
        _impl->unloadFonts();
    _impl->scale = scale;
    const float width = std::round(_impl->virtualWidth * scale);
    const float height = std::round(_impl->virtualHeight * scale);

    _impl->offset = Vector2{std::floor((windowWidth - width) / 2.f), std::floor((windowHeight - height) / 2.f)};
    BeginDrawing();
    ClearBackground(BARS);
    _impl->filterActive = _impl->filter != ColorFilter::None && _impl->filterLoaded;
    if (_impl->filterActive) {
        const int mode = static_cast<int>(_impl->filter);

        SetShaderValue(_impl->filterShader, _impl->filterModeLoc, &mode, SHADER_UNIFORM_INT);
        BeginShaderMode(_impl->filterShader);
    }
    DrawRectangleRec(Rectangle{_impl->offset.x, _impl->offset.y, width, height}, BACKGROUND);
    BeginScissorMode(static_cast<int>(_impl->offset.x), static_cast<int>(_impl->offset.y),
                     static_cast<int>(width), static_cast<int>(height));
    BeginMode2D(Camera2D{_impl->offset, Vector2{0.f, 0.f}, 0.f, scale});
}

void RaylibRenderer::drawSprite(const Sprite& sprite, float x, float y, float scaleX, float scaleY)
{
    auto it = _impl->textures.find(sprite.texture);

    if (it == _impl->textures.end())
        return;
    float w = sprite.srcW > 0 ? sprite.srcW : static_cast<float>(it->second.width);
    float h = sprite.srcH > 0 ? sprite.srcH : static_cast<float>(it->second.height);
    // A negative source size makes Raylib draw the frame mirrored.
    Rectangle src{sprite.srcX, sprite.srcY, sprite.flipX ? -w : w, sprite.flipY ? -h : h};
    Rectangle dest{x, y, w * scaleX, h * scaleY};

    DrawTexturePro(it->second, src, dest, Vector2{0, 0}, 0.0f,
                   Color{sprite.r, sprite.g, sprite.b, sprite.a});
}

void RaylibRenderer::drawText(const Text& text, const Transform2D& transform)
{
    const float size = static_cast<float>(text.size) * transform.scaleY;
    const Font font = _impl->font(text.font, size);
    const float spacing = spacingOf(font, size);
    Vector2 position{transform.x, transform.y};

    if (text.align == Text::Align::Center)
        position.x -= MeasureTextEx(font, text.text.c_str(), size, spacing).x / 2.f;
    // Whole pixels of the window: a pixel font drawn between two pixels gets blurry.
    position.x = std::floor(position.x * _impl->scale) / _impl->scale;
    position.y = std::floor(position.y * _impl->scale) / _impl->scale;
    DrawTextEx(font, text.text.c_str(), position, size, spacing, Color{text.r, text.g, text.b, text.a});
}

float RaylibRenderer::measureText(const std::string& font, const std::string& text, float size)
{
    if (!_impl->windowOpen)
        return IRenderer::measureText(font, text, size);
    const Font loaded = _impl->font(font, size);

    return MeasureTextEx(loaded, text.c_str(), size, spacingOf(loaded, size)).x;
}

void RaylibRenderer::drawRect(const Rect& rect, const Transform2D& transform)
{
    DrawRectangleRec(Rectangle{transform.x, transform.y, rect.width * transform.scaleX, rect.height * transform.scaleY},
                     Color{rect.r, rect.g, rect.b, rect.a});
}

void RaylibRenderer::endFrame()
{
    EndMode2D();
    if (_impl->filterActive)
        EndShaderMode();
    _impl->filterActive = false;
    EndScissorMode();
    EndDrawing();
}

// The shader is compiled once, by the first filter set: a failed compilation leaves the colors as they are.
void RaylibRenderer::setColorFilter(ColorFilter filter)
{
    if (filter >= ColorFilter::Count)
        filter = ColorFilter::None;
    _impl->filter = filter;
    if (filter == ColorFilter::None || _impl->filterLoaded || !_impl->windowOpen)
        return;
    Shader shader = LoadShaderFromMemory(nullptr, COLOR_FILTER_SHADER);

    if (!IsShaderValid(shader))
        return;
    _impl->filterShader = shader;
    _impl->filterModeLoc = GetShaderLocation(shader, "mode");
    _impl->filterLoaded = true;
}

ColorFilter RaylibRenderer::colorFilter() const
{
    return _impl->filter;
}

// Borderless window over the whole screen: no change of the screen's video mode.
void RaylibRenderer::toggleFullscreen()
{
    if (_impl->windowOpen)
        ToggleBorderlessWindowed();
}

bool RaylibRenderer::isFullscreen() const
{
    return _impl->windowOpen && IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
}

// The game keeps its virtual size: only the window changes, centered on its screen.
void RaylibRenderer::setWindowSize(int width, int height)
{
    if (!_impl->windowOpen || isFullscreen())
        return;
    const auto [screenWidth, screenHeight] = screenSize();

    SetWindowSize(width, height);
    if (screenWidth > 0 && screenHeight > 0)
        SetWindowPosition(std::max(0, (screenWidth - width) / 2), std::max(0, (screenHeight - height) / 2));
}

std::pair<int, int> RaylibRenderer::screenSize() const
{
    if (!_impl->windowOpen)
        return {0, 0};
    const int monitor = GetCurrentMonitor();

    return {GetMonitorWidth(monitor), GetMonitorHeight(monitor)};
}
