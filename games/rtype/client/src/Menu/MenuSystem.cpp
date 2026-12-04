/*
** MenuSystem
** File description:
** MenuSystem
*/

#include "MenuSystem.hpp"

namespace {
    // Files of assets/sounds/sfx, by their name without extension. Moving and validating: the UI theme.
    const char *const BACK_SOUND = "menu_back";
    const char *const PAUSE_SOUND = "pause";
    constexpr float MENU_VOLUME = 0.7f;
}

MenuSystem::MenuSystem(Menu &menu, AudioSystem &audio)
    : _menu(menu), _audio(audio)
{
}

// After the UiSystem: the keys moved on the screen this tick, the menu acts on what they did.
void MenuSystem::update(Registry &registry, Clock::Duration)
{
    _menu.handleUi(registry);
    for (Menu::Sound sound : _menu.takeSounds())
        _audio.play(sound == Menu::Sound::Pause ? PAUSE_SOUND : BACK_SOUND, MENU_VOLUME);
}
