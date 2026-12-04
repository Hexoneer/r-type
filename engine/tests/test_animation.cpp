/*
** R-Type
** File description:
** test_animation
*/

#include "Animation.hpp"
#include "AnimationSystem.hpp"
#include "Sprite.hpp"
#include "TestUtils.hpp"
#include <memory>

static const Clock::Duration kDt{0.1f};

static EntityHandle spawn(Registry& r, Animation anim)
{
    EntityHandle h = r.createEntity();

    r.addComponent(h, std::make_unique<Sprite>("sheet.png"));
    r.addComponent(h, std::make_unique<Animation>(std::move(anim)));
    return h;
}

static void testStripBuildsSideBySideFrames()
{
    Animation a = Animation::strip(10, 5, 33, 36, 3, 0.1f);

    CHECK(a.frames.size() == 3);
    CHECK(a.frames[0].x == 10 && a.frames[1].x == 43 && a.frames[2].x == 76);
    CHECK(a.frames[2].y == 5 && a.frames[2].w == 33 && a.frames[2].h == 36);
}

static void testFirstFrameIsAppliedRightAway()
{
    Registry r;
    AnimationSystem s;
    EntityHandle h = spawn(r, Animation::strip(10, 5, 33, 36, 3, 1.f));

    s.update(r, kDt);   // not enough time to change frame
    const Sprite* sprite = r.getComponent<Sprite>(h);
    CHECK(sprite->srcX == 10 && sprite->srcY == 5 && sprite->srcW == 33 && sprite->srcH == 36);
}

static void testLoopingAnimationWrapsAround()
{
    Registry r;
    AnimationSystem s;
    EntityHandle h = spawn(r, Animation::strip(0, 0, 10, 10, 3, 0.2f));

    s.update(r, Clock::Duration{0.25f});
    CHECK(r.getComponent<Animation>(h)->current == 1);
    s.update(r, Clock::Duration{0.4f});   // 0.65 s in: frames 1 -> 2 -> 0
    CHECK(r.getComponent<Animation>(h)->current == 0);
    CHECK(r.getComponent<Sprite>(h)->srcX == 0);
    CHECK(!r.getComponent<Animation>(h)->finished);
}

static void testOneShotAnimationStopsOnLastFrame()
{
    Registry r;
    AnimationSystem s;
    EntityHandle h = spawn(r, Animation::strip(0, 0, 10, 10, 3, 0.1f, false));

    for (int i = 0; i < 10; ++i)
        s.update(r, kDt);
    CHECK(r.isAlive(h));
    CHECK(r.getComponent<Animation>(h)->finished);
    CHECK(r.getComponent<Sprite>(h)->srcX == 20);   // stays on the last frame
}

static void testDestroyOnEndRemovesTheEntity()
{
    Registry r;
    AnimationSystem s;
    Animation anim = Animation::strip(0, 0, 10, 10, 2, 0.1f, false);

    anim.destroyOnEnd = true;
    EntityHandle h = spawn(r, anim);
    EntityHandle other = spawn(r, Animation::strip(0, 0, 10, 10, 2, 0.1f));

    s.update(r, kDt);
    CHECK(r.isAlive(h));
    s.update(r, kDt);
    s.update(r, kDt);
    CHECK(!r.isAlive(h));
    CHECK(r.isAlive(other));   // looping animations are never destroyed
}

static void testEmptyOrInvalidAnimationsAreIgnored()
{
    Registry r;
    AnimationSystem s;
    EntityHandle empty = spawn(r, Animation({}, 0.1f));
    EntityHandle frozen = spawn(r, Animation::strip(0, 0, 10, 10, 2, 0.f));

    s.update(r, kDt);
    CHECK(r.isAlive(empty));
    CHECK(r.getComponent<Animation>(frozen)->current == 0);   // frameTime 0 must not loop forever
}

int main()
{
    testStripBuildsSideBySideFrames();
    testFirstFrameIsAppliedRightAway();
    testLoopingAnimationWrapsAround();
    testOneShotAnimationStopsOnLastFrame();
    testDestroyOnEndRemovesTheEntity();
    testEmptyOrInvalidAnimationsAreIgnored();
    return TEST_MAIN_END();
}
