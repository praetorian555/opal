#pragma once

#include "opal/types.h"
#include "opal/type-traits.h"
#include "opal/casts.h"

OPAL_START_DISABLE_WARNINGS
OPAL_DISABLE_WARNING("-Wold-style-cast")
OPAL_DISABLE_WARNING("-Wconversion")
#include "rapidhash/rapidhash.h"
OPAL_END_DISABLE_WARNINGS

namespace Opal
{
namespace Hash
{
/**
 * Calculates 64-bit hash from an array of bytes.
 * @param data Pointer to data to use to create a hash.
 * @param size Number of bytes of data to be used to create hash.
 * @param seed Specific seed to use. Default is 0.
 * @return Returns 64-bit hash value.
 */
inline u64 CalcRawArray(const u8* data, u64 size, u64 seed = 0);

/**
 * Calculates 64-bit hash from the POD object.
 * @tparam T Object type.
 * @param value Object.
 * @param seed Specific seed to use. Default is 0.
 * @return Returns 64-bit hash value.
 */
template <typename T>
u64 CalcPOD(const T& value, u64 seed = 0);

/**
 * Calculates 64-bit hash using container data. Ranges holding the same elements produce the same hash regardless of the container they
 * come from. Only meaningful for ranges of plain old data, since the bytes of the elements are what gets hashed, and only possible for
 * a range that keeps its elements in one block.
 * @tparam T Type of the container.
 * @param range Container object to use.
 * @param seed Specific seed to use. Default is 0.
 * @return Returns 64-bit hash value.
 */
template <typename T>
    requires ContiguousRange<T>
u64 CalcRange(const T& range, u64 seed = 0);

}  // namespace Hash

/**
 * @brief Class used to generate 64-bit hash value for a given type.
 *
 * Specialize this for any type used as a `HashSet` or `HashMap` key that is not covered below. Equal keys must produce equal hashes, so a
 * hasher should read the members that carry the value rather than the object's bytes. Reaching this primary template fails the build, which
 * is what a type with padding does.
 *
 * @tparam T Type of value for which to generate hash.
 */
template <typename T>
struct Hasher
{
    static_assert(k_always_false_value<T>,
                  "No Hasher for this type. Its bytes do not determine its value, which is the case for padding and for floating point "
                  "members, so hashing them would let two equal keys hash differently. Specialize Opal::Hasher for it.");
};

/**
 * Specialization for types whose value is fully determined by their bytes.
 *
 * Deliberately narrower than plain old data. A type with padding is trivially copyable and standard layout, but its padding bytes are
 * indeterminate, so two objects that compare equal can hash differently. Such a type falls through to the primary template and has to be
 * given a hasher of its own.
 *
 * @tparam T Type with a unique object representation.
 */
template <typename T>
    requires HasUniqueObjectRepresentations<T> && (!Range<T>)
struct Hasher<T>
{
    u64 operator()(const T& value) const
    {
        return Hash::CalcPOD(value);
    }
};

/**
 * Specialization for floating-point types, which have no unique object representation of their own: positive and negative zero compare
 * equal while their bytes differ. Both hash alike here.
 * @tparam T Floating-point type.
 */
template <typename T>
    requires FloatingPoint<T>
struct Hasher<T>
{
    u64 operator()(const T& value) const
    {
        return Hash::CalcPOD(value == T{0} ? T{0} : value);
    }
};

/**
 * Specialization for ranges that keep their elements in one block. A range that does not has no hasher until it is given one.
 * @tparam T Range type.
 */
template <typename T>
    requires ContiguousRange<T>
struct Hasher<T>
{
    u64 operator()(const T& value) const
    {
        return Hash::CalcRange(value);
    }
};

/**
 * @brief Names a type that a `HashSet<T>` or `HashMap<T, V>` can be searched with without building a `T`, such as a view for an owning
 * string.
 *
 * Specialize with `using Type = ...;`. `Type` has to be constructible from `const T&`, comparable with `==`, and hashed by `Hasher<Type>` to
 * the same value `Hasher<T>` gives the key it stands for. The primary template names no type, so a key type has no such lookup until it is
 * given one.
 *
 * A specialization may also build a key from its lookup type, so that `HashMap::GetOrInsert` can be given the lookup type and build a key
 * only when it stores one: `static Expected<T, ErrorCode> MakeKey(const Type& lookup, AllocatorBase* allocator)`, returning a key equal to
 * `lookup` on `allocator`, or the error that stopped it.
 *
 * @tparam T Key type.
 */
template <typename T>
struct HashLookupKey
{
};

/** Concept: LookupType is not KeyType itself, and converts to the type HashLookupKey names for KeyType. */
template <typename KeyType, typename LookupType>
concept HashLookupFor = requires { typename HashLookupKey<KeyType>::Type; } && !k_is_same_value<LookupType, KeyType> &&
                        Constructible<const LookupType&, typename HashLookupKey<KeyType>::Type>;

}  // namespace Opal

inline Opal::u64 Opal::Hash::CalcRawArray(const Opal::u8* data, Opal::u64 size, Opal::u64 seed)
{
    return rapidhash_withSeed(data, size, seed);
}

template <typename T>
Opal::u64 Opal::Hash::CalcPOD(const T& value, Opal::u64 seed)
{
    return CalcRawArray(reinterpret_cast<const u8*>(&value), sizeof(T), seed);
}

template <typename T>
    requires Opal::ContiguousRange<T>
Opal::u64 Opal::Hash::CalcRange(const T& range, Opal::u64 seed)
{
    if (range.empty())
    {
        return CalcRawArray(nullptr, 0, seed);
    }
    const u64 count = Narrow<u64>(range.end() - range.begin());
    return CalcRawArray(reinterpret_cast<const u8*>(&(*range.begin())), count * sizeof(*range.begin()), seed);
}
