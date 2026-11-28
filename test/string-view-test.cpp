#include "test-helpers.h"

#include "opal/container/string-view.h"

using namespace Opal;

TEST_CASE("Construction", "[StringView]")
{
    SECTION("Default constructor")
    {
        StringViewUtf8 view;
        REQUIRE(view.GetData() == nullptr);
        REQUIRE(view.GetSize() == 0);
        REQUIRE(view.IsEmpty());
    }

    SECTION("From pointer and size")
    {
        const char8* str = "Hello";
        StringViewUtf8 view(str, 5);
        REQUIRE(view.GetData() == str);
        REQUIRE(view.GetSize() == 5);
        REQUIRE_FALSE(view.IsEmpty());
    }

    SECTION("From null-terminated string")
    {
        const char8* str = "Hello";
        StringViewUtf8 view(str);
        REQUIRE(view.GetData() == str);
        REQUIRE(view.GetSize() == 5);
    }

    SECTION("From null pointer")
    {
        const char8* str = nullptr;
        StringViewUtf8 view(str);
        REQUIRE(view.GetData() == nullptr);
        REQUIRE(view.GetSize() == 0);
    }

    SECTION("From String")
    {
        StringUtf8 str("Hello");
        StringViewUtf8 view(str);
        REQUIRE(view.GetData() == str.GetData());
        REQUIRE(view.GetSize() == str.GetSize());
    }

    SECTION("From empty String")
    {
        StringUtf8 str;
        StringViewUtf8 view(str);
        REQUIRE(view.GetData() != nullptr);
        REQUIRE(view.GetSize() == 0);
    }

    SECTION("From ArrayView")
    {
        const char8 data[] = {'H', 'e', 'l', 'l', 'o'};
        ArrayView<const char8> arr(data, 5);
        StringViewUtf8 view(arr);
        REQUIRE(view.GetData() == data);
        REQUIRE(view.GetSize() == 5);
    }

    SECTION("Copy constructor")
    {
        const char8* str = "Hello";
        StringViewUtf8 view1(str, 5);
        StringViewUtf8 view2(view1);
        REQUIRE(view2.GetData() == str);
        REQUIRE(view2.GetSize() == 5);
    }

    SECTION("Copy assignment")
    {
        const char8* str = "Hello";
        StringViewUtf8 view1(str, 5);
        StringViewUtf8 view2;
        view2 = view1;
        REQUIRE(view2.GetData() == str);
        REQUIRE(view2.GetSize() == 5);
    }

    SECTION("Implicit conversion from String")
    {
        StringUtf8 str("Hello");
        auto check = [](StringViewUtf8 view) { return view.GetSize(); };
        REQUIRE(check(str) == 5);
    }
}

TEST_CASE("Access", "[StringView]")
{
    const char8* str = "Hello";
    StringViewUtf8 view(str, 5);

    SECTION("GetData")
    {
        REQUIRE(view.GetData() == str);
    }

    SECTION("operator*")
    {
        REQUIRE(*view == str);
    }

    SECTION("GetSize")
    {
        REQUIRE(view.GetSize() == 5);
    }

    SECTION("IsEmpty")
    {
        REQUIRE_FALSE(view.IsEmpty());
        StringViewUtf8 empty_view;
        REQUIRE(empty_view.IsEmpty());
    }

    SECTION("operator[] valid index")
    {
        REQUIRE(*view[0] == 'H');
        REQUIRE(*view[1] == 'e');
        REQUIRE(*view[4] == 'o');
    }

    SECTION("operator[] out of bounds is reported")
    {
        REQUIRE(view[5].GetError() == ErrorCode::OutOfBounds);
    }

    SECTION("GetUnchecked access")
    {
        REQUIRE(view.GetUnchecked(0) == 'H');
        REQUIRE(view.GetUnchecked(4) == 'o');
    }

    SECTION("Front")
    {
        auto result = view.Front();
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == 'H');
    }

    SECTION("Front on empty view")
    {
        StringViewUtf8 empty_view;
        auto result = empty_view.Front();
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
    }

    SECTION("Back")
    {
        auto result = view.Back();
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == 'o');
    }

    SECTION("Back on empty view")
    {
        StringViewUtf8 empty_view;
        auto result = empty_view.Back();
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
    }
}

TEST_CASE("View operations", "[StringView]")
{
    SECTION("RemovePrefix")
    {
        StringViewUtf8 view("Hello World");
        view.RemovePrefix(6);
        REQUIRE(view.GetSize() == 5);
        REQUIRE(*view[0] == 'W');
    }

    SECTION("RemoveSuffix")
    {
        StringViewUtf8 view("Hello World");
        view.RemoveSuffix(6);
        REQUIRE(view.GetSize() == 5);
        REQUIRE(*view[4] == 'o');
    }

    SECTION("SubView")
    {
        StringViewUtf8 view("Hello World");
        auto result = view.SubView(6, 5);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue().GetSize() == 5);
        REQUIRE(*result.GetValue()[0] == 'W');
    }

    SECTION("SubView with k_npos count")
    {
        StringViewUtf8 view("Hello World");
        auto result = view.SubView(6);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue().GetSize() == 5);
        REQUIRE(*result.GetValue()[0] == 'W');
    }

    SECTION("SubView out of bounds")
    {
        StringViewUtf8 view("Hello");
        auto result = view.SubView(10);
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
    }

    SECTION("SubView at the end")
    {
        StringViewUtf8 view("Hello");
        auto result = view.SubView(5);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue().GetSize() == 0);
    }

    SECTION("SubView count exceeds remaining")
    {
        StringViewUtf8 view("Hello");
        auto result = view.SubView(3, 100);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue().GetSize() == 2);
    }

    // pos + count wrapped, so the clamp was skipped and the view kept the count it was given.
    SECTION("SubView count that overflows the sum with the position")
    {
        StringViewUtf8 view("Hello");
        auto result = view.SubView(2, StringViewUtf8::k_npos - 1);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue().GetSize() == 3);
    }

    SECTION("RemovePrefix of the whole view")
    {
        StringViewUtf8 view("Hello");
        view.RemovePrefix(5);
        REQUIRE(view.GetSize() == 0);
    }

    SECTION("RemoveSuffix of the whole view")
    {
        StringViewUtf8 view("Hello");
        view.RemoveSuffix(5);
        REQUIRE(view.GetSize() == 0);
    }
}

TEST_CASE("Comparison", "[StringView]")
{
    SECTION("Equal views")
    {
        StringViewUtf8 view1("Hello");
        StringViewUtf8 view2("Hello");
        REQUIRE(view1 == view2);
    }

    SECTION("Same pointer")
    {
        const char8* str = "Hello";
        StringViewUtf8 view1(str, 5);
        StringViewUtf8 view2(str, 5);
        REQUIRE(view1 == view2);
    }

    SECTION("Different content")
    {
        StringViewUtf8 view1("Hello");
        StringViewUtf8 view2("World");
        REQUIRE_FALSE(view1 == view2);
    }

    SECTION("Different sizes")
    {
        StringViewUtf8 view1("Hello");
        StringViewUtf8 view2("Hell");
        REQUIRE_FALSE(view1 == view2);
    }

    SECTION("Both empty")
    {
        StringViewUtf8 view1;
        StringViewUtf8 view2;
        REQUIRE(view1 == view2);
    }
}

TEST_CASE("Ordering", "[StringView]")
{
    SECTION("Equality with a null-terminated string")
    {
        const StringViewUtf8 view("Hello");
        REQUIRE(view == "Hello");
        REQUIRE_FALSE(view == "Hell");
        REQUIRE_FALSE(view == "Hello there");
        REQUIRE(view != "World");
        const StringViewUtf8 empty;
        REQUIRE(empty == "");
        REQUIRE(empty == static_cast<const char8*>(nullptr));
    }

    SECTION("Ordering against another view")
    {
        REQUIRE(StringViewUtf8("abc") < StringViewUtf8("abd"));
        REQUIRE(StringViewUtf8("abd") > StringViewUtf8("abc"));
        REQUIRE(StringViewUtf8("abc") < StringViewUtf8("abcd"));
        REQUIRE(StringViewUtf8("abcd") > StringViewUtf8("abc"));
        REQUIRE(StringViewUtf8("abc") <= StringViewUtf8("abc"));
        REQUIRE(StringViewUtf8("abc") >= StringViewUtf8("abc"));
        REQUIRE(StringViewUtf8("") < StringViewUtf8("a"));
        REQUIRE_FALSE(StringViewUtf8("") < StringViewUtf8(""));
    }

    SECTION("Ordering against a null-terminated string")
    {
        const StringViewUtf8 view("abc");
        REQUIRE(view < "abd");
        REQUIRE(view > "abb");
        REQUIRE(view < "abcd");
        REQUIRE(view >= "abc");
        REQUIRE(view > static_cast<const char8*>(nullptr));
    }

    SECTION("A view stops at its own end")
    {
        const StringUtf8 source("abcdef");
        const StringViewUtf8 view(source.GetData(), 3);
        REQUIRE(view == "abc");
        REQUIRE(view < "abcd");
    }

    SECTION("Ordering matches String")
    {
        const StringUtf8 first("apple");
        const StringUtf8 second("banana");
        const StringViewUtf8 first_view(first);
        const StringViewUtf8 second_view(second);
        REQUIRE((first_view < second_view) == (first < second));
        REQUIRE((second_view < first_view) == (second < first));
    }

    SECTION("Sorting a range of views")
    {
        DynamicArray<StringViewUtf8> views;
        REQUIRE(views.PushBack(StringViewUtf8("pear")) == ErrorCode::Success);
        REQUIRE(views.PushBack(StringViewUtf8("apple")) == ErrorCode::Success);
        REQUIRE(views.PushBack(StringViewUtf8("orange")) == ErrorCode::Success);
        for (u64 i = 0; i < views.GetSize(); ++i)
        {
            for (u64 j = i + 1; j < views.GetSize(); ++j)
            {
                if (*views[j] < *views[i])
                {
                    const StringViewUtf8 temp = *views[i];
                    *views[i] = *views[j];
                    *views[j] = temp;
                }
            }
        }
        REQUIRE(*views[0] == "apple");
        REQUIRE(*views[1] == "orange");
        REQUIRE(*views[2] == "pear");
    }
}

TEST_CASE("Iterators", "[StringView]")
{
    const char8* str = "Hello";
    StringViewUtf8 view(str, 5);

    SECTION("Begin and End")
    {
        auto it = view.Begin();
        REQUIRE(*it == 'H');
        ++it;
        REQUIRE(*it == 'e');
    }

    SECTION("Range-based for loop")
    {
        u64 count = 0;
        for (auto ch : view)
        {
            REQUIRE(ch == str[count]);
            ++count;
        }
        REQUIRE(count == 5);
    }

    SECTION("ConstBegin and ConstEnd")
    {
        auto it = view.ConstBegin();
        auto end = view.ConstEnd();
        REQUIRE(end - it == 5);
    }

    SECTION("Iterator arithmetic")
    {
        auto it = view.begin();
        it += 2;
        REQUIRE(*it == 'l');
        it -= 1;
        REQUIRE(*it == 'e');
    }

    SECTION("Empty view iterators")
    {
        StringViewUtf8 empty_view;
        REQUIRE(empty_view.begin() == empty_view.end());
    }
}

TEST_CASE("Free function compatibility", "[StringView]")
{
    SECTION("Compare equal views")
    {
        StringViewUtf8 view1("Hello");
        StringViewUtf8 view2("Hello");
        auto result = Compare(view1, view2);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == 0);
    }

    SECTION("Compare different views")
    {
        StringViewUtf8 view1("Hello");
        StringViewUtf8 view2("World");
        auto result = Compare(view1, view2);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() < 0);
    }

    SECTION("Find string in view")
    {
        StringViewUtf8 haystack("Hello World");
        StringViewUtf8 needle("World");
        auto pos = Find(haystack, needle);
        REQUIRE(pos == 6);
    }

    SECTION("Find string not in view")
    {
        StringViewUtf8 haystack("Hello World");
        StringViewUtf8 needle("Foo");
        auto pos = Find(haystack, needle);
        REQUIRE(pos == StringViewUtf8::k_npos);
    }

    SECTION("ReverseFind")
    {
        StringViewUtf8 haystack("Hello World");
        StringViewUtf8 needle("World");
        auto pos = ReverseFind(haystack, needle);
        REQUIRE(pos == 6);
    }

    SECTION("StartsWith")
    {
        StringViewUtf8 view("Hello World");
        StringViewUtf8 prefix("Hello");
        REQUIRE(StartsWith(view, prefix));
    }

    SECTION("StartsWith false")
    {
        StringViewUtf8 view("Hello World");
        StringViewUtf8 prefix("World");
        REQUIRE_FALSE(StartsWith(view, prefix));
    }

    SECTION("EndsWith")
    {
        StringViewUtf8 view("Hello World");
        StringViewUtf8 suffix("World");
        REQUIRE(EndsWith(view, suffix));
    }

    SECTION("EndsWith false")
    {
        StringViewUtf8 view("Hello World");
        StringViewUtf8 suffix("Hello");
        REQUIRE_FALSE(EndsWith(view, suffix));
    }
}

TEST_CASE("ToString", "[StringView]")
{
    StringViewUtf8 view("Hello World");
    StringUtf8 str = view.ToString().GetValue();
    REQUIRE(str == "Hello World");

    SECTION("With an explicit allocator")
    {
        MallocAllocator allocator;
        StringUtf8 with_allocator = view.ToString(&allocator).GetValue();
        REQUIRE(with_allocator == "Hello World");
    }
}

TEST_CASE("ToString reports what the allocator answers", "[StringView]")
{
    StringViewUtf8 view("Hello World");

    SECTION("Succeeds on an allocator that can supply the storage")
    {
        auto str = view.ToString();
        REQUIRE(str.HasValue());
        REQUIRE(str.GetValue() == "Hello World");
    }
    // Past the small-string buffer, so the allocator is actually asked for storage.
    SECTION("Reports an allocator that cannot")
    {
        StringViewUtf8 long_view("Hello World, and quite a lot more of it than fits inline");
        REQUIRE(long_view.GetSize() > StringUtf8::k_sso_capacity);

        NullAllocator allocator;
        auto str = long_view.ToString(&allocator);
        REQUIRE_FALSE(str.HasValue());
        REQUIRE(str.GetError() == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("Reverse iterators", "[StringView]")
{
    StringViewUtf8 view("abc");

    SECTION("Walk backwards")
    {
        auto it = view.rbegin();
        REQUIRE(*it == 'c');
        ++it;
        REQUIRE(*it == 'b');
        ++it;
        REQUIRE(*it == 'a');
        ++it;
        REQUIRE(it == view.rend());
    }
    SECTION("Const forms")
    {
        REQUIRE(*view.crbegin() == 'c');
        REQUIRE(view.crend() - view.crbegin() == 3);
    }
    SECTION("Empty view")
    {
        StringViewUtf8 empty;
        REQUIRE(empty.rbegin() == empty.rend());
    }
}

TEST_CASE("StartsWith, EndsWith and Contains", "[StringView]")
{
    StringViewUtf8 view("Hello World");

    SECTION("StartsWith")
    {
        REQUIRE(StartsWith(view, StringViewUtf8("Hello")));
        REQUIRE(StartsWith(view, "Hello"));
        REQUIRE(StartsWith(view, 'H'));
        REQUIRE_FALSE(StartsWith(view, "World"));
        REQUIRE_FALSE(StartsWith(view, 'W'));
        REQUIRE(StartsWith(view, ""));
        REQUIRE_FALSE(StartsWith(view, "Hello World and then some"));
    }
    SECTION("EndsWith")
    {
        REQUIRE(EndsWith(view, StringViewUtf8("World")));
        REQUIRE(EndsWith(view, "World"));
        REQUIRE(EndsWith(view, 'd'));
        REQUIRE_FALSE(EndsWith(view, "Hello"));
        REQUIRE_FALSE(EndsWith(view, 'H'));
        REQUIRE(EndsWith(view, ""));
        REQUIRE_FALSE(EndsWith(view, "and then some Hello World"));
    }
    SECTION("Contains")
    {
        REQUIRE(Contains(view, StringViewUtf8("lo Wo")));
        REQUIRE(Contains(view, "lo Wo"));
        REQUIRE(Contains(view, 'W'));
        REQUIRE_FALSE(Contains(view, "planet"));
        REQUIRE_FALSE(Contains(view, 'z'));
        REQUIRE(Contains(view, ""));
    }
    SECTION("An empty view holds nothing but the empty needle")
    {
        StringViewUtf8 empty;
        REQUIRE_FALSE(StartsWith(empty, 'a'));
        REQUIRE_FALSE(EndsWith(empty, 'a'));
        REQUIRE_FALSE(Contains(empty, "a"));
        REQUIRE(StartsWith(empty, ""));
        REQUIRE(EndsWith(empty, ""));
    }
    SECTION("The same functions take a String")
    {
        StringUtf8 str("Hello World");
        REQUIRE(StartsWith(str, "Hello"));
        REQUIRE(EndsWith(str, 'd'));
        REQUIRE(Contains(str, "lo Wo"));
    }
}
