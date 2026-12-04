/*
** R-Type
** File description:
** EventBus
*/

#include "EventBus.hpp"
#include <algorithm>

void EventBus::unsubscribe(Subscription subscription)
{
    for (auto &[type, handlers] : _handlers)
        std::erase_if(handlers, [subscription](const Handler &handler) { return handler.first == subscription; });
}

void EventBus::deliver(std::type_index type, const void *event) const
{
    const auto found = _handlers.find(type);

    if (found == _handlers.end())
        return;
    // A copy: a handler may subscribe or unsubscribe while it runs.
    const std::vector<Handler> handlers = found->second;

    for (const Handler &handler : handlers)
        handler.second(event);
}

void EventBus::dispatch()
{
    std::vector<Posted> posted;

    {
        std::lock_guard<std::mutex> lock(_postedMutex);
        posted.swap(_posted);
    }
    for (const Posted &event : posted)
        deliver(event.first, event.second.get());
}

std::size_t EventBus::pending() const
{
    std::lock_guard<std::mutex> lock(_postedMutex);

    return _posted.size();
}

void EventBus::clear()
{
    std::lock_guard<std::mutex> lock(_postedMutex);

    _handlers.clear();
    _posted.clear();
}
