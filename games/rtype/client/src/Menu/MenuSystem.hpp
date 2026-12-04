/*
** MenuSystem
** File description:
** MenuSystem
*/

#ifndef MENUSYSTEM_HPP_
#define MENUSYSTEM_HPP_

#include "Menu.hpp"
#include "AudioSystem.hpp"
#include "system/ISystem.hpp"

/// @brief Acts on the events of the menu screens (the UiSystem reads the keys), plays the sounds of the menu.
class MenuSystem : public ISystem {
    public:
        /// @brief Builds the system.
        /// @param menu The menu.
        /// @param audio Plays the sounds of the menu.
        MenuSystem(Menu &menu, AudioSystem &audio);
        ~MenuSystem() override = default;

        /// @brief Runs the menu for one tick.
        /// @param registry ECS world of the client.
        /// @param dt Duration of the tick.
        void update(Registry &registry, Clock::Duration dt) override;

    private:
        Menu &_menu;
        AudioSystem &_audio;
};

#endif /* !MENUSYSTEM_HPP_ */
