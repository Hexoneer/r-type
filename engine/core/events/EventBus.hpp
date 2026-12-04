/*
** R-Type
** File description:
** EventBus
*/

#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

/**
 * @brief Publish/subscribe bus: a system sends an event, the systems that subscribed to its type
 * receive it, without knowing each other.
 *
 * An event is any type (a struct: CollisionEvent...). publish() delivers it at once, on the calling
 * thread; post() keeps it until the next dispatch(), which the Engine runs once per frame on the
 * main thread: post() is the one to call from another thread (network), or from a handler.
 *
 * @code
 * bus.subscribe<CollisionEvent>([](const CollisionEvent &hit) { ... });
 * bus.publish(CollisionEvent{a, b, 1, 2});
 * @endcode
 */
class EventBus {
public:
    /// Returned by subscribe(), to unsubscribe.
    using Subscription = std::size_t;

    /**
     * @brief Calls @p handler for every event of type @p E from now on.
     *
     * @tparam E Type of the events.
     * @param handler Receives each event.
     * @return What unsubscribe() takes.
     */
    template <typename E>
    Subscription subscribe(std::function<void(const E &)> handler)
    {
        const Subscription id = ++_lastId;

        _handlers[std::type_index(typeid(E))].push_back(
            {id, [handler = std::move(handler)](const void *event) { handler(*static_cast<const E *>(event)); }});
        return id;
    }

    /// @brief Stops calling a handler.
    /// @param subscription What subscribe() returned.
    void unsubscribe(Subscription subscription);

    /**
     * @brief Delivers an event now to the handlers of its type, in the order they subscribed.
     *
     * @tparam E Type of the event.
     * @param event The event.
     */
    template <typename E>
    void publish(const E &event) const
    {
        deliver(std::type_index(typeid(E)), &event);
    }

    /**
     * @brief Keeps an event for the next dispatch(). Thread-safe.
     *
     * @tparam E Type of the event.
     * @param event The event.
     */
    template <typename E>
    void post(E event)
    {
        auto kept = std::make_shared<E>(std::move(event));
        std::lock_guard<std::mutex> lock(_postedMutex);

        _posted.push_back({std::type_index(typeid(E)), std::shared_ptr<const void>(kept, kept.get())});
    }

    /**
     * @brief Delivers the events posted since the last call, in the order they were posted.
     *
     * The events posted by the handlers meanwhile wait for the next call.
     */
    void dispatch();

    /// @brief Number of events posted and not dispatched yet.
    /// @return The count.
    std::size_t pending() const;

    /// @brief Drops every handler and every posted event.
    void clear();

private:
    using Handler = std::pair<Subscription, std::function<void(const void *)>>; ///< id, callback.
    using Posted = std::pair<std::type_index, std::shared_ptr<const void>>;     ///< event type, payload.

    void deliver(std::type_index type, const void *event) const;

    std::unordered_map<std::type_index, std::vector<Handler>> _handlers;
    Subscription _lastId = 0;
    std::vector<Posted> _posted;
    mutable std::mutex _postedMutex;
};
