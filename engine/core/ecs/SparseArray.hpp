/*
** R-Type
** File description:
** SparseArray
*/

#pragma once
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

/**
 * @brief Container indexed by entity id, holding one optional value per slot.
 *
 * The Registry keeps one SparseArray per component type: the value at index
 * `i` is the component of entity `i`, or an empty optional if that entity has
 * none. Lookup by entity id is therefore a plain array access, and iterating
 * a single component type does not touch the other types.
 *
 * This is a template: the definitions can't go in a .cpp, they follow the
 * class in this header.
 *
 * @tparam Component Type of the stored values.
 */
template <class Component>
class SparseArray {
public:
    using value_type = std::optional<Component>;                   ///< One slot: a component or nothing.
    using container_t = std::vector<value_type>;                   ///< Storage of the slots.
    using iterator = typename container_t::iterator;               ///< Iterator over the slots.
    using const_iterator = typename container_t::const_iterator;   ///< Const iterator over the slots.

    /**
     * @brief Stores a value at an index, growing the array if needed.
     * An existing value at this index is replaced.
     *
     * @param pos Entity id.
     * @param value Value to store.
     * @return Reference to the stored value.
     */
    Component& insertAt(size_t pos, Component&& value);

    /**
     * @brief Constructs a value in place at an index, growing the array if needed.
     *
     * @param pos Entity id.
     * @param params Arguments forwarded to the Component constructor.
     * @return Reference to the stored value.
     */
    template <class... Params>
    Component& emplaceAt(size_t pos, Params&&... params);

    /**
     * @brief Empties the slot at an index; out-of-range indexes are ignored.
     * The array does not shrink, so the other indexes stay valid.
     *
     * @param pos Entity id.
     */
    void erase(size_t pos);

    /**
     * @brief Checks whether the slot at an index holds a value.
     *
     * @param pos Entity id.
     * @return true if the index is in range and the slot is not empty.
     */
    bool has(size_t pos) const;

    /**
     * @brief Accesses the value at an index.
     *
     * @param pos Entity id.
     * @return Pointer to the value, or nullptr if the slot is empty or out of range.
     */
    Component* get(size_t pos);

    /**
     * @brief Accesses the value at an index (const overload).
     *
     * @param pos Entity id.
     * @return Const pointer to the value, or nullptr if the slot is empty or out of range.
     */
    const Component* get(size_t pos) const;

    /**
     * @brief Raw slot access, no bounds check.
     *
     * @param pos Entity id, must be lower than size().
     * @return The (possibly empty) slot.
     */
    value_type& operator[](size_t pos);

    /**
     * @brief Raw slot access, no bounds check (const overload).
     *
     * @param pos Entity id, must be lower than size().
     * @return The (possibly empty) slot.
     */
    const value_type& operator[](size_t pos) const;

    /**
     * @brief Number of slots (highest used index + 1), empty ones included.
     *
     * @return Count of slots.
     */
    size_t size() const;

    /**
     * @brief Empties every slot and releases the storage.
     */
    void clear();

    /// @brief First slot, empty ones included.
    /// @return Iterator to the first slot.
    iterator begin();
    /// @brief Past-the-end slot.
    /// @return Iterator past the last slot.
    iterator end();
    /// @brief First slot, empty ones included (const overload).
    /// @return Const iterator to the first slot.
    const_iterator begin() const;
    /// @brief Past-the-end slot (const overload).
    /// @return Const iterator past the last slot.
    const_iterator end() const;

private:
    container_t _data;
};

template <class Component>
Component& SparseArray<Component>::insertAt(size_t pos, Component&& value)
{
    if (pos >= _data.size())
        _data.resize(pos + 1);
    _data[pos] = std::move(value);
    return *_data[pos];
}

template <class Component>
template <class... Params>
Component& SparseArray<Component>::emplaceAt(size_t pos, Params&&... params)
{
    if (pos >= _data.size())
        _data.resize(pos + 1);
    _data[pos].emplace(std::forward<Params>(params)...);
    return *_data[pos];
}

template <class Component>
void SparseArray<Component>::erase(size_t pos)
{
    if (pos < _data.size())
        _data[pos].reset();
}

template <class Component>
bool SparseArray<Component>::has(size_t pos) const
{
    return pos < _data.size() && _data[pos].has_value();
}

template <class Component>
Component* SparseArray<Component>::get(size_t pos)
{
    return has(pos) ? &*_data[pos] : nullptr;
}

template <class Component>
const Component* SparseArray<Component>::get(size_t pos) const
{
    return has(pos) ? &*_data[pos] : nullptr;
}

template <class Component>
typename SparseArray<Component>::value_type& SparseArray<Component>::operator[](size_t pos)
{
    return _data[pos];
}

template <class Component>
const typename SparseArray<Component>::value_type& SparseArray<Component>::operator[](size_t pos) const
{
    return _data[pos];
}

template <class Component>
size_t SparseArray<Component>::size() const
{
    return _data.size();
}

template <class Component>
void SparseArray<Component>::clear()
{
    _data.clear();
}

template <class Component>
typename SparseArray<Component>::iterator SparseArray<Component>::begin()
{
    return _data.begin();
}

template <class Component>
typename SparseArray<Component>::iterator SparseArray<Component>::end()
{
    return _data.end();
}

template <class Component>
typename SparseArray<Component>::const_iterator SparseArray<Component>::begin() const
{
    return _data.begin();
}

template <class Component>
typename SparseArray<Component>::const_iterator SparseArray<Component>::end() const
{
    return _data.end();
}
