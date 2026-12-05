#pragma once

#include <cstring>

#include "opal/allocator.h"
#include "opal/assert.h"
#include "opal/bit.h"
#include "opal/clonable-base.h"
#include "opal/common.h"
#include "opal/container/array-view.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/hash-table-base.h"
#include "opal/error-codes.h"
#include "opal/hash.h"
#include "opal/try.h"

namespace Opal
{

/**
 * @brief A key and a value held together. What a HashMap stores and what its iterators refer to.
 * @tparam KeyType Type of the key.
 * @tparam ValueType Type of the value.
 */
template <typename KeyType, typename ValueType>
struct Pair
{
    KeyType key;
    ValueType value;

    [[nodiscard]] Expected<Pair, ErrorCode> Clone(AllocatorBase* allocator = nullptr) const
        requires Clonable<KeyType> && Clonable<ValueType>
    {
        OPAL_TRY_LET(KeyType key_copy, Opal::Clone(key, allocator));
        OPAL_TRY_LET(ValueType value_copy, Opal::Clone(value, allocator));
        return Expected<Pair, ErrorCode>(Pair{Move(key_copy), Move(value_copy)});
    }
};

/**
 * @brief Forward iterator over the pairs of a HashMap, in unspecified order.
 * @tparam HashMapClass Map this iterator refers into.
 */
template <typename HashMapClass>
class HashMapIterator
{
public:
    using hash_set_type = HashMapClass;
    using key_type = HashMapClass::key_type;
    using value_type = hash_set_type::value_type;
    using pair_type = hash_set_type::pair_type;
    using difference_type = hash_set_type::difference_type;
    using reference = hash_set_type::reference;
    using pointer = hash_set_type::pointer;

    HashMapIterator() = default;
    HashMapIterator(hash_set_type* hash_set, u64 index) : m_hash_map(hash_set), m_index(index) {}
    HashMapIterator(hash_set_type* hash_set, u64 index, u32 next_mask) : m_hash_map(hash_set), m_index(index), m_next_mask(next_mask) {}

    bool operator==(const HashMapIterator& other) const { return m_hash_map == other.m_hash_map && m_index == other.m_index; }
    bool operator>(const HashMapIterator& other) const { return m_hash_map == other.m_hash_map && m_index > other.m_index; }
    bool operator>=(const HashMapIterator& other) const { return m_hash_map == other.m_hash_map && m_index >= other.m_index; }
    bool operator<(const HashMapIterator& other) const { return m_hash_map == other.m_hash_map && m_index < other.m_index; }
    bool operator<=(const HashMapIterator& other) const { return m_hash_map == other.m_hash_map && m_index <= other.m_index; }

    HashMapIterator& operator++()
    {
        m_index = m_hash_map->FindNextIndex(m_index, m_next_mask);
        return *this;
    }
    HashMapIterator operator++(int)
    {
        auto rtn_it = *this;
        m_index = m_hash_map->FindNextIndex(m_index, m_next_mask);
        return rtn_it;
    }

    // The pair is handed out whole so that values stay writable, which leaves the key writable too. Do not write it, see the note on
    // HashMap. GetKey is the accessor that enforces the rule.
    pair_type& operator*() const { return m_hash_map->GetAt(m_index); }
    pair_type* operator->() const { return &m_hash_map->GetAt(m_index); }
    const key_type& GetKey() const { return m_hash_map->GetKeyAt(m_index); }
    value_type& GetValue() const { return m_hash_map->GetValueAt(m_index); }

    [[nodiscard]] u64 GetIndex() const { return m_index; }

private:
    HashMapClass* m_hash_map = nullptr;
    u64 m_index = 0;
    // Occupied slots after m_index in its group, one bit per slot of the group, or 0 when the group has not been read yet.
    u32 m_next_mask = 0;
};

/**
 * @brief Forward iterator over the pairs of a const HashMap, in unspecified order.
 * @tparam HashMapClass Map this iterator refers into.
 */
template <typename HashMapClass>
class HashMapConstIterator
{
public:
    using hash_set_type = HashMapClass;
    using key_type = HashMapClass::key_type;
    using value_type = hash_set_type::value_type;
    using pair_type = hash_set_type::pair_type;
    using difference_type = hash_set_type::difference_type;
    using reference = hash_set_type::reference;
    using const_reference = hash_set_type::const_reference;
    using pointer = hash_set_type::pointer;

    HashMapConstIterator() = default;
    HashMapConstIterator(const hash_set_type* hash_set, u64 index) : m_hash_map(hash_set), m_index(index) {}
    HashMapConstIterator(const hash_set_type* hash_set, u64 index, u32 next_mask)
        : m_hash_map(hash_set), m_index(index), m_next_mask(next_mask)
    {
    }

    bool operator==(const HashMapConstIterator& other) const { return m_hash_map == other.m_hash_map && m_index == other.m_index; }
    bool operator>(const HashMapConstIterator& other) const { return m_hash_map == other.m_hash_map && m_index > other.m_index; }
    bool operator>=(const HashMapConstIterator& other) const { return m_hash_map == other.m_hash_map && m_index >= other.m_index; }
    bool operator<(const HashMapConstIterator& other) const { return m_hash_map == other.m_hash_map && m_index < other.m_index; }
    bool operator<=(const HashMapConstIterator& other) const { return m_hash_map == other.m_hash_map && m_index <= other.m_index; }

    HashMapConstIterator& operator++()
    {
        m_index = m_hash_map->FindNextIndex(m_index, m_next_mask);
        return *this;
    }
    HashMapConstIterator operator++(int)
    {
        auto rtn_it = *this;
        m_index = m_hash_map->FindNextIndex(m_index, m_next_mask);
        return rtn_it;
    }

    const pair_type& operator*() const { return m_hash_map->GetAt(m_index); }
    const pair_type* operator->() const { return &m_hash_map->GetAt(m_index); }
    const key_type& GetKey() const { return m_hash_map->GetKeyAt(m_index); }
    const value_type& GetValue() const { return m_hash_map->GetValueAt(m_index); }

    [[nodiscard]] u64 GetIndex() const { return m_index; }

private:
    const HashMapClass* m_hash_map = nullptr;
    u64 m_index = 0;
    // Occupied slots after m_index in its group, one bit per slot of the group, or 0 when the group has not been read yet.
    u32 m_next_mask = 0;
};

/**
 * @brief Unordered collection of values stored under unique keys, with average constant time lookup, insertion and removal.
 *
 * `KeyType` needs an equality operator and a `Hasher` specialization. Values may be written through an iterator, keys may not: a key that
 * changed would no longer be findable. Any insertion that makes the map grow invalidates every iterator into it, as does Reserve.
 *
 * @tparam KeyType Type of the stored keys.
 * @tparam ValueType Type of the stored values.
 */
template <typename KeyType, typename ValueType>
class HashMap
{
public:
    using key_type = KeyType;
    using value_type = ValueType;
    using pair_type = Pair<KeyType, ValueType>;
    using size_type = u64;
    using difference_type = i64;
    using reference = value_type&;
    using const_reference = const value_type&;
    using pointer = value_type*;
    using const_pointer = const value_type*;
    using iterator = HashMapIterator<HashMap>;
    using const_iterator = HashMapConstIterator<HashMap>;

    /** Smallest number of pairs a map makes room for. */
    constexpr static u64 k_default_capacity = Impl::k_default_capacity;

    /** Creates an empty map on the default allocator, with no room reserved. Does not allocate, so it cannot fail. */
    HashMap() noexcept : HashMap(nullptr) {}

    /**
     * Creates an empty map with no room reserved. Does not allocate, so it cannot fail. The first insertion makes room.
     * @param allocator Allocator to use, or nullptr to use the default one.
     */
    explicit HashMap(AllocatorBase* allocator) noexcept;

    /**
     * Build a map with room made up front.
     * - capacity: an empty map able to hold at least that many pairs before it has to grow. Smaller requests are raised to a
     *   usable minimum.
     * - pairs: a map holding a copy of every given pair. Later pairs replace earlier ones with an equal key. Copies are given the
     *   map's allocator.
     * @param allocator Allocator to use, or nullptr to use the default one.
     * @return The map, or ErrorCode::OutOfMemory. A key or value that fails to copy is reported with its own error.
     */
    [[nodiscard]] static Expected<HashMap, ErrorCode> Create(size_type capacity, AllocatorBase* allocator = nullptr);
    [[nodiscard]] static Expected<HashMap, ErrorCode> Create(const ArrayView<Pair<KeyType, ValueType>>& pairs,
                                                             AllocatorBase* allocator = nullptr);
    [[nodiscard]] static Expected<HashMap, ErrorCode> Create(std::initializer_list<pair_type> pairs, AllocatorBase* allocator = nullptr);

    HashMap(const HashMap& other) = delete;
    HashMap(HashMap&& other) noexcept;

    ~HashMap();

    HashMap& operator=(const HashMap& other) = delete;
    HashMap& operator=(HashMap&& other) noexcept;

    /**
     * Creates a map holding a copy of every pair in this one. Keys and values are copied with Opal::Clone, so one that fails to copy
     * is reported too.
     * @param allocator Allocator the copy should use, or nullptr to use the default allocator. Copied keys and values are given the
     * same allocator.
     * @return The copy, or ErrorCode::OutOfMemory.
     */
    [[nodiscard]] Expected<HashMap, ErrorCode> Clone(AllocatorBase* allocator = nullptr) const
        requires Clonable<KeyType> && Clonable<ValueType>;

    /**
     * Makes room for at least `capacity` pairs. Never makes the map smaller than what it already holds, and does nothing useful when the
     * room is already there. Invalidates every iterator into the map.
     * @param capacity How many pairs the map should make room for.
     * @return ErrorCode::Success if the operation was successful, ErrorCode::OutOfMemory if memory allocation failed.
     */
    ErrorCode Reserve(size_type capacity);

    /** @return Number of pairs in the map. */
    [[nodiscard]] u64 GetSize() const { return m_size; }
    /** @return How many pairs the map can hold before it has to grow. */
    [[nodiscard]] u64 GetCapacity() const { return m_capacity; }
    /** @return How many more pairs can be inserted before the map has to grow. Erasing a pair does not give this budget back. */
    [[nodiscard]] u64 GetGrowthLeft() const { return m_growth_left; }
    /** @return True when the map holds no pairs. */
    [[nodiscard]] bool IsEmpty() const { return m_size == 0; }
    /** @return True when the map holds no pairs. */
    [[nodiscard]] bool empty() const { return m_size == 0; }

    /**
     * Looks for the pair with the given key.
     * @param key Key to look for.
     * @return Iterator to the pair, or end() when the map does not hold the key.
     */
    iterator Find(const key_type& key);
    const_iterator Find(const key_type& key) const;

    /**
     * Looks for the pair with the given key without building a key_type from it. Available when HashLookupKey names a lookup type for
     * KeyType, so a map keyed by strings can be searched with a view or a literal. Contains, GetValue and Erase have the same overload.
     * @param key Key to look for, of the lookup type or of a type that converts to it.
     * @return Iterator to the pair, or end() when the map does not hold the key.
     */
    template <typename LookupType>
        requires HashLookupFor<KeyType, LookupType>
    iterator Find(const LookupType& key);
    template <typename LookupType>
        requires HashLookupFor<KeyType, LookupType>
    const_iterator Find(const LookupType& key) const;

    /**
     * @param key Key to look for.
     * @return True when the map holds the key.
     */
    bool Contains(const key_type& key) const;
    template <typename LookupType>
        requires HashLookupFor<KeyType, LookupType>
    bool Contains(const LookupType& key) const;

    /**
     * Get the value stored under a key.
     * @param key Key to look for.
     * @return The value stored under the key, or ErrorCode::NotFound when the map does not hold it.
     */
    [[nodiscard]] Expected<value_type&, ErrorCode> GetValue(const key_type& key);
    [[nodiscard]] Expected<const value_type&, ErrorCode> GetValue(const key_type& key) const;
    template <typename LookupType>
        requires HashLookupFor<KeyType, LookupType>
    [[nodiscard]] Expected<value_type&, ErrorCode> GetValue(const LookupType& key);
    template <typename LookupType>
        requires HashLookupFor<KeyType, LookupType>
    [[nodiscard]] Expected<const value_type&, ErrorCode> GetValue(const LookupType& key) const;

    /**
     * Get the value stored under a key the caller knows the map holds. Checked in a debug build only.
     * @param key Key to look for. Must be in the map.
     * @return The value stored under the key.
     */
    value_type& GetValueUnchecked(const key_type& key);
    const value_type& GetValueUnchecked(const key_type& key) const;
    template <typename LookupType>
        requires HashLookupFor<KeyType, LookupType>
    value_type& GetValueUnchecked(const LookupType& key);
    template <typename LookupType>
        requires HashLookupFor<KeyType, LookupType>
    const value_type& GetValueUnchecked(const LookupType& key) const;

    /**
     * Stores a value under a key, replacing the pair already stored under an equal key.
     * @param key Key to store under.
     * @param value Value to store.
     * @return ErrorCode::Success if the operation was successful, ErrorCode::OutOfMemory if memory allocation failed.
     */
    ErrorCode Insert(const key_type& key, const value_type& value)
        requires(IsPOD<key_type> && IsPOD<value_type>);
    ErrorCode Insert(key_type&& key, value_type&& value);
    ErrorCode Insert(const key_type& key, value_type&& value)
        requires IsPOD<key_type>;
    ErrorCode Insert(key_type&& key, const value_type& value)
        requires IsPOD<value_type>;

    /**
     * Get the value stored under a key, storing a new one first when the map does not hold the key. One lookup does both, so counting
     * or grouping needs neither a Find before an Insert nor a second error path.
     * @param key Key to look for and, when the map does not hold it, to store under. Nothing is made from it unless it is stored:
     * - an rvalue is moved into the map, and left as it was when the map already holds an equal key;
     * - a const reference is copied, with Opal::Clone onto the map's allocator;
     * - the lookup type HashLookupKey names for key_type, a view for a string key, or anything that converts to it, is made into a
     *   key with that HashLookupKey's MakeKey. Counting words given as views then builds a string only for a word not seen before.
     * @param args Arguments for the new value's constructor, used only when the key is stored. With none, the value is value
     * initialized: zero for a number, empty for a container.
     * @return The value stored under the key; ErrorCode::OutOfMemory when the map had to grow and could not; or the error copying or
     * making the key reported, such as ErrorCode::OutOfMemory. On failure the pairs the map holds are as they were.
     */
    template <typename... Args>
    [[nodiscard]] Expected<value_type&, ErrorCode> GetOrInsert(const key_type& key, Args&&... args);
    template <typename... Args>
    [[nodiscard]] Expected<value_type&, ErrorCode> GetOrInsert(key_type&& key, Args&&... args);
    template <typename LookupType, typename... Args>
        requires HashLookupFor<KeyType, LookupType> && HashLookupMakesKey<KeyType>
    [[nodiscard]] Expected<value_type&, ErrorCode> GetOrInsert(const LookupType& key, Args&&... args);

    /**
     * Get the value stored under a key, storing a pair a function makes first when the map does not hold the key. Like GetOrInsert,
     * but the function makes both the key and the value, and can fail: for a key type that cannot be made from its lookup type, or
     * a value that is built from the key or takes memory.
     * @param key Key to look for: a key_type, or the lookup type HashLookupKey names for it, or anything that converts to that.
     * @param make Called with no arguments, only when the map does not hold the key. Returns Expected<pair_type, ErrorCode>. The key
     * of the pair has to equal `key`; a key that does not is a contract violation. It must not add to this map or remove from it,
     * so a value that needs other values of the map gets them before the call; doing either is a contract violation too.
     * @return The value stored under the key; ErrorCode::OutOfMemory when the map had to grow and could not; or the error `make`
     * returned. On failure the pairs the map holds are as they were.
     */
    template <typename MakeFunction>
    [[nodiscard]] Expected<value_type&, ErrorCode> GetOrInsertWith(const key_type& key, MakeFunction&& make);
    template <typename LookupType, typename MakeFunction>
        requires HashLookupFor<KeyType, LookupType>
    [[nodiscard]] Expected<value_type&, ErrorCode> GetOrInsertWith(const LookupType& key, MakeFunction&& make);

    /**
     * Removes the pair stored under a key.
     * @param key Key to remove.
     * @return ErrorCode::Success if the pair was removed, ErrorCode::NotFound if the map does not hold the key.
     */
    ErrorCode Erase(const key_type& key);
    template <typename LookupType>
        requires HashLookupFor<KeyType, LookupType>
    ErrorCode Erase(const LookupType& key);

    /**
     * Removes the pair an iterator refers to.
     * @param it Iterator into this map.
     * @return ErrorCode::Success if the pair was removed, ErrorCode::OutOfBounds if the iterator is not in [begin(), end()),
     * ErrorCode::InvalidArgument if it does not refer to a pair.
     */
    ErrorCode Erase(iterator it);
    ErrorCode Erase(const_iterator it);

    /**
     * Removes every pair in [first, last).
     * @param first Iterator to the first pair to remove.
     * @param last Iterator past the last pair to remove.
     * @return ErrorCode::Success if the pairs were removed, ErrorCode::OutOfBounds if the range is not a valid range of this map,
     * ErrorCode::InvalidArgument if either end is neither end() nor a pair, which a stale iterator can be. Nothing is removed on
     * failure.
     */
    ErrorCode Erase(iterator first, iterator last);
    ErrorCode Erase(const_iterator first, const_iterator last);

    /** Removes every pair. Keeps the room the map has already made. */
    void Clear();

    /** @return The allocator the map takes its memory from. A map always has one. */
    [[nodiscard]] AllocatorBase& GetAllocator() const { return *m_allocator; }

    /**
     * Copies the contents into an array. The order is unspecified, and is the same for all three.
     * @param allocator Allocator for the array and the copies in it. If nullptr, the default allocator is used.
     * @return Array holding a copy of every pair, key or value, or ErrorCode::OutOfMemory when the array or a copy could not be
     * allocated.
     */
    [[nodiscard]] Expected<DynamicArray<pair_type>, ErrorCode> ToArray(AllocatorBase* allocator = nullptr) const;
    [[nodiscard]] Expected<DynamicArray<key_type>, ErrorCode> ToArrayOfKeys(AllocatorBase* allocator = nullptr) const;
    [[nodiscard]] Expected<DynamicArray<value_type>, ErrorCode> ToArrayOfValues(AllocatorBase* allocator = nullptr) const;

    iterator begin() { return FindFirstIterator(); }
    const_iterator begin() const { return FindFirstIterator(); }
    const_iterator cbegin() const { return FindFirstIterator(); }
    iterator end() { return iterator{this, ~u64{}}; }
    const_iterator end() const { return const_iterator{this, ~u64{}}; }
    const_iterator cend() const { return const_iterator{this, ~u64{}}; }

private:
    friend class HashMapIterator<HashMap>;
    friend class HashMapConstIterator<HashMap>;

    iterator FindFirstIterator();
    const_iterator FindFirstIterator() const;

    // Advances an iteration from the slot `index`, carrying `mask` as Impl::FindNextFull describes. Returns ~u64{} at the end.
    u64 FindNextIndex(u64 index, u32& mask) const;

    // By slot index, as the iterators reach a pair. Named apart from the lookups by key so that a key type of u64 does not
    // make every call ambiguous.
    pair_type& GetAt(u64 index);
    const pair_type& GetAt(u64 index) const;
    key_type& GetKeyAt(u64 index);
    const key_type& GetKeyAt(u64 index) const;
    value_type& GetValueAt(u64 index);
    const value_type& GetValueAt(u64 index) const;

    static u64 CalculateHash(const key_type& key)
    {
        Hasher<key_type> hasher;
        return hasher(key);
    }
    // Probes for a key_type, or for the lookup type HashLookupKey names along with its Hasher's hash.
    template <typename ProbeType>
    bool FindIndex(const ProbeType& key, u64 hash, u64& out_index) const;
    // Converts a key given as a lookup type through HashLookupKey and probes for it.
    template <typename LookupType>
    bool FindLookupIndex(const LookupType& key, u64& out_index) const;
    void OccupySlot(const key_type& key, const value_type& value, u64 hash, u64 index)
        requires(IsPOD<key_type> && IsPOD<value_type>);
    void OccupySlot(key_type&& key, value_type&& value, u64 hash, u64 index);
    void OccupySlot(const key_type& key, value_type&& value, u64 hash, u64 index)
        requires IsPOD<key_type>;
    void OccupySlot(key_type&& key, const value_type& value, u64 hash, u64 index)
        requires IsPOD<value_type>;
    // Probes for `probe`. On a hit, out_index is its slot and the result true; on a miss, the map has made room for one more pair,
    // out_index is the free slot it goes in and the result false. Fails only when growing does.
    template <typename ProbeType>
    Expected<bool, ErrorCode> FindOrMakeRoom(const ProbeType& probe, u64 hash, u64& out_index);
    // Probes for `probe`, and on a miss stores the key make_key() returns, an Expected<key_type, ErrorCode>, with a value made from
    // args. The key is made only after the map has made room, so that a key moved in is untouched when growing fails.
    template <typename ProbeType, typename MakeKeyFunction, typename... Args>
    Expected<value_type&, ErrorCode> GetOrInsertImpl(const ProbeType& probe, u64 hash, MakeKeyFunction&& make_key, Args&&... args);
    // Probes for `probe`, and on a miss stores the pair make() returns, an Expected<pair_type, ErrorCode>.
    template <typename ProbeType, typename MakeFunction>
    Expected<value_type&, ErrorCode> GetOrInsertWithImpl(const ProbeType& probe, u64 hash, MakeFunction& make);
    void DeleteSlot(u64 index);
    void DestroyAllPairs();
    ErrorCode Grow();

    AllocatorBase* m_allocator = nullptr;
    i8* m_control_bytes = nullptr;
    pair_type* m_slots = nullptr;
    u64 m_capacity = 0;
    // Varies the group a hash starts probing from per table. Set when the table allocates and shared with its clones.
    u64 m_seed = 0;
    u64 m_size = 0;
    u64 m_growth_left = 0;
};

}  // namespace Opal

template <typename KeyType, typename ValueType>
Opal::HashMap<KeyType, ValueType>::HashMap(AllocatorBase* allocator) noexcept
    : m_allocator(allocator != nullptr ? allocator : GetDefaultAllocator())
{
}

template <typename KeyType, typename ValueType>
Opal::Expected<Opal::HashMap<KeyType, ValueType>, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::Create(size_type capacity,
                                                                                                            AllocatorBase* allocator)
{
    using Result = Expected<HashMap, ErrorCode>;
    HashMap map(allocator);
    OPAL_TRY(map.Reserve(capacity));
    return Result(Move(map));
}

template <typename KeyType, typename ValueType>
Opal::Expected<Opal::HashMap<KeyType, ValueType>, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::Create(
    const ArrayView<Pair<KeyType, ValueType>>& pairs, AllocatorBase* allocator)
{
    using Result = Expected<HashMap, ErrorCode>;
    HashMap map(allocator);
    OPAL_TRY(map.Reserve(pairs.GetSize()));
    for (const auto& pair : pairs)
    {
        OPAL_TRY_LET(key_type key, Opal::Clone(pair.key, map.m_allocator));
        OPAL_TRY_LET(value_type value, Opal::Clone(pair.value, map.m_allocator));
        OPAL_TRY(map.Insert(Move(key), Move(value)));
    }
    return Result(Move(map));
}

template <typename KeyType, typename ValueType>
Opal::Expected<Opal::HashMap<KeyType, ValueType>, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::Create(
    std::initializer_list<pair_type> pairs, AllocatorBase* allocator)
{
    using Result = Expected<HashMap, ErrorCode>;
    HashMap map(allocator);
    OPAL_TRY(map.Reserve(pairs.size()));
    for (const auto& pair : pairs)
    {
        OPAL_TRY_LET(key_type key, Opal::Clone(pair.key, map.m_allocator));
        OPAL_TRY_LET(value_type value, Opal::Clone(pair.value, map.m_allocator));
        OPAL_TRY(map.Insert(Move(key), Move(value)));
    }
    return Result(Move(map));
}

template <typename KeyType, typename ValueType>
Opal::HashMap<KeyType, ValueType>::HashMap(HashMap&& other) noexcept
    : m_allocator(other.m_allocator),
      m_control_bytes(other.m_control_bytes),
      m_slots(other.m_slots),
      m_capacity(other.m_capacity),
      m_seed(other.m_seed),
      m_size(other.m_size),
      m_growth_left(other.m_growth_left)
{
    other.m_control_bytes = nullptr;
    other.m_slots = nullptr;
    other.m_capacity = 0;
    other.m_seed = 0;
    other.m_size = 0;
    other.m_growth_left = 0;
}

template <typename KeyType, typename ValueType>
Opal::HashMap<KeyType, ValueType>& Opal::HashMap<KeyType, ValueType>::operator=(HashMap&& other) noexcept
{
    if (this == &other)
    {
        return *this;
    }

    DestroyAllPairs();
    m_allocator->Free(m_control_bytes);

    m_allocator = other.m_allocator;
    m_control_bytes = other.m_control_bytes;
    m_slots = other.m_slots;
    m_growth_left = other.m_growth_left;
    m_size = other.m_size;
    m_capacity = other.m_capacity;
    m_seed = other.m_seed;

    other.m_control_bytes = nullptr;
    other.m_slots = nullptr;
    other.m_growth_left = 0;
    other.m_size = 0;
    other.m_capacity = 0;
    other.m_seed = 0;

    return *this;
}

template <typename KeyType, typename ValueType>
Opal::HashMap<KeyType, ValueType>::HashMap::~HashMap()
{
    DestroyAllPairs();
    m_allocator->Free(m_control_bytes);
}

template <typename KeyType, typename ValueType>
void Opal::HashMap<KeyType, ValueType>::DestroyAllPairs()
{
    if (m_control_bytes == nullptr)
    {
        return;
    }
    for (u64 i = 0; i < m_capacity; ++i)
    {
        if (Impl::IsControlFull(m_control_bytes[i]))
        {
            m_slots[i].key.~KeyType();
            m_slots[i].value.~ValueType();
        }
    }
}

template <typename KeyType, typename ValueType>
Opal::Expected<Opal::HashMap<KeyType, ValueType>, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::Clone(AllocatorBase* allocator) const
    requires Clonable<KeyType> && Clonable<ValueType>
{
    using Result = Expected<HashMap, ErrorCode>;
    allocator = allocator == nullptr ? GetDefaultAllocator() : allocator;
    HashMap clone(allocator);
    if (m_control_bytes == nullptr)
    {
        return Result(Move(clone));
    }
    OPAL_TRY(clone.Reserve(m_capacity));
    clone.m_seed = m_seed;
    // Same capacity and seed, so every pair keeps its slot and none is hashed again. The control bytes come over as they are,
    // erased markers included, since a probe that passed over an erased slot on the way in has to pass over it on the way back.
    if constexpr (IsPOD<key_type> && IsPOD<value_type>)
    {
        memcpy(clone.m_slots, m_slots, m_capacity * sizeof(pair_type));
    }
    else
    {
        // Each slot is marked as it is filled, so a clone that fails part way still destroys what it holds.
        for (const_iterator it = cbegin(); it != cend(); ++it)
        {
            const u64 index = it.GetIndex();
            OPAL_TRY(CloneAt(&clone.m_slots[index], m_slots[index], allocator));
            Impl::SetControlByte(index, m_control_bytes[index], clone.m_control_bytes, m_capacity);
            clone.m_size++;
        }
    }
    memcpy(clone.m_control_bytes, m_control_bytes, m_capacity + Impl::k_group_width);
    clone.m_size = m_size;
    clone.m_growth_left = m_growth_left;
    return Result(Move(clone));
}

template <typename KeyType, typename ValueType>
Opal::ErrorCode Opal::HashMap<KeyType, ValueType>::Reserve(size_type capacity)
{
    // Far beyond any memory there is, and low enough that the size of the block below cannot wrap around.
    constexpr u64 k_max_capacity = (u64{1} << 60) / (sizeof(pair_type) + 2);
    if (capacity > k_max_capacity) [[unlikely]]
    {
        return ErrorCode::OutOfMemory;
    }
    u64 new_capacity = Impl::GetNextPowerOf2MinusOne(capacity < k_default_capacity ? k_default_capacity : capacity);
    // Probing walks until it meets a slot that was never occupied, so a table that cannot hold the pairs already in the map with room to
    // spare would corrupt them and never terminate. Raise the request rather than honour it.
    while (Impl::GetGrowthThreshold(new_capacity) < m_size)
    {
        new_capacity = (new_capacity << 1) | 1;
    }
    u64 new_size = 0;
    // Control bytes and pairs share one allocation, so the block has to satisfy whichever of the two needs the stricter alignment, and the
    // pairs have to start at an offset that keeps it.
    constexpr u64 k_slot_alignment = alignof(pair_type) > 16 ? alignof(pair_type) : 16;
    const u64 control_bytes_size = Impl::GetNextPowerOf2MinusOne(new_capacity + Impl::k_group_width) + 1;
    const u64 slots_offset = (control_bytes_size + k_slot_alignment - 1) & ~(k_slot_alignment - 1);
    const u64 size_to_allocate = slots_offset + (new_capacity * sizeof(pair_type));

    i8* new_control_bytes = static_cast<i8*>(m_allocator->Alloc(size_to_allocate, k_slot_alignment));
    if (new_control_bytes == nullptr)
    {
        return ErrorCode::OutOfMemory;
    }
    memset(new_control_bytes, Impl::k_control_empty, control_bytes_size);
    const u64 new_seed = Impl::MakeTableSeed(new_control_bytes);
    new_control_bytes[new_capacity] = Impl::k_control_sentinel;
    pair_type* new_slots = reinterpret_cast<pair_type*>(new_control_bytes + slots_offset);

    if (m_capacity > 0)
    {
        for (pair_type& pair : *this)
        {
            const u64 hash = CalculateHash(pair.key);
            u64 offset = Impl::GetHash1(hash, new_seed) & new_capacity;
            while (true)
            {
                const i8* group = new_control_bytes + offset;
                if (BitMask<u32> not_full_mask = Impl::GetGroupNotFull(group))
                {
                    u64 slot_index = offset + not_full_mask.GetLowestSetBitIndex();
                    slot_index &= new_capacity;
                    Impl::SetControlByte(slot_index, Impl::GetHash2(hash), new_control_bytes, new_capacity);
                    // Invokes move constructors on allocated memory
                    new (&new_slots[slot_index].key) KeyType(Move(pair.key));
                    new (&new_slots[slot_index].value) ValueType(Move(pair.value));
                    new_size++;
                    break;
                }
                offset = (offset + Impl::k_group_width) & new_capacity;
            }
            // Invokes destructors on the slot we just moved out of
            pair.key.~KeyType();
            pair.value.~ValueType();
        }
    }

    m_allocator->Free(m_control_bytes);

    m_capacity = new_capacity;
    m_seed = new_seed;
    m_size = new_size;
    m_growth_left = m_capacity - m_size;
    m_control_bytes = new_control_bytes;
    m_slots = new_slots;

    return ErrorCode::Success;
}

template <typename KeyType, typename ValueType>
Opal::ErrorCode Opal::HashMap<KeyType, ValueType>::Grow()
{
    // Erasing a pair frees a slot but not the growth budget, since the slot it leaves behind still has to be probed through. When those
    // deleted slots, rather than live pairs, are what filled the table, reallocate at the same capacity to drop them instead of growing.
    if (m_size + 1 <= Impl::GetGrowthThreshold(m_capacity) / 2)
    {
        return Reserve(m_capacity);
    }
    return Reserve(m_capacity + 1);
}

template <typename KeyType, typename ValueType>
template <typename ProbeType>
bool Opal::HashMap<KeyType, ValueType>::FindIndex(const ProbeType& key, u64 hash, u64& out_index) const
{
    if (m_control_bytes == nullptr)
    {
        return false;
    }
    u64 offset = Impl::GetHash1(hash, m_seed) & m_capacity;
    while (true)
    {
        const i8* group = m_control_bytes + offset;
        const i8 hash2 = Impl::GetHash2(hash);
        // Get slots in this group that match lower 7-bits of the hash
        const BitMask<u32> match_mask = Impl::GetGroupMatch(group, hash2);
        // Iterate over matches by index, if the key from one of them matches we found our target
        for (const u32 i : match_mask)
        {
            const u64 pos = (offset + i) & m_capacity;
            if (Impl::IsKeyMatch(m_slots[pos].key, key))
            {
                out_index = pos;
                return true;
            }
        }
        // Key doesn't seem to exist so return first available slot position
        if (BitMask<u32> empty_group = Impl::GetGroupMatchEmpty(group))
        {
            out_index = (offset + empty_group.GetLowestSetBitIndex()) & m_capacity;
            break;
        }
        // Move to the next group
        offset = (offset + Impl::k_group_width) & m_capacity;
    }
    return false;
}

template <typename KeyType, typename ValueType>
Opal::HashMap<KeyType, ValueType>::iterator Opal::HashMap<KeyType, ValueType>::Find(const key_type& key)
{
    u64 index = 0;
    if (FindIndex(key, CalculateHash(key), index))
    {
        return iterator(this, index);
    }
    return end();
}

template <typename KeyType, typename ValueType>
Opal::HashMap<KeyType, ValueType>::const_iterator Opal::HashMap<KeyType, ValueType>::Find(const key_type& key) const
{
    u64 index = 0;
    if (FindIndex(key, CalculateHash(key), index))
    {
        return const_iterator(this, index);
    }
    return cend();
}

template <typename KeyType, typename ValueType>
bool Opal::HashMap<KeyType, ValueType>::Contains(const key_type& key) const
{
    u64 index = 0;
    return FindIndex(key, CalculateHash(key), index);
}

template <typename KeyType, typename ValueType>
template <typename LookupType>
bool Opal::HashMap<KeyType, ValueType>::FindLookupIndex(const LookupType& key, u64& out_index) const
{
    using LookupKeyType = typename HashLookupKey<KeyType>::Type;
    const LookupKeyType lookup_key(key);
    return FindIndex(lookup_key, Hasher<LookupKeyType>{}(lookup_key), out_index);
}

template <typename KeyType, typename ValueType>
template <typename LookupType>
    requires Opal::HashLookupFor<KeyType, LookupType>
Opal::HashMap<KeyType, ValueType>::iterator Opal::HashMap<KeyType, ValueType>::Find(const LookupType& key)
{
    u64 index = 0;
    if (FindLookupIndex(key, index))
    {
        return iterator(this, index);
    }
    return end();
}

template <typename KeyType, typename ValueType>
template <typename LookupType>
    requires Opal::HashLookupFor<KeyType, LookupType>
Opal::HashMap<KeyType, ValueType>::const_iterator Opal::HashMap<KeyType, ValueType>::Find(const LookupType& key) const
{
    u64 index = 0;
    if (FindLookupIndex(key, index))
    {
        return const_iterator(this, index);
    }
    return cend();
}

template <typename KeyType, typename ValueType>
template <typename LookupType>
    requires Opal::HashLookupFor<KeyType, LookupType>
bool Opal::HashMap<KeyType, ValueType>::Contains(const LookupType& key) const
{
    u64 index = 0;
    return FindLookupIndex(key, index);
}

template <typename KeyType, typename ValueType>
template <typename LookupType>
    requires Opal::HashLookupFor<KeyType, LookupType>
Opal::Expected<typename Opal::HashMap<KeyType, ValueType>::value_type&, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::GetValue(
    const LookupType& key)
{
    using Result = Expected<value_type&, ErrorCode>;
    u64 index = 0;
    if (!FindLookupIndex(key, index))
    {
        return Result(Unexpected(ErrorCode::NotFound));
    }
    return Result(m_slots[index].value);
}

template <typename KeyType, typename ValueType>
template <typename LookupType>
    requires Opal::HashLookupFor<KeyType, LookupType>
Opal::Expected<const typename Opal::HashMap<KeyType, ValueType>::value_type&, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::GetValue(
    const LookupType& key) const
{
    using Result = Expected<const value_type&, ErrorCode>;
    u64 index = 0;
    if (!FindLookupIndex(key, index))
    {
        return Result(Unexpected(ErrorCode::NotFound));
    }
    return Result(m_slots[index].value);
}

template <typename KeyType, typename ValueType>
template <typename LookupType>
    requires Opal::HashLookupFor<KeyType, LookupType>
Opal::HashMap<KeyType, ValueType>::value_type& Opal::HashMap<KeyType, ValueType>::GetValueUnchecked(const LookupType& key)
{
    u64 index = 0;
    [[maybe_unused]] const bool found = FindLookupIndex(key, index);
    OPAL_ASSERT(found, "Key not found");
    return m_slots[index].value;
}

template <typename KeyType, typename ValueType>
template <typename LookupType>
    requires Opal::HashLookupFor<KeyType, LookupType>
const typename Opal::HashMap<KeyType, ValueType>::value_type& Opal::HashMap<KeyType, ValueType>::GetValueUnchecked(
    const LookupType& key) const
{
    u64 index = 0;
    [[maybe_unused]] const bool found = FindLookupIndex(key, index);
    OPAL_ASSERT(found, "Key not found");
    return m_slots[index].value;
}

template <typename KeyType, typename ValueType>
template <typename LookupType>
    requires Opal::HashLookupFor<KeyType, LookupType>
Opal::ErrorCode Opal::HashMap<KeyType, ValueType>::Erase(const LookupType& key)
{
    u64 index = 0;
    if (FindLookupIndex(key, index))
    {
        DeleteSlot(index);
        return ErrorCode::Success;
    }
    return ErrorCode::NotFound;
}

template <typename KeyType, typename ValueType>
void Opal::HashMap<KeyType, ValueType>::OccupySlot(const key_type& key, const value_type& value, u64 hash, u64 index)
    requires(IsPOD<key_type> && IsPOD<value_type>)
{
    Impl::SetControlByte(index, Impl::GetHash2(hash), m_control_bytes, m_capacity);
    new (&m_slots[index].key) KeyType(key);
    new (&m_slots[index].value) ValueType(value);
    m_size++;
    m_growth_left--;
}

template <typename KeyType, typename ValueType>
void Opal::HashMap<KeyType, ValueType>::OccupySlot(key_type&& key, value_type&& value, u64 hash, u64 index)
{
    Impl::SetControlByte(index, Impl::GetHash2(hash), m_control_bytes, m_capacity);
    new (&m_slots[index].key) KeyType(Move(key));
    new (&m_slots[index].value) ValueType(Move(value));
    m_size++;
    m_growth_left--;
}

template <typename KeyType, typename ValueType>
void Opal::HashMap<KeyType, ValueType>::OccupySlot(const key_type& key, value_type&& value, u64 hash, u64 index)
    requires IsPOD<key_type>
{
    Impl::SetControlByte(index, Impl::GetHash2(hash), m_control_bytes, m_capacity);
    new (&m_slots[index].key) KeyType(key);
    new (&m_slots[index].value) ValueType(Move(value));
    m_size++;
    m_growth_left--;
}

template <typename KeyType, typename ValueType>
void Opal::HashMap<KeyType, ValueType>::OccupySlot(key_type&& key, const value_type& value, u64 hash, u64 index)
    requires IsPOD<value_type>
{
    Impl::SetControlByte(index, Impl::GetHash2(hash), m_control_bytes, m_capacity);
    new (&m_slots[index].key) KeyType(Move(key));
    new (&m_slots[index].value) ValueType(value);
    m_size++;
    m_growth_left--;
}

template <typename KeyType, typename ValueType>
void Opal::HashMap<KeyType, ValueType>::DeleteSlot(u64 index)
{
    m_slots[index].key.~key_type();
    m_slots[index].value.~value_type();
    m_size--;
    Impl::SetControlByte(index, Impl::k_control_deleted, m_control_bytes, m_capacity);
}

template <typename KeyType, typename ValueType>
Opal::Expected<typename Opal::HashMap<KeyType, ValueType>::value_type&, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::GetValue(
    const key_type& key)
{
    using Result = Expected<value_type&, ErrorCode>;
    iterator it = Find(key);
    if (it == end())
    {
        return Result(Unexpected(ErrorCode::NotFound));
    }
    return Result(it.GetValue());
}

template <typename KeyType, typename ValueType>
Opal::Expected<const typename Opal::HashMap<KeyType, ValueType>::value_type&, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::GetValue(
    const key_type& key) const
{
    using Result = Expected<const value_type&, ErrorCode>;
    const_iterator it = Find(key);
    if (it == cend())
    {
        return Result(Unexpected(ErrorCode::NotFound));
    }
    return Result(it.GetValue());
}

template <typename KeyType, typename ValueType>
Opal::HashMap<KeyType, ValueType>::value_type& Opal::HashMap<KeyType, ValueType>::GetValueUnchecked(const key_type& key)
{
    iterator it = Find(key);
    OPAL_ASSERT(it != end(), "Key not found");
    return it.GetValue();
}

template <typename KeyType, typename ValueType>
const typename Opal::HashMap<KeyType, ValueType>::value_type& Opal::HashMap<KeyType, ValueType>::GetValueUnchecked(
    const key_type& key) const
{
    const_iterator it = Find(key);
    OPAL_ASSERT(it != cend(), "Key not found");
    return it.GetValue();
}

template <typename KeyType, typename ValueType>
Opal::ErrorCode Opal::HashMap<KeyType, ValueType>::Insert(const key_type& key, const value_type& value)
    requires(IsPOD<key_type> && IsPOD<value_type>)
{
    const u64 hash = CalculateHash(key);
    u64 index = 0;
    if (FindIndex(key, hash, index))
    {
        m_slots[index].key = key;
        m_slots[index].value = value;
        return ErrorCode::Success;
    }

    if (m_capacity - m_growth_left >= Impl::GetGrowthThreshold(m_capacity))
    {
        OPAL_TRY(Grow());
        // We have to get the index again since we rehashed the table
        FindIndex(key, hash, index);
    }

    OccupySlot(key, value, hash, index);
    return ErrorCode::Success;
}

template <typename KeyType, typename ValueType>
Opal::ErrorCode Opal::HashMap<KeyType, ValueType>::Insert(key_type&& key, value_type&& value)
{
    const u64 hash = CalculateHash(key);
    u64 index = 0;
    if (FindIndex(key, hash, index))
    {
        m_slots[index].key = Move(key);
        m_slots[index].value = Move(value);
        return ErrorCode::Success;
    }

    if (m_capacity - m_growth_left >= Impl::GetGrowthThreshold(m_capacity))
    {
        OPAL_TRY(Grow());
        // We have to get the index again since we rehashed the table
        FindIndex(key, hash, index);
    }

    OccupySlot(Move(key), Move(value), hash, index);
    return ErrorCode::Success;
}

template <typename KeyType, typename ValueType>
Opal::ErrorCode Opal::HashMap<KeyType, ValueType>::Insert(const key_type& key, value_type&& value)
    requires IsPOD<key_type>
{
    const u64 hash = CalculateHash(key);
    u64 index = 0;
    if (FindIndex(key, hash, index))
    {
        m_slots[index].key = key;
        m_slots[index].value = Move(value);
        return ErrorCode::Success;
    }

    if (m_capacity - m_growth_left >= Impl::GetGrowthThreshold(m_capacity))
    {
        OPAL_TRY(Grow());
        // We have to get the index again since we rehashed the table
        FindIndex(key, hash, index);
    }

    OccupySlot(key, Move(value), hash, index);
    return ErrorCode::Success;
}

template <typename KeyType, typename ValueType>
Opal::ErrorCode Opal::HashMap<KeyType, ValueType>::Insert(key_type&& key, const value_type& value)
    requires IsPOD<value_type>
{
    const u64 hash = CalculateHash(key);
    u64 index = 0;
    if (FindIndex(key, hash, index))
    {
        m_slots[index].key = Move(key);
        m_slots[index].value = value;
        return ErrorCode::Success;
    }

    if (m_capacity - m_growth_left >= Impl::GetGrowthThreshold(m_capacity))
    {
        OPAL_TRY(Grow());
        // We have to get the index again since we rehashed the table
        FindIndex(key, hash, index);
    }

    OccupySlot(Move(key), value, hash, index);
    return ErrorCode::Success;
}

template <typename KeyType, typename ValueType>
template <typename... Args>
Opal::Expected<typename Opal::HashMap<KeyType, ValueType>::value_type&, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::GetOrInsert(
    const key_type& key, Args&&... args)
{
    return GetOrInsertImpl(
        key, CalculateHash(key), [this, &key] { return Opal::Clone(key, m_allocator); }, Forward<Args>(args)...);
}

template <typename KeyType, typename ValueType>
template <typename... Args>
Opal::Expected<typename Opal::HashMap<KeyType, ValueType>::value_type&, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::GetOrInsert(
    key_type&& key, Args&&... args)
{
    return GetOrInsertImpl(
        key, CalculateHash(key), [&key] { return Expected<key_type, ErrorCode>(Move(key)); }, Forward<Args>(args)...);
}

template <typename KeyType, typename ValueType>
template <typename LookupType, typename... Args>
    requires Opal::HashLookupFor<KeyType, LookupType> && Opal::HashLookupMakesKey<KeyType>
Opal::Expected<typename Opal::HashMap<KeyType, ValueType>::value_type&, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::GetOrInsert(
    const LookupType& key, Args&&... args)
{
    using LookupKeyType = typename HashLookupKey<KeyType>::Type;
    const LookupKeyType lookup_key(key);
    return GetOrInsertImpl(
        lookup_key, Hasher<LookupKeyType>{}(lookup_key),
        [this, &lookup_key] { return HashLookupKey<KeyType>::MakeKey(lookup_key, m_allocator); }, Forward<Args>(args)...);
}

template <typename KeyType, typename ValueType>
template <typename ProbeType, typename MakeKeyFunction, typename... Args>
Opal::Expected<typename Opal::HashMap<KeyType, ValueType>::value_type&, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::GetOrInsertImpl(
    const ProbeType& probe, u64 hash, MakeKeyFunction&& make_key, Args&&... args)
{
    using Result = Expected<value_type&, ErrorCode>;
    u64 index = 0;
    const Expected<bool, ErrorCode> found = FindOrMakeRoom(probe, hash, index);
    if (!found.HasValue())
    {
        return Result(Unexpected(found.GetError()));
    }
    if (found.GetValue())
    {
        return Result(m_slots[index].value);
    }

    Expected<key_type, ErrorCode> key = make_key();
    if (!key.HasValue())
    {
        return Result(Unexpected(key.GetError()));
    }
    Impl::SetControlByte(index, Impl::GetHash2(hash), m_control_bytes, m_capacity);
    new (&m_slots[index].key) KeyType(Move(key.GetValue()));
    new (&m_slots[index].value) ValueType(Forward<Args>(args)...);
    m_size++;
    m_growth_left--;
    return Result(m_slots[index].value);
}

template <typename KeyType, typename ValueType>
template <typename ProbeType>
Opal::Expected<bool, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::FindOrMakeRoom(const ProbeType& probe, u64 hash, u64& out_index)
{
    using Result = Expected<bool, ErrorCode>;
    if (FindIndex(probe, hash, out_index))
    {
        return Result(true);
    }
    if (m_capacity - m_growth_left >= Impl::GetGrowthThreshold(m_capacity))
    {
        if (const ErrorCode error = Grow(); error != ErrorCode::Success)
        {
            return Result(Unexpected(error));
        }
        FindIndex(probe, hash, out_index);
    }
    return Result(false);
}

template <typename KeyType, typename ValueType>
template <typename MakeFunction>
Opal::Expected<typename Opal::HashMap<KeyType, ValueType>::value_type&, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::GetOrInsertWith(
    const key_type& key, MakeFunction&& make)
{
    return GetOrInsertWithImpl(key, CalculateHash(key), make);
}

template <typename KeyType, typename ValueType>
template <typename LookupType, typename MakeFunction>
    requires Opal::HashLookupFor<KeyType, LookupType>
Opal::Expected<typename Opal::HashMap<KeyType, ValueType>::value_type&, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::GetOrInsertWith(
    const LookupType& key, MakeFunction&& make)
{
    using LookupKeyType = typename HashLookupKey<KeyType>::Type;
    const LookupKeyType lookup_key(key);
    return GetOrInsertWithImpl(lookup_key, Hasher<LookupKeyType>{}(lookup_key), make);
}

template <typename KeyType, typename ValueType>
template <typename ProbeType, typename MakeFunction>
Opal::Expected<typename Opal::HashMap<KeyType, ValueType>::value_type&, Opal::ErrorCode>
Opal::HashMap<KeyType, ValueType>::GetOrInsertWithImpl(const ProbeType& probe, u64 hash, MakeFunction& make)
{
    using Result = Expected<value_type&, ErrorCode>;
    u64 index = 0;
    const Expected<bool, ErrorCode> found = FindOrMakeRoom(probe, hash, index);
    if (!found.HasValue())
    {
        return Result(Unexpected(found.GetError()));
    }
    if (found.GetValue())
    {
        return Result(m_slots[index].value);
    }

    const u64 capacity_before = m_capacity;
    const u64 size_before = m_size;
    const u64 growth_left_before = m_growth_left;
    Expected<pair_type, ErrorCode> pair = make();
    OPAL_VERIFY(m_capacity == capacity_before && m_size == size_before && m_growth_left == growth_left_before,
                "The function given to GetOrInsertWith added to or removed from the map");
    if (!pair.HasValue())
    {
        return Result(Unexpected(pair.GetError()));
    }
    OPAL_VERIFY(Impl::IsKeyMatch(pair.GetValue().key, probe), "GetOrInsertWith made a key that does not equal the one looked up");
    OPAL_ASSERT(CalculateHash(pair.GetValue().key) == hash, "GetOrInsertWith made a key that hashes apart from the one looked up");
    Impl::SetControlByte(index, Impl::GetHash2(hash), m_control_bytes, m_capacity);
    new (&m_slots[index].key) KeyType(Move(pair.GetValue().key));
    new (&m_slots[index].value) ValueType(Move(pair.GetValue().value));
    m_size++;
    m_growth_left--;
    return Result(m_slots[index].value);
}

template <typename KeyType, typename ValueType>
Opal::ErrorCode Opal::HashMap<KeyType, ValueType>::Erase(const key_type& key)
{
    u64 index = 0;
    if (FindIndex(key, CalculateHash(key), index))
    {
        DeleteSlot(index);
        return ErrorCode::Success;
    }
    return ErrorCode::NotFound;
}

template <typename KeyType, typename ValueType>
Opal::ErrorCode Opal::HashMap<KeyType, ValueType>::Erase(iterator it)
{
    if (it < begin() || it >= end())
    {
        return ErrorCode::OutOfBounds;
    }
    const u64 index = it.GetIndex();
    if (Impl::IsControlFull(m_control_bytes[index]))
    {
        DeleteSlot(index);
        return ErrorCode::Success;
    }
    return ErrorCode::InvalidArgument;
}

template <typename KeyType, typename ValueType>
Opal::ErrorCode Opal::HashMap<KeyType, ValueType>::Erase(const_iterator it)
{
    if (it < cbegin() || it >= cend())
    {
        return ErrorCode::OutOfBounds;
    }
    const u64 index = it.GetIndex();
    if (Impl::IsControlFull(m_control_bytes[index]))
    {
        DeleteSlot(index);
        return ErrorCode::Success;
    }
    return ErrorCode::InvalidArgument;
}

template <typename KeyType, typename ValueType>
Opal::ErrorCode Opal::HashMap<KeyType, ValueType>::Erase(iterator first, iterator last)
{
    if (first < begin() || first > end() || last < first || last > end())
    {
        return ErrorCode::OutOfBounds;
    }
    // Stepping only ever lands on a pair or on end(), so checking the two ends checks every position in between, and the map is
    // left as it was when either does not refer to a pair.
    if ((first != last && !Impl::IsControlFull(m_control_bytes[first.GetIndex()])) ||
        (last != end() && !Impl::IsControlFull(m_control_bytes[last.GetIndex()])))
    {
        return ErrorCode::InvalidArgument;
    }
    for (auto it = first; it != last; ++it)
    {
        DeleteSlot(it.GetIndex());
    }
    return ErrorCode::Success;
}

template <typename KeyType, typename ValueType>
Opal::ErrorCode Opal::HashMap<KeyType, ValueType>::Erase(const_iterator first, const_iterator last)
{
    if (first < cbegin() || first > cend() || last < first || last > cend())
    {
        return ErrorCode::OutOfBounds;
    }
    if ((first != last && !Impl::IsControlFull(m_control_bytes[first.GetIndex()])) ||
        (last != cend() && !Impl::IsControlFull(m_control_bytes[last.GetIndex()])))
    {
        return ErrorCode::InvalidArgument;
    }
    for (auto it = first; it != last; ++it)
    {
        DeleteSlot(it.GetIndex());
    }
    return ErrorCode::Success;
}

template <typename KeyType, typename ValueType>
void Opal::HashMap<KeyType, ValueType>::Clear()
{
    if (m_control_bytes == nullptr)
    {
        return;
    }
    DestroyAllPairs();
    memset(m_control_bytes, Impl::k_control_empty, m_capacity + Impl::k_group_width);
    m_control_bytes[m_capacity] = Impl::k_control_sentinel;
    m_growth_left = m_capacity;
    m_size = 0;
}

template <typename KeyType, typename ValueType>
Opal::Expected<Opal::DynamicArray<Opal::Pair<KeyType, ValueType>>, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::ToArray(
    AllocatorBase* allocator) const
{
    DynamicArray<pair_type> result(allocator);
    OPAL_TRY(result.Reserve(m_size));
    for (const auto& pair : *this)
    {
        OPAL_TRY_LET(pair_type copy, Opal::Clone(pair, &result.GetAllocator()));
        OPAL_TRY(result.PushBack(Move(copy)));
    }
    return result;
}

template <typename KeyType, typename ValueType>
Opal::Expected<Opal::DynamicArray<KeyType>, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::ToArrayOfKeys(
    AllocatorBase* allocator) const
{
    DynamicArray<key_type> result(allocator);
    OPAL_TRY(result.Reserve(m_size));
    for (const auto& pair : *this)
    {
        OPAL_TRY_LET(key_type copy, Opal::Clone(pair.key, &result.GetAllocator()));
        OPAL_TRY(result.PushBack(Move(copy)));
    }
    return result;
}

template <typename KeyType, typename ValueType>
Opal::Expected<Opal::DynamicArray<ValueType>, Opal::ErrorCode> Opal::HashMap<KeyType, ValueType>::ToArrayOfValues(
    AllocatorBase* allocator) const
{
    DynamicArray<value_type> result(allocator);
    OPAL_TRY(result.Reserve(m_size));
    for (const auto& pair : *this)
    {
        OPAL_TRY_LET(value_type copy, Opal::Clone(pair.value, &result.GetAllocator()));
        OPAL_TRY(result.PushBack(Move(copy)));
    }
    return result;
}

template <typename KeyType, typename ValueType>
Opal::HashMap<KeyType, ValueType>::iterator Opal::HashMap<KeyType, ValueType>::FindFirstIterator()
{
    u32 mask = 0;
    const u64 index = Impl::FindNextFull(m_control_bytes, ~u64{}, mask, m_capacity);
    return iterator(this, index, mask);
}

template <typename KeyType, typename ValueType>
Opal::HashMap<KeyType, ValueType>::const_iterator Opal::HashMap<KeyType, ValueType>::FindFirstIterator() const
{
    u32 mask = 0;
    const u64 index = Impl::FindNextFull(m_control_bytes, ~u64{}, mask, m_capacity);
    return const_iterator(this, index, mask);
}

template <typename KeyType, typename ValueType>
Opal::u64 Opal::HashMap<KeyType, ValueType>::FindNextIndex(u64 index, u32& mask) const
{
    if (index == ~u64{})
    {
        return ~u64{};
    }
    return Impl::FindNextFull(m_control_bytes, index, mask, m_capacity);
}

template <typename KeyType, typename ValueType>
Opal::HashMap<KeyType, ValueType>::pair_type& Opal::HashMap<KeyType, ValueType>::GetAt(u64 index)
{
    OPAL_ASSERT(Impl::IsControlFull(m_control_bytes[index]), "There is no valid key at this index!");
    return m_slots[index];
}

template <typename KeyType, typename ValueType>
const typename Opal::HashMap<KeyType, ValueType>::pair_type& Opal::HashMap<KeyType, ValueType>::GetAt(u64 index) const
{
    OPAL_ASSERT(Impl::IsControlFull(m_control_bytes[index]), "There is no valid key at this index!");
    return m_slots[index];
}

template <typename KeyType, typename ValueType>
typename Opal::HashMap<KeyType, ValueType>::key_type& Opal::HashMap<KeyType, ValueType>::GetKeyAt(u64 index)
{
    OPAL_ASSERT(Impl::IsControlFull(m_control_bytes[index]), "There is no valid key at this index!");
    return m_slots[index].key;
}

template <typename KeyType, typename ValueType>
const typename Opal::HashMap<KeyType, ValueType>::key_type& Opal::HashMap<KeyType, ValueType>::GetKeyAt(u64 index) const
{
    OPAL_ASSERT(Impl::IsControlFull(m_control_bytes[index]), "There is no valid key at this index!");
    return m_slots[index].key;
}

template <typename KeyType, typename ValueType>
typename Opal::HashMap<KeyType, ValueType>::value_type& Opal::HashMap<KeyType, ValueType>::GetValueAt(u64 index)
{
    OPAL_ASSERT(Impl::IsControlFull(m_control_bytes[index]), "There is no valid key at this index!");
    return m_slots[index].value;
}

template <typename KeyType, typename ValueType>
const typename Opal::HashMap<KeyType, ValueType>::value_type& Opal::HashMap<KeyType, ValueType>::GetValueAt(u64 index) const
{
    OPAL_ASSERT(Impl::IsControlFull(m_control_bytes[index]), "There is no valid key at this index!");
    return m_slots[index].value;
}
