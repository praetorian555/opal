#include "test-helpers.h"

#include "allocation-failure.h"

#include "opal/container/array-view.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/hash-map.h"
#include "opal/container/hash-set.h"
#include "opal/container/in-place-string.h"

#include "opal/clonable-base.h"
#include "opal/container/string.h"
#include "opal/container/string-view.h"

using namespace Opal;

TEST_CASE("Create a hash map", "[HashMap]")
{
    SECTION("Default constructor")
    {
        HashMap<i32, i32> map = HashMap<i32, i32>::Create(5).GetValue();
        REQUIRE(map.GetSize() == 0);
        REQUIRE(map.GetCapacity() == 7);

        REQUIRE(map.Insert(2, 7) == ErrorCode::Success);
        REQUIRE(map.GetSize() == 1);
        REQUIRE(map.Contains(2));
        REQUIRE(*map.GetValue(2) == 7);
    }
    SECTION("Clone")
    {
        HashMap<i32, i32> map = HashMap<i32, i32>::Create(5).GetValue();
        REQUIRE(map.Insert(2, 7) == ErrorCode::Success);
        REQUIRE(map.Insert(5, 14) == ErrorCode::Success);

        const HashMap<i32, i32> clone = map.Clone().GetValue();
        REQUIRE(clone.GetSize() == 2);
        REQUIRE(map.Contains(2));
        REQUIRE(*map.GetValue(2) == 7);
        REQUIRE(map.Contains(5));
        REQUIRE(*map.GetValue(5) == 14);
    }
    SECTION("Move")
    {
        HashMap<i32, i32> map = HashMap<i32, i32>::Create(5).GetValue();
        REQUIRE(map.Insert(2, 7) == ErrorCode::Success);
        REQUIRE(map.Insert(5, 14) == ErrorCode::Success);

        auto moved_map = Move(map);
        REQUIRE(moved_map.GetSize() == 2);
        REQUIRE(moved_map.Contains(2));
        REQUIRE(*moved_map.GetValue(2) == 7);
        REQUIRE(moved_map.Contains(5));
        REQUIRE(*moved_map.GetValue(5) == 14);

        REQUIRE(map.GetSize() == 0);
        REQUIRE(!map.Contains(2));
        REQUIRE(!map.Contains(5));
    }
    SECTION("Move Assignment")
    {
        HashMap<i32, i32> map = HashMap<i32, i32>::Create(5).GetValue();
        REQUIRE(map.Insert(2, 7) == ErrorCode::Success);
        REQUIRE(map.Insert(5, 14) == ErrorCode::Success);

        HashMap<i32, i32> second_map = HashMap<i32, i32>::Create(15).GetValue();
        REQUIRE(second_map.Insert(4, 12) == ErrorCode::Success);

        second_map = Move(map);
        REQUIRE(second_map.GetSize() == 2);
        REQUIRE(second_map.Contains(2));
        REQUIRE(*second_map.GetValue(2) == 7);
        REQUIRE(second_map.Contains(5));
        REQUIRE(*second_map.GetValue(5) == 14);

        REQUIRE(map.GetSize() == 0);
        REQUIRE(!map.Contains(2));
        REQUIRE(!map.Contains(5));
    }
    SECTION("Initializer list")
    {
        HashMap<i32, i32> map = HashMap<i32, i32>::Create({{2, 7}, {5, 14}}).GetValue();
        REQUIRE(map.GetSize() == 2);
        REQUIRE(map.Contains(2));
        REQUIRE(*map.GetValue(2) == 7);
        REQUIRE(map.Contains(5));
        REQUIRE(*map.GetValue(5) == 14);
    }
}

TEST_CASE("Hash map self move assignment", "[HashMap]")
{
    HashMap<StringUtf8, StringUtf8> map = HashMap<StringUtf8, StringUtf8>::Create(4).GetValue();
    REQUIRE(map.Insert("Hello", "World") == ErrorCode::Success);
    REQUIRE(map.Insert("name", "Marko") == ErrorCode::Success);

    HashMap<StringUtf8, StringUtf8>& alias = map;
    map = Move(alias);

    REQUIRE(map.GetSize() == 2);
    REQUIRE(map.Contains("Hello"));
    REQUIRE(*map.GetValue("Hello") == "World");
    REQUIRE(map.Contains("name"));
    REQUIRE(*map.GetValue("name") == "Marko");
}

TEST_CASE("Hash map use after move", "[HashMap]")
{
    HashMap<StringUtf8, StringUtf8> map = HashMap<StringUtf8, StringUtf8>::Create(4).GetValue();
    REQUIRE(map.Insert("Hello", "World") == ErrorCode::Success);
    const HashMap<StringUtf8, StringUtf8> moved(Move(map));

    SECTION("Queries on a moved from map are well defined")
    {
        REQUIRE(map.GetSize() == 0);
        REQUIRE(map.GetCapacity() == 0);
        REQUIRE(!map.Contains("Hello"));
        REQUIRE(map.Find("Hello") == map.end());
        REQUIRE(map.begin() == map.end());
        map.Clear();
        REQUIRE(map.GetSize() == 0);
    }
    SECTION("A moved from map can be filled again")
    {
        REQUIRE(map.Insert("Again", "Value") == ErrorCode::Success);
        REQUIRE(map.GetSize() == 1);
        REQUIRE(*map.GetValue("Again") == "Value");
        // The map must not come back as a degenerate table that cannot hold a pair.
        REQUIRE(map.GetCapacity() >= (HashMap<StringUtf8, StringUtf8>::k_default_capacity));
    }
}

TEST_CASE("Hash map insert", "[HashMap]")
{
    HashMap<i32, i32> map = HashMap<i32, i32>::Create(5).GetValue();
    REQUIRE(map.Insert(2, 7) == ErrorCode::Success);
    REQUIRE(map.GetSize() == 1);
    REQUIRE(map.Contains(2));
    REQUIRE(*map.GetValue(2) == 7);

    i32 key = 5;
    i32 value = 14;
    REQUIRE(map.Insert(key, value) == ErrorCode::Success);
    REQUIRE(map.GetSize() == 2);
    REQUIRE(map.Contains(key));
    REQUIRE(*map.GetValue(key) == value);
}

OPAL_START_DISABLE_WARNINGS
OPAL_DISABLE_MSVC_WARNING(4324)  // Padding the type is the whole point of this one.
struct alignas(64) CacheLineAlignedMapKey
{
    i32 value = 0;

    bool operator==(const CacheLineAlignedMapKey& other) const { return value == other.value; }
};
OPAL_END_DISABLE_WARNINGS

// Four bytes of value and sixty of padding. The default hasher for plain old data hashes the object's
// bytes, padding included, and padding is indeterminate, so two keys that compare equal would not hash
// equal. Hash the member that actually carries the value.
template <>
struct Opal::Hasher<CacheLineAlignedMapKey>
{
    u64 operator()(const CacheLineAlignedMapKey& key) const { return Hash::CalcPOD(key.value); }
};

TEST_CASE("Hash map reports failures through error codes", "[HashMap]")
{
    HashMap<i32, i32> map;

    SECTION("Insert and reserve succeed")
    {
        REQUIRE(map.Reserve(64) == ErrorCode::Success);
        REQUIRE(map.Insert(1, 10) == ErrorCode::Success);
        // Inserting over an existing key is an overwrite, not a failure.
        REQUIRE(map.Insert(1, 20) == ErrorCode::Success);
        REQUIRE(map.GetSize() == 1);
        REQUIRE(*map.GetValue(1) == 20);
    }
    SECTION("Erasing a key that is not there is reported")
    {
        REQUIRE(map.Insert(1, 10) == ErrorCode::Success);
        REQUIRE(map.Erase(1) == ErrorCode::Success);
        REQUIRE(map.Erase(1) == ErrorCode::NotFound);
        REQUIRE(map.Erase(99) == ErrorCode::NotFound);
    }
    SECTION("Erasing outside the map is reported")
    {
        REQUIRE(map.Insert(1, 10) == ErrorCode::Success);
        REQUIRE(map.Erase(map.end()) == ErrorCode::OutOfBounds);
        REQUIRE(map.Erase(map.cend()) == ErrorCode::OutOfBounds);
        REQUIRE(map.Erase(map.end(), map.begin()) == ErrorCode::OutOfBounds);
        REQUIRE(map.Erase(map.cend(), map.cbegin()) == ErrorCode::OutOfBounds);
        REQUIRE(map.GetSize() == 1);

        REQUIRE(map.Erase(map.begin()) == ErrorCode::Success);
        REQUIRE(map.IsEmpty());
    }
    SECTION("Allocation failure after construction is returned")
    {
        // Hands out the first block the map asks for and refuses every one after it, so the map is
        // built but cannot grow.
        struct OneShotAllocator : AllocatorBase
        {
            OneShotAllocator() : AllocatorBase("OneShotAllocator") {}

            void* Alloc(u64 size, u64 alignment) override
            {
                if (m_exhausted)
                {
                    return nullptr;
                }
                m_exhausted = true;
                return m_inner.Alloc(size, alignment);
            }
            void Free(void* ptr) override { m_inner.Free(ptr); }
            [[nodiscard]] bool IsThreadSafe() const override { return false; }

            MallocAllocator m_inner;
            bool m_exhausted = false;
        };

        OneShotAllocator allocator;
        HashMap<i32, i32> starved = HashMap<i32, i32>::Create(4, &allocator).GetValue();
        REQUIRE(starved.GetCapacity() == 7);

        REQUIRE(starved.Reserve(64) == ErrorCode::OutOfMemory);
        // The failed reserve must leave the map exactly as it was.
        REQUIRE(starved.GetCapacity() == 7);

        // Filling it past the growth threshold now fails instead of throwing.
        ErrorCode status = ErrorCode::Success;
        for (i32 i = 0; i < 32 && status == ErrorCode::Success; i++)
        {
            status = starved.Insert(i, i);
        }
        REQUIRE(status == ErrorCode::OutOfMemory);
    }
    SECTION("Create reports an allocator that has no memory")
    {
        NullAllocator allocator;
        using Map = HashMap<i32, i32>;
        REQUIRE(Map::Create(4, &allocator).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("Clone a hash map on a budgeted allocator", "[HashMap]")
{
    HashMap<StringUtf8, i32> source;
    REQUIRE(source.Insert(StringUtf8("one"), 1) == ErrorCode::Success);
    REQUIRE(source.Insert(StringUtf8("two"), 2) == ErrorCode::Success);

    SECTION("Copies the pairs")
    {
        auto clone = source.Clone();
        REQUIRE(clone.HasValue());
        REQUIRE(clone.GetValue().GetSize() == 2);
        REQUIRE(*clone.GetValue().GetValue(StringUtf8("two")) == 2);

        *source.GetValue(StringUtf8("two")) = 99;
        REQUIRE(*clone.GetValue().GetValue(StringUtf8("two")) == 2);
    }
    SECTION("Reports a failed allocation")
    {
        NullAllocator null_allocator;
        auto clone = source.Clone(&null_allocator);
        REQUIRE_FALSE(clone.HasValue());
        REQUIRE(clone.GetError() == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("Hash map default constructor does not allocate", "[HashMap]")
{
    static_assert(std::is_nothrow_default_constructible_v<HashMap<StringUtf8, StringUtf8>>);

    SECTION("Constructs on an allocator that has nothing to give")
    {
        NullAllocator null_allocator;
        HashMap<i32, i32> map(&null_allocator);
        REQUIRE(map.IsEmpty());
        REQUIRE(map.GetCapacity() == 0);
        REQUIRE_FALSE(map.Contains(1));
        REQUIRE(map.Find(1) == map.end());
        REQUIRE(map.begin() == map.end());
        REQUIRE(map.Erase(1) == ErrorCode::NotFound);
        REQUIRE(map.Erase(map.begin()) == ErrorCode::OutOfBounds);
        map.Clear();
        REQUIRE(map.Insert(1, 10) == ErrorCode::OutOfMemory);
        REQUIRE(map.IsEmpty());
    }
    SECTION("First insertion makes room")
    {
        HashMap<StringUtf8, StringUtf8> map;
        REQUIRE(map.GetCapacity() == 0);
        REQUIRE(map.Insert(StringUtf8("key"), StringUtf8("value")) == ErrorCode::Success);
        REQUIRE(map.GetCapacity() == 7);
        REQUIRE(*map.GetValue(StringUtf8("key")) == StringUtf8("value"));
    }
    SECTION("Clone of an empty map does not allocate")
    {
        NullAllocator null_allocator;
        HashMap<i32, i32> map(&null_allocator);
        HashMap<i32, i32> clone = map.Clone().GetValue();
        REQUIRE(clone.IsEmpty());
        REQUIRE(clone.GetCapacity() == 0);
    }
    SECTION("Member of a default constructed struct")
    {
        struct Registry
        {
            HashMap<i32, i32> ids;
            HashSet<i32> tags;
        };
        static_assert(std::is_nothrow_default_constructible_v<Registry>);
        Registry registry = {};
        REQUIRE(registry.ids.Insert(1, 2) == ErrorCode::Success);
        REQUIRE(registry.tags.Insert(3) == ErrorCode::Success);
    }
}

TEST_CASE("Hash map emptiness", "[HashMap]")
{
    HashMap<i32, i32> map;
    REQUIRE(map.IsEmpty());
    REQUIRE(map.empty());

    REQUIRE(map.Insert(5, 10) == ErrorCode::Success);
    REQUIRE(!map.IsEmpty());
    REQUIRE(!map.empty());

    REQUIRE(map.Erase(5) == ErrorCode::Success);
    REQUIRE(map.IsEmpty());

    REQUIRE(map.Insert(5, 10) == ErrorCode::Success);
    map.Clear();
    REQUIRE(map.IsEmpty());
}

TEST_CASE("Hash map erase by range", "[HashMap]")
{
    SECTION("Erasing the whole range empties the map")
    {
        HashMap<i32, i32> map;
        REQUIRE(map.Insert(1, 10) == ErrorCode::Success);
        REQUIRE(map.Insert(2, 20) == ErrorCode::Success);
        REQUIRE(map.Insert(3, 30) == ErrorCode::Success);

        REQUIRE(map.Erase(map.begin(), map.end()) == ErrorCode::Success);
        REQUIRE(map.IsEmpty());
        REQUIRE(!map.Contains(1));
        REQUIRE(!map.Contains(2));
        REQUIRE(!map.Contains(3));

        // Erasing an already empty range is not an error.
        REQUIRE(map.Erase(map.begin(), map.end()) == ErrorCode::Success);
        REQUIRE(map.IsEmpty());
    }
    SECTION("An inverted range leaves the map alone")
    {
        HashMap<i32, i32> map;
        REQUIRE(map.Insert(1, 10) == ErrorCode::Success);
        REQUIRE(map.Insert(2, 20) == ErrorCode::Success);

        REQUIRE(map.Erase(map.end(), map.begin()) == ErrorCode::OutOfBounds);
        REQUIRE(map.GetSize() == 2);
    }
    SECTION("Through const iterators")
    {
        HashMap<i32, i32> map;
        REQUIRE(map.Insert(1, 10) == ErrorCode::Success);
        REQUIRE(map.Insert(2, 20) == ErrorCode::Success);

        REQUIRE(map.Erase(map.cbegin(), map.cend()) == ErrorCode::Success);
        REQUIRE(map.IsEmpty());
    }
    SECTION("An end that no longer refers to a pair leaves the map alone")
    {
        HashMap<i32, i32> map;
        for (i32 key = 0; key < 8; key++)
        {
            REQUIRE(map.Insert(key, key * 10) == ErrorCode::Success);
        }
        HashMap<i32, i32>::iterator last_pair = map.begin();
        for (auto it = map.begin(); it != map.end(); ++it)
        {
            last_pair = it;
        }
        const i32 last_key = last_pair.GetKey();
        REQUIRE(map.Erase(last_key) == ErrorCode::Success);

        REQUIRE(map.Erase(map.begin(), last_pair) == ErrorCode::InvalidArgument);
        REQUIRE(map.Erase(last_pair, map.end()) == ErrorCode::InvalidArgument);
        REQUIRE(map.GetSize() == 7);
        for (i32 key = 0; key < 8; key++)
        {
            REQUIRE(map.Contains(key) == (key != last_key));
        }
    }
}

TEST_CASE("Hash map refuses a capacity whose size in bytes does not fit", "[HashMap]")
{
    HashMap<i32, i32> map;
    REQUIRE(map.Insert(1, 10) == ErrorCode::Success);
    REQUIRE(map.Reserve(~u64{0}) == ErrorCode::OutOfMemory);
    REQUIRE(map.Reserve(u64{1} << 62) == ErrorCode::OutOfMemory);
    REQUIRE(map.GetSize() == 1);
    REQUIRE(map.Contains(1));
    REQUIRE(HashMap<i32, i32>::Create(~u64{0}).GetError() == ErrorCode::OutOfMemory);
}

TEST_CASE("Hash map with pairs aligned more strictly than the block", "[HashMap]")
{
    static_assert(IsPOD<CacheLineAlignedMapKey>, "alignas must not cost the type its POD hasher");

    HashMap<CacheLineAlignedMapKey, i32> map;
    for (i32 i = 0; i < 100; i++)
    {
        REQUIRE(map.Insert(CacheLineAlignedMapKey{i}, i * 2) == ErrorCode::Success);
    }
    REQUIRE(map.GetSize() == 100);

    for (const auto& pair : map)
    {
        REQUIRE(reinterpret_cast<u64>(&pair) % alignof(Pair<CacheLineAlignedMapKey, i32>) == 0);
        REQUIRE(*map.GetValue(pair.key) == pair.key.value * 2);
    }
}

TEST_CASE("Hash map reserve never drops below what the map holds", "[HashMap]")
{
    HashMap<i32, i32> map = HashMap<i32, i32>::Create(100).GetValue();
    for (i32 i = 0; i < 100; i++)
    {
        REQUIRE(map.Insert(i, i * 2) == ErrorCode::Success);
    }
    REQUIRE(map.GetSize() == 100);

    // Asking for less room than the map already uses must not lose pairs.
    REQUIRE(map.Reserve(4) == ErrorCode::Success);
    REQUIRE(map.GetSize() == 100);
    REQUIRE(map.GetCapacity() > 100);
    for (i32 i = 0; i < 100; i++)
    {
        REQUIRE(*map.GetValue(i) == i * 2);
    }

    // The map is still usable afterwards.
    REQUIRE(map.Insert(100, 200) == ErrorCode::Success);
    REQUIRE(*map.GetValue(100) == 200);
}

TEST_CASE("Hash map capacity survives insert and erase churn", "[HashMap]")
{
    constexpr i32 k_live_keys = 50;
    HashMap<i32, i32> map;
    for (i32 i = 0; i < k_live_keys; i++)
    {
        REQUIRE(map.Insert(i, i * 2) == ErrorCode::Success);
    }

    for (i32 i = k_live_keys; i < 10000; i++)
    {
        REQUIRE(map.Insert(i, i * 2) == ErrorCode::Success);
        REQUIRE(map.Erase(i - k_live_keys) == ErrorCode::Success);
    }

    REQUIRE(map.GetSize() == k_live_keys);
    // Capacity has to track the live pairs, not the number of insertions ever made.
    REQUIRE(map.GetCapacity() < 1000);
    for (i32 i = 10000 - k_live_keys; i < 10000; i++)
    {
        REQUIRE(*map.GetValue(i) == i * 2);
    }
}

TEST_CASE("Hash map erase", "[HashMap]")
{
    SECTION("Erase with key and iterator")
    {
        HashMap<i32, i32> map = HashMap<i32, i32>::Create(5).GetValue();
        REQUIRE(map.Insert(2, 7) == ErrorCode::Success);
        REQUIRE(map.Insert(5, 14) == ErrorCode::Success);

        REQUIRE(map.Erase(2) == ErrorCode::Success);
        REQUIRE(map.GetSize() == 1);
        REQUIRE(!map.Contains(2));

        HashMap<i32, i32>::iterator it = map.Find(5);
        REQUIRE(it != map.end());
        REQUIRE(map.Erase(it) == ErrorCode::Success);
        REQUIRE(map.GetSize() == 0);
        REQUIRE(!map.Contains(5));
    }
    SECTION("Erase with const iterator")
    {
        DynamicArray<Pair<i32, i32>> pairs = DynamicArray<Pair<i32, i32>>::Create({{2, 7}, {5, 14}}).GetValue();
        const HashMap<i32, i32> map = HashMap<i32, i32>::Create({ArrayView<Pair<i32, i32>>(pairs)}).GetValue();
        HashMap<i32, i32>::const_iterator it = map.Find(5);
        REQUIRE(it.GetValue() == 14);
    }
    SECTION("Clear")
    {
        DynamicArray<Pair<i32, i32>> pairs = DynamicArray<Pair<i32, i32>>::Create({{2, 7}, {5, 14}}).GetValue();
        HashMap<i32, i32> map = HashMap<i32, i32>::Create({ArrayView<Pair<i32, i32>>(pairs)}).GetValue();
        REQUIRE(map.GetSize() == 2);
        map.Clear();
        REQUIRE(map.GetSize() == 0);
    }
}

TEST_CASE("Hash map iterator member access", "[HashMap]")
{
    HashMap<StringUtf8, StringUtf8> map;
    REQUIRE(map.Insert("Hello", "World") == ErrorCode::Success);

    SECTION("Through a mutable iterator")
    {
        HashMap<StringUtf8, StringUtf8>::iterator it = map.Find("Hello");
        REQUIRE(it != map.end());
        REQUIRE(it->key == "Hello");
        REQUIRE(it->value == "World");
        REQUIRE((*it).value == "World");
    }
    SECTION("Through a const iterator")
    {
        const HashMap<StringUtf8, StringUtf8>& const_map = map;
        HashMap<StringUtf8, StringUtf8>::const_iterator it = const_map.Find("Hello");
        REQUIRE(it != const_map.end());
        REQUIRE(it->key == "Hello");
        REQUIRE(it->value == "World");
        REQUIRE((*it).value == "World");
    }
}

TEST_CASE("Hash map keyed by u64", "[HashMap]")
{
    // The key type matches the type of a slot index, so every lookup by key has to stay distinct from the map's own
    // lookups by slot.
    HashMap<u64, u64> map;
    REQUIRE(map.Insert(u64{7}, u64{70}) == ErrorCode::Success);
    REQUIRE(map.Insert(u64{9}, u64{90}) == ErrorCode::Success);
    REQUIRE(*map.GetValue(u64{7}) == 70);

    HashMap<u64, u64>::iterator it = map.Find(u64{9});
    REQUIRE(it != map.end());
    REQUIRE(it.GetKey() == 9);
    REQUIRE(it.GetValue() == 90);
    it.GetValue() = 91;

    const HashMap<u64, u64>& const_map = map;
    REQUIRE(*const_map.GetValue(u64{9}) == 91);
    HashMap<u64, u64>::const_iterator const_it = const_map.Find(u64{7});
    REQUIRE(const_it != const_map.end());
    REQUIRE(const_it.GetKey() == 7);
    REQUIRE(const_it.GetValue() == 70);

    u64 sum = 0;
    for (const auto& pair : const_map)
    {
        sum += pair.value;
    }
    REQUIRE(sum == 161);
}

TEST_CASE("Hash map clone", "[HashMap]")
{
    SECTION("Non-POD key and value")
    {
        HashMap<StringUtf8, StringUtf8> map;
        REQUIRE(map.Insert("Hello", "World") == ErrorCode::Success);
        REQUIRE(map.Insert("name", "Marko") == ErrorCode::Success);

        HashMap<StringUtf8, StringUtf8> clone = map.Clone().GetValue();
        REQUIRE(clone.GetSize() == 2);
        REQUIRE(*clone.GetValue("Hello") == "World");
        REQUIRE(*clone.GetValue("name") == "Marko");

        // Dropping the original must leave the clone intact, so the copy has to be deep.
        map.Clear();
        REQUIRE(clone.GetSize() == 2);
        REQUIRE(*clone.GetValue("Hello") == "World");
        REQUIRE(*clone.GetValue("name") == "Marko");
    }
    SECTION("Empty map")
    {
        HashMap<StringUtf8, StringUtf8> map;
        HashMap<StringUtf8, StringUtf8> clone = map.Clone().GetValue();
        REQUIRE(clone.GetSize() == 0);
        REQUIRE(clone.begin() == clone.end());
    }
    SECTION("Into a different allocator")
    {
        MallocAllocator allocator;
        HashMap<StringUtf8, StringUtf8> map;
        REQUIRE(map.Insert("Hello", "World") == ErrorCode::Success);

        HashMap<StringUtf8, StringUtf8> clone = map.Clone(&allocator).GetValue();
        REQUIRE(clone.GetSize() == 1);
        REQUIRE(*clone.GetValue("Hello") == "World");
    }
}

TEST_CASE("Hash map to array with non-POD pairs", "[HashMap]")
{
    HashMap<StringUtf8, StringUtf8> map;
    REQUIRE(map.Insert("Hello", "World") == ErrorCode::Success);
    REQUIRE(map.Insert("name", "Marko") == ErrorCode::Success);

    DynamicArray<Pair<StringUtf8, StringUtf8>> pairs = map.ToArray().GetValue();
    REQUIRE(pairs.GetSize() == 2);

    map.Clear();
    for (const auto& pair : pairs)
    {
        REQUIRE((pair.key == "Hello" || pair.key == "name"));
        if (pair.key == "Hello")
        {
            REQUIRE(pair.value == "World");
        }
        else
        {
            REQUIRE(pair.value == "Marko");
        }
    }
}

TEST_CASE("Convert to array", "[HashMap]")
{
    SECTION("To array")
    {
        HashMap<i32, i32> map;
        REQUIRE(map.Insert(2, 7) == ErrorCode::Success);
        REQUIRE(map.Insert(5, 14) == ErrorCode::Success);
        auto arr = map.ToArray().GetValue();
        REQUIRE(arr.GetSize() == 2);
        for (auto& pair : arr)
        {
            REQUIRE(pair.value == map.Find(pair.key).GetValue());
            REQUIRE(map.Erase(pair.key) == ErrorCode::Success);
        }
        REQUIRE(map.GetSize() == 0);
    }
    SECTION("To array of keys")
    {
        HashMap<i32, i32> map;
        REQUIRE(map.Insert(2, 7) == ErrorCode::Success);
        REQUIRE(map.Insert(5, 14) == ErrorCode::Success);
        auto arr = map.ToArrayOfKeys().GetValue();
        REQUIRE(arr.GetSize() == 2);
        for (auto& key : arr)
        {
            REQUIRE(map.Contains(key));
            REQUIRE(map.Erase(key) == ErrorCode::Success);
        }
        REQUIRE(map.GetSize() == 0);
    }
    SECTION("To array of keys - string")
    {
        HashMap<i32, i32> map;
        REQUIRE(map.Insert(2, 7) == ErrorCode::Success);
        REQUIRE(map.Insert(5, 14) == ErrorCode::Success);
        auto arr = map.ToArrayOfKeys().GetValue();
        REQUIRE(arr.GetSize() == 2);
        for (auto& key : arr)
        {
            REQUIRE(map.Contains(key));
            REQUIRE(map.Erase(key) == ErrorCode::Success);
        }
        REQUIRE(map.GetSize() == 0);
    }
    SECTION("To array of values")
    {
        HashMap<StringUtf8, StringUtf8> map;
        REQUIRE(map.Insert("Hello", "World") == ErrorCode::Success);
        REQUIRE(map.Insert("name", "Marko") == ErrorCode::Success);
        auto arr = map.ToArrayOfKeys().GetValue();
        REQUIRE(arr.GetSize() == 2);
        for (auto& value : arr)
        {
            for (auto& pair : map)
            {
                if (pair.key == value)
                {
                    REQUIRE(map.Erase(pair.key) == ErrorCode::Success);
                    break;
                }
            }
        }
        REQUIRE(map.GetSize() == 0);
    }
    SECTION("To array of values - strings")
    {
        HashMap<StringUtf8, StringUtf8> map;
        REQUIRE(map.Insert("Hello", "World") == ErrorCode::Success);
        REQUIRE(map.Insert("name", "Marko") == ErrorCode::Success);
        auto arr = map.ToArrayOfValues().GetValue();
        REQUIRE(arr.GetSize() == 2);
        for (auto& value : arr)
        {
            for (auto& pair : map)
            {
                if (pair.value == value)
                {
                    REQUIRE(map.Erase(pair.key) == ErrorCode::Success);
                    break;
                }
            }
        }
        REQUIRE(map.GetSize() == 0);
    }
}

TEST_CASE("Clonable interface for pair", "[HashMap]")
{
    enum class Color : u8
    {
        Red,
        Green,
        Blue
    };

    struct Data : ClonableBase<Data>
    {
        Pair<i32, i32> a;
        i32 b = 0;
        DynamicArray<Pair<Color, i32>> c;

        OPAL_CLONE_FIELDS(a, b, c);
    };

    Data first;
    first.a = {1, 2};
    first.b = 3;
    first.c = DynamicArray<Pair<Color, i32>>::Create({{Color::Red, 5}}).GetValue();
    Data second = first.Clone().GetValue();
    REQUIRE(second.a.key == 1);
    REQUIRE(second.a.value == 2);
    REQUIRE(second.b == 3);
    REQUIRE(second.c[0]->key == Color::Red);
    REQUIRE(second.c[0]->value == 5);
}

TEST_CASE("Clonable deep copy for pair", "[HashMap]")
{
    struct Data : ClonableBase<Data>
    {
        Pair<StringUtf8, i32> a;
        DynamicArray<Pair<StringUtf8, i32>> b;

        OPAL_CLONE_FIELDS(a, b);
    };

    Data original;
    original.a = {"Hello", 1};
    original.b = DynamicArray<Pair<StringUtf8, i32>>::Create({{"World", 2}, {"Foo", 3}}).GetValue();
    Data cloned = original.Clone().GetValue();

    // Mutating the original should not affect the clone.
    original.a.key = "Changed";
    original.b[0]->key = "Changed";

    REQUIRE(cloned.a.key == "Hello");
    REQUIRE(cloned.a.value == 1);
    REQUIRE(cloned.b[0]->key == "World");
    REQUIRE(cloned.b[1]->key == "Foo");
}

TEST_CASE("Clonable with user-defined constructor for pair", "[HashMap]")
{
    struct Data : ClonableBase<Data>
    {
        StringUtf8 name;
        Pair<i32, i32> dimensions;

        Data() = default;
        Data(StringUtf8 in_name, i32 width, i32 height) : name(std::move(in_name)), dimensions{width, height} {}

        OPAL_CLONE_FIELDS(name, dimensions);
    };

    Data original("Rectangle", 10, 20);
    Data cloned = original.Clone().GetValue();
    REQUIRE(cloned.name == "Rectangle");
    REQUIRE(cloned.dimensions.key == 10);
    REQUIRE(cloned.dimensions.value == 20);

    // Verify deep copy.
    original.name = "Changed";
    REQUIRE(cloned.name == "Rectangle");
}

TEST_CASE("Create a hash map and get the failure back", "[HashMap]")
{
    SECTION("Capacity")
    {
        auto map = HashMap<i32, i32>::Create(16);
        REQUIRE(map.HasValue());
        REQUIRE(map.GetValue().GetSize() == 0);
    }
    SECTION("Initializer list")
    {
        auto map = HashMap<i32, i32>::Create({{1, 10}, {2, 20}});
        REQUIRE(map.HasValue());
        REQUIRE(map.GetValue().GetSize() == 2);
        REQUIRE(*map.GetValue().GetValue(1) == 10);
    }
    SECTION("Reports a failed allocation")
    {
        NullAllocator null_allocator;
        auto map = HashMap<i32, i32>::Create(16, &null_allocator);
        REQUIRE_FALSE(map.HasValue());
        REQUIRE(map.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("Initializer list reports a failed allocation")
    {
        NullAllocator null_allocator;
        auto map = HashMap<i32, i32>::Create({{1, 10}, {2, 20}}, &null_allocator);
        REQUIRE_FALSE(map.HasValue());
        REQUIRE(map.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("Create with a capacity reports an allocator that has no memory")
    {
        NullAllocator null_allocator;
        using MapType = HashMap<i32, i32>;
        REQUIRE(MapType::Create(16, &null_allocator).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("HashMap iteration across many groups", "[hash-map]")
{
    HashMap<i32, i32> map;
    for (i32 i = 0; i < 1000; i++)
    {
        REQUIRE(map.Insert(i * 7, i) == ErrorCode::Success);
    }
    SECTION("Every pair is visited exactly once")
    {
        HashSet<i32> seen;
        u64 count = 0;
        for (const auto& pair : map)
        {
            REQUIRE(pair.key == pair.value * 7);
            REQUIRE_FALSE(seen.Contains(pair.key));
            REQUIRE(seen.Insert(pair.key) == ErrorCode::Success);
            count++;
        }
        REQUIRE(count == map.GetSize());
    }
    SECTION("Pairs erased ahead of the iterator are skipped")
    {
        HashSet<i32> seen;
        bool erased = false;
        for (const auto& pair : map)
        {
            if (erased)
            {
                REQUIRE(pair.value % 2 == 0);
            }
            REQUIRE(seen.Insert(pair.key) == ErrorCode::Success);
            if (!erased)
            {
                for (i32 i = 1; i < 1000; i += 2)
                {
                    REQUIRE(map.Erase(i * 7) == ErrorCode::Success);
                }
                erased = true;
            }
        }
        for (i32 i = 0; i < 1000; i += 2)
        {
            REQUIRE(seen.Contains(i * 7));
        }
    }
}

TEST_CASE("HashMap Clone after erasures", "[hash-map]")
{
    SECTION("POD pairs")
    {
        HashMap<i32, i32> map;
        for (i32 i = 0; i < 300; i++)
        {
            REQUIRE(map.Insert(i * 3, i) == ErrorCode::Success);
        }
        for (i32 i = 0; i < 300; i += 2)
        {
            REQUIRE(map.Erase(i * 3) == ErrorCode::Success);
        }

        HashMap<i32, i32> clone = map.Clone().GetValue();
        REQUIRE(clone.GetSize() == 150);
        for (i32 i = 0; i < 300; i++)
        {
            REQUIRE(clone.Contains(i * 3) == (i % 2 == 1));
        }
        REQUIRE(*clone.GetValue(9) == 3);

        // The clone stays independent and usable, on both erased and live slots.
        REQUIRE(clone.Insert(6, 2) == ErrorCode::Success);
        REQUIRE(*clone.GetValue(6) == 2);
        REQUIRE_FALSE(map.Contains(6));
        REQUIRE(clone.Erase(9) == ErrorCode::Success);
        REQUIRE(map.Contains(9));
        REQUIRE(clone.GetSize() == 150);
    }
    SECTION("String pairs")
    {
        HashMap<StringUtf8, StringUtf8> map;
        for (i32 i = 0; i < 200; i++)
        {
            const char8 buffer[3] = {static_cast<char8>('a' + i / 26), static_cast<char8>('a' + i % 26), 0};
            REQUIRE(map.Insert(StringUtf8(buffer), StringUtf8(buffer)) == ErrorCode::Success);
        }
        for (i32 i = 0; i < 200; i += 3)
        {
            const char8 buffer[3] = {static_cast<char8>('a' + i / 26), static_cast<char8>('a' + i % 26), 0};
            REQUIRE(map.Erase(StringUtf8(buffer)) == ErrorCode::Success);
        }

        HashMap<StringUtf8, StringUtf8> clone = map.Clone().GetValue();
        REQUIRE(clone.GetSize() == map.GetSize());
        for (i32 i = 0; i < 200; i++)
        {
            const char8 buffer[3] = {static_cast<char8>('a' + i / 26), static_cast<char8>('a' + i % 26), 0};
            const StringUtf8 key(buffer);
            REQUIRE(clone.Contains(key) == (i % 3 != 0));
            if (i % 3 != 0)
            {
                REQUIRE(*clone.GetValue(key) == key);
            }
        }

        // Dropping the original must leave the clone intact, so the copy has to be deep.
        map.Clear();
        REQUIRE(*clone.GetValue("ab") == "ab");
        REQUIRE_FALSE(clone.Contains("aa"));
    }
}

TEST_CASE("Hash map lookup without building a key", "[HashMap]")
{
    // Longer than the small string buffer, so building a StringUtf8 from it would allocate.
    const char* const k_key = "a key long enough to need storage of its own";

    HashMap<StringUtf8, i32> map;
    REQUIRE(map.Insert(StringUtf8::Create(k_key).GetValue(), 1) == ErrorCode::Success);
    REQUIRE(map.Insert(StringUtf8("short"), 2) == ErrorCode::Success);

    SECTION("Strings and views hash alike")
    {
        const StringUtf8 key = StringUtf8::Create(k_key).GetValue();
        REQUIRE(Hasher<StringUtf8>{}(key) == Hasher<StringViewUtf8>{}(StringViewUtf8(key)));
    }
    SECTION("By literal")
    {
        REQUIRE(map.Contains(k_key));
        REQUIRE(*map.GetValue("short") == 2);
        REQUIRE(map.Find("short") != map.end());
        REQUIRE_FALSE(map.Contains("missing"));
    }
    SECTION("By a view of part of a longer string")
    {
        const StringViewUtf8 text("short and more");
        const StringViewUtf8 prefix(text.GetData(), 5);
        REQUIRE(map.Contains(prefix));
        REQUIRE(*map.GetValue(prefix) == 2);
        REQUIRE_FALSE(map.Contains(StringViewUtf8(text.GetData(), 4)));
    }
    SECTION("Through a const map")
    {
        const HashMap<StringUtf8, i32>& const_map = map;
        REQUIRE(const_map.Find(StringViewUtf8("short")) != const_map.cend());
        REQUIRE(*const_map.GetValue(StringViewUtf8("short")) == 2);
    }
    SECTION("Erase")
    {
        REQUIRE(map.Erase("short") == ErrorCode::Success);
        REQUIRE_FALSE(map.Contains("short"));
        REQUIRE(map.Erase("short") == ErrorCode::NotFound);
        REQUIRE(map.GetSize() == 1);
    }
    SECTION("Does not allocate")
    {
        NullAllocator null_allocator;
        ScopedDefaultAllocator no_allocations(&null_allocator);
        REQUIRE(map.Contains(k_key));
        REQUIRE(*map.GetValue(k_key) == 1);
        REQUIRE(map.Erase(k_key) == ErrorCode::Success);
    }
    SECTION("Other key types keep their own lookups")
    {
        STATIC_REQUIRE_FALSE(HashLookupFor<i32, i64>);
        STATIC_REQUIRE_FALSE(HashLookupFor<StringUtf8, StringUtf8>);
        STATIC_REQUIRE(HashLookupFor<StringUtf8, StringViewUtf8>);
        HashMap<i32, i32> numbers;
        REQUIRE(numbers.Insert(5, 50) == ErrorCode::Success);
        REQUIRE(*numbers.GetValue(5) == 50);
    }
}

TEST_CASE("Get or insert a value", "[HashMap]")
{
    SECTION("Counts with one lookup per word")
    {
        HashMap<i32, i32> counts;
        for (const i32 word : {3, 1, 3, 3, 2, 1})
        {
            Expected<i32&, ErrorCode> count = counts.GetOrInsert(word);
            REQUIRE(count.HasValue());
            ++count.GetValue();
        }
        REQUIRE(counts.GetSize() == 3);
        REQUIRE(*counts.GetValue(1) == 2);
        REQUIRE(*counts.GetValue(2) == 1);
        REQUIRE(*counts.GetValue(3) == 3);
    }
    SECTION("Builds the value from the arguments only when the key is new")
    {
        HashMap<i32, i32> map;
        REQUIRE(*map.GetOrInsert(7, 70) == 70);
        REQUIRE(*map.GetOrInsert(7, 99) == 70);
        REQUIRE(map.GetSize() == 1);
    }
    SECTION("Keys that are not plain data")
    {
        HashMap<StringUtf8, DynamicArray<i32>> groups;
        StringUtf8 key = StringUtf8::Create("a key long enough to be on the heap").GetValue();
        Expected<DynamicArray<i32>&, ErrorCode> group = groups.GetOrInsert(Move(key));
        REQUIRE(group.HasValue());
        REQUIRE(group.GetValue().PushBack(1) == ErrorCode::Success);
        REQUIRE(key.IsEmpty());

        StringUtf8 same = StringUtf8::Create("a key long enough to be on the heap").GetValue();
        Expected<DynamicArray<i32>&, ErrorCode> found = groups.GetOrInsert(Move(same));
        REQUIRE(found.HasValue());
        REQUIRE(found.GetValue().GetSize() == 1);
        REQUIRE(same == "a key long enough to be on the heap");
        REQUIRE(groups.GetSize() == 1);
    }
    SECTION("Keeps working as the map grows")
    {
        HashMap<i32, i32> map;
        for (i32 i = 0; i < 1000; ++i)
        {
            REQUIRE(map.GetOrInsert(i, i * 2).HasValue());
        }
        REQUIRE(map.GetSize() == 1000);
        for (i32 i = 0; i < 1000; ++i)
        {
            REQUIRE(*map.GetValue(i) == i * 2);
        }
    }
    SECTION("A map that cannot grow is left as it was")
    {
        NullAllocator allocator;
        HashMap<i32, i32> map(&allocator);
        Expected<i32&, ErrorCode> value = map.GetOrInsert(1);
        REQUIRE(value.GetError() == ErrorCode::OutOfMemory);
        REQUIRE(map.IsEmpty());
    }
}

TEST_CASE("Get or insert by a lookup type", "[HashMap]")
{
    SECTION("Builds a key only for a word not seen before")
    {
        FailingAllocator allocator;
        HashMap<StringUtf8, i32> counts(&allocator);
        const StringViewUtf8 text = "the cat and the dog and the bird, all of them with names long enough to need memory";
        for (const StringViewUtf8 word : SplitToRange(text, " "))
        {
            Expected<i32&, ErrorCode> count = counts.GetOrInsert(word);
            REQUIRE(count.HasValue());
            ++count.GetValue();
        }
        REQUIRE(*counts.GetValue("the") == 3);
        REQUIRE(*counts.GetValue("and") == 2);

        const u64 allocations = allocator.GetAllocationCount();
        for (const StringViewUtf8 word : SplitToRange(text, " "))
        {
            REQUIRE(counts.GetOrInsert(word).HasValue());
        }
        REQUIRE(allocator.GetAllocationCount() == allocations);
    }
    SECTION("A literal, and arguments for the value")
    {
        HashMap<StringUtf8, i32> map;
        REQUIRE(*map.GetOrInsert("a key that is too long to be a literal String", 5) == 5);
        REQUIRE(*map.GetOrInsert("a key that is too long to be a literal String", 9) == 5);
        REQUIRE(map.GetSize() == 1);
    }
    SECTION("The key is made on the map's allocator")
    {
        FailingAllocator allocator;
        HashMap<StringUtf8, i32> map(&allocator);
        REQUIRE(map.GetOrInsert(StringViewUtf8("a key long enough to be stored on the heap")).HasValue());
        REQUIRE(&map.begin().GetKey().GetAllocator() == &allocator);
    }
    SECTION("A key that cannot be made leaves the map as it was")
    {
        HashMap<InPlaceStringUtf8<8>, i32> map;
        REQUIRE(*map.GetOrInsert(StringViewUtf8("short"), 1) == 1);
        Expected<i32&, ErrorCode> value = map.GetOrInsert(StringViewUtf8("much too long for eight"));
        REQUIRE(value.GetError() == ErrorCode::InsufficientSpace);
        REQUIRE(map.GetSize() == 1);
        REQUIRE(*map.GetOrInsert(StringViewUtf8("short")) == 1);
    }
}

TEST_CASE("Get or insert by a const reference", "[HashMap]")
{
    FailingAllocator allocator;
    HashMap<StringUtf8, i32> map(&allocator);
    const StringUtf8 key = StringUtf8::Create("a key the caller keeps, long enough for the heap").GetValue();

    REQUIRE(*map.GetOrInsert(key, 1) == 1);
    REQUIRE(key == "a key the caller keeps, long enough for the heap");
    REQUIRE(&map.begin().GetKey().GetAllocator() == &allocator);

    const u64 allocations = allocator.GetAllocationCount();
    REQUIRE(*map.GetOrInsert(key, 2) == 1);
    REQUIRE(allocator.GetAllocationCount() == allocations);
    REQUIRE(map.GetSize() == 1);
}

TEST_CASE("Get or insert with a function", "[HashMap]")
{
    SECTION("Makes the pair only when the key is missing")
    {
        HashMap<StringUtf8, DynamicArray<i32>> map;
        i32 made = 0;
        auto make = [&made]() -> Expected<Pair<StringUtf8, DynamicArray<i32>>, ErrorCode>
        {
            ++made;
            OPAL_TRY_LET(StringUtf8 key, StringUtf8::Create("a key built by the function, long enough for the heap"));
            OPAL_TRY_LET(DynamicArray<i32> value, DynamicArray<i32>::Create({1, 2, 3}));
            return Pair<StringUtf8, DynamicArray<i32>>{Move(key), Move(value)};
        };
        const StringViewUtf8 key = "a key built by the function, long enough for the heap";
        Expected<DynamicArray<i32>&, ErrorCode> value = map.GetOrInsertWith(key, make);
        REQUIRE(value.HasValue());
        REQUIRE(value.GetValue().GetSize() == 3);
        Expected<DynamicArray<i32>&, ErrorCode> again = map.GetOrInsertWith(key, make);
        REQUIRE(again.HasValue());
        REQUIRE(made == 1);
        REQUIRE(map.GetSize() == 1);
    }
    SECTION("A key_type to look for, and a value built from the key")
    {
        HashMap<i32, i32> squares;
        for (const i32 n : {3, 4, 3})
        {
            Expected<i32&, ErrorCode> square =
                squares.GetOrInsertWith(n, [n]() -> Expected<Pair<i32, i32>, ErrorCode> { return Pair<i32, i32>{n, n * n}; });
            REQUIRE(square.HasValue());
            REQUIRE(square.GetValue() == n * n);
        }
        REQUIRE(squares.GetSize() == 2);
    }
    SECTION("The function's error comes back and the map is as it was")
    {
        HashMap<i32, i32> map;
        Expected<i32&, ErrorCode> value =
            map.GetOrInsertWith(1, []() -> Expected<Pair<i32, i32>, ErrorCode> { return Unexpected(ErrorCode::InvalidArgument); });
        REQUIRE(value.GetError() == ErrorCode::InvalidArgument);
        REQUIRE(map.IsEmpty());
    }
    SECTION("A made key that is not the one looked up is a contract violation")
    {
        HashMap<i32, i32> map;
        REQUIRE_CONTRACT_VIOLATION(
            (void)map.GetOrInsertWith(1, []() -> Expected<Pair<i32, i32>, ErrorCode> { return Pair<i32, i32>{2, 0}; }));

        HashMap<StringUtf8, i32> names;
        REQUIRE_CONTRACT_VIOLATION((void)names.GetOrInsertWith(StringViewUtf8("asked"),
                                                               []() -> Expected<Pair<StringUtf8, i32>, ErrorCode>
                                                               { return Pair<StringUtf8, i32>{StringUtf8("made"), 0}; }));
    }
    SECTION("A function that adds to the map or removes from it is a contract violation")
    {
        HashMap<i32, i32> map;
        REQUIRE(map.Insert(7, 49) == ErrorCode::Success);
        REQUIRE_CONTRACT_VIOLATION((void)map.GetOrInsertWith(1,
                                                             [&map]() -> Expected<Pair<i32, i32>, ErrorCode>
                                                             {
                                                                 (void)map.Insert(2, 4);
                                                                 return Pair<i32, i32>{1, 1};
                                                             }));
        REQUIRE_CONTRACT_VIOLATION((void)map.GetOrInsertWith(3,
                                                             [&map]() -> Expected<Pair<i32, i32>, ErrorCode>
                                                             {
                                                                 (void)map.Erase(7);
                                                                 return Pair<i32, i32>{3, 9};
                                                             }));
        REQUIRE_CONTRACT_VIOLATION((void)map.GetOrInsertWith(5,
                                                             [&map]() -> Expected<Pair<i32, i32>, ErrorCode>
                                                             {
                                                                 (void)map.Insert(6, 36);
                                                                 return Unexpected(ErrorCode::InvalidArgument);
                                                             }));
    }
    SECTION("A function may read the map")
    {
        HashMap<i32, i32> map;
        REQUIRE(map.Insert(7, 49) == ErrorCode::Success);
        Expected<i32&, ErrorCode> value = map.GetOrInsertWith(
            8, [&map]() -> Expected<Pair<i32, i32>, ErrorCode> { return Pair<i32, i32>{8, *map.GetValue(7) + 15}; });
        REQUIRE(value.HasValue());
        REQUIRE(value.GetValue() == 64);
    }
}
