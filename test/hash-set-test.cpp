#include "test-helpers.h"

#include "allocation-failure.h"

#include "opal/container/dynamic-array.h"
#include "opal/container/hash-set.h"
#include "opal/container/in-place-string.h"
#include "opal/container/string-view.h"
#include "opal/container/string.h"
#include "opal/hash.h"

using namespace Opal;

TEST_CASE("Hash", "[hash]")
{
    u8 data[] = {1, 2, 3};
    u64 hash = Hash::CalcRawArray(data, 3);
    REQUIRE(hash != 0);

    StringUtf8 str = "Hello there";
    hash = Hash::CalcRange(str);
    REQUIRE(hash != 0);

    DynamicArray<i32> arr = DynamicArray<i32>::Create({1, 2, 3}).GetValue();
    hash = Hash::CalcRange(arr);
    REQUIRE(hash != 0);

    struct Pod
    {
        int a = 5;
        double c = 10.0;
    };

    Pod pod;
    hash = Hash::CalcPOD(pod);
    REQUIRE(hash != 0);
}

TEST_CASE("Hash of a range covers every byte of every element", "[hash]")
{
    // Both arrays share their first element, and differ only past the first byte of the second one.
    DynamicArray<i32> first = DynamicArray<i32>::Create({1, 2}).GetValue();
    DynamicArray<i32> second = DynamicArray<i32>::Create({1, 258}).GetValue();
    REQUIRE(Hash::CalcRange(first) != Hash::CalcRange(second));
}

TEST_CASE("Hash of a range depends only on its elements", "[hash]")
{
    SECTION("Equal empty ranges hash the same")
    {
        const StringUtf8 first;
        const StringUtf8 second;
        REQUIRE(Hash::CalcRange(first) == Hash::CalcRange(second));

        const DynamicArray<i32> first_array;
        const DynamicArray<i32> second_array;
        REQUIRE(Hash::CalcRange(first_array) == Hash::CalcRange(second_array));
    }
    SECTION("Equal non empty ranges hash the same")
    {
        const StringUtf8 first = "Hello there";
        const StringUtf8 second = "Hello there";
        REQUIRE(Hash::CalcRange(first) == Hash::CalcRange(second));
    }
    SECTION("An empty range does not hash like a populated one")
    {
        const StringUtf8 empty;
        const StringUtf8 populated = "Hello there";
        REQUIRE(Hash::CalcRange(empty) != Hash::CalcRange(populated));
    }
}

OPAL_START_DISABLE_WARNINGS
OPAL_DISABLE_MSVC_WARNING(4324)
struct PaddedPod
{
    i8 a = 0;
    i64 b = 0;

    bool operator==(const PaddedPod& other) const { return a == other.a && b == other.b; }
};
OPAL_END_DISABLE_WARNINGS

TEST_CASE("Types whose bytes do not determine their value get no default hasher", "[hash]")
{
    // Trivially copyable and standard layout, so it is plain old data, but the seven bytes between the
    // members are indeterminate. Hashing its bytes would let two equal values hash differently.
    static_assert(IsPOD<PaddedPod>);
    static_assert(!HasUniqueObjectRepresentations<PaddedPod>);

    // Naming Hasher<PaddedPod> is a build error, so what it does cannot be asserted from a binary that
    // links. The two traits above are what decides it, and the specializations below cover the types
    // that do get a hasher; uncommenting either line fails the build with the static_assert message.
    //
    //     Hasher<PaddedPod> hasher;
    //     HashSet<PaddedPod> set;  set.Insert(PaddedPod{1, 2});
    static_assert(HasUniqueObjectRepresentations<i32>);
    static_assert(!HasUniqueObjectRepresentations<f32>);
}

TEST_CASE("Floating point keys hash by value, not by bytes", "[hash]")
{
    // Positive and negative zero compare equal but do not share a representation.
    REQUIRE(0.0F == -0.0F);
    REQUIRE(Hasher<f32>{}(0.0F) == Hasher<f32>{}(-0.0F));
    REQUIRE(Hasher<f64>{}(0.0) == Hasher<f64>{}(-0.0));

    REQUIRE(Hasher<f32>{}(1.5F) != Hasher<f32>{}(2.5F));

    HashSet<f32> set;
    REQUIRE(set.Insert(0.0F) == ErrorCode::Success);
    REQUIRE(set.Contains(-0.0F));
    // Inserting the value that already compares equal must not add a second key.
    REQUIRE(set.Insert(-0.0F) == ErrorCode::Success);
    REQUIRE(set.GetSize() == 1);
}

TEST_CASE("Hash set with empty keys", "[hash-set]")
{
    HashSet<StringUtf8> set;
    REQUIRE(set.Insert(StringUtf8("")) == ErrorCode::Success);
    REQUIRE(set.GetSize() == 1);
    REQUIRE(set.Contains(StringUtf8("")));

    // A second empty key is the same key, so it must not add an entry.
    REQUIRE(set.Insert(StringUtf8("")) == ErrorCode::Success);
    REQUIRE(set.GetSize() == 1);

    REQUIRE(set.Insert("Hello") == ErrorCode::Success);
    REQUIRE(set.GetSize() == 2);
    REQUIRE(set.Contains(StringUtf8("")));
    REQUIRE(set.Contains("Hello"));

    REQUIRE(set.Erase(StringUtf8("")) == ErrorCode::Success);
    REQUIRE(!set.Contains(StringUtf8("")));
    REQUIRE(set.Contains("Hello"));
}

TEST_CASE("Hash Set", "[hash-set]")
{
    HashSet<i32> set = HashSet<i32>::Create(100).GetValue();
    REQUIRE(set.GetSize() == 0);
    REQUIRE(set.GetCapacity() == 127);
    for (int i = 0; i < 100; i++)
    {
        REQUIRE(set.Insert(i) == ErrorCode::Success);
    }
    for (int i = 0; i < 100; i++)
    {
        REQUIRE(i == *set.Find(i));
    }
    REQUIRE(set.GetSize() == 100);
    REQUIRE(set.GetCapacity() == 127);

    i32 sum = 0;
    for (i32 i : set)
    {
        sum += i;
    }
    REQUIRE(sum == 4950);

    REQUIRE(set.Reserve(1000) == ErrorCode::Success);
    sum = 0;
    for (i32 i : set)
    {
        sum += i;
    }
    REQUIRE(sum == 4950);
}

TEST_CASE("Hash set move constructor", "[hash-set]")
{
    HashSet<i32> set = HashSet<i32>::Create(4).GetValue();
    REQUIRE(set.Insert(5) == ErrorCode::Success);
    REQUIRE(set.Insert(10) == ErrorCode::Success);
    REQUIRE(set.GetSize() == 2);

    const HashSet<i32> set_move(Opal::Move(set));
    REQUIRE(set_move.GetSize() == 2);
    REQUIRE(set_move.Contains(5));
    REQUIRE(set_move.Contains(10));

    REQUIRE(set.GetSize() == 0);
    REQUIRE(!set.Contains(5));
    REQUIRE(!set.Contains(10));
}

TEST_CASE("Hash set move assignment", "[hash-set]")
{
    HashSet<i32> set = HashSet<i32>::Create(4).GetValue();
    REQUIRE(set.Insert(5) == ErrorCode::Success);
    REQUIRE(set.Insert(10) == ErrorCode::Success);

    HashSet<i32> set_move = HashSet<i32>::Create(4).GetValue();
    REQUIRE(set_move.Insert(6) == ErrorCode::Success);

    set_move = Move(set);
    REQUIRE(set_move.GetSize() == 2);
    REQUIRE(!set_move.Contains(6));
    REQUIRE(set_move.Contains(5));
    REQUIRE(set_move.Contains(10));
    REQUIRE(set.GetSize() == 0);
    REQUIRE(!set.Contains(5));
    REQUIRE(!set.Contains(10));
}

TEST_CASE("Hash set self move assignment", "[hash-set]")
{
    HashSet<StringUtf8> set = HashSet<StringUtf8>::Create(4).GetValue();
    REQUIRE(set.Insert("Hello") == ErrorCode::Success);
    REQUIRE(set.Insert("World") == ErrorCode::Success);

    HashSet<StringUtf8>& alias = set;
    set = Move(alias);

    REQUIRE(set.GetSize() == 2);
    REQUIRE(set.Contains("Hello"));
    REQUIRE(set.Contains("World"));
}

TEST_CASE("Hash set use after move", "[hash-set]")
{
    HashSet<StringUtf8> set = HashSet<StringUtf8>::Create(4).GetValue();
    REQUIRE(set.Insert("Hello") == ErrorCode::Success);
    const HashSet<StringUtf8> moved(Move(set));

    SECTION("Queries on a moved from set are well defined")
    {
        REQUIRE(set.GetSize() == 0);
        REQUIRE(set.GetCapacity() == 0);
        REQUIRE(!set.Contains("Hello"));
        REQUIRE(set.Find("Hello") == set.end());
        REQUIRE(set.begin() == set.end());
        REQUIRE(set.ToArray().GetValue().GetSize() == 0);
        set.Clear();
        REQUIRE(set.GetSize() == 0);
    }
    SECTION("A moved from set can be filled again")
    {
        REQUIRE(set.Insert("Again") == ErrorCode::Success);
        REQUIRE(set.GetSize() == 1);
        REQUIRE(set.Contains("Again"));
        // The set must not come back as a degenerate table that cannot hold a key.
        REQUIRE(set.GetCapacity() >= HashSet<StringUtf8>::k_default_capacity);
    }
}

TEST_CASE("Hash set automatic growth", "[hash-set]")
{
    HashSet<i32> set = HashSet<i32>::Create(120).GetValue();
    for (int i = 0; i < 120; i++)
    {
        REQUIRE(set.Insert(i) == ErrorCode::Success);
    }
    REQUIRE(set.GetCapacity() == 255);
    REQUIRE(set.GetSize() == 120);
    for (int i = 0; i < 120; i++)
    {
        REQUIRE(i == *set.Find(i));
    }
}

OPAL_START_DISABLE_WARNINGS
OPAL_DISABLE_MSVC_WARNING(4324)  // Padding the type is the whole point of this one.
struct alignas(64) CacheLineAlignedKey
{
    i32 value = 0;

    bool operator==(const CacheLineAlignedKey& other) const { return value == other.value; }
};
OPAL_END_DISABLE_WARNINGS

// Four bytes of value and sixty of padding. The default hasher for plain old data hashes the object's
// bytes, padding included, and padding is indeterminate, so two keys that compare equal would not hash
// equal. Hash the member that actually carries the value.
template <>
struct Opal::Hasher<CacheLineAlignedKey>
{
    u64 operator()(const CacheLineAlignedKey& key) const { return Hash::CalcPOD(key.value); }
};

TEST_CASE("Hash set emptiness", "[hash-set]")
{
    HashSet<i32> set;
    REQUIRE(set.IsEmpty());
    REQUIRE(set.empty());

    REQUIRE(set.Insert(5) == ErrorCode::Success);
    REQUIRE(!set.IsEmpty());
    REQUIRE(!set.empty());

    REQUIRE(set.Erase(5) == ErrorCode::Success);
    REQUIRE(set.IsEmpty());

    REQUIRE(set.Insert(5) == ErrorCode::Success);
    set.Clear();
    REQUIRE(set.IsEmpty());
}

TEST_CASE("Hash set with keys aligned more strictly than the block", "[hash-set]")
{
    static_assert(IsPOD<CacheLineAlignedKey>, "alignas must not cost the type its POD hasher");

    // The control bytes occupy a power of two sized run, 32 bytes for the smallest tables and growing from there. A key aligned more
    // strictly than that run is long has to be pushed past it, so the smallest tables are where the offset arithmetic matters.
    SECTION("Smallest table")
    {
        HashSet<CacheLineAlignedKey> set;
        REQUIRE(set.Insert(CacheLineAlignedKey{1}) == ErrorCode::Success);
        REQUIRE(set.GetCapacity() == 7);

        for (const CacheLineAlignedKey& key : set)
        {
            REQUIRE(reinterpret_cast<u64>(&key) % alignof(CacheLineAlignedKey) == 0);
        }
    }
    SECTION("After growing")
    {
        HashSet<CacheLineAlignedKey> set;
        for (i32 i = 0; i < 100; i++)
        {
            REQUIRE(set.Insert(CacheLineAlignedKey{i}) == ErrorCode::Success);
        }
        REQUIRE(set.GetSize() == 100);

        for (i32 i = 0; i < 100; i++)
        {
            REQUIRE(set.Contains(CacheLineAlignedKey{i}));
        }
        for (const CacheLineAlignedKey& key : set)
        {
            REQUIRE(reinterpret_cast<u64>(&key) % alignof(CacheLineAlignedKey) == 0);
        }
    }
}

TEST_CASE("Hash set reserve never drops below what the set holds", "[hash-set]")
{
    HashSet<i32> set = HashSet<i32>::Create(100).GetValue();
    for (i32 i = 0; i < 100; i++)
    {
        REQUIRE(set.Insert(i) == ErrorCode::Success);
    }
    REQUIRE(set.GetSize() == 100);

    // Asking for less room than the set already uses must not lose keys.
    REQUIRE(set.Reserve(4) == ErrorCode::Success);
    REQUIRE(set.GetSize() == 100);
    REQUIRE(set.GetCapacity() > 100);
    for (i32 i = 0; i < 100; i++)
    {
        REQUIRE(set.Contains(i));
    }

    // The set is still usable afterwards.
    REQUIRE(set.Insert(100) == ErrorCode::Success);
    REQUIRE(set.Contains(100));
}

TEST_CASE("Hash set capacity survives insert and erase churn", "[hash-set]")
{
    SECTION("A set that never holds more than one key never grows")
    {
        HashSet<i32> set;
        REQUIRE(set.Insert(0) == ErrorCode::Success);
        REQUIRE(set.Erase(0) == ErrorCode::Success);
        const u64 stable_capacity = set.GetCapacity();

        for (i32 i = 1; i < 10000; i++)
        {
            REQUIRE(set.Insert(i) == ErrorCode::Success);
            REQUIRE(set.Erase(i) == ErrorCode::Success);
        }

        REQUIRE(set.GetSize() == 0);
        REQUIRE(set.GetCapacity() == stable_capacity);
    }
    SECTION("A set holding a steady population stays bounded")
    {
        constexpr i32 k_live_keys = 50;
        HashSet<i32> set;
        for (i32 i = 0; i < k_live_keys; i++)
        {
            REQUIRE(set.Insert(i) == ErrorCode::Success);
        }

        for (i32 i = k_live_keys; i < 10000; i++)
        {
            REQUIRE(set.Insert(i) == ErrorCode::Success);
            REQUIRE(set.Erase(i - k_live_keys) == ErrorCode::Success);
        }

        REQUIRE(set.GetSize() == k_live_keys);
        // Capacity has to track the live keys, not the number of insertions ever made.
        REQUIRE(set.GetCapacity() < 1000);
        for (i32 i = 10000 - k_live_keys; i < 10000; i++)
        {
            REQUIRE(set.Contains(i));
        }
    }
}

TEST_CASE("Hash set contains", "[hash-set]")
{
    HashSet<i32> set = HashSet<i32>::Create(120).GetValue();
    for (int i = 0; i < 120; i++)
    {
        REQUIRE(set.Insert(i) == ErrorCode::Success);
    }
    REQUIRE(set.Contains(5));
    REQUIRE(!set.Contains(250));

    i32 t = 5;
    REQUIRE(set.Contains(t));
    t = 250;
    REQUIRE(!set.Contains(t));
}

TEST_CASE("Insert from variable", "[hash-set]")
{
    HashSet<i32> set = HashSet<i32>::Create(120).GetValue();
    i32 val = 10;
    REQUIRE(set.Insert(val) == ErrorCode::Success);
    REQUIRE(set.Contains(val));
}

TEST_CASE("Deletion", "[hash-set]")
{
    HashSet<i32> set = HashSet<i32>::Create(100).GetValue();
    REQUIRE(set.Insert(5) == ErrorCode::Success);
    REQUIRE(set.Insert(10) == ErrorCode::Success);
    ErrorCode err = set.Erase(5);
    REQUIRE(set.GetSize() == 1);
    REQUIRE(err == ErrorCode::Success);
    auto it = set.Find(5);
    REQUIRE(it == set.end());
    err = set.Erase(15);
    REQUIRE(err == ErrorCode::NotFound);
}

TEST_CASE("Delete by iterator", "hash-set")
{
    HashSet<i32> set = HashSet<i32>::Create(100).GetValue();
    REQUIRE(set.Insert(1) == ErrorCode::Success);
    REQUIRE(set.Insert(2) == ErrorCode::Success);
    REQUIRE(set.Insert(3) == ErrorCode::Success);
    const i32 deleted_value = *set.begin();
    ErrorCode err = set.Erase(set.begin());
    REQUIRE(err == ErrorCode::Success);
    REQUIRE(set.GetSize() == 2);
    REQUIRE(set.Find(deleted_value) == set.end());
    err = set.Erase(set.end());
    REQUIRE(err == ErrorCode::OutOfBounds);
}

TEST_CASE("Delete by const iterator", "hash-set")
{
    HashSet<i32> set = HashSet<i32>::Create(100).GetValue();
    REQUIRE(set.Insert(1) == ErrorCode::Success);
    REQUIRE(set.Insert(2) == ErrorCode::Success);
    REQUIRE(set.Insert(3) == ErrorCode::Success);
    const i32 deleted_value = *set.begin();
    ErrorCode err = set.Erase(set.cbegin());
    REQUIRE(err == ErrorCode::Success);
    REQUIRE(set.GetSize() == 2);
    err = set.Erase(set.cend());
    REQUIRE(set.Find(deleted_value) == set.end());
    REQUIRE(err == ErrorCode::OutOfBounds);
}

TEST_CASE("Erase range by iterator", "hash-set")
{
    HashSet<i32> set = HashSet<i32>::Create(100).GetValue();
    REQUIRE(set.Insert(1) == ErrorCode::Success);
    REQUIRE(set.Insert(2) == ErrorCode::Success);
    REQUIRE(set.Insert(3) == ErrorCode::Success);

    // Error cases
    ErrorCode err = set.Erase(set.end(), set.begin());
    REQUIRE(err == ErrorCode::OutOfBounds);

    err = set.Erase(set.begin(), set.end());
    REQUIRE(err == ErrorCode::Success);
    REQUIRE(set.GetSize() == 0);
    REQUIRE(set.Find(1) == set.end());
    REQUIRE(set.Find(2) == set.end());
    REQUIRE(set.Find(3) == set.end());
    err = set.Erase(set.begin(), set.end());
    REQUIRE(err == ErrorCode::Success);
}

TEST_CASE("Erase range with an end that no longer refers to a key leaves the set alone", "hash-set")
{
    HashSet<i32> set;
    for (i32 key = 0; key < 8; key++)
    {
        REQUIRE(set.Insert(key) == ErrorCode::Success);
    }
    HashSet<i32>::iterator last_key_it = set.begin();
    for (auto it = set.begin(); it != set.end(); ++it)
    {
        last_key_it = it;
    }
    const i32 last_key = *last_key_it;
    REQUIRE(set.Erase(last_key) == ErrorCode::Success);

    REQUIRE(set.Erase(set.begin(), last_key_it) == ErrorCode::InvalidArgument);
    REQUIRE(set.Erase(last_key_it, set.end()) == ErrorCode::InvalidArgument);
    REQUIRE(set.GetSize() == 7);
    for (i32 key = 0; key < 8; key++)
    {
        REQUIRE((set.Find(key) != set.end()) == (key != last_key));
    }
}

TEST_CASE("Erase range by const iterator", "hash-set")
{
    HashSet<i32> set = HashSet<i32>::Create(100).GetValue();
    REQUIRE(set.Insert(1) == ErrorCode::Success);
    REQUIRE(set.Insert(2) == ErrorCode::Success);
    REQUIRE(set.Insert(3) == ErrorCode::Success);

    // Error cases.
    ErrorCode err = set.Erase(set.cend(), set.cbegin());
    REQUIRE(err == ErrorCode::OutOfBounds);

    err = set.Erase(set.cbegin(), set.cend());
    REQUIRE(err == ErrorCode::Success);
    REQUIRE(set.GetSize() == 0);
    REQUIRE(set.Find(1) == set.end());
    REQUIRE(set.Find(2) == set.end());
    REQUIRE(set.Find(3) == set.end());
    err = set.Erase(set.cbegin(), set.cend());
    REQUIRE(err == ErrorCode::Success);
}

TEST_CASE("Check if growth left changes properly")
{
    HashSet<i32> set = HashSet<i32>::Create(100).GetValue();
    REQUIRE(set.GetGrowthLeft() == set.GetCapacity());
    REQUIRE(set.Insert(5) == ErrorCode::Success);
    REQUIRE(set.GetGrowthLeft() == set.GetCapacity() - 1);
    REQUIRE(set.Erase(5) == ErrorCode::Success);
    REQUIRE(set.GetGrowthLeft() == set.GetCapacity() - 1);
}

TEST_CASE("Clear")
{
    HashSet<i32> set;
    for (int i = 0; i < 100; i++)
    {
        REQUIRE(set.Insert(i) == ErrorCode::Success);
    }
    REQUIRE(set.GetSize() == 100);
    REQUIRE(set.GetGrowthLeft() == 27);

    set.Clear();
    REQUIRE(set.GetSize() == 0);
    REQUIRE(set.GetGrowthLeft() == 127);
}

struct SomeType
{
    i32* a = nullptr;
    f32 b = 5;

    SomeType() = default;
    SomeType(int aa, f32 bb)
    {
        a = new i32(aa);
        b = bb;
    }
    ~SomeType() { delete a; }

    SomeType(SomeType&& other) noexcept : a(other.a), b(other.b)
    {
        other.a = nullptr;
    }

    SomeType& operator=(SomeType&& other) noexcept
    {
        if (this != &other)
        {
            delete a;
            a = other.a;
            b = other.b;
            other.a = nullptr;
        }
        return *this;
    }

    SomeType Clone(AllocatorBase* = nullptr)
    {
        SomeType other;
        other.a = new i32(*a);
        other.b = b;
        return other;
    }

    bool operator==(const SomeType& other)
    {
        if (b != other.b)
        {
            return false;
        }
        if (a == other.a)
        {
            return true;
        }
        if (a == nullptr || other.a == nullptr)
        {
            return false;
        }
        return *a == *other.a;
    }
};

template <>
struct Opal::Hasher<SomeType>
{
    u64 operator()(const SomeType& value)
    {
        return static_cast<u64>(*value.a) + static_cast<u64>(12341 * value.b);
    }
};

TEST_CASE("Non-POD type")
{
    HashSet<SomeType> set;
    REQUIRE(set.Insert(SomeType(5, 10)) == ErrorCode::Success);
}

TEST_CASE("HashSet iterators do not hand out writable keys", "[hash-set]")
{
    // A key picks the slot it lives in, so letting one be written in place would leave it unreachable.
    HashSet<StringUtf8> set;
    REQUIRE(set.Insert("Hello") == ErrorCode::Success);

    auto it = set.begin();
    auto const_it = set.cbegin();

    static_assert(k_is_same_value<decltype(*it), const StringUtf8&>, "A mutable iterator still dereferences to a const key");
    static_assert(k_is_same_value<decltype(*const_it), const StringUtf8&>);
    static_assert(k_is_same_value<decltype(it.operator->()), const StringUtf8*>);
    static_assert(k_is_same_value<decltype(const_it.operator->()), const StringUtf8*>);

    for (auto& key : set)
    {
        REQUIRE(key == "Hello");
    }
}

TEST_CASE("HashSet iterator member access", "[hash-set]")
{
    HashSet<StringUtf8> set;
    REQUIRE(set.Insert("Hello") == ErrorCode::Success);

    SECTION("Through a mutable iterator")
    {
        HashSet<StringUtf8>::iterator it = set.Find("Hello");
        REQUIRE(it != set.end());
        REQUIRE(it->GetSize() == 5);
        REQUIRE((*it).GetSize() == 5);
    }
    SECTION("Through a const iterator")
    {
        const HashSet<StringUtf8>& const_set = set;
        HashSet<StringUtf8>::const_iterator it = const_set.Find("Hello");
        REQUIRE(it != const_set.end());
        REQUIRE(it->GetSize() == 5);
        REQUIRE((*it).GetSize() == 5);
    }
}

TEST_CASE("HashSet Clone", "[hash-set]")
{
    SECTION("POD type")
    {
        HashSet<i32> set = HashSet<i32>::Create(100).GetValue();
        for (i32 i = 0; i < 20; i++)
        {
            REQUIRE(set.Insert(i) == ErrorCode::Success);
        }

        HashSet<i32> clone = set.Clone().GetValue();
        REQUIRE(clone.GetSize() == set.GetSize());
        for (i32 i = 0; i < 20; i++)
        {
            REQUIRE(clone.Contains(i));
        }

        // The clone is independent of the set it came from.
        set.Clear();
        REQUIRE(clone.GetSize() == 20);
        REQUIRE(clone.Contains(5));
    }
    SECTION("Non-POD type")
    {
        HashSet<StringUtf8> set;
        REQUIRE(set.Insert("Hello") == ErrorCode::Success);
        REQUIRE(set.Insert("World") == ErrorCode::Success);

        HashSet<StringUtf8> clone = set.Clone().GetValue();
        REQUIRE(clone.GetSize() == 2);
        REQUIRE(clone.Contains("Hello"));
        REQUIRE(clone.Contains("World"));

        // Dropping the original must leave the clone's keys intact, so the copy has to be deep.
        set.Clear();
        REQUIRE(clone.GetSize() == 2);
        REQUIRE(clone.Contains("Hello"));
        REQUIRE(clone.Contains("World"));
    }
    SECTION("Empty set")
    {
        HashSet<StringUtf8> set;
        HashSet<StringUtf8> clone = set.Clone().GetValue();
        REQUIRE(clone.GetSize() == 0);
        REQUIRE(clone.begin() == clone.end());
    }
    SECTION("Into a different allocator")
    {
        MallocAllocator allocator;
        HashSet<StringUtf8> set;
        REQUIRE(set.Insert("Hello") == ErrorCode::Success);

        HashSet<StringUtf8> clone = set.Clone(&allocator).GetValue();
        REQUIRE(clone.GetSize() == 1);
        REQUIRE(clone.Contains("Hello"));
    }
}

TEST_CASE("HashSet ToArray", "[hash-set]")
{
    SECTION("POD type")
    {
        HashSet<i32> set;
        REQUIRE(set.Insert(1) == ErrorCode::Success);
        REQUIRE(set.Insert(2) == ErrorCode::Success);
        REQUIRE(set.Insert(3) == ErrorCode::Success);
        DynamicArray<i32> arr = set.ToArray().GetValue();
        REQUIRE(arr.GetSize() == 3);
        for (u64 i = 0; i < arr.GetSize(); i++)
        {
            REQUIRE(set.Contains(*arr[i]));
        }
    }
    SECTION("Empty set")
    {
        HashSet<i32> set;
        DynamicArray<i32> arr = set.ToArray().GetValue();
        REQUIRE(arr.GetSize() == 0);
    }
    SECTION("Non-POD type")
    {
        HashSet<StringUtf8> set;
        REQUIRE(set.Insert("Hello") == ErrorCode::Success);
        REQUIRE(set.Insert("World") == ErrorCode::Success);
        DynamicArray<StringUtf8> arr = set.ToArray().GetValue();
        REQUIRE(arr.GetSize() == 2);
        for (u64 i = 0; i < arr.GetSize(); i++)
        {
            REQUIRE(set.Contains(*arr[i]));
        }
    }
}
TEST_CASE("Create a hash set and get the failure back", "[hash-set]")
{
    SECTION("Capacity")
    {
        auto set = HashSet<i32>::Create(16);
        REQUIRE(set.HasValue());
        REQUIRE(set.GetValue().GetSize() == 0);
    }
    SECTION("Reports a failed allocation")
    {
        NullAllocator null_allocator;
        auto set = HashSet<i32>::Create(16, &null_allocator);
        REQUIRE_FALSE(set.HasValue());
        REQUIRE(set.GetError() == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("HashSet Clone on a budgeted allocator", "[hash-set]")
{
    HashSet<StringUtf8> source;
    REQUIRE(source.Insert(StringUtf8("one")) == ErrorCode::Success);
    REQUIRE(source.Insert(StringUtf8("two")) == ErrorCode::Success);

    SECTION("Copies the keys")
    {
        auto clone = source.Clone();
        REQUIRE(clone.HasValue());
        REQUIRE(clone.GetValue().GetSize() == 2);
        REQUIRE(clone.GetValue().Contains(StringUtf8("two")));

        REQUIRE(source.Erase(StringUtf8("two")) == ErrorCode::Success);
        REQUIRE(clone.GetValue().Contains(StringUtf8("two")));
    }
    SECTION("Reports a failed allocation")
    {
        NullAllocator null_allocator;
        auto clone = source.Clone(&null_allocator);
        REQUIRE_FALSE(clone.HasValue());
        REQUIRE(clone.GetError() == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("HashSet default constructor does not allocate", "[hash-set]")
{
    static_assert(std::is_nothrow_default_constructible_v<HashSet<StringUtf8>>);

    SECTION("Constructs on an allocator that has nothing to give")
    {
        NullAllocator null_allocator;
        HashSet<i32> set(&null_allocator);
        REQUIRE(set.IsEmpty());
        REQUIRE(set.GetCapacity() == 0);
        REQUIRE_FALSE(set.Contains(1));
        REQUIRE(set.Find(1) == set.end());
        REQUIRE(set.begin() == set.end());
        REQUIRE(set.Erase(1) == ErrorCode::NotFound);
        set.Clear();
        REQUIRE(set.Insert(1) == ErrorCode::OutOfMemory);
        REQUIRE(set.IsEmpty());
    }
    SECTION("First insertion makes room")
    {
        HashSet<StringUtf8> set;
        REQUIRE(set.GetCapacity() == 0);
        REQUIRE(set.Insert(StringUtf8("key")) == ErrorCode::Success);
        REQUIRE(set.GetCapacity() == 7);
        REQUIRE(set.Contains(StringUtf8("key")));
    }
    SECTION("Clone of an empty set does not allocate")
    {
        NullAllocator null_allocator;
        HashSet<i32> set(&null_allocator);
        HashSet<i32> clone = set.Clone().GetValue();
        REQUIRE(clone.IsEmpty());
        REQUIRE(clone.GetCapacity() == 0);
    }
}

TEST_CASE("HashSet iteration across many groups", "[hash-set]")
{
    HashSet<i32> set;
    for (i32 i = 0; i < 1000; i++)
    {
        REQUIRE(set.Insert(i * 7) == ErrorCode::Success);
    }
    SECTION("Every key is visited exactly once")
    {
        HashSet<i32> seen;
        u64 count = 0;
        for (const i32& key : set)
        {
            REQUIRE(set.Contains(key));
            REQUIRE_FALSE(seen.Contains(key));
            REQUIRE(seen.Insert(key) == ErrorCode::Success);
            count++;
        }
        REQUIRE(count == set.GetSize());
    }
    SECTION("Keys erased ahead of the iterator are skipped")
    {
        // Erased through the key rather than the iterator, so whatever the iterator has read about the slots ahead of it is stale.
        HashSet<i32> seen;
        bool erased = false;
        for (const i32& key : set)
        {
            if (erased)
            {
                REQUIRE(key % 14 == 0);
            }
            REQUIRE(seen.Insert(key) == ErrorCode::Success);
            if (!erased)
            {
                for (i32 i = 1; i < 1000; i += 2)
                {
                    REQUIRE(set.Erase(i * 7) == ErrorCode::Success);
                }
                erased = true;
            }
        }
        for (i32 i = 0; i < 1000; i += 2)
        {
            REQUIRE(seen.Contains(i * 7));
        }
    }
    SECTION("A cleared set iterates as empty")
    {
        set.Clear();
        REQUIRE(set.begin() == set.end());
        REQUIRE(set.Insert(3) == ErrorCode::Success);
        u64 count = 0;
        for (const i32& key : set)
        {
            REQUIRE(key == 3);
            count++;
        }
        REQUIRE(count == 1);
    }
}

TEST_CASE("HashSet Clone after erasures", "[hash-set]")
{
    SECTION("POD keys")
    {
        HashSet<i32> set;
        for (i32 i = 0; i < 300; i++)
        {
            REQUIRE(set.Insert(i * 3) == ErrorCode::Success);
        }
        for (i32 i = 0; i < 300; i += 2)
        {
            REQUIRE(set.Erase(i * 3) == ErrorCode::Success);
        }

        HashSet<i32> clone = set.Clone().GetValue();
        REQUIRE(clone.GetSize() == 150);
        for (i32 i = 0; i < 300; i++)
        {
            REQUIRE(clone.Contains(i * 3) == (i % 2 == 1));
        }

        // The clone stays independent and usable, on both erased and live slots.
        REQUIRE(clone.Insert(6) == ErrorCode::Success);
        REQUIRE(clone.Contains(6));
        REQUIRE_FALSE(set.Contains(6));
        REQUIRE(clone.Erase(9) == ErrorCode::Success);
        REQUIRE(set.Contains(9));
        REQUIRE(clone.GetSize() == 150);
    }
    SECTION("String keys")
    {
        HashSet<StringUtf8> set;
        for (i32 i = 0; i < 200; i++)
        {
            const char8 buffer[3] = {static_cast<char8>('a' + i / 26), static_cast<char8>('a' + i % 26), 0};
            REQUIRE(set.Insert(StringUtf8(buffer)) == ErrorCode::Success);
        }
        for (i32 i = 0; i < 200; i += 3)
        {
            const char8 buffer[3] = {static_cast<char8>('a' + i / 26), static_cast<char8>('a' + i % 26), 0};
            REQUIRE(set.Erase(StringUtf8(buffer)) == ErrorCode::Success);
        }

        HashSet<StringUtf8> clone = set.Clone().GetValue();
        REQUIRE(clone.GetSize() == set.GetSize());
        for (i32 i = 0; i < 200; i++)
        {
            const char8 buffer[3] = {static_cast<char8>('a' + i / 26), static_cast<char8>('a' + i % 26), 0};
            REQUIRE(clone.Contains(StringUtf8(buffer)) == (i % 3 != 0));
        }

        // Dropping the original must leave the clone intact, so the copy has to be deep.
        set.Clear();
        REQUIRE(clone.Contains("ab"));
        REQUIRE_FALSE(clone.Contains("aa"));
    }
}

TEST_CASE("HashSet lookup without building a key", "[hash-set]")
{
    // Longer than the small string buffer, so building a StringUtf8 from it would allocate.
    const char* const k_key = "a key long enough to need storage of its own";

    HashSet<StringUtf8> set;
    REQUIRE(set.Insert(StringUtf8::Create(k_key).GetValue()) == ErrorCode::Success);
    REQUIRE(set.Insert(StringUtf8("short")) == ErrorCode::Success);

    SECTION("By literal and by view")
    {
        REQUIRE(set.Contains(k_key));
        REQUIRE(set.Find("short") != set.end());
        const StringViewUtf8 text("short and more");
        REQUIRE(set.Contains(StringViewUtf8(text.GetData(), 5)));
        REQUIRE_FALSE(set.Contains(StringViewUtf8(text.GetData(), 4)));
    }
    SECTION("Erase")
    {
        REQUIRE(set.Erase("short") == ErrorCode::Success);
        REQUIRE_FALSE(set.Contains("short"));
        REQUIRE(set.Erase("short") == ErrorCode::NotFound);
    }
    SECTION("Does not allocate")
    {
        NullAllocator null_allocator;
        ScopedDefaultAllocator no_allocations(&null_allocator);
        REQUIRE(set.Contains(k_key));
        REQUIRE(set.Erase(k_key) == ErrorCode::Success);
    }
}

TEST_CASE("HashSet insert by a lookup type", "[hash-set]")
{
    SECTION("Builds a key only for a word not seen before")
    {
        FailingAllocator allocator;
        HashSet<StringUtf8> words(&allocator);
        const StringViewUtf8 text = "the cat and the dog and the bird, all of them with names long enough to need memory";
        for (const StringViewUtf8 word : SplitToRange(text, " "))
        {
            REQUIRE(words.Insert(word) == ErrorCode::Success);
        }
        REQUIRE(words.Contains("the"));
        REQUIRE(words.Contains("memory"));

        const u64 allocations = allocator.GetAllocationCount();
        for (const StringViewUtf8 word : SplitToRange(text, " "))
        {
            REQUIRE(words.Insert(word) == ErrorCode::Success);
        }
        REQUIRE(allocator.GetAllocationCount() == allocations);
    }
    SECTION("A key that cannot be made leaves the set as it was")
    {
        HashSet<InPlaceStringUtf8<8>> names;
        REQUIRE(names.Insert(StringViewUtf8("short")) == ErrorCode::Success);
        REQUIRE(names.Insert(StringViewUtf8("much too long for eight")) == ErrorCode::InsufficientSpace);
        REQUIRE(names.GetSize() == 1);
    }
    SECTION("A const reference is copied onto the set's allocator, once")
    {
        FailingAllocator allocator;
        HashSet<StringUtf8> names(&allocator);
        const StringUtf8 name = StringUtf8::Create("a name the caller keeps, long enough for the heap").GetValue();
        REQUIRE(names.Insert(name) == ErrorCode::Success);
        REQUIRE(name == "a name the caller keeps, long enough for the heap");
        REQUIRE(&(*names.begin()).GetAllocator() == &allocator);

        const u64 allocations = allocator.GetAllocationCount();
        REQUIRE(names.Insert(name) == ErrorCode::Success);
        REQUIRE(allocator.GetAllocationCount() == allocations);
        REQUIRE(names.GetSize() == 1);
    }
    SECTION("An equal key the set holds stays, however the new one is given")
    {
        const char* const k_name = "a name the set already holds, long enough for the heap";
        HashSet<StringUtf8> names;
        REQUIRE(names.Insert(StringUtf8::Create(k_name).GetValue()) == ErrorCode::Success);
        const char8* const held = (*names.begin()).GetData();

        StringUtf8 moved_in = StringUtf8::Create(k_name).GetValue();
        REQUIRE(names.Insert(Move(moved_in)) == ErrorCode::Success);
        REQUIRE(moved_in == k_name);
        REQUIRE((*names.begin()).GetData() == held);

        const StringUtf8 copied = StringUtf8::Create(k_name).GetValue();
        REQUIRE(names.Insert(copied) == ErrorCode::Success);
        REQUIRE(names.Insert(StringViewUtf8(k_name)) == ErrorCode::Success);
        REQUIRE((*names.begin()).GetData() == held);
        REQUIRE(names.GetSize() == 1);
    }
}
