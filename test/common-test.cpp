#include "test-helpers.h"

#include "opal/clonable-base.h"
#include "opal/common.h"
#include "opal/container/deque.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/function.h"
#include "opal/container/hash-map.h"
#include "opal/container/hash-set.h"
#include "opal/container/in-place-array.h"
#include "opal/container/optional.h"
#include "opal/container/shared-ptr.h"
#include "opal/container/string.h"
#include "opal/variant.h"

using namespace Opal;

TEST_CASE("Swap", "[common]")
{
    SECTION("Swap base types")
    {
        u32 a = 1;
        u32 b = 2;
        Opal::Swap(a, b);
        REQUIRE(a == 2);
        REQUIRE(b == 1);
    }
    SECTION("Swap arrays")
    {
        u32 a[2] = {1, 2};
        u32 b[2] = {3, 4};
        Opal::Swap(a, b);
        REQUIRE(a[0] == 3);
        REQUIRE(a[1] == 4);
        REQUIRE(b[0] == 1);
        REQUIRE(b[1] == 2);
    }
    SECTION("Swap pointers")
    {
        u32 a = 1;
        u32 b = 2;
        u32* pa = &a;
        u32* pb = &b;
        Opal::Swap(pa, pb);
        REQUIRE(*pa == 2);
        REQUIRE(*pb == 1);
        REQUIRE(pa == &b);
        REQUIRE(pb == &a);
    }
    SECTION("Swap dynamic array")
    {
        DynamicArray<u32> a = DynamicArray<u32>::Create({1, 2}).GetValue();
        DynamicArray<u32> b = DynamicArray<u32>::Create({3, 4}).GetValue();
        Opal::Swap(a, b);
        REQUIRE(*a[0] == 3);
        REQUIRE(*a[1] == 4);
        REQUIRE(*b[0] == 1);
        REQUIRE(*b[1] == 2);
    }
}

namespace
{

// Hands out a fixed number of blocks and refuses every one after them.
struct CountedAllocator final : AllocatorBase
{
    explicit CountedAllocator(i32 blocks) : AllocatorBase("CountedAllocator"), m_blocks_left(blocks) {}

    void* Alloc(u64 size, u64 alignment) override
    {
        if (m_blocks_left == 0)
        {
            return nullptr;
        }
        m_blocks_left--;
        return m_inner.Alloc(size, alignment);
    }
    void Free(void* ptr) override { m_inner.Free(ptr); }
    [[nodiscard]] bool IsThreadSafe() const override { return false; }

    MallocAllocator m_inner;
    i32 m_blocks_left = 0;
};

// Too long for the small string buffer, so every copy takes a block of its own.
const char* const k_long_strings[] = {
    "the first string, long enough to live on the heap",
    "the second string, long enough to live on the heap",
    "the third string, long enough to live on the heap",
};

struct CloneOnly
{
    CloneOnly() = default;
    CloneOnly(const CloneOnly&) = delete;
    CloneOnly(CloneOnly&&) = default;
    CloneOnly& operator=(CloneOnly&&) = default;
    // Not trivially copyable, so Opal does not treat it as POD.
    ~CloneOnly() {}

    CloneOnly Clone(AllocatorBase* = nullptr) const
    {
        CloneOnly copy;
        copy.clone_count = clone_count + 1;
        return copy;
    }

    i32 clone_count = 0;
};

struct Record : ClonableBase<Record>
{
    StringUtf8 first;
    i32 id = 0;
    StringUtf8 second;

    OPAL_CLONE_FIELDS(first, id, second);
};

// Trivially copyable, but not standard layout: its members differ in access.
class MixedAccess
{
public:
    MixedAccess() = default;
    MixedAccess(i32 shown_value, i32 hidden_value) : shown(shown_value), m_hidden(hidden_value) {}

    [[nodiscard]] i32 GetHidden() const { return m_hidden; }

    i32 shown = 0;

private:
    i32 m_hidden = 0;
};
static_assert(IsTriviallyCopyable<MixedAccess>);
static_assert(!IsPOD<MixedAccess>);

// Trivially copyable through its move alone, and with no Clone: there is no way to copy it.
struct MoveOnlyData
{
    MoveOnlyData() = default;
    MoveOnlyData(const MoveOnlyData&) = delete;
    MoveOnlyData& operator=(const MoveOnlyData&) = delete;
    MoveOnlyData(MoveOnlyData&&) = default;
    MoveOnlyData& operator=(MoveOnlyData&&) = default;

    i32 value = 0;
};
static_assert(IsPOD<MoveOnlyData>);

// The same, but with a Clone, which is then the one way to copy it.
struct ClonedData
{
    ClonedData() = default;
    ClonedData(const ClonedData&) = delete;
    ClonedData& operator=(const ClonedData&) = delete;
    ClonedData(ClonedData&&) = default;
    ClonedData& operator=(ClonedData&&) = default;

    ClonedData Clone(AllocatorBase* = nullptr) const
    {
        ClonedData copy;
        copy.clone_count = clone_count + 1;
        return copy;
    }

    i32 clone_count = 0;
};
static_assert(IsPOD<ClonedData>);

// A Clone that Opal::Clone cannot call, since it takes no allocator.
struct CloneWithoutAllocator
{
    CloneWithoutAllocator() = default;
    CloneWithoutAllocator(const CloneWithoutAllocator&) = delete;
    CloneWithoutAllocator(CloneWithoutAllocator&&) = default;

    CloneWithoutAllocator Clone() const;
};

// A Clone that returns something other than the object.
struct CloneOfAnotherType
{
    CloneOfAnotherType() = default;
    CloneOfAnotherType(const CloneOfAnotherType&) = delete;
    CloneOfAnotherType(CloneOfAnotherType&&) = default;

    i32 Clone(AllocatorBase* = nullptr) const;
};

// What code that knows nothing of Opal::Clone asks of a container.
template <typename T>
concept HasCallableClone = requires(const T& value) { value.Clone(); };

}  // namespace

TEST_CASE("Default constructors cannot fail", "[common]")
{
    STATIC_REQUIRE(std::is_nothrow_default_constructible_v<DynamicArray<StringUtf8>>);
    STATIC_REQUIRE(std::is_nothrow_default_constructible_v<Deque<StringUtf8>>);
    STATIC_REQUIRE(std::is_nothrow_default_constructible_v<StringUtf8>);
    STATIC_REQUIRE(std::is_nothrow_default_constructible_v<HashMap<StringUtf8, StringUtf8>>);
    STATIC_REQUIRE(std::is_nothrow_default_constructible_v<HashSet<StringUtf8>>);
    STATIC_REQUIRE(std::is_nothrow_default_constructible_v<Record>);
}

TEST_CASE("Clone of any type", "[common]")
{
    SECTION("Copies a POD value")
    {
        auto copy = Opal::Clone(42);
        REQUIRE(copy.HasValue());
        REQUIRE(copy.GetValue() == 42);
    }
    SECTION("Wraps the copy of a type whose Clone returns the object")
    {
        CloneOnly source;
        auto copy = Opal::Clone(source);
        REQUIRE(copy.HasValue());
        REQUIRE(copy.GetValue().clone_count == 1);
    }
    SECTION("Returns the error of a type whose Clone can fail")
    {
        StringUtf8 source = StringUtf8::Create(k_long_strings[0]).GetValue();
        CountedAllocator allocator(0);
        auto copy = Opal::Clone(source, &allocator);
        REQUIRE_FALSE(copy.HasValue());
        REQUIRE(copy.GetError() == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("Clonable concept", "[common]")
{
    SECTION("Plain data")
    {
        STATIC_REQUIRE(Clonable<i32>);
        STATIC_REQUIRE(Clonable<const char*>);
        STATIC_REQUIRE(Clonable<MixedAccess>);
        STATIC_REQUIRE_FALSE(Clonable<MoveOnlyData>);
    }
    SECTION("Types with a Clone")
    {
        STATIC_REQUIRE(Clonable<CloneOnly>);
        STATIC_REQUIRE(Clonable<ClonedData>);
        STATIC_REQUIRE(Clonable<Record>);
        STATIC_REQUIRE(Clonable<StringUtf8>);
        STATIC_REQUIRE(Clonable<SharedPtr<i32>>);
        STATIC_REQUIRE(Clonable<Function<i32()>>);
        STATIC_REQUIRE_FALSE(Clonable<CloneWithoutAllocator>);
        STATIC_REQUIRE_FALSE(Clonable<CloneOfAnotherType>);
    }
    SECTION("A container is clonable when its elements are")
    {
        STATIC_REQUIRE(Clonable<DynamicArray<i32>>);
        STATIC_REQUIRE(Clonable<DynamicArray<StringUtf8>>);
        STATIC_REQUIRE(Clonable<DynamicArray<DynamicArray<StringUtf8>>>);
        STATIC_REQUIRE(Clonable<Deque<StringUtf8>>);
        STATIC_REQUIRE(Clonable<HashSet<StringUtf8>>);
        STATIC_REQUIRE(Clonable<HashMap<StringUtf8, DynamicArray<i32>>>);
        STATIC_REQUIRE(Clonable<Pair<StringUtf8, i32>>);
        STATIC_REQUIRE(Clonable<InPlaceArray<StringUtf8, 2>>);
        STATIC_REQUIRE(Clonable<Optional<StringUtf8>>);
        STATIC_REQUIRE(Clonable<Variant<i32, StringUtf8>>);

        STATIC_REQUIRE_FALSE(Clonable<DynamicArray<MoveOnlyData>>);
        STATIC_REQUIRE_FALSE(Clonable<DynamicArray<DynamicArray<MoveOnlyData>>>);
        STATIC_REQUIRE_FALSE(Clonable<Deque<MoveOnlyData>>);
        STATIC_REQUIRE_FALSE(Clonable<HashSet<MoveOnlyData>>);
        STATIC_REQUIRE_FALSE(Clonable<HashMap<i32, MoveOnlyData>>);
        STATIC_REQUIRE_FALSE(Clonable<HashMap<MoveOnlyData, i32>>);
        STATIC_REQUIRE_FALSE(Clonable<Pair<i32, MoveOnlyData>>);
        STATIC_REQUIRE_FALSE(Clonable<InPlaceArray<MoveOnlyData, 2>>);
        STATIC_REQUIRE_FALSE(Clonable<Optional<MoveOnlyData>>);
        STATIC_REQUIRE_FALSE(Clonable<Optional<DynamicArray<MoveOnlyData>>>);
        STATIC_REQUIRE_FALSE(Clonable<Variant<i32, MoveOnlyData>>);
    }
    SECTION("A container whose elements are not clonable has no Clone to call")
    {
        STATIC_REQUIRE(HasCallableClone<DynamicArray<StringUtf8>>);
        STATIC_REQUIRE(HasCallableClone<HashMap<StringUtf8, i32>>);
        STATIC_REQUIRE(HasCallableClone<Optional<i32>>);
        STATIC_REQUIRE_FALSE(HasCallableClone<DynamicArray<MoveOnlyData>>);
        STATIC_REQUIRE_FALSE(HasCallableClone<Deque<MoveOnlyData>>);
        STATIC_REQUIRE_FALSE(HasCallableClone<HashSet<MoveOnlyData>>);
        STATIC_REQUIRE_FALSE(HasCallableClone<HashMap<i32, MoveOnlyData>>);
        STATIC_REQUIRE_FALSE(HasCallableClone<InPlaceArray<MoveOnlyData, 2>>);
        STATIC_REQUIRE_FALSE(HasCallableClone<Optional<MoveOnlyData>>);
        STATIC_REQUIRE_FALSE(HasCallableClone<Variant<i32, MoveOnlyData>>);
    }
}

TEST_CASE("Clone tells plain data by how it copies", "[common]")
{
    SECTION("Copies a trivially copyable type that is not standard layout")
    {
        const MixedAccess source(1, 2);
        auto copy = Opal::Clone(source);
        REQUIRE(copy.HasValue());
        REQUIRE(copy.GetValue().shown == 1);
        REQUIRE(copy.GetValue().GetHidden() == 2);

        DynamicArray<MixedAccess> array;
        REQUIRE(array.PushBack(MixedAccess(3, 4)) == ErrorCode::Success);
        auto clone = array.Clone();
        REQUIRE(clone.HasValue());
        REQUIRE(clone.GetValue()[0]->shown == 3);
        REQUIRE(clone.GetValue()[0]->GetHidden() == 4);
    }
    SECTION("Clones a trivially copyable type whose copy constructor is deleted")
    {
        ClonedData source;
        auto copy = Opal::Clone(source);
        REQUIRE(copy.HasValue());
        REQUIRE(copy.GetValue().clone_count == 1);

        alignas(ClonedData) u8 storage[sizeof(ClonedData)];
        ClonedData* built = reinterpret_cast<ClonedData*>(storage);
        REQUIRE(Opal::CloneAt(built, source) == ErrorCode::Success);
        REQUIRE(built->clone_count == 1);
    }
}

TEST_CASE("Clone reports an element that fails to copy", "[common]")
{
    // One block for the container's own storage and one for the first element. The second element is refused.
    constexpr i32 k_blocks_for_one_element = 2;
    constexpr i32 k_blocks_for_all = 4;

    SECTION("DynamicArray")
    {
        DynamicArray<StringUtf8> source;
        for (const char* text : k_long_strings)
        {
            REQUIRE(source.PushBack(StringUtf8::Create(text).GetValue()) == ErrorCode::Success);
        }
        CountedAllocator starved(k_blocks_for_one_element);
        auto failed = source.Clone(&starved);
        REQUIRE_FALSE(failed.HasValue());
        REQUIRE(failed.GetError() == ErrorCode::OutOfMemory);

        CountedAllocator enough(k_blocks_for_all);
        auto clone = source.Clone(&enough);
        REQUIRE(clone.HasValue());
        REQUIRE(*clone.GetValue()[2] == *source[2]);
        REQUIRE(&clone.GetValue()[2]->GetAllocator() == &enough);
    }
    SECTION("Deque")
    {
        Deque<StringUtf8> source;
        for (const char* text : k_long_strings)
        {
            REQUIRE(source.PushBack(StringUtf8::Create(text).GetValue()) == ErrorCode::Success);
        }
        CountedAllocator starved(k_blocks_for_one_element);
        auto failed = source.Clone(&starved);
        REQUIRE_FALSE(failed.HasValue());
        REQUIRE(failed.GetError() == ErrorCode::OutOfMemory);

        CountedAllocator enough(k_blocks_for_all);
        auto clone = source.Clone(&enough);
        REQUIRE(clone.HasValue());
        REQUIRE(clone.GetValue().GetSize() == 3);
    }
    SECTION("HashMap")
    {
        HashMap<StringUtf8, i32> source;
        for (i32 i = 0; i < 3; i++)
        {
            REQUIRE(source.Insert(StringUtf8::Create(k_long_strings[i]).GetValue(), i) == ErrorCode::Success);
        }
        CountedAllocator starved(k_blocks_for_one_element);
        auto failed = source.Clone(&starved);
        REQUIRE_FALSE(failed.HasValue());
        REQUIRE(failed.GetError() == ErrorCode::OutOfMemory);

        CountedAllocator enough(k_blocks_for_all);
        auto clone = source.Clone(&enough);
        REQUIRE(clone.HasValue());
        REQUIRE(*clone.GetValue().GetValue(StringUtf8::Create(k_long_strings[2]).GetValue()) == 2);
    }
    SECTION("HashSet")
    {
        HashSet<StringUtf8> source;
        for (const char* text : k_long_strings)
        {
            REQUIRE(source.Insert(StringUtf8::Create(text).GetValue()) == ErrorCode::Success);
        }
        CountedAllocator starved(k_blocks_for_one_element);
        auto failed = source.Clone(&starved);
        REQUIRE_FALSE(failed.HasValue());
        REQUIRE(failed.GetError() == ErrorCode::OutOfMemory);

        CountedAllocator enough(k_blocks_for_all);
        auto clone = source.Clone(&enough);
        REQUIRE(clone.HasValue());
        REQUIRE(clone.GetValue().Contains(StringUtf8::Create(k_long_strings[2]).GetValue()));
    }
    SECTION("Optional")
    {
        Optional<StringUtf8> source(StringUtf8::Create(k_long_strings[0]).GetValue());

        CountedAllocator starved(0);
        auto failed = source.Clone(&starved);
        REQUIRE_FALSE(failed.HasValue());
        REQUIRE(failed.GetError() == ErrorCode::OutOfMemory);

        CountedAllocator enough(1);
        auto clone = source.Clone(&enough);
        REQUIRE(clone.HasValue());
        REQUIRE(clone.GetValue().GetValue() == source.GetValue());

        Optional<StringUtf8> empty;
        auto empty_clone = empty.Clone(&starved);
        REQUIRE(empty_clone.HasValue());
        REQUIRE_FALSE(empty_clone.GetValue().HasValue());
    }
    SECTION("InPlaceArray")
    {
        InPlaceArray<StringUtf8, 3> source;
        for (u64 i = 0; i < 3; i++)
        {
            *source[i] = StringUtf8::Create(k_long_strings[i]).GetValue();
        }

        // An InPlaceArray holds its elements itself, so only the elements allocate.
        CountedAllocator starved(1);
        auto failed = source.Clone(&starved);
        REQUIRE_FALSE(failed.HasValue());
        REQUIRE(failed.GetError() == ErrorCode::OutOfMemory);

        CountedAllocator enough(3);
        auto clone = source.Clone(&enough);
        REQUIRE(clone.HasValue());
        REQUIRE(*clone.GetValue()[2] == *source[2]);
    }
    SECTION("Variant")
    {
        StringUtf8 text = StringUtf8::Create(k_long_strings[0]).GetValue();
        Variant<i32, StringUtf8> source(Move(text));

        CountedAllocator starved(0);
        auto failed = source.Clone(&starved);
        REQUIRE_FALSE(failed.HasValue());
        REQUIRE(failed.GetError() == ErrorCode::OutOfMemory);

        CountedAllocator enough(1);
        auto clone = source.Clone(&enough);
        REQUIRE(clone.HasValue());
        REQUIRE(*clone.GetValue().Get<StringUtf8>() == *source.Get<StringUtf8>());

        Variant<i32, StringUtf8> number(7);
        auto number_clone = number.Clone(&starved);
        REQUIRE(number_clone.HasValue());
        REQUIRE(*number_clone.GetValue().Get<i32>() == 7);
    }
    SECTION("ClonableBase")
    {
        Record source;
        source.first = StringUtf8::Create(k_long_strings[0]).GetValue();
        source.id = 7;
        source.second = StringUtf8::Create(k_long_strings[1]).GetValue();

        CountedAllocator starved(1);
        auto failed = source.Clone(&starved);
        REQUIRE_FALSE(failed.HasValue());
        REQUIRE(failed.GetError() == ErrorCode::OutOfMemory);

        CountedAllocator enough(2);
        auto clone = source.Clone(&enough);
        REQUIRE(clone.HasValue());
        REQUIRE(clone.GetValue().id == 7);
        REQUIRE(clone.GetValue().second == source.second);
    }
}
