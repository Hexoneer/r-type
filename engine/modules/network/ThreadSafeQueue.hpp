/*
** ThreadSafeQueue
** File description:
** ThreadSafeQueue
*/

#pragma once

#include <mutex>
#include <optional>
#include <queue>

namespace net {
    /**
     * @brief FIFO queue shared by two threads (the network thread fills it, a game thread empties it).
     *
     * @tparam T Type of the elements.
     */
    template <typename T>
    class ThreadSafeQueue {
        public:

            /// @brief Adds an element at the back.
            /// @param value The element.
            void push(T value)
            {
                std::lock_guard<std::mutex> lock(_mutex);
                _queue.push(std::move(value));
            }

            /// @brief Takes the element at the front, without waiting.
            /// @return The element, or nullopt if the queue is empty.
            std::optional<T> tryPop()
            {
                std::lock_guard<std::mutex> lock(_mutex);
                if (_queue.empty()) {
                    return std::nullopt;
                }
                T value = std::move(_queue.front());
                _queue.pop();
                return value;
            }

            /// @brief Tells whether the queue is empty.
            /// @return true if it holds nothing.
            bool empty() const
            {
                std::lock_guard<std::mutex> lock(_mutex);
                return _queue.empty();
            }

            /// @brief Number of elements.
            /// @return The count.
            std::size_t size() const
            {
                std::lock_guard<std::mutex> lock(_mutex);
                return _queue.size();
            }

        private:
            mutable std::mutex _mutex;
            std::queue<T> _queue;
    };
}
