#include "test-helpers.h"

#include "opal/container/dynamic-array.h"
#include "opal/container/in-place-array.h"
#include "opal/container/string.h"
#include "opal/rng.h"
#include "opal/sort.h"

using namespace Opal;

namespace
{

struct Record
{
    i32 key = 0;
    i32 tag = 0;

    bool operator<(const Record& other) const { return key < other.key; }
};

bool IsSortedAscending(const DynamicArray<i32>& values)
{
    for (u64 i = 1; i < values.GetSize(); ++i)
    {
        if (values.GetUnchecked(i) < values.GetUnchecked(i - 1))
        {
            return false;
        }
    }
    return true;
}

DynamicArray<i32> MakeRandom(u64 count, u64 seed)
{
    RNG rng(seed);
    DynamicArray<i32> values = DynamicArray<i32>::Create(count).GetValue();
    for (u64 i = 0; i < count; ++i)
    {
        values.GetUnchecked(i) = rng.RandomI32(-1000, 1000);
    }
    return values;
}

/** Sorts by repeatedly taking the smallest of what is left: slow, but too plain to be wrong, so the sorts are checked against it. */
DynamicArray<i32> SortedBySelection(const DynamicArray<i32>& values)
{
    DynamicArray<i32> sorted = values.Clone().GetValue();
    for (u64 i = 0; i < sorted.GetSize(); ++i)
    {
        u64 smallest = i;
        for (u64 j = i + 1; j < sorted.GetSize(); ++j)
        {
            if (sorted.GetUnchecked(j) < sorted.GetUnchecked(smallest))
            {
                smallest = j;
            }
        }
        Swap(sorted.GetUnchecked(i), sorted.GetUnchecked(smallest));
    }
    return sorted;
}

template <typename SortFunction>
void CheckSortsIntegers(SortFunction sort)
{
    {
        DynamicArray<i32> values;
        ArrayView<i32> view(values);
        sort(view);
        CHECK(values.GetSize() == 0);
    }
    {
        DynamicArray<i32> values = DynamicArray<i32>::Create({7}).GetValue();
        ArrayView<i32> view(values);
        sort(view);
        CHECK(values == DynamicArray<i32>::Create({7}).GetValue());
    }
    {
        DynamicArray<i32> values = DynamicArray<i32>::Create({1, 2, 3, 4, 5, 6, 7, 8}).GetValue();
        ArrayView<i32> view(values);
        sort(view);
        CHECK(values == DynamicArray<i32>::Create({1, 2, 3, 4, 5, 6, 7, 8}).GetValue());
    }
    {
        DynamicArray<i32> values = DynamicArray<i32>::Create({8, 7, 6, 5, 4, 3, 2, 1}).GetValue();
        ArrayView<i32> view(values);
        sort(view);
        CHECK(values == DynamicArray<i32>::Create({1, 2, 3, 4, 5, 6, 7, 8}).GetValue());
    }
    {
        DynamicArray<i32> values = DynamicArray<i32>::Create({4, 4, 4, 4, 4, 4}).GetValue();
        ArrayView<i32> view(values);
        sort(view);
        CHECK(values == DynamicArray<i32>::Create({4, 4, 4, 4, 4, 4}).GetValue());
    }
    {
        DynamicArray<i32> values = DynamicArray<i32>::Create({3, 1, 2, 3, 1, 2, 3, 1, 2}).GetValue();
        ArrayView<i32> view(values);
        sort(view);
        CHECK(values == DynamicArray<i32>::Create({1, 1, 1, 2, 2, 2, 3, 3, 3}).GetValue());
    }
    // Larger than the ranges the sorts hand to insertion sort, so the recursive path is exercised.
    for (const u64 count : {17u, 33u, 64u, 500u})
    {
        DynamicArray<i32> values = MakeRandom(count, count * 7 + 1);
        const DynamicArray<i32> expected = SortedBySelection(values);

        ArrayView<i32> view(values);
        sort(view);
        CHECK(IsSortedAscending(values));
        CHECK(values == expected);
    }
}

template <typename SortFunction>
void CheckSortIsStable(SortFunction sort)
{
    DynamicArray<Record> values =
        DynamicArray<Record>::Create({{2, 0}, {1, 1}, {2, 2}, {1, 3}, {3, 4}, {2, 5}, {1, 6}, {3, 7}, {2, 8}}).GetValue();
    ArrayView<Record> view(values);
    sort(view);

    const i32 expected_tags[] = {1, 3, 6, 0, 2, 5, 8, 4, 7};
    REQUIRE(values.GetSize() == 9);
    for (u64 i = 0; i < values.GetSize(); ++i)
    {
        CHECK(values.GetUnchecked(i).tag == expected_tags[i]);
    }
    for (u64 i = 1; i < values.GetSize(); ++i)
    {
        CHECK(!(values.GetUnchecked(i) < values.GetUnchecked(i - 1)));
    }
}

}  // namespace

TEST_CASE("Sort", "[Sort]")
{
    SECTION("Sorts the shared cases") { CheckSortsIntegers([](ArrayView<i32>& view) { Sort(view); }); }
    SECTION("Ascending by default")
    {
        DynamicArray<i32> values = MakeRandom(1000, 7);
        Sort(values);
        REQUIRE(IsSortedAscending(values));
    }
    SECTION("With a comparator")
    {
        DynamicArray<i32> values = MakeRandom(1000, 8);
        Sort(values, Greater{});
        for (u64 i = 1; i < values.GetSize(); ++i)
        {
            REQUIRE(values.GetUnchecked(i - 1) >= values.GetUnchecked(i));
        }
    }
    SECTION("By a key")
    {
        DynamicArray<Record> records;
        for (i32 i = 0; i < 50; ++i)
        {
            REQUIRE(records.PushBack(Record{.key = i, .tag = (i * 37) % 50}) == ErrorCode::Success);
        }
        Sort(records, [](const Record& left, const Record& right) { return left.tag < right.tag; });
        for (u64 i = 0; i < records.GetSize(); ++i)
        {
            REQUIRE(records.GetUnchecked(i).tag == static_cast<i32>(i));
        }
    }
    SECTION("Part of an array through a view, and other ranges")
    {
        DynamicArray<i32> values = DynamicArray<i32>::Create({5, 4, 3, 2, 1}).GetValue();
        Sort(ArrayView<i32>(values.GetData() + 1, 3));
        REQUIRE(values == DynamicArray<i32>::Create({5, 2, 3, 4, 1}).GetValue());

        InPlaceArray<i32, 4> fixed = {3, 1, 4, 2};
        Sort(fixed);
        REQUIRE(fixed == InPlaceArray<i32, 4>{1, 2, 3, 4});

        StringUtf8 text("dcba");
        Sort(text);
        REQUIRE(text == "abcd");
    }
    SECTION("Elements that only move")
    {
        DynamicArray<StringUtf8> names;
        for (const char* name : {"delta", "alpha", "charlie", "bravo"})
        {
            REQUIRE(names.PushBack(StringUtf8::Create(name).GetValue()) == ErrorCode::Success);
        }
        Sort(names);
        REQUIRE(*names[0] == "alpha");
        REQUIRE(*names[3] == "delta");
    }
}

TEST_CASE("Stable sort", "[Sort]")
{
    SECTION("Sorts the shared cases")
    {
        CheckSortsIntegers([](ArrayView<i32>& view) { REQUIRE(StableSort(view) == ErrorCode::Success); });
    }
    SECTION("Is stable on the shared case")
    {
        CheckSortIsStable([](ArrayView<Record>& view) { REQUIRE(StableSort(view) == ErrorCode::Success); });
    }
    SECTION("Keeps equal elements in order, at every size")
    {
        const u64 count = GENERATE(as<u64>{}, 0, 1, 2, 16, 17, 100, 1000);
        DynamicArray<Record> records;
        RNG rng(count + 1);
        for (u64 i = 0; i < count; ++i)
        {
            REQUIRE(records.PushBack(Record{.key = static_cast<i32>(rng.RandomU32(0, 10)), .tag = static_cast<i32>(i)}) ==
                    ErrorCode::Success);
        }
        REQUIRE(StableSort(records) == ErrorCode::Success);
        for (u64 i = 1; i < records.GetSize(); ++i)
        {
            const Record& previous = records.GetUnchecked(i - 1);
            const Record& current = records.GetUnchecked(i);
            REQUIRE(previous.key <= current.key);
            if (previous.key == current.key)
            {
                REQUIRE(previous.tag < current.tag);
            }
        }
    }
    SECTION("With a comparator")
    {
        DynamicArray<i32> values = MakeRandom(500, 9);
        REQUIRE(StableSort(values, Greater{}) == ErrorCode::Success);
        for (u64 i = 1; i < values.GetSize(); ++i)
        {
            REQUIRE(values.GetUnchecked(i - 1) >= values.GetUnchecked(i));
        }
    }
    SECTION("Elements that only move")
    {
        DynamicArray<StringUtf8> names;
        for (i32 i = 0; i < 40; ++i)
        {
            REQUIRE(names.PushBack(StringUtf8::Create(i % 2 == 0 ? "a name long enough to be on the heap, even" :
                                                                   "a name long enough to be on the heap, odd")
                                       .GetValue()) == ErrorCode::Success);
        }
        REQUIRE(StableSort(names) == ErrorCode::Success);
        REQUIRE(*names[0] == "a name long enough to be on the heap, even");
        REQUIRE(*names[39] == "a name long enough to be on the heap, odd");
    }
    SECTION("No scratch space leaves the range as it was")
    {
        DynamicArray<i32> values = MakeRandom(100, 10);
        Expected<DynamicArray<i32>, ErrorCode> before = values.Clone();
        REQUIRE(before.HasValue());
        NullAllocator allocator;
        REQUIRE(StableSort(values, Less{}, &allocator) == ErrorCode::OutOfMemory);
        REQUIRE(values == before.GetValue());
    }
    SECTION("A short range takes no scratch space")
    {
        DynamicArray<i32> values = MakeRandom(16, 11);
        NullAllocator allocator;
        REQUIRE(StableSort(values, Less{}, &allocator) == ErrorCode::Success);
        REQUIRE(IsSortedAscending(values));
    }
}
