# Using the engine renderer in the client

This guide is for whoever builds the R-Type client (`games/rtype/client`).
It explains how to open a window, draw sprites and texts, and plug the
renderer into the engine loop. The renderer lives in `engine/modules/render`
and is built only when `RTYPE_BUILD_CLIENT` is `ON` (it needs Raylib).

## 1. Overview

| Piece | Role |
| --- | --- |
| `IRenderer` | Abstract renderer (textures, sprites, texts, rectangles). The engine only knows this interface. |
| `RaylibRenderer` | The Raylib implementation. It **owns the window**: opened by its constructor, closed by its destructor. |
| `RenderSystem` | ECS system that draws every entity that has a drawable component and a `Transform2D`. |
| `Transform2D` | Component: where (and how big) an entity is drawn, in pixels. |
| `Sprite`, `Text`, `Rect` | Drawable components: an image (or part of a spritesheet), a text, and a plain colored rectangle. |
| `IDrawable` | Interface implemented by every drawable component (see section 7). |
| `Animation`, `AnimationSystem` | Spritesheet animations: the system changes the `Sprite` frame over time (see section 5). |

Raylib types never appear in the headers you include: `raylib.h` stays
inside `RaylibRenderer.cpp`.

## 2. Build setup

The client target links `engine`, which already contains
`engine_render`, so the include paths are flat:

```cpp
#include "Engine.hpp"
#include "RaylibRenderer.hpp"
#include "RenderSystem.hpp"
```

`Sprite.hpp`, `Text.hpp`, `Rect.hpp` and `Transform2D.hpp` come with `RenderSystem.hpp`.

## 3. Minimal client

```cpp
#include "Engine.hpp"
#include "RaylibRenderer.hpp"
#include "RenderSystem.hpp"
#include <memory>

int main()
{
    Engine engine;
    RaylibRenderer renderer(1280, 720, "R-Type");   // opens the window

    engine.scheduler().add<RenderSystem>(Phase::Render, renderer);

    Registry& world = engine.registry();

    EntityHandle ship = world.createEntity();
    world.addComponent(ship, std::make_unique<Sprite>("games/rtype/assets/sprites/r-typesheet1.gif", 0, 0, 33, 17));
    world.addComponent(ship, std::make_unique<Transform2D>(100.f, 300.f, 3.f, 3.f));

    EntityHandle score = world.createEntity();
    world.addComponent(score, std::make_unique<Text>("SCORE 0", 24, 10));
    world.addComponent(score, std::make_unique<Transform2D>(20.f, 20.f));

    while (renderer.isOpen())   // false once the user clicks the window's close button
        engine.step();
}
```

Points to know:

- Create the `RaylibRenderer` **once** and keep it alive as long as the
  `RenderSystem` exists (the system keeps a reference to it). Raylib has a
  single global window, so two renderers cannot coexist.
- Register `RenderSystem` in `Phase::Render`. The engine runs it **once per
  frame**, after all the fixed 60 Hz simulation ticks of that frame.
- `Engine::run()` has no idea the window was closed. Either loop on
  `renderer.isOpen()` as above, or call `engine.stop()` from one of your
  systems when `isOpen()` returns `false`.
- Escape does **not** close the window; only the close button does. Handle
  Escape yourself (menu, pause...) if you want it to do something.
- The size given to the constructor is a **virtual size**: every position and
  size of the components is in those pixels, whatever the window. Each frame
  is scaled to fit the window (aspect ratio kept, black bars around, what goes
  past the edges is cut). The window can be resized, and `toggleFullscreen()`
  switches to a borderless fullscreen window (F11 in the client). Texts are
  rasterized at their size on screen, so they stay sharp at any scale.
- If the window cannot be created (no display), `isOpen()` returns `false`
  and the `RenderSystem` draws nothing.

## 4. Components

An entity is drawn when it has a `Transform2D` **and** a drawable component.
The components are plain data: create them with `std::make_unique` and give
them to `Registry::addComponent`.

### `Transform2D(x, y, scaleX = 1, scaleY = 1)`

- `x`, `y`: top-left corner of the sprite or text, in **pixels**.
- `scaleX`, `scaleY`: size factor. For a sprite it multiplies the width and
  height drawn; for a text it multiplies the font size (`scaleY`).

This is a *screen* position, not the game world position. The game must copy
(and convert) the world position into the `Transform2D` itself, with its own
system running before `Phase::Render` (typically in `Phase::Logic`). This
keeps the engine independent from the game code.

### `Sprite(url, srcX = 0, srcY = 0, srcW = 0, srcH = 0, layer = 0)`

- `url`: path of the image file, relative to the **working directory** of the
  client (the `games/rtype/assets/` folder is installed next to the executable).
- `srcX, srcY, srcW, srcH`: area of the image to draw, in pixels. A zero
  width or height means the whole image. Use it to pick a frame in a
  spritesheet such as `r-typesheet1.gif`.
- `layer`: drawing order, higher layers are drawn on top.
- `r, g, b, a`: tint multiplied with the image, white (255) = unchanged.
  Example: `sprite->a = 128;` for a half-transparent sprite.
- Leave `texture` at 0: the image is loaded the first time it is needed.

### `Text(text, size = 20, layer = 0)`

- `size`: font size in pixels (before `Transform2D::scaleY`).
- `layer`, `r, g, b, a`: same meaning as for `Sprite`.
- Uses Raylib's default font. An empty text is not drawn.
- Change `text` on an existing entity to update it (score, timer...):

```cpp
auto* t = static_cast<Text*>(world.getComponent(score, typeid(Text)));
t->text = "SCORE " + std::to_string(points);
```

### `Rect(width, height, layer = 0)`

- `width`, `height`: size in pixels (before `Transform2D::scaleX` / `scaleY`).
- `layer`, `r, g, b, a`: same meaning as for `Sprite`; the color is the fill
  color (white by default).
- No texture: useful for stars, particles, health bars... A rect with a zero
  width or height is not drawn.

### Layers

Sprites, texts and rects share the same ordering: everything is sorted by `layer`
(stable sort, so same layer = registry order) and drawn in one pass.
Suggested convention: background `0`, enemies and bullets `10`, players
`20`, HUD `100`.

## 5. Animations

An `Animation` component plays a list of spritesheet frames on the `Sprite`
of the same entity. The `AnimationSystem` advances it with the tick duration
(so the speed does not depend on the frame rate) and writes the current
frame into `Sprite::srcX/srcY/srcW/srcH`.

Register the system once, in a phase that runs before `Phase::Render`:

```cpp
#include "AnimationSystem.hpp"
#include "Animation.hpp"

engine.scheduler().add<AnimationSystem>(Phase::Logic);
```

Then give an entity a `Sprite` and an `Animation`:

```cpp
// 16 frames of 33x36 laid side by side from (0, 0), 0.06 s each, looping
world.addComponent(enemy, std::make_unique<Animation>(Animation::strip(0, 0, 33, 36, 16, 0.06f)));

// Frames that are not in a single row: list them one by one
Animation boom({{129, 0, 33, 33}, {162, 0, 33, 33}, {195, 0, 33, 33}}, 0.08f, false);
boom.destroyOnEnd = true;   // the entity is removed after the last frame
world.addComponent(explosion, std::make_unique<Animation>(std::move(boom)));
```

| Field | Meaning |
| --- | --- |
| `frames` | Areas of the spritesheet, `{x, y, w, h}` in pixels. |
| `frameTime` | Seconds per frame. `0` or less freezes the animation. |
| `loop` | `true`: starts again after the last frame. `false`: stops on the last frame and sets `finished`. |
| `destroyOnEnd` | With `loop = false`: destroys the entity when the animation ends (explosions, one-shot effects). |
| `current`, `elapsed`, `finished` | Playback state, updated by the system. Set `current` yourself to jump to a frame. |

## 6. What the renderer does for you

- **Texture cache**: `RaylibRenderer::loadTexture` loads a file only once per
  path. 100 sprites using `r-typesheet1.gif` share one texture. A file that
  fails to load is remembered too, so it is not retried every frame; such
  sprites are simply not drawn.
- **Missing pieces are skipped silently**: an entity without `Transform2D`,
  or with an unloadable image, does not crash anything, it just is not drawn.
- **Cleanup**: textures are released when the `RaylibRenderer` is destroyed.
  Declare it before anything that must not outlive it, and let it go out of
  scope normally.

- **Color blind filter**: `setColorFilter(ColorFilter::Protanopia)` (or
  `Deuteranopia`, `Tritanopia`, `None`) corrects the colors of every pixel
  drawn from the next frame on, through a fragment shader compiled the
  first time a filter is set. It "daltonizes" the frame: the colors are
  converted to the LMS space of the cone cells, the missing cone is
  simulated, and what is lost is moved to the channels the player still
  sees, so red and green (or blue and yellow) stay distinct. Nothing to do
  in the drawables. `color_filter::name()` and `color_filter::fromName()`
  give the names used to store it (`off`, `protanopia`...).

## 7. Adding a new kind of drawable (optional)

Everything the `RenderSystem` draws is an `IDrawable`. To add one (an
animation, a health bar...), write a component that derives from it:

```cpp
class MyThing : public IDrawable {
public:
    void prepare(IRenderer& renderer) override;               // load what you need
    bool ready() const override;                              // false = skipped
    int drawLayer() const override;
    void draw(IRenderer& renderer, const Transform2D& transform) const override;
};
```

Then register it once, next to the system creation:

```cpp
engine.scheduler().add<RenderSystem>(Phase::Render, renderer).addDrawable<MyThing>();
```

`Sprite`, `Text` and `Rect` are registered by default. In `draw`, use the
`IRenderer` methods (`drawSprite`, `drawText`, `drawRect`); if you need a new primitive,
add it to `IRenderer` and implement it in `RaylibRenderer`.

## 8. Testing without a window

`IRenderer` can be replaced by a fake that only records the calls: see
`FakeRenderer` in `engine/tests/test_render.cpp`. `games/rtype/tests/test_render_window.cpp`
opens a real window (it needs a display: always present on a desktop,
including Windows; on a headless Linux CI use `xvfb-run ctest`; it is
skipped otherwise) and checks that pixels are really drawn. You can
reproduce a screenshot of a frame with:

```bash
RTYPE_SCREENSHOT=/tmp/shot.png build/tests/test_render_window
```

On Windows PowerShell:

```powershell
$env:RTYPE_SCREENSHOT = "shot.png"
.\build\tests\test_render_window.exe
```
