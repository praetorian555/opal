#include <algorithm>
#include <cmath>
#include <iostream>
#include <iterator>
#include <limits>
#include <string.h>

#include "allocation-failure.h"
#include "test-helpers.h"

#include "opal/container/string.h"

#include "opal/clonable-base.h"
#include "opal/container/hash-map.h"
#include "opal/container/string-hash.h"
#include "opal/container/string-view.h"

using namespace Opal;

namespace
{
// Longer than the inline buffer, so every string built from it has to allocate.
const char8* k_heap_text = "0123456789012345678901234567890123456789";
}  // namespace

TEST_CASE("Construction", "[String]")
{
    SECTION("Short string")
    {
        const char ref[] = "Hello there";
        (void)ref;
        SECTION("Default constructor")
        {
            StringUtf8 str;
            REQUIRE(str.GetSize() == 0);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetData() != nullptr);
            REQUIRE(str.GetData()[0] == 0);
        }
        SECTION("Default constructor with allocator")
        {
            MallocAllocator da;
            StringUtf8 str(&da);
            REQUIRE(str.GetSize() == 0);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetData() != nullptr);
            REQUIRE(str.GetData()[0] == 0);
        }
        SECTION("Count and value")
        {
            StringUtf8 str = StringUtf8::Create(5, 'd').GetValue();
            REQUIRE(str.GetSize() == 5);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetData() != nullptr);
            for (u64 i = 0; i < str.GetSize(); i++)
            {
                REQUIRE(str.GetData()[i] == 'd');
            }
        }
        SECTION("Count and value with allocator")
        {
            MallocAllocator da;
            StringUtf8 str = StringUtf8::Create(5, 'd', &da).GetValue();
            REQUIRE(str.GetSize() == 5);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetData() != nullptr);
            for (u64 i = 0; i < str.GetSize(); i++)
            {
                REQUIRE(str.GetData()[i] == 'd');
            }
        }
        SECTION("C array")
        {
            StringUtf8 str(ref);
            REQUIRE(str.GetSize() == 11);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetData() != nullptr);
            REQUIRE(strcmp(ref, str.GetData()) == 0);
        }
        SECTION("C array with allocator")
        {
            MallocAllocator da;
            StringUtf8 str(ref, &da);
            REQUIRE(str.GetSize() == 11);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetData() != nullptr);
            REQUIRE(strcmp(ref, str.GetData()) == 0);
        }
        SECTION("Substring of a string literal")
        {
            StringUtf8 str = StringUtf8::Create(ref, 5).GetValue();
            REQUIRE(str.GetSize() == 5);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetData() != nullptr);
            REQUIRE(str.GetData()[0] == 'H');
            REQUIRE(str.GetData()[1] == 'e');
            REQUIRE(str.GetData()[2] == 'l');
            REQUIRE(str.GetData()[3] == 'l');
            REQUIRE(str.GetData()[4] == 'o');
        }
        SECTION("Substring of a string literal with allocator")
        {
            MallocAllocator da;
            StringUtf8 str = StringUtf8::Create(ref, 5, &da).GetValue();
            REQUIRE(str.GetSize() == 5);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetData() != nullptr);
            REQUIRE(str.GetData()[0] == 'H');
            REQUIRE(str.GetData()[1] == 'e');
            REQUIRE(str.GetData()[2] == 'l');
            REQUIRE(str.GetData()[3] == 'l');
            REQUIRE(str.GetData()[4] == 'o');
        }
        SECTION("Copy substring")
        {
            MallocAllocator da;
            StringUtf8 first(ref);
            StringUtf8 second = StringUtf8::Create(first, 6, &da).GetValue();
            REQUIRE(second.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(second.GetSize() == 5);
            REQUIRE(first.GetData() != second.GetData());
            REQUIRE(&first.GetAllocator() != &second.GetAllocator());
            REQUIRE(strcmp("there", second.GetData()) == 0);
        }
        SECTION("Copy substring with allocator")
        {
            MallocAllocator da1;
            MallocAllocator da2;
            StringUtf8 first(ref);
            StringUtf8 second = StringUtf8::Create(first, 6, &da2).GetValue();
            REQUIRE(second.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(second.GetSize() == 5);
            REQUIRE(first.GetData() != second.GetData());
            REQUIRE(&first.GetAllocator() != &second.GetAllocator());
            REQUIRE(strcmp("there", second.GetData()) == 0);
        }
        SECTION("Move")
        {
            StringUtf8 first(ref);
            StringUtf8 second(Move(first));
            REQUIRE(second.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(second.GetSize() == 11);
            REQUIRE(second.GetData() != nullptr);
            REQUIRE(first.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(first.GetSize() == 0);
            REQUIRE(first.GetData() != nullptr);
            REQUIRE(strcmp(ref, second.GetData()) == 0);
        }
    }
    SECTION("Long string")
    {
        const char ref[] =
            "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the industry's standard dummy "
            "text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to make a type specimen book. It "
            "has survived not only five centuries, but also the leap into electronic typesetting, remaining essentially unchanged. It was "
            "popularised in the 1960s with the release of Letraset sheets containing Lorem Ipsum passages, and more recently with desktop "
            "publishing software like Aldus PageMaker including versions of Lorem Ipsum.";
        SECTION("Count and value")
        {
            StringUtf8 str = StringUtf8::Create(50, 'd').GetValue();
            REQUIRE(str.GetSize() == 50);
            REQUIRE(str.GetCapacity() == 51);
            REQUIRE(str.GetData() != nullptr);
            for (u64 i = 0; i < str.GetSize(); i++)
            {
                REQUIRE(str.GetData()[i] == 'd');
            }
        }
        SECTION("Count and value with iterator")
        {
            StringUtf8 str = StringUtf8::Create(50, 'd').GetValue();
            REQUIRE(str.GetSize() == 50);
            REQUIRE(str.GetCapacity() == 51);
            REQUIRE(str.GetData() != nullptr);
            for (u64 i = 0; i < str.GetSize(); i++)
            {
                REQUIRE(str.GetData()[i] == 'd');
            }
        }
        SECTION("C array")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            REQUIRE(str.GetSize() == 574);
            REQUIRE(str.GetCapacity() == 575);
            REQUIRE(str.GetData() != nullptr);
            REQUIRE(strcmp(ref, str.GetData()) == 0);
        }
        SECTION("C array with allocator")
        {
            MallocAllocator da;
            StringUtf8 str = StringUtf8::Create(ref, &da).GetValue();
            REQUIRE(str.GetSize() == 574);
            REQUIRE(str.GetCapacity() == 575);
            REQUIRE(str.GetData() != nullptr);
            REQUIRE(strcmp(ref, str.GetData()) == 0);
        }
        SECTION("Substring of a string literal")
        {
            constexpr u64 k_sub_str_size = 75;
            StringUtf8 str = StringUtf8::Create(ref, k_sub_str_size).GetValue();
            REQUIRE(str.GetSize() == k_sub_str_size);
            REQUIRE(str.GetCapacity() == k_sub_str_size + 1);
            REQUIRE(str.GetData() != nullptr);
            for (u64 i = 0; i < k_sub_str_size; i++)
            {
                REQUIRE(ref[i] == str.GetData()[i]);
            }
        }
        SECTION("Substring of a string literal with allocator")
        {
            MallocAllocator da;
            constexpr u64 k_sub_str_size = 75;
            StringUtf8 str = StringUtf8::Create(ref, k_sub_str_size, &da).GetValue();
            REQUIRE(str.GetSize() == k_sub_str_size);
            REQUIRE(str.GetCapacity() == k_sub_str_size + 1);
            REQUIRE(str.GetData() != nullptr);
            for (u64 i = 0; i < k_sub_str_size; i++)
            {
                REQUIRE(ref[i] == str.GetData()[i]);
            }
        }
        SECTION("Copy substring")
        {
            MallocAllocator da;
            StringUtf8 first = StringUtf8::Create(ref).GetValue();
            StringUtf8 second = StringUtf8::Create(first, 6, &da).GetValue();
            REQUIRE(second.GetCapacity() == 569);
            REQUIRE(second.GetSize() == 568);
            REQUIRE(first.GetData() != second.GetData());
            REQUIRE(&first.GetAllocator() != &second.GetAllocator());
            for (u64 i = 0; i < second.GetSize(); i++)
            {
                REQUIRE(ref[6 + i] == second.GetData()[i]);
            }
        }
        SECTION("Copy substring with allocator")
        {
            MallocAllocator da;
            StringUtf8 first = StringUtf8::Create(ref).GetValue();
            StringUtf8 second = StringUtf8::Create(first, 6, &da).GetValue();
            REQUIRE(second.GetCapacity() == 569);
            REQUIRE(second.GetSize() == 568);
            REQUIRE(first.GetData() != second.GetData());
            REQUIRE(&first.GetAllocator() != &second.GetAllocator());
            for (u64 i = 0; i < second.GetSize(); i++)
            {
                REQUIRE(ref[6 + i] == second.GetData()[i]);
            }
        }
        SECTION("Move")
        {
            StringUtf8 first = StringUtf8::Create(ref).GetValue();
            StringUtf8 second(Move(first));
            REQUIRE(second.GetCapacity() == 575);
            REQUIRE(second.GetSize() == 574);
            REQUIRE(second.GetData() != nullptr);
            REQUIRE(first.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(first.GetSize() == 0);
            REQUIRE(first.GetData() != nullptr);
            REQUIRE(strcmp(ref, second.GetData()) == 0);
        }
    }
}

TEST_CASE("Assignment", "[String]")
{
    SECTION("Short string")
    {
        SECTION("Move")
        {
            const char ref[] = "Hello there";
            StringUtf8 str1(ref);
            StringUtf8 str3;
            str3 = Move(str1);
            REQUIRE(strcmp(str3.GetData(), ref) == 0);
            REQUIRE(str1.GetData() != str3.GetData());
            REQUIRE(str3.GetSize() == 11);
            REQUIRE(str3.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str1.GetData() != nullptr);
            REQUIRE(str1.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str1.GetSize() == 0);
        }
    }
    SECTION("Long string")
    {
        const char ref[] =
            "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the industry's standard dummy "
            "text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to make a type specimen book. It "
            "has survived not only five centuries, but also the leap into electronic typesetting, remaining essentially unchanged. It was "
            "popularised in the 1960s with the release of Letraset sheets containing Lorem Ipsum passages, and more recently with desktop "
            "publishing software like Aldus PageMaker including versions of Lorem Ipsum.";
        SECTION("Move")
        {
            StringUtf8 str1 = StringUtf8::Create(ref).GetValue();
            StringUtf8 str3;
            str3 = Move(str1);
            REQUIRE(strcmp(str3.GetData(), ref) == 0);
            REQUIRE(str1.GetData() != str3.GetData());
            REQUIRE(str3.GetSize() == 574);
            REQUIRE(str3.GetCapacity() == 575);
            REQUIRE(str1.GetData() != nullptr);
            REQUIRE(str1.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str1.GetSize() == 0);
        }
    }
}

TEST_CASE("Comparison", "[String]")
{
    SECTION("Short string")
    {
        const char ref[] = "Hello there";
        StringUtf8 str1(ref);
        StringUtf8 str2(ref);
        StringUtf8 str3("Test");
        REQUIRE(str1 == str2);
        REQUIRE(str1 != str3);
    }
    SECTION("Long string")
    {
        const char ref[] =
            "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the industry's standard dummy "
            "text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to make a type specimen book. It "
            "has survived not only five centuries, but also the leap into electronic typesetting, remaining essentially unchanged. It was "
            "popularised in the 1960s with the release of Letraset sheets containing Lorem Ipsum passages, and more recently with desktop "
            "publishing software like Aldus PageMaker including versions of Lorem Ipsum.";
        StringUtf8 str1 = StringUtf8::Create(ref).GetValue();
        StringUtf8 str2 = StringUtf8::Create(ref).GetValue();
        StringUtf8 str3("Test");
        REQUIRE(str1 == str2);
        REQUIRE(str1 != str3);
    }
}

TEST_CASE("Accessor", "[String]")
{
    SECTION("Const")
    {
        const StringUtf8 str("Hello there");
        REQUIRE(strcmp(*str, "Hello world!"));
    }
    SECTION("Non-const")
    {
        StringUtf8 str("Hello there");
        REQUIRE(strcmp(*str, "Hello world!"));
    }
}

TEST_CASE("Assign", "[String]")
{
    SECTION("Short string")
    {
        SECTION("Count and value")
        {
            SECTION("Count is zero")
            {
                StringUtf8 str("Hello there");
                REQUIRE_NOTHROW(str.Assign(0, 'd'));
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(str.GetSize() == 0);
            }
            SECTION("Count is normal and no resize")
            {
                StringUtf8 str("Hello there");
                REQUIRE_NOTHROW(str.Assign(5, 'd'));
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(str.GetSize() == 5);
                for (i32 i = 0; i < 5; i++)
                {
                    REQUIRE(str.GetData()[i] == 'd');
                }
            }
            SECTION("Count is normal and triggers resize")
            {
                StringUtf8 str;
                REQUIRE_NOTHROW(str.Assign(5, 'd'));
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(str.GetSize() == 5);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == 'd');
                }
            }
            SECTION("Resize fails")
            {
                NullAllocator null_allocator;
                StringUtf8 str(&null_allocator);
                REQUIRE_NOTHROW(str.Assign(5, 'd'));
            }
        }
        SECTION("Other string")
        {
            SECTION("Empty string")
            {
                StringUtf8 str("Hello there");
                const StringUtf8 other;
                REQUIRE_NOTHROW(str.Assign(other));
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(str.GetSize() == 0);
            }
            SECTION("Same string")
            {
                StringUtf8 str("Hello there");
                REQUIRE_NOTHROW(str.Assign(str));
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(str.GetSize() == 11);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Hello there"[i]);
                }
            }
            SECTION("Other string smaller then current capacity")
            {
                StringUtf8 str("Hello there");
                const StringUtf8 other("Hello");
                REQUIRE_NOTHROW(str.Assign(other));
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(str.GetSize() == 5);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Hello"[i]);
                }
            }
            SECTION("Other string larger then current capacity")
            {
                StringUtf8 str("Hello there");
                const StringUtf8 other("Hello there and then");
                REQUIRE_NOTHROW(str.Assign(other));
                REQUIRE(str.GetSize() == 20);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Hello there and then some"[i]);
                }
            }
        }
        SECTION("Part of the other string")
        {
            SECTION("Empty string")
            {
                StringUtf8 str("Hello there");
                const StringUtf8 other;
                const ErrorCode err = str.Assign(other, 0);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.IsEmpty());
            }
            SECTION("Same string")
            {
                StringUtf8 str("Hello there");
                const ErrorCode err = str.Assign(str, 6, 5);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str == "there");
            }
            SECTION("Bad position")
            {
                StringUtf8 str("Hello there");
                const StringUtf8 other("Hello");
                const ErrorCode err = str.Assign(other, 10);
                REQUIRE(err == ErrorCode::OutOfBounds);
            }
            SECTION("Bad count")
            {
                StringUtf8 str("Hello there");
                const StringUtf8 other("Hello");
                const ErrorCode err = str.Assign(other, 0, 10);
                REQUIRE(err == ErrorCode::OutOfBounds);
            }
            SECTION("Copy rest of the string")
            {
                const StringUtf8 ref("Hello there");
                StringUtf8 copy;
                const ErrorCode err = copy.Assign(ref, 6);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(copy.GetSize() == 5);
                REQUIRE(copy.GetCapacity() == StringUtf8::k_sso_capacity);
                for (u64 i = 0; i < copy.GetSize(); i++)
                {
                    REQUIRE(copy.GetData()[i] == u8"there"[i]);
                }
            }
            SECTION("Copy with specific count")
            {
                const StringUtf8 ref("Hello there");
                StringUtf8 copy;
                const ErrorCode err = copy.Assign(ref, 6, 3);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(copy.GetSize() == 3);
                REQUIRE(copy.GetCapacity() == StringUtf8::k_sso_capacity);
                for (u64 i = 0; i < copy.GetSize(); i++)
                {
                    REQUIRE(copy.GetData()[i] == u8"the"[i]);
                }
            }
            SECTION("Other string smaller then current capacity")
            {
                StringUtf8 str("Hello there");
                const StringUtf8 other("Hello");
                const ErrorCode err = str.Assign(other, 0, 5);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(str.GetSize() == 5);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Hello"[i]);
                }
            }
            SECTION("Other string larger then current capacity")
            {
                StringUtf8 str("Hello there");
                const StringUtf8 other("Hello there and then");
                const ErrorCode err = str.Assign(other, 0, 20);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 20);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Hello there and then some"[i]);
                }
            }
        }
        SECTION("Move string")
        {
            SECTION("Empty string")
            {
                StringUtf8 str("Hello there");
                StringUtf8 other;
                str.Assign(Move(other));
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(str.GetSize() == 0);
                REQUIRE(other.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(other.GetSize() == 0);
            }
            SECTION("Self")
            {
                StringUtf8 str("Hello there");
                str.Assign(Move(str));
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(str.GetSize() == 11);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Hello there"[i]);
                }
            }
            SECTION("Non-empty string")
            {
                StringUtf8 str("Hello there");
                StringUtf8 other("Goodbye");
                str.Assign(Move(other));
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(str.GetSize() == 7);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Goodbye"[i]);
                }
                REQUIRE(other.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(other.GetSize() == 0);
            }
        }
        SECTION("String literal and count")
        {
            SECTION("Null pointer")
            {
                StringUtf8 str("Hello there");
                ErrorCode err = str.Assign(nullptr, 0);
                REQUIRE(err == ErrorCode::InvalidArgument);
            }
            SECTION("Count larger then string literal")
            {
                StringUtf8 str("Hello there");
                const ErrorCode err = str.Assign("Hello there", 15);
                REQUIRE(err == ErrorCode::OutOfBounds);
            }
            SECTION("Empty string literal")
            {
                StringUtf8 str("Hello there");
                const ErrorCode err = str.Assign("");
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 0);
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            }
            SECTION("Non-empty string literal")
            {
                StringUtf8 str("Hello there");
                const ErrorCode err = str.Assign("Goodbye");
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 7);
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Goodbye"[i]);
                }
            }
            SECTION("Partial string literal")
            {
                StringUtf8 str("Hello there");
                const ErrorCode err = str.Assign("Goodbye", 4);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 4);
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Good"[i]);
                }
            }
            SECTION("String literal that triggers resize")
            {
                StringUtf8 str("Hello there");
                const ErrorCode err = str.Assign("Goodbye and then some");
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 21);
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Goodbye and then some"[i]);
                }
            }
            SECTION("Resize failure")
            {
                NullAllocator null_allocator;
                StringUtf8 str(&null_allocator);
                REQUIRE_NOTHROW(str.Assign("Goodbye and then some"));
            }
        }
        SECTION("Iterators")
        {
            SECTION("Invalid iterator")
            {
                const char* ref = "Hello there";
                StringUtf8 str;
                const ErrorCode err = str.Assign(ref + 5, ref + 3);
                REQUIRE(err == ErrorCode::InvalidArgument);
            }
            SECTION("Assign from self")
            {
                StringUtf8 str("Hello there");
                const ErrorCode err = str.Assign(str.begin(), str.end());
                REQUIRE(err == ErrorCode::SelfNotAllowed);
            }
            SECTION("Empty range")
            {
                const char* ref = "Hello there";
                StringUtf8 str;
                const ErrorCode err = str.Assign(ref + 5, ref + 5);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 0);
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            }
            SECTION("Normal range that triggers resize")
            {
                const char* ref = "Hello there";
                StringUtf8 str;
                const ErrorCode err = str.Assign(ref + 5, ref + 10);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 5);
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == ref[5 + i]);
                }
            }
            SECTION("Resize fails")
            {
                NullAllocator null_allocator;
                StringUtf8 str(&null_allocator);
                const char* ref = "Hello there";
                REQUIRE_NOTHROW(str.Assign(ref + 5, ref + 10));
            }
        }
    }
    SECTION("Long string")
    {
        SECTION("Count and value")
        {
            SECTION("Count is zero")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                REQUIRE_NOTHROW(str.Assign(0, 'd'));
                REQUIRE(str.GetCapacity() == 31);
                REQUIRE(str.GetSize() == 0);
            }
            SECTION("Count is normal and no resize")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                REQUIRE_NOTHROW(str.Assign(5, 'd'));
                REQUIRE(str.GetCapacity() == 31);
                REQUIRE(str.GetSize() == 5);
                for (i32 i = 0; i < 5; i++)
                {
                    REQUIRE(str.GetData()[i] == 'd');
                }
            }
            SECTION("Count is normal and triggers resize")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                REQUIRE_NOTHROW(str.Assign(50, 'd'));
                REQUIRE(str.GetSize() == 50);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == 'd');
                }
            }
            SECTION("Resize fails")
            {
                FailingAllocator allocator(0);
                StringUtf8 str(&allocator);
                REQUIRE(str.Assign(50, 'd') == ErrorCode::OutOfMemory);
                REQUIRE(str.IsEmpty());
            }
        }
        SECTION("Other string")
        {
            SECTION("Empty string")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const StringUtf8 other;
                REQUIRE_NOTHROW(str.Assign(other));
                REQUIRE(str.GetCapacity() == 31);
                REQUIRE(str.GetSize() == 0);
            }
            SECTION("Same string")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                REQUIRE_NOTHROW(str.Assign(str));
                REQUIRE(str.GetCapacity() == 31);
                REQUIRE(str.GetSize() == 30);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Hello there and then some more"[i]);
                }
            }
            SECTION("Other string smaller then current capacity")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const StringUtf8 other("Hello");
                REQUIRE_NOTHROW(str.Assign(other));
                REQUIRE(str.GetCapacity() == 31);
                REQUIRE(str.GetSize() == 5);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Hello"[i]);
                }
            }
            SECTION("Other string larger then current capacity")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const StringUtf8 other = StringUtf8::Create("Hello there and then some more and double").GetValue();
                REQUIRE_NOTHROW(str.Assign(other));
                REQUIRE(str.GetSize() == 41);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Hello there and then some more and double"[i]);
                }
            }
        }
        SECTION("Part of the other string")
        {
            SECTION("Empty string")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const StringUtf8 other;
                const ErrorCode err = str.Assign(other, 0);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.IsEmpty());
            }
            SECTION("Same string")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const ErrorCode err = str.Assign(str, 6, 9);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str == "there and");
            }
            SECTION("Bad position")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const StringUtf8 other("Hello");
                const ErrorCode err = str.Assign(other, 40);
                REQUIRE(err == ErrorCode::OutOfBounds);
            }
            SECTION("Bad count")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const StringUtf8 other("Hello");
                const ErrorCode err = str.Assign(other, 0, 50);
                REQUIRE(err == ErrorCode::OutOfBounds);
            }
            SECTION("Copy rest of the string")
            {
                const StringUtf8 ref = StringUtf8::Create("Hello there and then some more and double").GetValue();
                StringUtf8 copy;
                const ErrorCode err = copy.Assign(ref, 6);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(copy.GetSize() == 35);
                for (u64 i = 0; i < copy.GetSize(); i++)
                {
                    REQUIRE(copy.GetData()[i] == u8"there and then some more and double"[i]);
                }
            }
            SECTION("Copy with specific count")
            {
                const StringUtf8 ref = StringUtf8::Create("Hello there and then some more and double").GetValue();
                StringUtf8 copy;
                const ErrorCode err = copy.Assign(ref, 6, 28);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(copy.GetSize() == 28);
                REQUIRE(copy.GetCapacity() == 29);
                for (u64 i = 0; i < copy.GetSize(); i++)
                {
                    REQUIRE(copy.GetData()[i] == u8"there and then some more and"[i]);
                }
            }
            SECTION("Other string smaller then current capacity")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const StringUtf8 other("Hello");
                const ErrorCode err = str.Assign(other, 0, 5);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetCapacity() == 31);
                REQUIRE(str.GetSize() == 5);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Hello"[i]);
                }
            }
            SECTION("Other string larger then current capacity")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const StringUtf8 other("Hello there and then");
                const ErrorCode err = str.Assign(other, 0, 20);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 20);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Hello there and then"[i]);
                }
            }
        }
        SECTION("Move string")
        {
            SECTION("Empty string")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                StringUtf8 other;
                str.Assign(Move(other));
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(str.GetSize() == 0);
                REQUIRE(other.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(other.GetSize() == 0);
            }
            SECTION("Self")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                str.Assign(Move(str));
                REQUIRE(str.GetCapacity() == 31);
                REQUIRE(str.GetSize() == 30);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Hello there and then some more"[i]);
                }
            }
            SECTION("Non-empty string")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                StringUtf8 other("Goodbye");
                str.Assign(Move(other));
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(str.GetSize() == 7);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Goodbye"[i]);
                }
                REQUIRE(other.GetCapacity() == StringUtf8::k_sso_capacity);
                REQUIRE(other.GetSize() == 0);
            }
        }
        SECTION("String literal and count")
        {
            SECTION("Null pointer")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                ErrorCode err = str.Assign(nullptr, 0);
                REQUIRE(err == ErrorCode::InvalidArgument);
            }
            SECTION("Count larger then string literal")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const ErrorCode err = str.Assign("Hello there", 50);
                REQUIRE(err == ErrorCode::OutOfBounds);
            }
            SECTION("Empty string literal")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const ErrorCode err = str.Assign("");
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 0);
                REQUIRE(str.GetCapacity() == 31);
            }
            SECTION("Non-empty string literal")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const ErrorCode err = str.Assign("Goodbye");
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 7);
                REQUIRE(str.GetCapacity() == 31);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Goodbye"[i]);
                }
            }
            SECTION("Partial string literal")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const ErrorCode err = str.Assign("Goodbye", 4);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 4);
                REQUIRE(str.GetCapacity() == 31);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Good"[i]);
                }
            }
            SECTION("String literal that triggers resize")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const ErrorCode err = str.Assign("Goodbye and then some");
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 21);
                REQUIRE(str.GetCapacity() == 31);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == u8"Goodbye and then some"[i]);
                }
            }
            SECTION("Resize failure")
            {
                NullAllocator null_allocator;
                StringUtf8 str(&null_allocator);
                REQUIRE_NOTHROW(str.Assign("Goodbye and then some"));
            }
        }
        SECTION("Iterators")
        {
            SECTION("Invalid iterator")
            {
                const char* ref = "Hello there and then some more";
                StringUtf8 str;
                const ErrorCode err = str.Assign(ref + 5, ref + 3);
                REQUIRE(err == ErrorCode::InvalidArgument);
            }
            SECTION("Assign from self")
            {
                StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
                const ErrorCode err = str.Assign(str.begin(), str.end());
                REQUIRE(err == ErrorCode::SelfNotAllowed);
            }
            SECTION("Empty range")
            {
                const char* ref = "Hello there and then some more";
                StringUtf8 str;
                const ErrorCode err = str.Assign(ref + 5, ref + 5);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 0);
                REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            }
            SECTION("Normal range that triggers resize")
            {
                const char* ref = "Hello there and then some more";
                StringUtf8 str;
                const ErrorCode err = str.Assign(ref + 5, ref + 30);
                REQUIRE(err == ErrorCode::Success);
                REQUIRE(str.GetSize() == 25);
                REQUIRE(str.GetCapacity() == 26);
                for (u64 i = 0; i < str.GetSize(); i++)
                {
                    REQUIRE(str.GetData()[i] == ref[5 + i]);
                }
            }
            SECTION("Resize fails")
            {
                NullAllocator null_allocator;
                StringUtf8 str(&null_allocator);
                const char* ref = "Hello there";
                REQUIRE_NOTHROW(str.Assign(ref + 5, ref + 10));
            }
        }
    }
}

TEST_CASE("Accessors", "[String]")
{
    SECTION("Short string")
    {
        SECTION("GetUnchecked")
        {
            StringUtf8 str("Hello there");
            REQUIRE(str.GetUnchecked(0) == 'H');
            REQUIRE(str.GetUnchecked(1) == 'e');
            REQUIRE(str.GetUnchecked(2) == 'l');
            REQUIRE(str.GetUnchecked(3) == 'l');
            REQUIRE(str.GetUnchecked(4) == 'o');
            REQUIRE(str.GetUnchecked(5) == ' ');
            REQUIRE(str.GetUnchecked(6) == 't');
            REQUIRE(str.GetUnchecked(7) == 'h');
            REQUIRE(str.GetUnchecked(8) == 'e');
            REQUIRE(str.GetUnchecked(9) == 'r');
            REQUIRE(str.GetUnchecked(10) == 'e');
        }
        SECTION("Out of bounds array operator")
        {
            StringUtf8 str("Hello there");
            REQUIRE(str[12].GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Const GetUnchecked")
        {
            const StringUtf8 str("Hello there");
            REQUIRE(str.GetUnchecked(0) == 'H');
            REQUIRE(str.GetUnchecked(1) == 'e');
            REQUIRE(str.GetUnchecked(2) == 'l');
            REQUIRE(str.GetUnchecked(3) == 'l');
            REQUIRE(str.GetUnchecked(4) == 'o');
            REQUIRE(str.GetUnchecked(5) == ' ');
            REQUIRE(str.GetUnchecked(6) == 't');
            REQUIRE(str.GetUnchecked(7) == 'h');
            REQUIRE(str.GetUnchecked(8) == 'e');
            REQUIRE(str.GetUnchecked(9) == 'r');
            REQUIRE(str.GetUnchecked(10) == 'e');
        }
        SECTION("Out of bounds const array operator")
        {
            const StringUtf8 str("Hello there");
            REQUIRE(str[11].GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Array operator")
        {
            StringUtf8 str("Hello there");
            REQUIRE(*str[0] == 'H');
            REQUIRE(*str[1] == 'e');
            REQUIRE(*str[2] == 'l');
        }
        SECTION("Const array operator")
        {
            const StringUtf8 str("Hello there");
            REQUIRE(*str[0] == 'H');
            REQUIRE(*str[1] == 'e');
            REQUIRE(*str[2] == 'l');
        }
        SECTION("Front")
        {
            StringUtf8 str("Hello there");
            REQUIRE(str.Front().GetValue() == 'H');
        }
        SECTION("Bad Front")
        {
            StringUtf8 str;
            REQUIRE(!str.Front().HasValue());
            REQUIRE(str.Front().GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Const Front")
        {
            const StringUtf8 str("Hello there");
            REQUIRE(str.Front().GetValue() == 'H');
        }
        SECTION("Const bad Front")
        {
            const StringUtf8 str;
            REQUIRE(!str.Front().HasValue());
            REQUIRE(str.Front().GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Back")
        {
            StringUtf8 str("Hello there");
            REQUIRE(str.Back().GetValue() == 'e');
        }
        SECTION("Bad Back")
        {
            StringUtf8 str;
            REQUIRE(!str.Back().HasValue());
            REQUIRE(str.Back().GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Const Back")
        {
            const StringUtf8 str("Hello there");
            REQUIRE(str.Back().GetValue() == 'e');
        }
        SECTION("Const bad Back")
        {
            const StringUtf8 str;
            REQUIRE(!str.Back().HasValue());
            REQUIRE(str.Back().GetError() == ErrorCode::OutOfBounds);
        }
    }
    SECTION("Long string")
    {
        SECTION("GetUnchecked") {}
        SECTION("Const GetUnchecked") {}
        SECTION("Array operator") {}
        SECTION("Const array operator") {}
        SECTION("Front") {}
        SECTION("Bad Front") {}
        SECTION("Const Front") {}
        SECTION("Const bad Front") {}
        SECTION("Back") {}
        SECTION("Bad Back") {}
        SECTION("Const Back") {}
        SECTION("Const bad Back") {}
    }
}

TEST_CASE("Reserve", "[String]")
{
    SECTION("Short string")
    {
        SECTION("Reserve zero")
        {
            StringUtf8 str("Hello there");
            REQUIRE_NOTHROW(str.Reserve(0));
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str == "Hello there");
        }
        SECTION("Out of memory")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            REQUIRE_NOTHROW(str.Reserve(10));
        }
        SECTION("Reserve larger then current capacity")
        {
            StringUtf8 str("Hello there");
            REQUIRE(str.Reserve(20) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 11);
            for (u64 i = 0; i < str.GetSize(); i++)
            {
                REQUIRE(str.GetData()[i] == u8"Hello there"[i]);
            }
        }
        SECTION("Reserve smaller then current capacity")
        {
            StringUtf8 str("Hello there");
            REQUIRE(str.Reserve(5) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 11);
            for (u64 i = 0; i < str.GetSize(); i++)
            {
                REQUIRE(str.GetData()[i] == u8"Hello there"[i]);
            }
        }
    }
    SECTION("Long string")
    {
        const char8 ref_str[] =
            "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the industry's standard "
            "dummy text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to make a type specimen "
            "book. "
            "It has survived not only five centuries, but also the leap into electronic typesetting, remaining essentially unchanged. "
            "It was popularised in the 1960s with the release of Letraset sheets containing Lorem Ipsum passages, and more recently with "
            "desktop publishing software like Aldus PageMaker including versions of Lorem Ipsum.";
        SECTION("Reserve zero")
        {
            StringUtf8 str = StringUtf8::Create(ref_str).GetValue();
            const u64 old_capacity = str.GetCapacity();
            REQUIRE_NOTHROW(str.Reserve(0));
            REQUIRE(str.GetCapacity() == old_capacity);
            REQUIRE(str == ref_str);
        }
        SECTION("Out of memory")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            REQUIRE_NOTHROW(str.Reserve(10));
        }
        SECTION("Reserve larger then current capacity")
        {

            StringUtf8 str = StringUtf8::Create(ref_str).GetValue();
            REQUIRE(str.Reserve(600) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 600);
            REQUIRE(str.GetSize() == 574);
            for (u64 i = 0; i < str.GetSize(); i++)
            {
                REQUIRE(str.GetData()[i] == ref_str[i]);
            }
        }
        SECTION("Reserve smaller then current capacity")
        {
            StringUtf8 str = StringUtf8::Create(ref_str).GetValue();
            REQUIRE(str.Reserve(500) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 575);
            REQUIRE(str.GetSize() == 574);
            for (u64 i = 0; i < str.GetSize(); i++)
            {
                REQUIRE(str.GetData()[i] == ref_str[i]);
            }
        }
    }
    SECTION("Capacity counts the null terminator")
    {
        StringUtf8 str;
        REQUIRE(str.Reserve(100) == ErrorCode::Success);
        REQUIRE(str.GetCapacity() == 100);
        REQUIRE(str.Append(99, 'a') == ErrorCode::Success);
        REQUIRE(str.GetSize() == 99);
        REQUIRE(str.GetCapacity() == 100);
    }
}

TEST_CASE("Resize", "[String]")
{
    SECTION("Short string")
    {
        SECTION("Resize to zero")
        {
            StringUtf8 str("Hello there");
            REQUIRE(str.Resize(0) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 0);
            REQUIRE(str.GetData() != nullptr);
            REQUIRE(strlen(str.GetData()) == 0);
        }
        SECTION("New size smaller then old")
        {
            StringUtf8 str("Hello there");
            REQUIRE(str.Resize(5) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 5);
            REQUIRE(str.GetData() != nullptr);
            REQUIRE(strcmp(str.GetData(), "Hello") == 0);
        }
        SECTION("New size larger then old")
        {
            StringUtf8 str("Hello there");
            REQUIRE(str.Resize(20) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 20);
            REQUIRE(str.GetData() != nullptr);
            REQUIRE(strcmp(str.GetData(), "Hello there") == 0);
        }
        SECTION("New size larger then old with non-zero value")
        {
            StringUtf8 str("Hello there");
            REQUIRE(str.Resize(20, 'd') == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 20);
            REQUIRE(str.GetData() != nullptr);
            REQUIRE(strcmp(str.GetData(), "Hello thereddddddddd") == 0);
        }
    }
    SECTION("Long string") {}
}

TEST_CASE("Append", "[String]")
{
    SECTION("Short string")
    {
        SECTION("Character")
        {
            StringUtf8 str("Hello");
            REQUIRE(str.Append(' ') == ErrorCode::Success);
            REQUIRE(str.GetSize() == 6);
            REQUIRE(strcmp(str.GetData(), "Hello ") == 0);
        }
        SECTION("Character but allocation fails")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            REQUIRE_NOTHROW(str.Append(' '));
        }
        SECTION("String literal no change to capacity")
        {
            StringUtf8 str("Hello");
            REQUIRE(str.Reserve(200) == ErrorCode::Success);
            REQUIRE(str.Append(" there") == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 200);
            REQUIRE(str.GetSize() == 11);
            REQUIRE(strcmp(str.GetData(), "Hello there") == 0);
        }
        SECTION("String literal increase capacity")
        {
            StringUtf8 str("Hello");
            ErrorCode err = str.Append(" there");
            REQUIRE(err == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 11);
            REQUIRE(strcmp(str.GetData(), "Hello there") == 0);
        }
        SECTION("Null string literal")
        {
            StringUtf8 str("Hello");
            ErrorCode err = str.Append(nullptr);
            REQUIRE(err == ErrorCode::InvalidArgument);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 5);
            REQUIRE(strcmp(str.GetData(), "Hello") == 0);
        }
        SECTION("Empty string literal")
        {
            StringUtf8 str("Hello");
            ErrorCode err = str.Append("");
            REQUIRE(err == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 5);
            REQUIRE(strcmp(str.GetData(), "Hello") == 0);
        }
        SECTION("Sub string literal no change to capacity")
        {
            StringUtf8 str("Hello");
            REQUIRE(str.Reserve(200) == ErrorCode::Success);
            REQUIRE(str.Append(" there", 5) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 200);
            REQUIRE(str.GetSize() == 10);
            REQUIRE(strcmp(str.GetData(), "Hello ther") == 0);
        }
        SECTION("Sub string literal increase capacity")
        {
            StringUtf8 str("Hello");
            ErrorCode err = str.Append(" there", 5);
            REQUIRE(err == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 10);
            REQUIRE(strcmp(str.GetData(), "Hello ther") == 0);
        }
        SECTION("String literal allocation fails")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            REQUIRE_NOTHROW(str.Append(" there"));
        }
        SECTION("Count and value")
        {
            StringUtf8 str("Hello");
            REQUIRE(str.Reserve(200) == ErrorCode::Success);
            REQUIRE(str.Append(5, 'd') == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 200);
            REQUIRE(str.GetSize() == 10);
            REQUIRE(strcmp(str.GetData(), "Helloddddd") == 0);
        }
        SECTION("Zero count and value")
        {
            StringUtf8 str("Hello");
            REQUIRE(str.Reserve(200) == ErrorCode::Success);
            REQUIRE(str.Append(0, 'd') == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 200);
            REQUIRE(str.GetSize() == 5);
            REQUIRE(strcmp(str.GetData(), "Hello") == 0);
        }
        SECTION("String")
        {
            StringUtf8 str("Hello");
            StringUtf8 str2(" there");
            REQUIRE(str.Append(str2) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 11);
            REQUIRE(strcmp(str.GetData(), "Hello there") == 0);
        }
        SECTION("Empty string")
        {
            StringUtf8 str("Hello");
            StringUtf8 str2("");
            REQUIRE(str.Append(str2) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 5);
            REQUIRE(strcmp(str.GetData(), "Hello") == 0);
        }
        SECTION("String but allocation fails")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            StringUtf8 str2(" there");
            REQUIRE_NOTHROW(str.Append(str2));
        }
        SECTION("Sub string")
        {
            StringUtf8 str("Hello");
            StringUtf8 str2(" there");
            REQUIRE(str.Append(str2, 0, 5) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 10);
            REQUIRE(strcmp(str.GetData(), "Hello ther") == 0);
        }
        SECTION("Sub string bad position")
        {
            StringUtf8 str("Hello");
            StringUtf8 str2(" there");
            ErrorCode err = str.Append(str2, 6, 5);
            REQUIRE(err == ErrorCode::OutOfBounds);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 5);
            REQUIRE(strcmp(str.GetData(), "Hello") == 0);
        }
        SECTION("Sub string zero count")
        {
            StringUtf8 str("Hello");
            StringUtf8 str2(" there");
            REQUIRE(str.Append(str2, 0, 0) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 5);
            REQUIRE(strcmp(str.GetData(), "Hello") == 0);
        }
        SECTION("Sub string bad count")
        {
            StringUtf8 str("Hello");
            StringUtf8 str2(" there");
            ErrorCode err = str.Append(str2, 0, 10);
            REQUIRE(err == ErrorCode::OutOfBounds);
        }
        SECTION("Sub string allocation fails")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            StringUtf8 str2(" there");
            REQUIRE_NOTHROW(str.Append(str2, 0, 5));
        }
        SECTION("Sub string with k_npos")
        {
            StringUtf8 str("Hello");
            StringUtf8 str2(" there");
            REQUIRE(str.Append(str2, 0, StringUtf8::k_npos) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
            REQUIRE(str.GetSize() == 11);
            REQUIRE(strcmp(str.GetData(), "Hello there") == 0);
        }
    }
    SECTION("Long string")
    {
        const char ref[] =
            "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the industry's standard "
            "dummy "
            "text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to make a type specimen book. It "
            "has survived not only five centuries, but also the leap into electronic typesetting, remaining essentially unchanged. It was "
            "popularised in the 1960s with the release of Letraset sheets containing Lorem Ipsum passages, and more recently with desktop "
            "publishing software like Aldus PageMaker including versions of Lorem Ipsum.";
        const char ref_final[] =
            "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the industry's standard "
            "dummy "
            "text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to make a type specimen book. It "
            "has survived not only five centuries, but also the leap into electronic typesetting, remaining essentially unchanged. It was "
            "popularised in the 1960s with the release of Letraset sheets containing Lorem Ipsum passages, and more recently with desktop "
            "publishing software like Aldus PageMaker including versions of Lorem Ipsum. there";
        SECTION("String literal no change to capacity")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            REQUIRE(str.Reserve(1000) == ErrorCode::Success);
            REQUIRE(str.Append(" there") == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 1000);
            REQUIRE(str.GetSize() == 580);
            REQUIRE(strcmp(str.GetData(), ref_final) == 0);
        }
        SECTION("String literal increase capacity")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            ErrorCode err = str.Append(" there");
            REQUIRE(err == ErrorCode::Success);
            REQUIRE(str.GetCapacity() >= 581);
            REQUIRE(str.GetSize() == 580);
            REQUIRE(strcmp(str.GetData(), ref_final) == 0);
        }
        SECTION("Null string literal")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            ErrorCode err = str.Append(nullptr);
            REQUIRE(err == ErrorCode::InvalidArgument);
            REQUIRE(str.GetCapacity() == 575);
            REQUIRE(str.GetSize() == 574);
            REQUIRE(strcmp(str.GetData(), ref) == 0);
        }
        SECTION("Empty string literal")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            ErrorCode err = str.Append("");
            REQUIRE(err == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 575);
            REQUIRE(str.GetSize() == 574);
            REQUIRE(strcmp(str.GetData(), ref) == 0);
        }
        SECTION("Sub string literal no change to capacity")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            REQUIRE(str.Reserve(1000) == ErrorCode::Success);
            REQUIRE(str.Append(" there", 5) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 1000);
            REQUIRE(str.GetSize() == 579);
        }
        SECTION("Sub string literal increase capacity")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            ErrorCode err = str.Append(" there", 5);
            REQUIRE(err == ErrorCode::Success);
            REQUIRE(str.GetCapacity() >= 580);
            REQUIRE(str.GetSize() == 579);
        }
        SECTION("Null sub string literal")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            ErrorCode err = str.Append(nullptr, 5);
            REQUIRE(err == ErrorCode::InvalidArgument);
            REQUIRE(str.GetCapacity() == 575);
            REQUIRE(str.GetSize() == 574);
            REQUIRE(strcmp(str.GetData(), ref) == 0);
        }
        SECTION("Count and value")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            REQUIRE(str.Reserve(1000) == ErrorCode::Success);
            REQUIRE(str.Append(5, 'd') == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 1000);
            REQUIRE(str.GetSize() == 579);
        }
        SECTION("Zero count and value")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            REQUIRE(str.Reserve(1000) == ErrorCode::Success);
            REQUIRE(str.Append(0, 'd') == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 1000);
            REQUIRE(str.GetSize() == 574);
            REQUIRE(strcmp(str.GetData(), ref) == 0);
        }
        SECTION("String")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            StringUtf8 str2(" there");
            REQUIRE(str.Append(str2) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() >= 581);
            REQUIRE(str.GetSize() == 580);
            REQUIRE(strcmp(str.GetData(), ref_final) == 0);
        }
        SECTION("Empty string")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            StringUtf8 str2("");
            REQUIRE(str.Append(str2) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 575);
            REQUIRE(str.GetSize() == 574);
            REQUIRE(strcmp(str.GetData(), ref) == 0);
        }
        SECTION("Sub string")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            StringUtf8 str2(" there");
            REQUIRE(str.Append(str2, 0, 5) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() >= 580);
            REQUIRE(str.GetSize() == 579);
        }
        SECTION("Sub string bad position")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            StringUtf8 str2(" there");
            ErrorCode err = str.Append(str2, 6, 5);
            REQUIRE(err == ErrorCode::OutOfBounds);
            REQUIRE(str.GetCapacity() == 575);
            REQUIRE(str.GetSize() == 574);
            REQUIRE(strcmp(str.GetData(), ref) == 0);
        }
        SECTION("Sub string zero count")
        {
            StringUtf8 str = StringUtf8::Create(ref).GetValue();
            StringUtf8 str2(" there");
            REQUIRE(str.Append(str2, 0, 0) == ErrorCode::Success);
            REQUIRE(str.GetCapacity() == 575);
            REQUIRE(str.GetSize() == 574);
            REQUIRE(strcmp(str.GetData(), ref) == 0);
        }
    }
}

TEST_CASE("Iterator", "[String]")
{
    SECTION("Increment")
    {
        StringUtf8 str("Hello there");
        auto it = str.Begin();
        REQUIRE(*it == 'H');
        ++it;
        REQUIRE(*it == 'e');
        ++it;
        REQUIRE(*it == 'l');
    }
    SECTION("Post increment")
    {
        StringUtf8 str("Hello there");
        auto it = str.Begin();
        REQUIRE(*it == 'H');
        ++it;
        REQUIRE(*it == 'e');
        ++it;
        REQUIRE(*it == 'l');
        auto prev = it++;
        REQUIRE(it - prev == 1);
    }
    SECTION("Decrement")
    {
        StringUtf8 str("Hello there");
        auto it = str.End();
        --it;
        REQUIRE(*it == 'e');
        --it;
        REQUIRE(*it == 'r');
        --it;
        REQUIRE(*it == 'e');
    }
    SECTION("Post decrement")
    {
        StringUtf8 str("Hello there");
        auto it = str.End();
        --it;
        REQUIRE(*it == 'e');
        --it;
        REQUIRE(*it == 'r');
        --it;
        REQUIRE(*it == 'e');
        auto prev = it--;
        REQUIRE(prev - it == 1);
    }
    SECTION("Add")
    {
        StringUtf8 str("Hello there");
        auto it = str.Begin();
        REQUIRE(*(it + 0) == 'H');
        REQUIRE(*(it + 1) == 'e');
        REQUIRE(*(it + 2) == 'l');

        auto it2 = str.Begin();
        REQUIRE((11 + it2) == str.End());
    }
    SECTION("Add assignment")
    {
        StringUtf8 str("Hello there");
        auto it = str.Begin();
        REQUIRE(*(it += 0) == 'H');
        REQUIRE(*(it += 1) == 'e');
        REQUIRE(*(it += 1) == 'l');
    }
    SECTION("Subtract")
    {
        StringUtf8 str("Hello there");
        auto it = str.End();
        REQUIRE((it - 0) == str.End());
        REQUIRE(*(it - 1) == 'e');
        REQUIRE(*(it - 2) == 'r');
        REQUIRE(*(it - 3) == 'e');
    }
    SECTION("Subtract assignment")
    {
        StringUtf8 str("Hello there");
        auto it = str.End();
        REQUIRE((it -= 0) == str.End());
        REQUIRE(*(it -= 1) == 'e');
        REQUIRE(*(it -= 1) == 'r');
        REQUIRE(*(it -= 1) == 'e');
    }
    SECTION("Difference")
    {
        StringUtf8 str("Hello there");
        auto it1 = str.Begin();
        auto it2 = str.End();
        REQUIRE(it2 - it1 == 11);
    }
    SECTION("Access")
    {
        StringUtf8 str("Hello there");
        auto it = str.Begin();
        REQUIRE(it[0] == 'H');
        REQUIRE(it[1] == 'e');
        REQUIRE(it[2] == 'l');
    }
    SECTION("Dereference")
    {
        StringUtf8 str("Hello there");
        auto it = str.Begin();
        REQUIRE(*it == 'H');
    }
    SECTION("Compare")
    {
        StringUtf8 str("Hello there");
        auto it1 = str.Begin();
        auto it2 = str.Begin();
        REQUIRE(it1 == it2);
        REQUIRE(it1 <= it2);
        REQUIRE(it1 >= it2);
        REQUIRE_FALSE(it1 != it2);
        REQUIRE_FALSE(it1 < it2);
        REQUIRE_FALSE(it1 > it2);

        it2++;
        REQUIRE(it1 != it2);
        REQUIRE(it1 < it2);
        REQUIRE(it1 <= it2);
        REQUIRE(it2 > it1);
        REQUIRE(it2 >= it1);
        REQUIRE_FALSE(it1 == it2);
    }
    SECTION("For loop")
    {
        StringUtf8 str("Hello there");
        StringUtf8 dst;
        for (auto it = str.Begin(); it != str.End(); ++it)
        {
            REQUIRE(dst.Append(*it) == ErrorCode::Success);
        }
        REQUIRE(dst.GetSize() == 11);
        REQUIRE(strcmp(dst.GetData(), "Hello there") == 0);
    }
    SECTION("Modern for loop")
    {
        StringUtf8 str("Hello there");
        StringUtf8 dst;
        for (auto c : str)
        {
            REQUIRE(dst.Append(c) == ErrorCode::Success);
        }
        REQUIRE(dst.GetSize() == 11);
        REQUIRE(strcmp(dst.GetData(), "Hello there") == 0);
    }
}

TEST_CASE("Const iterator", "[String]")
{
    SECTION("Difference")
    {
        StringUtf8 str("Hello there");
        auto it1 = str.ConstBegin();
        auto it2 = str.ConstEnd();
        REQUIRE(it2 - it1 == 11);
    }
    SECTION("Increment")
    {
        const StringUtf8 str("Hello there");
        auto it = str.Begin();
        REQUIRE(*it == 'H');
        ++it;
        REQUIRE(*it == 'e');
        ++it;
        REQUIRE(*it == 'l');
    }
    SECTION("Post increment")
    {
        const StringUtf8 str("Hello there");
        auto it = str.Begin();
        REQUIRE(*it == 'H');
        ++it;
        REQUIRE(*it == 'e');
        ++it;
        REQUIRE(*it == 'l');
        auto prev = it++;
        REQUIRE(it - prev == 1);
    }
    SECTION("Decrement")
    {
        StringUtf8 str("Hello there");
        auto it = str.ConstEnd();
        --it;
        REQUIRE(*it == 'e');
        --it;
        REQUIRE(*it == 'r');
        --it;
        REQUIRE(*it == 'e');
    }
    SECTION("Post decrement")
    {
        StringUtf8 str("Hello there");
        auto it = str.ConstEnd();
        --it;
        REQUIRE(*it == 'e');
        --it;
        REQUIRE(*it == 'r');
        --it;
        REQUIRE(*it == 'e');
        auto prev = it--;
        REQUIRE(prev - it == 1);
    }
    SECTION("Add")
    {
        const StringUtf8 str("Hello there");
        auto it = str.Begin();
        REQUIRE(*(it + 0) == 'H');
        REQUIRE(*(it + 1) == 'e');
        REQUIRE(*(it + 2) == 'l');

        auto it2 = str.ConstBegin();
        REQUIRE((11 + it2) == str.End());
    }
    SECTION("Add assignment")
    {
        StringUtf8 str("Hello there");
        auto it = str.ConstBegin();
        REQUIRE(*(it += 0) == 'H');
        REQUIRE(*(it += 1) == 'e');
        REQUIRE(*(it += 1) == 'l');
    }
    SECTION("Subtract")
    {
        const StringUtf8 str("Hello there");
        auto it = str.End();
        REQUIRE((it - 0) == str.End());
        REQUIRE(*(it - 1) == 'e');
        REQUIRE(*(it - 2) == 'r');
        REQUIRE(*(it - 3) == 'e');
    }
    SECTION("Subtract assignment")
    {
        const StringUtf8 str("Hello there");
        auto it = str.End();
        REQUIRE((it -= 0) == str.End());
        REQUIRE(*(it -= 1) == 'e');
        REQUIRE(*(it -= 1) == 'r');
        REQUIRE(*(it -= 1) == 'e');
    }
    SECTION("Access")
    {
        const StringUtf8 str("Hello there");
        auto it = str.Begin();
        REQUIRE(it[0] == 'H');
        REQUIRE(it[1] == 'e');
        REQUIRE(it[2] == 'l');
    }
    SECTION("Dereference")
    {
        StringUtf8 str("Hello there");
        auto it = str.ConstBegin();
        REQUIRE(*it == 'H');
    }
    SECTION("Compare")
    {
        StringUtf8 str("Hello there");
        auto it1 = str.ConstBegin();
        auto it2 = str.ConstBegin();
        REQUIRE(it1 == it2);
        REQUIRE(it1 <= it2);
        REQUIRE(it1 >= it2);
        REQUIRE_FALSE(it1 != it2);
        REQUIRE_FALSE(it1 < it2);
        REQUIRE_FALSE(it1 > it2);

        it2++;
        REQUIRE(it1 != it2);
        REQUIRE(it1 < it2);
        REQUIRE(it1 <= it2);
        REQUIRE(it2 > it1);
        REQUIRE(it2 >= it1);
        REQUIRE_FALSE(it1 == it2);
    }
    SECTION("For loop")
    {
        const StringUtf8 str("Hello there");
        StringUtf8 dst;
        for (auto it = str.Begin(); it != str.End(); ++it)
        {
            REQUIRE(dst.Append(*it) == ErrorCode::Success);
        }
        REQUIRE(dst.GetSize() == 11);
        REQUIRE(strcmp(dst.GetData(), "Hello there") == 0);
    }
    SECTION("Modern for loop")
    {
        const StringUtf8 str("Hello there");
        StringUtf8 dst;
        for (auto c : str)
        {
            REQUIRE(dst.Append(c) == ErrorCode::Success);
        }
        REQUIRE(dst.GetSize() == 11);
        REQUIRE(strcmp(dst.GetData(), "Hello there") == 0);
    }
}

TEST_CASE("From UTF8 to UTF32", "[String]")
{
    StringUtf8 utf8 = StringUtf8::Create("での日本語文字コードを扱うために使用されている従来の").GetValue();
    StringUtf32 utf32 = StringUtf32::Create(U"での日本語文字コードを扱うために使用されている従来の").GetValue();

    StringUtf32 utf32_result;
    REQUIRE(utf32_result.Resize(200) == ErrorCode::Success);
    ErrorCode error = Transcode(utf8, utf32_result);
    REQUIRE(error == ErrorCode::Success);
    REQUIRE(utf32_result == utf32);
}

TEST_CASE("From UTF32 to UTF8", "[String]")
{
    StringUtf8 utf8 = StringUtf8::Create("での日本語文字コードを扱うために使用されている従来の").GetValue();
    StringUtf32 utf32 = StringUtf32::Create(U"での日本語文字コードを扱うために使用されている従来の").GetValue();

    StringUtf8 utf8_result;
    REQUIRE(utf8_result.Resize(200) == ErrorCode::Success);
    ErrorCode error = Transcode(utf32, utf8_result);
    REQUIRE(error == ErrorCode::Success);
    REQUIRE(utf8_result == utf8);
}

TEST_CASE("From native wide to UTF32", "[String]")
{
#if defined(OPAL_PLATFORM_WINDOWS)
    StringWide utf_wide = StringWide::Create(L"での日本語文字コードを扱うために使用されている従来の").GetValue();
#elif defined(OPAL_PLATFORM_POSIX)
    const StringWide utf_wide = StringWide::Create(u"での日本語文字コードを扱うために使用されている従来の").GetValue();
#endif
    StringUtf32 utf32 = StringUtf32::Create(U"での日本語文字コードを扱うために使用されている従来の").GetValue();

    StringUtf32 utf32_result;
    REQUIRE(utf32_result.Resize(200) == ErrorCode::Success);
    ErrorCode error = Transcode(utf_wide, utf32_result);
    REQUIRE(error == ErrorCode::Success);
    REQUIRE(utf32_result == utf32);
}

TEST_CASE("From UTF32 to native wide", "[String]")
{
#if defined(OPAL_PLATFORM_WINDOWS)
    StringWide wide = StringWide::Create(L"での日本語文字コードを扱うために使用されている従来の").GetValue();
#elif defined(OPAL_PLATFORM_POSIX)
    const StringWide wide = StringWide::Create(u"での日本語文字コードを扱うために使用されている従来の").GetValue();
#endif
    const StringUtf32 utf32 = StringUtf32::Create(U"での日本語文字コードを扱うために使用されている従来の").GetValue();

    StringWide wide_result;
    REQUIRE(wide_result.Resize(200) == ErrorCode::Success);
    ErrorCode error = Transcode(utf32, wide_result);
    REQUIRE(error == ErrorCode::Success);
    REQUIRE(wide_result == wide);
}

TEST_CASE("Transcode with empty destination", "[String]")
{
    SECTION("Output is StringUtf8")
    {
        const StringUtf32 utf32 = StringUtf32::Create(U"での日本語文字コードを扱うために使用されている従来の").GetValue();
        const StringUtf8 utf8 = StringUtf8::Create("での日本語文字コードを扱うために使用されている従来の").GetValue();
        StringUtf8 utf8_result;
        ErrorCode error = Transcode(utf32, utf8_result);
        REQUIRE(error == ErrorCode::Success);
        REQUIRE(utf8_result == utf8);
    }
    SECTION("Output is StringUtf32")
    {
        const StringUtf8 utf8 = StringUtf8::Create("での日本語文字コードを扱うために使用されている従来の").GetValue();
        const StringUtf32 utf32 = StringUtf32::Create(U"での日本語文字コードを扱うために使用されている従来の").GetValue();
        StringUtf32 utf32_result;
        ErrorCode error = Transcode(utf8, utf32_result);
        REQUIRE(error == ErrorCode::Success);
        REQUIRE(utf32_result == utf32);
    }
    SECTION("Output is StringWide")
    {
#if defined(OPAL_PLATFORM_WINDOWS)
        const StringWide wide = StringWide::Create(L"での日本語文字コードを扱うために使用されている従来の").GetValue();
#elif defined(OPAL_PLATFORM_POSIX)
        const StringWide wide = StringWide::Create(u"での日本語文字コードを扱うために使用されている従来の").GetValue();
#endif
        const StringUtf32 utf32 = StringUtf32::Create(U"での日本語文字コードを扱うために使用されている従来の").GetValue();
        StringWide wide_result;
        ErrorCode error = Transcode(utf32, wide_result);
        REQUIRE(error == ErrorCode::Success);
        REQUIRE(wide_result == wide);
    }
    SECTION("Destination shorter than the result")
    {
        const StringUtf32 utf32 = StringUtf32::Create(U"での日本語文字コードを扱うために使用されている従来の").GetValue();
        const StringUtf8 utf8 = StringUtf8::Create("での日本語文字コードを扱うために使用されている従来の").GetValue();
        StringUtf8 utf8_result;
        REQUIRE(utf8_result.Resize(3) == ErrorCode::Success);
        ErrorCode error = Transcode(utf32, utf8_result);
        REQUIRE(error == ErrorCode::Success);
        REQUIRE(utf8_result == utf8);
    }
    SECTION("Empty input")
    {
        const StringUtf32 utf32;
        StringUtf8 utf8_result;
        ErrorCode error = Transcode(utf32, utf8_result);
        REQUIRE(error == ErrorCode::Success);
        REQUIRE(utf8_result.IsEmpty());
    }
}

TEST_CASE("Lexicographical compare", "[String]")
{
    SECTION("Two strings")
    {
        SECTION("Both empty")
        {
            const StringUtf8 a("");
            const StringUtf8 b("");
            REQUIRE(Compare(a, b) == 0);
        }
        SECTION("First empty")
        {
            StringUtf8 a("");
            StringUtf8 b("aa");
            REQUIRE(Compare(a, b) == -1);
        }
        SECTION("Second empty")
        {
            StringUtf8 a("aa");
            StringUtf8 b("");
            REQUIRE(Compare(a, b) == 1);
        }
        SECTION("First shorter and equal")
        {
            StringUtf8 a("aaa");
            StringUtf8 b("aaabbb");
            REQUIRE(Compare(a, b) == -1);
        }
        SECTION("Second shorter and equal")
        {
            StringUtf8 a("aaabbb");
            StringUtf8 b("aaa");
            REQUIRE(Compare(a, b) == 1);
        }
        SECTION("First shorter and smaller")
        {
            StringUtf8 a("aaa");
            StringUtf8 b("bbbb");
            REQUIRE(Compare(a, b) == -1);
        }
        SECTION("First shorter and larger")
        {
            StringUtf8 a("bbb");
            StringUtf8 b("aaaa");
            REQUIRE(Compare(a, b) == 1);
        }
        SECTION("Second shorter and smaller")
        {
            StringUtf8 a("bbbb");
            StringUtf8 b("aaa");
            REQUIRE(Compare(a, b) == 1);
        }
        SECTION("Second shorter and larger")
        {
            StringUtf8 a("aaaa");
            StringUtf8 b("bbb");
            REQUIRE(Compare(a, b) == -1);
        }
        SECTION("Equal size and same")
        {
            StringUtf8 a("aaa");
            StringUtf8 b("aaa");
            REQUIRE(Compare(a, b) == 0);
        }
        SECTION("Equal size first smaller")
        {
            StringUtf8 a("aaa");
            StringUtf8 b("bbb");
            REQUIRE(Compare(a, b) == -1);
        }
        SECTION("Equal size second smaller")
        {
            StringUtf8 a("ccc");
            StringUtf8 b("bbb");
            REQUIRE(Compare(a, b) == 1);
        }
    }
    SECTION("First substring second string")
    {
        SECTION("Both empty")
        {
            StringUtf8 a("aa");
            StringUtf8 b("");
            REQUIRE(Compare(a, 2, 0, b).GetValue() == 0);
        }
        SECTION("First empty")
        {
            StringUtf8 a("aa");
            StringUtf8 b("aa");
            REQUIRE(Compare(a, 2, 0, b).GetValue() == -1);
        }
        SECTION("Second empty")
        {
            StringUtf8 a("aa");
            StringUtf8 b("");
            REQUIRE(Compare(a, 1, 1, b).GetValue() == 1);
        }
        SECTION("First shorter and equal")
        {
            StringUtf8 a("bbbaaa");
            StringUtf8 b("aaabbb");
            REQUIRE(Compare(a, 3, 3, b).GetValue() == -1);
        }
        SECTION("Second shorter and equal")
        {
            StringUtf8 a("cccaaabbb");
            StringUtf8 b("aaa");
            REQUIRE(Compare(a, 3, 6, b).GetValue() == 1);
        }
        SECTION("First shorter and smaller")
        {
            StringUtf8 a("caaa");
            StringUtf8 b("bbbb");
            REQUIRE(Compare(a, 1, 3, b).GetValue() == -1);
        }
        SECTION("First shorter and larger")
        {
            StringUtf8 a("ccbbb");
            StringUtf8 b("aaaa");
            REQUIRE(Compare(a, 2, 3, b).GetValue() == 1);
        }
        SECTION("Second shorter and smaller")
        {
            StringUtf8 a("ccbbbb");
            StringUtf8 b("aaa");
            REQUIRE(Compare(a, 2, 4, b).GetValue() == 1);
        }
        SECTION("Second shorter and larger")
        {
            StringUtf8 a("caaaa");
            StringUtf8 b("bbb");
            REQUIRE(Compare(a, 1, 4, b).GetValue() == -1);
        }
        SECTION("Equal size and same")
        {
            StringUtf8 a("ccaaa");
            StringUtf8 b("aaa");
            REQUIRE(Compare(a, 2, 3, b).GetValue() == 0);
        }
        SECTION("Equal size first smaller")
        {
            StringUtf8 a("caaa");
            StringUtf8 b("bbb");
            REQUIRE(Compare(a, 1, 3, b).GetValue() == -1);
        }
        SECTION("Equal size second smaller")
        {
            StringUtf8 a("aaccc");
            StringUtf8 b("bbb");
            REQUIRE(Compare(a, 2, 3, b).GetValue() == 1);
        }
    }
    SECTION("Both substrings")
    {
        SECTION("Both empty")
        {
            StringUtf8 a("aa");
            StringUtf8 b("");
            REQUIRE(Compare(a, 2, 0, b, 0, 0).GetValue() == 0);
        }
        SECTION("First empty")
        {
            StringUtf8 a("aa");
            StringUtf8 b("aa");
            REQUIRE(Compare(a, 2, 0, b, 0, 2).GetValue() == -1);
        }
        SECTION("Second empty")
        {
            StringUtf8 a("aa");
            StringUtf8 b("");
            REQUIRE(Compare(a, 1, 1, b, 0, 0).GetValue() == 1);
        }
        SECTION("First shorter and equal")
        {
            StringUtf8 a("bbbaaa");
            StringUtf8 b("aaabbb");
            REQUIRE(Compare(a, 3, 3, b, 0, 6).GetValue() == -1);
        }
        SECTION("Second shorter and equal")
        {
            StringUtf8 a("cccaaabbb");
            StringUtf8 b("caaa");
            REQUIRE(Compare(a, 3, 6, b, 1, 3).GetValue() == 1);
        }
        SECTION("First shorter and smaller")
        {
            StringUtf8 a("caaa");
            StringUtf8 b("abbbb");
            REQUIRE(Compare(a, 1, 3, b, 1, 4).GetValue() == -1);
        }
        SECTION("First shorter and larger")
        {
            StringUtf8 a("ccbbb");
            StringUtf8 b("aaaaaa");
            REQUIRE(Compare(a, 2, 3, b, 2, 4).GetValue() == 1);
        }
        SECTION("Second shorter and smaller")
        {
            StringUtf8 a("ccbbbb");
            StringUtf8 b("aaa");
            REQUIRE(Compare(a, 2, 4, b, 0, 3).GetValue() == 1);
        }
        SECTION("Second shorter and larger")
        {
            StringUtf8 a("caaaa");
            StringUtf8 b("dfdbbb");
            REQUIRE(Compare(a, 1, 4, b, 3, 3).GetValue() == -1);
        }
        SECTION("Equal size and same")
        {
            StringUtf8 a("ccaaa");
            StringUtf8 b("baaa");
            REQUIRE(Compare(a, 2, 3, b, 1, 3).GetValue() == 0);
        }
        SECTION("Equal size first smaller")
        {
            StringUtf8 a("caaa");
            StringUtf8 b("bbb");
            REQUIRE(Compare(a, 1, 3, b, 0, 3).GetValue() == -1);
        }
        SECTION("Equal size second smaller")
        {
            StringUtf8 a("aaccc");
            StringUtf8 b("abbb");
            REQUIRE(Compare(a, 2, 3, b, 1, 3).GetValue() == 1);
        }
    }
    SECTION("First substring second string literal")
    {
        SECTION("Both empty")
        {
            StringUtf8 a("aa");
            REQUIRE(Compare(a, 2, 0, "").GetValue() == 0);
        }
        SECTION("First empty")
        {
            StringUtf8 a("aa");
            REQUIRE(Compare(a, 2, 0, "aa").GetValue() == -1);
        }
        SECTION("Second empty")
        {
            StringUtf8 a("aa");
            REQUIRE(Compare(a, 1, 1, "").GetValue() == 1);
        }
        SECTION("First shorter and equal")
        {
            StringUtf8 a("bbbaaa");
            REQUIRE(Compare(a, 3, 3, "aaabbb").GetValue() == -1);
        }
        SECTION("Second shorter and equal")
        {
            StringUtf8 a("cccaaabbb");
            REQUIRE(Compare(a, 3, 6, "aaa").GetValue() == 1);
        }
        SECTION("First shorter and smaller")
        {
            StringUtf8 a("caaa");
            REQUIRE(Compare(a, 1, 3, "bbbb").GetValue() == -1);
        }
        SECTION("First shorter and larger")
        {
            StringUtf8 a("ccbbb");
            REQUIRE(Compare(a, 2, 3, "aaaa").GetValue() == 1);
        }
        SECTION("Second shorter and smaller")
        {
            StringUtf8 a("ccbbbb");
            REQUIRE(Compare(a, 2, 4, "aaa").GetValue() == 1);
        }
        SECTION("Second shorter and larger")
        {
            StringUtf8 a("caaaa");
            REQUIRE(Compare(a, 1, 4, "bbb").GetValue() == -1);
        }
        SECTION("Equal size and same")
        {
            StringUtf8 a("ccaaa");
            REQUIRE(Compare(a, 2, 3, "aaa").GetValue() == 0);
        }
        SECTION("Equal size first smaller")
        {
            StringUtf8 a("caaa");
            REQUIRE(Compare(a, 1, 3, "bbb").GetValue() == -1);
        }
        SECTION("Equal size second smaller")
        {
            StringUtf8 a("aaccc");
            REQUIRE(Compare(a, 2, 3, "bbb").GetValue() == 1);
        }
    }
    SECTION("First substring second substring literal")
    {
        SECTION("Both empty")
        {
            StringUtf8 a("aa");
            StringUtf8 b("");
            REQUIRE(Compare(a, 2, 0, "a", 0).GetValue() == 0);
        }
        SECTION("First empty")
        {
            StringUtf8 a("aa");
            StringUtf8 b("aa");
            REQUIRE(Compare(a, 2, 0, "aab", 2).GetValue() == -1);
        }
        SECTION("Second empty")
        {
            StringUtf8 a("aa");
            REQUIRE(Compare(a, 1, 1, "", 0).GetValue() == 1);
        }
        SECTION("First shorter and equal")
        {
            StringUtf8 a("bbbaaa");
            REQUIRE(Compare(a, 3, 3, "aaabbba", 6).GetValue() == -1);
        }
        SECTION("Second shorter and equal")
        {
            StringUtf8 a("cccaaabbb");
            REQUIRE(Compare(a, 3, 6, "aaac", 3).GetValue() == 1);
        }
        SECTION("First shorter and smaller")
        {
            StringUtf8 a("caaa");
            REQUIRE(Compare(a, 1, 3, "bbbba", 4).GetValue() == -1);
        }
        SECTION("First shorter and larger")
        {
            StringUtf8 a("ccbbb");
            REQUIRE(Compare(a, 2, 3, "aaaabb", 4).GetValue() == 1);
        }
        SECTION("Second shorter and smaller")
        {
            StringUtf8 a("ccbbbb");
            REQUIRE(Compare(a, 2, 4, "aaa", 3).GetValue() == 1);
        }
        SECTION("Second shorter and larger")
        {
            StringUtf8 a("caaaa");
            REQUIRE(Compare(a, 1, 4, "bbbdfd", 3).GetValue() == -1);
        }
        SECTION("Equal size and same")
        {
            StringUtf8 a("ccaaa");
            REQUIRE(Compare(a, 2, 3, "aaaab", 3).GetValue() == 0);
        }
        SECTION("Equal size first smaller")
        {
            StringUtf8 a("caaa");
            REQUIRE(Compare(a, 1, 3, "bbb", 3).GetValue() == -1);
        }
        SECTION("Equal size second smaller")
        {
            StringUtf8 a("aaccc");
            REQUIRE(Compare(a, 2, 3, "bbb", 3).GetValue() == 1);
        }
    }
}

TEST_CASE("Sub string", "[String]")
{
    SECTION("Short string")
    {
        SECTION("Bad start position")
        {
            StringUtf8 str("Hello");
            auto result = Opal::GetSubString(str, 6, 1);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Empty sub string")
        {
            StringUtf8 str("Hello");
            auto result = Opal::GetSubString(str, 0, 0);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == "");
            REQUIRE(result.GetValue().GetSize() == 0);
        }
        SECTION("Empty source string")
        {
            StringUtf8 str("");
            auto result = Opal::GetSubString(str, 0, 0);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue().GetSize() == 0);
        }
        SECTION("Start position at the end")
        {
            StringUtf8 str("Hello");
            auto result = Opal::GetSubString(str, 5);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue().GetSize() == 0);
            auto counted = Opal::GetSubString(str, 5, 3);
            REQUIRE(counted.HasValue() == true);
            REQUIRE(counted.GetValue().GetSize() == 0);
        }
        SECTION("All defaults")
        {
            StringUtf8 str("Hello");
            auto result = Opal::GetSubString(str);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == "Hello");
            REQUIRE(result.GetValue().GetSize() == 5);
        }
        SECTION("Custom start pos")
        {
            StringUtf8 str("Hello");
            auto result = Opal::GetSubString(str, 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == "llo");
            REQUIRE(result.GetValue().GetSize() == 3);
        }
        SECTION("Custom count")
        {
            StringUtf8 str("Hello");
            auto result = Opal::GetSubString(str, 2, 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == "ll");
            REQUIRE(result.GetValue().GetSize() == 2);
        }
        SECTION("Count over size")
        {
            StringUtf8 str("Hello");
            auto result = Opal::GetSubString(str, 2, 10);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == "llo");
            REQUIRE(result.GetValue().GetSize() == 3);
        }
    }
    SECTION("Long string")
    {
        SECTION("Bad start position")
        {
            StringUtf8 str = StringUtf8::Create(
                                   "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the "
                                   "industry's standard "
                                   "dummy text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to "
                                   "make a type specimen "
                                   "book.")
                                   .GetValue();
            auto result = Opal::GetSubString(str, 500, 1);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Empty sub string")
        {
            StringUtf8 str = StringUtf8::Create(
                                   "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the "
                                   "industry's standard "
                                   "dummy text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to "
                                   "make a type specimen "
                                   "book.")
                                   .GetValue();
            auto result = Opal::GetSubString(str, 0, 0);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == "");
            REQUIRE(result.GetValue().GetSize() == 0);
        }
        SECTION("Empty source string")
        {
            StringUtf8 str("");
            auto result = Opal::GetSubString(str, 0, 0);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue().GetSize() == 0);
        }
        SECTION("Start position at the end")
        {
            StringUtf8 str = StringUtf8::Create(
                                   "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the "
                                   "industry's standard "
                                   "dummy text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to "
                                   "make a type specimen "
                                   "book.")
                                   .GetValue();
            auto result = Opal::GetSubString(str, str.GetSize());
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue().GetSize() == 0);
            auto past_end = Opal::GetSubString(str, str.GetSize() + 1);
            REQUIRE(past_end.HasValue() == false);
            REQUIRE(past_end.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("All defaults")
        {
            StringUtf8 str = StringUtf8::Create(
                                   "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the "
                                   "industry's standard "
                                   "dummy text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to "
                                   "make a type specimen "
                                   "book.")
                                   .GetValue();
            auto result = Opal::GetSubString(str);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == str);
            REQUIRE(result.GetValue().GetSize() == str.GetSize());
        }
        SECTION("Custom start pos")
        {
            StringUtf8 str = StringUtf8::Create(
                                   "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the "
                                   "industry's standard "
                                   "dummy text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to "
                                   "make a type specimen "
                                   "book.")
                                   .GetValue();
            auto result = Opal::GetSubString(str, 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == StringUtf8::Create(str.Begin() + 2, str.End()).GetValue());
            REQUIRE(result.GetValue().GetSize() == str.GetSize() - 2);
        }
        SECTION("Custom count")
        {
            StringUtf8 str = StringUtf8::Create(
                                   "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the "
                                   "industry's standard "
                                   "dummy text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to "
                                   "make a type specimen "
                                   "book.")
                                   .GetValue();
            auto result = Opal::GetSubString(str, 2, 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == StringUtf8::Create(str.Begin() + 2, str.Begin() + 4).GetValue());
            REQUIRE(result.GetValue().GetSize() == 2);
        }
        SECTION("Count over size")
        {
            StringUtf8 str = StringUtf8::Create(
                                   "Lorem Ipsum is simply dummy text of the printing and typesetting industry. Lorem Ipsum has been the "
                                   "industry's standard "
                                   "dummy text ever since the 1500s, when an unknown printer took a galley of type and scrambled it to "
                                   "make a type specimen "
                                   "book.")
                                   .GetValue();
            auto result = Opal::GetSubString(str, 2, 1000);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == StringUtf8::Create(str.Begin() + 2, str.End()).GetValue());
            REQUIRE(result.GetValue().GetSize() == str.GetSize() - 2);
        }
    }
}

TEST_CASE("Find", "[String]")
{
    SECTION("Find with string object")
    {
        SECTION("Search string is empty and start position is valid")
        {
            const StringUtf8 str("Hello there");
            const StringUtf8 search("");
            auto result = Find(str, search);
            REQUIRE(result == 0);
        }
        SECTION("Search string is empty and start position is not valid")
        {
            const StringUtf8 str("Hello there");
            const StringUtf8 search("");
            auto result = Find(str, search, 12);
            REQUIRE(result == k_null_opt);
        }
        SECTION("Bad start position")
        {
            const StringUtf8 str("Hello there");
            const StringUtf8 search("there");
            auto result = Find(str, search, 12);
            REQUIRE(result == k_null_opt);
        }
        SECTION("Not enough string is left for search")
        {
            const StringUtf8 str("Hello there");
            const StringUtf8 search("there");
            auto result = Find(str, search, 8);
            REQUIRE(result == k_null_opt);
        }
        SECTION("Main string is empty")
        {
            const StringUtf8 str;
            const StringUtf8 search("there");
            auto result = Find(str, search);
            REQUIRE(result == k_null_opt);
        }
        SECTION("Search success")
        {
            const StringUtf8 str("Hello there");
            const StringUtf8 search("there");
            auto result = Find(str, search);
            REQUIRE(result == 6);
        }
        SECTION("Search not found")
        {
            const StringUtf8 str("Hello there");
            const StringUtf8 search("world");
            auto result = Find(str, search);
            REQUIRE(result == k_null_opt);
        }
    }
    SECTION("Find with char pointer")
    {
        SECTION("Search string is nullptr")
        {
            const StringUtf8 str("Hello there");
            auto result = Find(str, nullptr);
            REQUIRE(result == k_null_opt);
        }
        SECTION("Search string is empty and start position is valid")
        {
            const StringUtf8 str("Hello there");
            auto result = Find(str, "");
            REQUIRE(result == 0);
        }
        SECTION("Search string is not empty but its not found")
        {
            const StringUtf8 str("Hello there");
            auto result = Find(str, "ema");
            REQUIRE(result == k_null_opt);
        }
        SECTION("Search string is empty and start position is not valid")
        {
            const StringUtf8 str("Hello there");
            auto result = Find(str, "", 12);
            REQUIRE(result == k_null_opt);
        }
        SECTION("Bad start position")
        {
            const StringUtf8 str("Hello there");
            auto result = Find(str, "there", 12);
            REQUIRE(result == k_null_opt);
        }
        SECTION("Not enough string is left for search")
        {
            const StringUtf8 str("Hello there");
            auto result = Find(str, "there", 8);
            REQUIRE(result == k_null_opt);
        }
        SECTION("Main string is empty")
        {
            const StringUtf8 str;
            auto result = Find(str, "there");
            REQUIRE(result == k_null_opt);
        }
        SECTION("Search success")
        {
            const StringUtf8 str("Hello there");
            auto result = Find(str, "there");
            REQUIRE(result == 6);
        }
        SECTION("Search success of part of the search string")
        {
            const StringUtf8 str("Hello there");
            auto result = Find(str, "therearr", 0, 5);
            REQUIRE(result == 6);
        }
        SECTION("Search not found")
        {
            const StringUtf8 str("Hello there");
            auto result = Find(str, "world");
            REQUIRE(result == k_null_opt);
        }
    }
    SECTION("Find a character")
    {
        SECTION("Main string is empty")
        {
            const StringUtf8 str;
            auto result = Find(str, 'a');
            REQUIRE(result == k_null_opt);
        }
        SECTION("Start position is out of bounds")
        {
            const StringUtf8 str("Hello there");
            auto result = Find(str, 'a', 12);
            REQUIRE(result == k_null_opt);
        }
        SECTION("Search success")
        {
            const StringUtf8 str("Hello there");
            auto result = Find(str, 't');
            REQUIRE(result == 6);
        }
        SECTION("Search not found")
        {
            const StringUtf8 str("Hello there");
            auto result = Find(str, 'w');
            REQUIRE(result == k_null_opt);
        }
    }
}

TEST_CASE("Reverse Find", "[String]")
{
    SECTION("With string object")
    {
        SECTION("Search string is empty and start position is valid")
        {
            const StringUtf8 str("Hello there");
            const StringUtf8 search("");
            auto result = ReverseFind(str, search, 5);
            REQUIRE(result == 5);
        }
        SECTION("Search string is empty and start position is not valid")
        {
            const StringUtf8 str("Hello there");
            const StringUtf8 search("");
            auto result = ReverseFind(str, search, 12);
            REQUIRE(result == 11);
        }
        SECTION("Match that begins before the start position and ends after it")
        {
            const StringUtf8 str("Hello there");
            const StringUtf8 search("Hello");
            auto result = ReverseFind(str, search, 2);
            REQUIRE(result == 0);
        }
        SECTION("Search success")
        {
            const StringUtf8 str("Hello Hello there");
            const StringUtf8 search("Hello");
            auto result = ReverseFind(str, search);
            REQUIRE(result == 6);
        }
        SECTION("Partial search success")
        {
            const StringUtf8 str("Hello Hello there");
            const StringUtf8 search("Hello");
            auto result = ReverseFind(str, search, 5);
            REQUIRE(result == 0);
        }
        SECTION("Search not found")
        {
            const StringUtf8 str("Hello there");
            const StringUtf8 search("world");
            auto result = ReverseFind(str, search);
            REQUIRE(result == k_null_opt);
        }
        SECTION("Match ending on the last code unit")
        {
            const StringUtf8 str("Hello there");
            const StringUtf8 search("there");
            REQUIRE(ReverseFind(str, search) == 6);
            REQUIRE(ReverseFind(str, search, str.GetSize()) == 6);
        }
        SECTION("Main string is empty")
        {
            const StringUtf8 str;
            const StringUtf8 search("a");
            REQUIRE(ReverseFind(str, search) == k_null_opt);
        }
    }
    SECTION("With char pointer")
    {
        SECTION("Search string is nullptr")
        {
            const StringUtf8 str("Hello there");
            auto result = ReverseFind(str, nullptr);
            REQUIRE(result == k_null_opt);
        }
        SECTION("Search string is empty and start position is valid")
        {
            const StringUtf8 str("Hello there");
            auto result = ReverseFind(str, "", 5);
            REQUIRE(result == 5);
        }
        SECTION("Search string is empty and start position is not valid")
        {
            const StringUtf8 str("Hello there");
            auto result = ReverseFind(str, "", 12);
            REQUIRE(result == 11);
        }
        SECTION("Match that begins before the start position and ends after it")
        {
            const StringUtf8 str("Hello there");
            auto result = ReverseFind(str, "Hello", 2);
            REQUIRE(result == 0);
        }
        SECTION("Search success")
        {
            const StringUtf8 str("Hello Hello there");
            auto result = ReverseFind(str, "Hello");
            REQUIRE(result == 6);
        }
        SECTION("Partial search success")
        {
            const StringUtf8 str("Hello Hello there");
            auto result = ReverseFind(str, "Hello", 5);
            REQUIRE(result == 0);
        }
        SECTION("Search not found")
        {
            const StringUtf8 str("Hello there");
            auto result = ReverseFind(str, "world");
            REQUIRE(result == k_null_opt);
        }
        SECTION("Match ending on the last code unit")
        {
            const StringUtf8 str("Hello there");
            REQUIRE(ReverseFind(str, "there") == 6);
            REQUIRE(ReverseFind(str, "there", str.GetSize()) == 6);
            REQUIRE(ReverseFind(str, "e") == 10);
        }
        SECTION("Main string is empty")
        {
            const StringUtf8 str;
            REQUIRE(ReverseFind(str, "a") == k_null_opt);
        }
        SECTION("Same result as the string object overload")
        {
            const StringUtf8 str("abcabc");
            const StringUtf8 search("bc");
            REQUIRE(ReverseFind(str, "bc") == ReverseFind(str, search));
            REQUIRE(ReverseFind(str, "bc") == 4);
        }
    }
    SECTION("Character")
    {
        SECTION("Main string is empty")
        {
            const StringUtf8 str;
            auto result = ReverseFind(str, 'a');
            REQUIRE(result == k_null_opt);
        }
        SECTION("Success search")
        {
            const StringUtf8 str("Hello there");
            auto result = ReverseFind(str, 't');
            REQUIRE(result == 6);
        }
        SECTION("Search not found")
        {
            const StringUtf8 str("Hello there");
            auto result = ReverseFind(str, 'w');
            REQUIRE(result == k_null_opt);
        }
    }
}

TEST_CASE("Erase", "[String]")
{
    SECTION("Erase with start position and count")
    {
        SECTION("Start position out of bounds")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(30);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Count out of bounds")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(5, 30);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == str.Begin() + 5);
        }
        SECTION("Small count")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(5, 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hellohere");
            REQUIRE(result.GetValue() == str.Begin() + 5);
        }
        SECTION("Start position at the end erases nothing")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(11, 5);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello there");
            REQUIRE(result.GetValue() == str.End());
        }
        SECTION("Empty string")
        {
            StringUtf8 str;
            auto result = str.Erase(0);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str.IsEmpty());
        }
    }
    SECTION("Erase with single iterator")
    {
        SECTION("Iterator out of bounds")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.End());
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Remove from beginning")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.Begin());
            REQUIRE(result.HasValue() == true);
            REQUIRE(*result.GetValue() == 'e');
            REQUIRE(str.GetSize() == 10);
        }
        SECTION("Remove from middle")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.Begin() + 5);
            REQUIRE(result.HasValue() == true);
            REQUIRE(*result.GetValue() == 't');
            REQUIRE(str.GetSize() == 10);
        }
        SECTION("Remove from end")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.End() - 1);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == str.End());
            REQUIRE(str.GetSize() == 10);
        }
    }
    SECTION("Erase with single const iterator")
    {
        SECTION("Iterator out of bounds")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.ConstEnd());
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Remove from beginning")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.ConstBegin());
            REQUIRE(result.HasValue() == true);
            REQUIRE(*result.GetValue() == 'e');
            REQUIRE(str.GetSize() == 10);
        }
        SECTION("Remove from middle")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.ConstBegin() + 5);
            REQUIRE(result.HasValue() == true);
            REQUIRE(*result.GetValue() == 't');
            REQUIRE(str.GetSize() == 10);
        }
        SECTION("Remove from end")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.ConstEnd() - 1);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == str.End());
            REQUIRE(str.GetSize() == 10);
        }
    }
    SECTION("Erase with a iterator range")
    {
        SECTION("Bad start iterator")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.End() + 1, str.End());
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Empty range at the end")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.End(), str.End());
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello there");
        }
        SECTION("Bad end iterator")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.Begin(), str.Begin() - 1);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Invalid range")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.Begin() + 5, str.Begin() + 3);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::InvalidArgument);
        }
        SECTION("Empty range")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.Begin(), str.Begin());
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == str.Begin());
            REQUIRE(str.GetSize() == 11);
        }
        SECTION("Remove from beginning")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.Begin(), str.Begin() + 5);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == str.Begin());
            REQUIRE(str == " there");
            REQUIRE(str.GetSize() == 6);
        }
        SECTION("Remove from middle")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.Begin() + 5, str.Begin() + 8);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == str.Begin() + 5);
            REQUIRE(str == "Helloere");
            REQUIRE(str.GetSize() == 8);
        }
        SECTION("Remove from end")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.Begin() + 5, str.End());
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == str.End());
            REQUIRE(str == "Hello");
            REQUIRE(str.GetSize() == 5);
        }
    }
    SECTION("Erase with a const iterator range")
    {
        SECTION("Bad start iterator")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.ConstEnd() + 1, str.ConstEnd());
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Empty range at the end")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.ConstEnd(), str.ConstEnd());
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello there");
        }
        SECTION("Bad end iterator")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.ConstBegin(), str.ConstBegin() - 1);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Invalid range")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.ConstBegin() + 5, str.ConstBegin() + 3);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::InvalidArgument);
        }
        SECTION("Empty range")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.ConstBegin(), str.ConstBegin());
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == str.Begin());
            REQUIRE(str.GetSize() == 11);
        }
        SECTION("Remove from beginning")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.ConstBegin(), str.ConstBegin() + 5);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == str.Begin());
            REQUIRE(str == " there");
            REQUIRE(str.GetSize() == 6);
        }
        SECTION("Remove from middle")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.ConstBegin() + 5, str.ConstBegin() + 8);
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == str.Begin() + 5);
            REQUIRE(str == "Helloere");
            REQUIRE(str.GetSize() == 8);
        }
        SECTION("Remove from end")
        {
            StringUtf8 str("Hello there");
            auto result = str.Erase(str.ConstBegin() + 5, str.ConstEnd());
            REQUIRE(result.HasValue() == true);
            REQUIRE(result.GetValue() == str.End());
            REQUIRE(str == "Hello");
            REQUIRE(str.GetSize() == 5);
        }
    }
}

TEST_CASE("Insert", "[String]")
{
    SECTION("With start position, count and value")
    {
        SECTION("Bad start position")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(30, 2, 'a');
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Memory allocation failed")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            // Past the small buffer, so the insert has to ask the allocator for storage.
            const auto result = str.Insert(0, StringUtf8::k_sso_capacity * 4, 'a');
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
        }
        SECTION("Insert at beginning")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(0, 2, 'a');
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "aaHello there");
            REQUIRE(result.GetValue() == str.Begin());
        }
        SECTION("Insert in the middle")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(5, 2, 'a');
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Helloaa there");
            REQUIRE(result.GetValue() == str.Begin() + 5);
        }
        SECTION("Insert at the end")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(11, 2, 'a');
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello thereaa");
            REQUIRE(result.GetValue() == str.End() - 2);
        }
    }
    SECTION("With char pointer and count")
    {
        SECTION("Null pointer")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(0, nullptr, 2);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::InvalidArgument);
        }
        SECTION("Bad start position")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(30, "aa", 2);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Memory allocation failed")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            const StringUtf8 source = StringUtf8::Create(StringUtf8::k_sso_capacity * 4, 'a').GetValue();
            const auto result = str.Insert(0, source.GetData(), source.GetSize());
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
        }
        SECTION("Count is zero")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(0, "aa", 0);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello there");
            REQUIRE(result.GetValue() == str.Begin());
        }
        SECTION("Insert at the beginning")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(0, "aa", 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "aaHello there");
            REQUIRE(result.GetValue() == str.Begin());
        }
        SECTION("Insert in the middle")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(5, "aa", 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Helloaa there");
            REQUIRE(result.GetValue() == str.Begin() + 5);
        }
        SECTION("Insert at the end")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(11, "aa", 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello thereaa");
            REQUIRE(result.GetValue() == str.End() - 2);
        }
    }
    SECTION("With string object")
    {
        SECTION("Bad start position")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(30, in);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Bad start position of insert string")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(30, in, 10);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Memory allocation failed")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            StringUtf8 in = StringUtf8::Create(StringUtf8::k_sso_capacity * 4, 'a').GetValue();
            const auto result = str.Insert(0, in);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
        }
        SECTION("Count is zero")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(0, in, 0, 0);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello there");
            REQUIRE(result.GetValue() == str.Begin());
        }
        SECTION("Insert at the beginning")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(0, in);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "aaHello there");
            REQUIRE(result.GetValue() == str.Begin());
        }
        SECTION("Insert in the middle")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(5, in);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Helloaa there");
            REQUIRE(result.GetValue() == str.Begin() + 5);
        }
        SECTION("Insert at the end")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(11, in);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello thereaa");
            REQUIRE(result.GetValue() == str.End() - 2);
        }
        SECTION("Start position in the inserted string")
        {
            StringUtf8 str("AB");
            StringUtf8 in("0123456789");
            auto result = str.Insert(1, in, 5, 3);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "A567B");
            REQUIRE(result.GetValue() == str.Begin() + 1);
        }
        SECTION("Start position in the inserted string without a count")
        {
            StringUtf8 str("AB");
            StringUtf8 in("0123456789");
            auto result = str.Insert(1, in, 7);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "A789B");
        }
        SECTION("Start position at the end of the inserted string")
        {
            StringUtf8 str("AB");
            StringUtf8 in("0123456789");
            auto result = str.Insert(1, in, 10);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "AB");
        }
        SECTION("Count past the end of the inserted string")
        {
            StringUtf8 str("AB");
            StringUtf8 in("0123456789");
            auto result = str.Insert(1, in, 5, 6);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
            REQUIRE(str == "AB");
        }
        SECTION("Bad start position in the inserted string")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(0, in, 3);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
    }
    SECTION("With single iterator")
    {
        SECTION("Bad start position")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(str.End() + 1, 'a', 2);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Memory allocation failed")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            const auto result = str.Insert(str.Begin(), 'a', StringUtf8::k_sso_capacity * 4);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
        }
        SECTION("Insert at beginning")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(str.Begin(), 'a', 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "aaHello there");
            REQUIRE(result.GetValue() == str.Begin());
        }
        SECTION("Insert in the middle")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(str.Begin() + 5, 'a', 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Helloaa there");
            REQUIRE(result.GetValue() == str.Begin() + 5);
        }
        SECTION("Insert at the end")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(str.End(), 'a', 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello thereaa");
            REQUIRE(result.GetValue() == str.End() - 2);
        }
    }
    SECTION("With single const iterator")
    {
        SECTION("Bad start position")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(str.ConstEnd() + 1, 'a', 2);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Memory allocation failed")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            const auto result = str.Insert(str.ConstBegin(), 'a', StringUtf8::k_sso_capacity * 4);
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
        }
        SECTION("Insert at beginning")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(str.ConstBegin(), 'a', 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "aaHello there");
            REQUIRE(result.GetValue() == str.Begin());
        }
        SECTION("Insert in the middle")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(str.ConstBegin() + 5, 'a', 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Helloaa there");
            REQUIRE(result.GetValue() == str.Begin() + 5);
        }
        SECTION("Insert at the end")
        {
            StringUtf8 str("Hello there");
            auto result = str.Insert(str.ConstEnd(), 'a', 2);
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello thereaa");
            REQUIRE(result.GetValue() == str.End() - 2);
        }
    }
    SECTION("With other iterator range")
    {
        SECTION("Bad start position")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(str.End() + 1, in.Begin(), in.End());
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Invalid input range")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(str.Begin(), in.End(), in.Begin());
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::InvalidArgument);
        }
        SECTION("Memory allocation failed")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            StringUtf8 in = StringUtf8::Create(StringUtf8::k_sso_capacity * 4, 'a').GetValue();
            const auto result = str.Insert(str.Begin(), in.Begin(), in.End());
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
        }
        SECTION("Count is zero")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(str.Begin(), in.Begin(), in.Begin());
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello there");
            REQUIRE(result.GetValue() == str.Begin());
        }
        SECTION("Insert at the beginning")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(str.Begin(), in.Begin(), in.End());
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "aaHello there");
            REQUIRE(result.GetValue() == str.Begin());
        }
        SECTION("Insert in the middle")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(str.Begin() + 5, in.Begin(), in.End());
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Helloaa there");
            REQUIRE(result.GetValue() == str.Begin() + 5);
        }
        SECTION("Insert at the end")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(str.End(), in.Begin(), in.End());
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello thereaa");
            REQUIRE(result.GetValue() == str.End() - 2);
        }
    }
    SECTION("With const iterator start and other iterator range")
    {
        SECTION("Bad start position")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(str.ConstEnd() + 1, in.Begin(), in.End());
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        }
        SECTION("Invalid input range")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(str.ConstBegin(), in.End(), in.Begin());
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::InvalidArgument);
        }
        SECTION("Memory allocation failed")
        {
            NullAllocator null_allocator;
            StringUtf8 str(&null_allocator);
            StringUtf8 in = StringUtf8::Create(StringUtf8::k_sso_capacity * 4, 'a').GetValue();
            const auto result = str.Insert(str.ConstBegin(), in.Begin(), in.End());
            REQUIRE(result.HasValue() == false);
            REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
        }
        SECTION("Count is zero")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(str.ConstBegin(), in.Begin(), in.Begin());
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello there");
            REQUIRE(result.GetValue() == str.Begin());
        }
        SECTION("Insert at the beginning")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(str.ConstBegin(), in.Begin(), in.End());
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "aaHello there");
            REQUIRE(result.GetValue() == str.Begin());
        }
        SECTION("Insert in the middle")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(str.ConstBegin() + 5, in.Begin(), in.End());
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Helloaa there");
            REQUIRE(result.GetValue() == str.Begin() + 5);
        }
        SECTION("Insert at the end")
        {
            StringUtf8 str("Hello there");
            StringUtf8 in("aa");
            auto result = str.Insert(str.ConstEnd(), in.Begin(), in.End());
            REQUIRE(result.HasValue() == true);
            REQUIRE(str == "Hello thereaa");
            REQUIRE(result.GetValue() == str.End() - 2);
        }
    }
}

TEST_CASE("String length", "[String]")
{
    SECTION("Null string")
    {
        const char* str = nullptr;
        REQUIRE(Opal::GetStringLength(str) == 0);
    }
    SECTION("Empty string")
    {
        const char* str = "";
        REQUIRE(Opal::GetStringLength(str) == 0);
    }
    SECTION("Non-empty string")
    {
        const char* str = "Hello there";
        REQUIRE(Opal::GetStringLength(str) == 11);
    }
}

TEST_CASE("String key in map", "[String]")
{
    Opal::HashMap<Opal::StringUtf8, uint64_t> map;
    REQUIRE(map.Insert("Hello", 1) == ErrorCode::Success);
    REQUIRE(map.Insert("there", 2) == ErrorCode::Success);

    REQUIRE(map.Find("Hello").GetValue() == 1);
    REQUIRE(map.Find("there").GetValue() == 2);
}

TEST_CASE("StartsWith", "[String]")
{
    const StringUtf8 str("Hello there");
    const StringUtf8 prefix("Hello");
    const StringUtf8 prefix_empty;
    REQUIRE(Opal::StartsWith(str, prefix));
    REQUIRE(Opal::StartsWith(str, prefix_empty));
    REQUIRE(Opal::StartsWith<StringUtf8>(str, "Hell"));
    REQUIRE(Opal::StartsWith<StringUtf8>(str, ""));
    REQUIRE(!Opal::StartsWith<StringUtf8>(str, "Hello there friends"));
}

TEST_CASE("EndsWith", "[String]")
{
    const StringUtf8 str("Hello there");
    const StringUtf8 suffix("there");
    const StringUtf8 suffix_empty;
    REQUIRE(Opal::EndsWith(str, suffix));
    REQUIRE(Opal::EndsWith(str, suffix_empty));
    REQUIRE(Opal::EndsWith<StringUtf8>(str, "re"));
    REQUIRE(Opal::EndsWith<StringUtf8>(str, ""));
    REQUIRE(!Opal::EndsWith<StringUtf8>(str, "Hello there friends"));
}

TEST_CASE("Split", "[String]")
{
    const StringUtf8 str("Hello there");
    const StringUtf8 delimiter(" ");
    {
        const Optional<SplitParts<StringUtf8>> parts = Opal::Split(str, delimiter).GetValue();
        REQUIRE(parts.HasValue());
        REQUIRE(parts->before == "Hello");
        REQUIRE(parts->after == "there");
    }
    {
        const Optional<SplitParts<StringUtf8>> parts = Opal::Split<StringUtf8>(str, " ").GetValue();
        REQUIRE(parts.HasValue());
        REQUIRE(parts->before == "Hello");
        REQUIRE(parts->after == "there");
    }
    REQUIRE_FALSE(Opal::Split<StringUtf8>(str, "m").GetValue().HasValue());
    REQUIRE_FALSE(Opal::Split<StringUtf8>(StringUtf8(""), "m").GetValue().HasValue());
    REQUIRE_FALSE(Opal::Split<StringUtf8>(StringUtf8(""), "").GetValue().HasValue());
    REQUIRE_FALSE(Opal::Split<StringUtf8>(str, "").GetValue().HasValue());
}

TEST_CASE("Split on a multi code unit delimiter", "[String]")
{
    SECTION("Delimiter in the middle")
    {
        const Optional<SplitParts<StringUtf8>> parts = Opal::Split<StringUtf8>(StringUtf8("a::b"), "::").GetValue();
        REQUIRE(parts.HasValue());
        REQUIRE(parts->before == "a");
        REQUIRE(parts->after == "b");
    }
    SECTION("Delimiter at the end")
    {
        const Optional<SplitParts<StringUtf8>> parts = Opal::Split<StringUtf8>(StringUtf8("a::"), "::").GetValue();
        REQUIRE(parts.HasValue());
        REQUIRE(parts->before == "a");
        REQUIRE(parts->after == "");
    }
    SECTION("Only the first occurrence splits")
    {
        const Optional<SplitParts<StringUtf8>> parts = Opal::Split<StringUtf8>(StringUtf8("a::b::c"), "::").GetValue();
        REQUIRE(parts.HasValue());
        REQUIRE(parts->before == "a");
        REQUIRE(parts->after == "b::c");
    }
}

TEST_CASE("ReverseCodeUnits", "[String]")
{
    SECTION("Normal case")
    {
        StringUtf8 str("Hello there");
        REQUIRE_NOTHROW(str.ReverseCodeUnits());
        REQUIRE(str == "ereht olleH");
    }
    SECTION("Empty case")
    {
        StringUtf8 empty;
        REQUIRE_NOTHROW(empty.ReverseCodeUnits());
        REQUIRE(empty == "");
    }
    SECTION("Reverse substring")
    {
        StringUtf8 str("Hello there");
        REQUIRE_NOTHROW(str.ReverseCodeUnits(str.begin() + 6, str.end()));
        REQUIRE(str == "Hello ereht");
    }
    SECTION("Reverse even number of characters")
    {
        StringUtf8 str("cube");
        REQUIRE_NOTHROW(str.ReverseCodeUnits());
        REQUIRE(str == "ebuc");
    }
}

TEST_CASE("Make string from i64", "[String]")
{
    SECTION("Binary")
    {
        StringUtf8 str = NumberToString(5ll, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "101");
        str = NumberToString(-5ll, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "1111111111111111111111111111111111111111111111111111111111111011");
        str = NumberToString(12345678ll, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "101111000110000101001110");
        str = NumberToString(-12345678ll, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "1111111111111111111111111111111111111111010000111001111010110010");
        str = NumberToString(std::numeric_limits<i64>::min(), NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "1000000000000000000000000000000000000000000000000000000000000000");
        str = NumberToString(std::numeric_limits<i64>::max(), NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "111111111111111111111111111111111111111111111111111111111111111");
        str = NumberToString(0ll, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "0");
        str = NumberToString(-0ll, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "0");
    }
    SECTION("Octal")
    {
        StringUtf8 str = NumberToString(5ll, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "5");
        str = NumberToString(-5ll, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "1777777777777777777773");
        str = NumberToString(12345678ll, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "57060516");
        str = NumberToString(-12345678ll, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "1777777777777720717262");
        str = NumberToString(std::numeric_limits<i64>::min(), NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "1000000000000000000000");
        str = NumberToString(std::numeric_limits<i64>::max(), NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "777777777777777777777");
        str = NumberToString(0ll, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "0");
        str = NumberToString(-0ll, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "0");
    }
    SECTION("Decimal")
    {
        StringUtf8 str = NumberToString(5ll).GetValue();
        REQUIRE(str == "5");
        str = NumberToString(-5ll).GetValue();
        REQUIRE(str == "-5");
        str = NumberToString(12345678ll).GetValue();
        REQUIRE(str == "12345678");
        str = NumberToString(-12345678ll).GetValue();
        REQUIRE(str == "-12345678");
        str = NumberToString(std::numeric_limits<i64>::min()).GetValue();
        REQUIRE(str == "-9223372036854775808");
        str = NumberToString(std::numeric_limits<i64>::max()).GetValue();
        REQUIRE(str == "9223372036854775807");
        str = NumberToString(0ll).GetValue();
        REQUIRE(str == "0");
        str = NumberToString(-0ll).GetValue();
        REQUIRE(str == "0");
    }
    SECTION("Hexadecimal")
    {
        StringUtf8 str = NumberToString(5ll, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "5");
        str = NumberToString<i64>(-5ll, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "FFFFFFFFFFFFFFFB");
        str = NumberToString(12345678ll, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "BC614E");
        str = NumberToString(-12345678ll, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "FFFFFFFFFF439EB2");
        str = NumberToString(std::numeric_limits<i64>::min(), NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "8000000000000000");
        str = NumberToString(std::numeric_limits<i64>::max(), NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "7FFFFFFFFFFFFFFF");
        str = NumberToString(0ll, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "0");
        str = NumberToString(-0ll, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "0");
    }
}

TEST_CASE("Make string from i32", "[String]")
{
    SECTION("Binary")
    {
        StringUtf8 str = NumberToString(5, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "101");
        str = NumberToString(-5, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "11111111111111111111111111111011");
        str = NumberToString(12345678, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "101111000110000101001110");
        str = NumberToString(-12345678, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "11111111010000111001111010110010");
        str = NumberToString(std::numeric_limits<i32>::min(), NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "10000000000000000000000000000000");
        str = NumberToString(std::numeric_limits<i32>::max(), NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "1111111111111111111111111111111");
        str = NumberToString(0, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "0");
        str = NumberToString(-0, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "0");
    }
    SECTION("Octal")
    {
        StringUtf8 str = NumberToString(5, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "5");
        str = NumberToString(-5, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "37777777773");
        str = NumberToString(12345678, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "57060516");
        str = NumberToString(-12345678, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "37720717262");
        str = NumberToString(std::numeric_limits<i32>::min(), NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "20000000000");
        str = NumberToString(std::numeric_limits<i32>::max(), NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "17777777777");
        str = NumberToString(0, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "0");
        str = NumberToString(-0, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "0");
    }
    SECTION("Decimal")
    {
        StringUtf8 str = NumberToString(5).GetValue();
        REQUIRE(str == "5");
        str = NumberToString(-5).GetValue();
        REQUIRE(str == "-5");
        str = NumberToString(12345678).GetValue();
        REQUIRE(str == "12345678");
        str = NumberToString(-12345678).GetValue();
        REQUIRE(str == "-12345678");
        str = NumberToString(std::numeric_limits<i32>::min()).GetValue();
        REQUIRE(str == "-2147483648");
        str = NumberToString(std::numeric_limits<i32>::max()).GetValue();
        REQUIRE(str == "2147483647");
        str = NumberToString(0).GetValue();
        REQUIRE(str == "0");
        str = NumberToString(-0).GetValue();
        REQUIRE(str == "0");
    }
    SECTION("Hexadecimal")
    {
        StringUtf8 str = NumberToString(5, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "5");
        str = NumberToString(-5, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "FFFFFFFB");
        str = NumberToString(12345678, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "BC614E");
        str = NumberToString(-12345678, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "FF439EB2");
        str = NumberToString(std::numeric_limits<i32>::min(), NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "80000000");
        str = NumberToString(std::numeric_limits<i32>::max(), NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "7FFFFFFF");
        str = NumberToString(0, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "0");
        str = NumberToString(-0, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "0");
    }
}

TEST_CASE("Make string from u64", "[String]")
{
    SECTION("Binary")
    {
        StringUtf8 str = NumberToString(5ull, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "101");
        str = NumberToString(12345678ull, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "101111000110000101001110");
        str = NumberToString(std::numeric_limits<u64>::max(), NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "1111111111111111111111111111111111111111111111111111111111111111");
        str = NumberToString(0ull, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "0");
    }
    SECTION("Octal")
    {
        StringUtf8 str = NumberToString(5ull, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "5");
        str = NumberToString(12345678ull, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "57060516");
        str = NumberToString(std::numeric_limits<u64>::max(), NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "1777777777777777777777");
        str = NumberToString(0ull, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "0");
    }
    SECTION("Decimal")
    {
        StringUtf8 str = NumberToString(5ull).GetValue();
        REQUIRE(str == "5");
        str = NumberToString(12345678ull).GetValue();
        REQUIRE(str == "12345678");
        str = NumberToString(std::numeric_limits<u64>::max()).GetValue();
        REQUIRE(str == "18446744073709551615");
        str = NumberToString(0ull).GetValue();
        REQUIRE(str == "0");
    }
    SECTION("Hexadecimal")
    {
        StringUtf8 str = NumberToString(5ull, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "5");
        str = NumberToString(12345678ull, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "BC614E");
        str = NumberToString(std::numeric_limits<u64>::max(), NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "FFFFFFFFFFFFFFFF");
        str = NumberToString(0ull, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "0");
    }
}

TEST_CASE("Make string from u32", "[String]")
{
    SECTION("Binary")
    {
        StringUtf8 str = NumberToString(5u, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "101");
        str = NumberToString(12345678u, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "101111000110000101001110");
        str = NumberToString(std::numeric_limits<u32>::max(), NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "11111111111111111111111111111111");
        str = NumberToString(0u, NumberSystemBase::Binary).GetValue();
        REQUIRE(str == "0");
    }
    SECTION("Octal")
    {
        StringUtf8 str = NumberToString(5u, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "5");
        str = NumberToString(12345678u, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "57060516");
        str = NumberToString(std::numeric_limits<u32>::max(), NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "37777777777");
        str = NumberToString(0u, NumberSystemBase::Octal).GetValue();
        REQUIRE(str == "0");
    }
    SECTION("Decimal")
    {
        StringUtf8 str = NumberToString(5u).GetValue();
        REQUIRE(str == "5");
        str = NumberToString(12345678u).GetValue();
        REQUIRE(str == "12345678");
        str = NumberToString(std::numeric_limits<u32>::max()).GetValue();
        REQUIRE(str == "4294967295");
        str = NumberToString(0u).GetValue();
        REQUIRE(str == "0");
    }
    SECTION("Hexadecimal")
    {
        StringUtf8 str = NumberToString(5u, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "5");
        str = NumberToString(12345678u, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "BC614E");
        str = NumberToString(std::numeric_limits<u32>::max(), NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "FFFFFFFF");
        str = NumberToString(0u, NumberSystemBase::Hexadecimal).GetValue();
        REQUIRE(str == "0");
    }
}

TEST_CASE("Make string from floating point", "[String]")
{
    SECTION("32 bit")
    {
        const f32 val = 2.33f;
        REQUIRE(NumberToString(val).GetValue() == "2.330000");
        REQUIRE(NumberToString(val, 1).GetValue() == "2.3");
        REQUIRE(NumberToString(val, 0).GetValue() == "2");
    }
    SECTION("64 bit")
    {
        const f64 val = 2.33;
        REQUIRE(NumberToString(val).GetValue() == "2.330000");
        REQUIRE(NumberToString(val, 1).GetValue() == "2.3");
        REQUIRE(NumberToString(val, 0).GetValue() == "2");
    }
    SECTION("Negative and zero")
    {
        REQUIRE(NumberToString(-2.5, 2).GetValue() == "-2.50");
        REQUIRE(NumberToString(0.0).GetValue() == "0.000000");
        REQUIRE(NumberToString(0.0, 0).GetValue() == "0");
    }
    SECTION("Any negative count of decimals means six")
    {
        REQUIRE(NumberToString(1.5, -7).GetValue() == "1.500000");
    }
    SECTION("Value with more digits than a small buffer holds")
    {
        const StringUtf8 text = NumberToString(1e300, 2).GetValue();
        REQUIRE(text.GetSize() == 304);
        REQUIRE(*text[0] == '1');
        REQUIRE(EndsWith(text, ".00"));
    }
    SECTION("Largest value")
    {
        const StringUtf8 text = NumberToString(std::numeric_limits<f64>::max()).GetValue();
        REQUIRE(text.GetSize() == 316);
        REQUIRE(StartsWith(text, "17976931348623157"));
        REQUIRE(EndsWith(text, ".000000"));
    }
    SECTION("More decimals than a small buffer holds")
    {
        const StringUtf8 text = NumberToString(0.5, 500).GetValue();
        REQUIRE(text.GetSize() == 502);
        REQUIRE(StartsWith(text, "0.5000"));
    }
    SECTION("Values that are not finite")
    {
        REQUIRE(NumberToString(std::numeric_limits<f64>::infinity()).GetValue() == "inf");
        REQUIRE(NumberToString(-std::numeric_limits<f64>::infinity()).GetValue() == "-inf");
        REQUIRE(NumberToString(std::numeric_limits<f64>::quiet_NaN()).GetValue() == "nan");
        REQUIRE(NumberToString(std::numeric_limits<f32>::infinity()).GetValue() == "inf");
    }
}

namespace
{

template <typename T, typename Text>
bool ParsesTo(const Text& text, T expected, i32 base = 10)
{
    const Expected<T, ErrorCode> result = StringToNumber<T>(text, base);
    return result.HasValue() && result.GetValue() == expected;
}

template <typename T, typename Text>
ErrorCode ParseError(const Text& text, i32 base = 10)
{
    return StringToNumber<T>(text, base).GetErrorOr(ErrorCode::Success);
}

template <typename T, typename Text>
bool ParsesToFloat(const Text& text, T expected)
{
    const Expected<T, ErrorCode> result = StringToNumber<T>(text);
    return result.HasValue() && result.GetValue() == expected;
}

template <typename T, typename Text>
ErrorCode ParseFloatError(const Text& text)
{
    return StringToNumber<T>(text).GetErrorOr(ErrorCode::Success);
}

}  // namespace

TEST_CASE("StringToNumber takes the range of a character type from its sign", "[String]")
{
    REQUIRE(ParsesTo<char16>("40000", static_cast<char16>(40000)));
    REQUIRE(ParsesTo<char16>("65535", static_cast<char16>(65535)));
    REQUIRE(ParseError<char16>("65536") == ErrorCode::OutOfBounds);
    REQUIRE(ParseError<char16>("-1") == ErrorCode::OutOfBounds);
    REQUIRE(ParsesTo<uchar32>("4294967295", static_cast<uchar32>(4294967295u)));
    REQUIRE(ParseError<uchar32>("-1") == ErrorCode::OutOfBounds);
}

TEST_CASE("StringToNumber signed", "[String]")
{
    REQUIRE(ParsesTo<i32>("-5", -5));
    REQUIRE(ParsesTo<i32>("+5", 5));
    REQUIRE(ParsesTo<i32>("0343", 343));
    REQUIRE(ParsesTo<i64>("2147483648", 2147483648LL));
    REQUIRE(ParsesTo<i16>("255", 255));
    REQUIRE(ParsesTo<i8>("127", 127));
    REQUIRE(ParsesTo<i32>("0", 0));
    REQUIRE(ParsesTo<i32>("-0", 0));
}

TEST_CASE("StringToNumber unsigned", "[String]")
{
    REQUIRE(ParsesTo<u32>("5", 5));
    REQUIRE(ParsesTo<u32>("0xFF", 255, 0));
    REQUIRE(ParsesTo<u32>("0Xff", 255, 0));
    REQUIRE(ParsesTo<u64>("4294967296", 4294967296ULL));
    REQUIRE(ParsesTo<u16>("65535", 65535));
    REQUIRE(ParsesTo<u8>("200", 200));
    REQUIRE(ParsesTo<u32>("-0", 0));
}

TEST_CASE("StringToNumber with explicit base", "[String]")
{
    REQUIRE(ParsesTo<u32>("FF", 255, 16));
    REQUIRE(ParsesTo<u32>("0xFF", 255, 16));
    REQUIRE(ParsesTo<u32>("11111111", 255, 2));
    REQUIRE(ParsesTo<u32>("377", 255, 8));
    REQUIRE(ParsesTo<i32>("-10", -10, 10));
    REQUIRE(ParsesTo<i32>("010", 10, 10));
    REQUIRE(ParsesTo<u32>("zz", 1295, 36));
}

TEST_CASE("StringToNumber reads decimal unless given a base", "[String]")
{
    SECTION("Without a base the text is decimal")
    {
        REQUIRE(StringToNumber<u32>("0343").GetValue() == 343);
        REQUIRE(StringToNumber<u32>(StringViewUtf8("010")).GetValue() == 10);
        REQUIRE(StringToNumber<u32>("0xFF").GetError() == ErrorCode::InvalidArgument);
    }
    SECTION("Base 0 takes the base from the text")
    {
        REQUIRE(ParsesTo<u32>("0343", 227, 0));
        REQUIRE(ParsesTo<u32>("0xFF", 255, 0));
        REQUIRE(ParsesTo<u32>("343", 343, 0));
    }
}

TEST_CASE("StringToNumber with StringUtf8", "[String]")
{
    const StringUtf8 negative("-5");
    const StringUtf8 octal("0343");
    const StringUtf8 hex("0xFF");
    const StringUtf8 large("4294967296");
    REQUIRE(ParsesTo<i32>(negative, -5));
    REQUIRE(ParsesTo<i32>(octal, 227, 0));
    REQUIRE(ParsesTo<u32>(hex, 255, 0));
    REQUIRE(ParsesTo<u64>(large, 4294967296ULL));
    REQUIRE(ParsesTo<u32>(StringUtf8("FF"), 255, 16));
}

TEST_CASE("StringToNumber with StringViewUtf8", "[String]")
{
    const StringUtf8 source("-5 0343 0xFF 4294967296");
    const StringViewUtf8 negative(*source, 2);
    const StringViewUtf8 octal(*source + 3, 4);
    const StringViewUtf8 hex(*source + 8, 4);
    const StringViewUtf8 large(*source + 13, 10);
    REQUIRE(ParsesTo<i32>(negative, -5));
    REQUIRE(ParsesTo<i32>(octal, 227, 0));
    REQUIRE(ParsesTo<u32>(hex, 255, 0));
    REQUIRE(ParsesTo<u64>(large, 4294967296ULL));
}

TEST_CASE("StringToNumber stops at the end of a view", "[String]")
{
    SECTION("Digits right after the view are not read")
    {
        const StringUtf8 source("12345");
        const StringViewUtf8 view(*source, 2);
        REQUIRE(ParsesTo<i32>(view, 12));
    }
    SECTION("Long run of leading zeros")
    {
        StringUtf8 source = StringUtf8::Create(200, '0').GetValue();
        REQUIRE(source.Append("42") == ErrorCode::Success);
        REQUIRE(ParsesTo<u64>(StringViewUtf8(*source, 201), 4, 10));
        REQUIRE(ParsesTo<u64>(source, 42, 10));
    }
    SECTION("View over a buffer with no null terminator")
    {
        const char8 raw[] = {'1', '2', '3'};
        const StringViewUtf8 view(raw, 3);
        REQUIRE(ParsesTo<i32>(view, 123));
    }
}

TEST_CASE("StringToNumber at the limits of the type", "[String]")
{
    SECTION("Largest and smallest values")
    {
        REQUIRE(ParsesTo<i8>("-128", std::numeric_limits<i8>::min()));
        REQUIRE(ParsesTo<i8>("127", std::numeric_limits<i8>::max()));
        REQUIRE(ParsesTo<u8>("255", std::numeric_limits<u8>::max()));
        REQUIRE(ParsesTo<i32>("-2147483648", std::numeric_limits<i32>::min()));
        REQUIRE(ParsesTo<i32>("2147483647", std::numeric_limits<i32>::max()));
        REQUIRE(ParsesTo<i64>("-9223372036854775808", std::numeric_limits<i64>::min()));
        REQUIRE(ParsesTo<i64>("9223372036854775807", std::numeric_limits<i64>::max()));
        REQUIRE(ParsesTo<u64>("18446744073709551615", std::numeric_limits<u64>::max()));
        REQUIRE(ParsesTo<u64>("0xFFFFFFFFFFFFFFFF", std::numeric_limits<u64>::max(), 0));
    }
    SECTION("One past the limits")
    {
        REQUIRE(ParseError<i8>("128") == ErrorCode::OutOfBounds);
        REQUIRE(ParseError<i8>("-129") == ErrorCode::OutOfBounds);
        REQUIRE(ParseError<u8>("256") == ErrorCode::OutOfBounds);
        REQUIRE(ParseError<u8>("300") == ErrorCode::OutOfBounds);
        REQUIRE(ParseError<i32>("2147483648") == ErrorCode::OutOfBounds);
        REQUIRE(ParseError<i32>("-2147483649") == ErrorCode::OutOfBounds);
        REQUIRE(ParseError<i64>("9223372036854775808") == ErrorCode::OutOfBounds);
        REQUIRE(ParseError<i64>("-9223372036854775809") == ErrorCode::OutOfBounds);
        REQUIRE(ParseError<u64>("18446744073709551616") == ErrorCode::OutOfBounds);
        REQUIRE(ParseError<u64>("99999999999999999999999999") == ErrorCode::OutOfBounds);
    }
    SECTION("Negative number for an unsigned type")
    {
        REQUIRE(ParseError<u32>("-1") == ErrorCode::OutOfBounds);
        REQUIRE(ParseError<u64>("-18446744073709551615") == ErrorCode::OutOfBounds);
    }
}

TEST_CASE("StringToNumber rejects text that is not a number", "[String]")
{
    SECTION("Nothing to read")
    {
        REQUIRE(ParseError<i32>("") == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<i32>(StringViewUtf8()) == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<i32>(static_cast<const char8*>(nullptr)) == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<i32>("-") == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<i32>("+") == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<u32>("0x", 0) == ErrorCode::InvalidArgument);
    }
    SECTION("Not digits")
    {
        REQUIRE(ParseError<i32>("abc") == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<i32>("--5") == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<i32>("+-5") == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<i32>("1.5") == ErrorCode::InvalidArgument);
    }
    SECTION("Something after the number")
    {
        REQUIRE(ParseError<i32>("12abc") == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<i32>("12 ") == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<u64>("99999999999999999999999999x") == ErrorCode::InvalidArgument);
    }
    SECTION("Space before the number")
    {
        REQUIRE(ParseError<i32>(" 12") == ErrorCode::InvalidArgument);
    }
    SECTION("Digit the base does not have")
    {
        REQUIRE(ParseError<u32>("12", 2) == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<u32>("08", 0) == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<u32>("FF", 10) == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<u32>("0xFF", 10) == ErrorCode::InvalidArgument);
    }
    SECTION("Base that does not exist")
    {
        REQUIRE(ParseError<u32>("1", 1) == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<u32>("1", 37) == ErrorCode::InvalidArgument);
        REQUIRE(ParseError<u32>("1", -10) == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("StringToNumber floating point", "[String]")
{
    SECTION("Plain numbers")
    {
        REQUIRE(ParsesToFloat<f64>("2.5", 2.5));
        REQUIRE(ParsesToFloat<f64>("-2.5", -2.5));
        REQUIRE(ParsesToFloat<f64>("+2.5", 2.5));
        REQUIRE(ParsesToFloat<f64>("42", 42.0));
        REQUIRE(ParsesToFloat<f64>("0", 0.0));
        REQUIRE(ParsesToFloat<f64>(".5", 0.5));
        REQUIRE(ParsesToFloat<f64>("5.", 5.0));
        REQUIRE(ParsesToFloat<f32>("2.5", 2.5f));
        REQUIRE(ParsesToFloat<f32>("0.1", 0.1f));
        REQUIRE(ParsesToFloat<f64>("0.1", 0.1));
    }
    SECTION("Exponents")
    {
        REQUIRE(ParsesToFloat<f64>("1e3", 1000.0));
        REQUIRE(ParsesToFloat<f64>("1E3", 1000.0));
        REQUIRE(ParsesToFloat<f64>("1.5e+2", 150.0));
        REQUIRE(ParsesToFloat<f64>("25e-2", 0.25));
        REQUIRE(ParsesToFloat<f64>("1e308", 1e308));
    }
    SECTION("String and view")
    {
        const StringUtf8 source("2.5 and more");
        REQUIRE(ParsesToFloat<f64>(StringUtf8("2.5"), 2.5));
        REQUIRE(ParsesToFloat<f64>(StringViewUtf8(*source, 3), 2.5));
        REQUIRE(ParsesToFloat<f64>(StringViewUtf8(*source, 1), 2.0));
    }
    SECTION("Values that are not finite")
    {
        REQUIRE(ParsesToFloat<f64>("inf", std::numeric_limits<f64>::infinity()));
        REQUIRE(ParsesToFloat<f64>("-inf", -std::numeric_limits<f64>::infinity()));
        const Expected<f64, ErrorCode> not_a_number = StringToNumber<f64>("nan");
        REQUIRE(not_a_number.HasValue());
        REQUIRE(std::isnan(not_a_number.GetValue()));
    }
    SECTION("What NumberToString writes reads back")
    {
        REQUIRE(ParsesToFloat<f64>(NumberToString(2.25, 2).GetValue(), 2.25));
        REQUIRE(ParsesToFloat<f64>(NumberToString(-1e300, 0).GetValue(), -1e300));
        REQUIRE(ParsesToFloat<f64>(NumberToString(std::numeric_limits<f64>::infinity()).GetValue(), std::numeric_limits<f64>::infinity()));
    }
    SECTION("Too large or too small for the type")
    {
        REQUIRE(ParseFloatError<f64>("1e400") == ErrorCode::OutOfBounds);
        REQUIRE(ParseFloatError<f64>("-1e400") == ErrorCode::OutOfBounds);
        REQUIRE(ParseFloatError<f64>("1e-400") == ErrorCode::OutOfBounds);
        REQUIRE(ParseFloatError<f32>("1e40") == ErrorCode::OutOfBounds);
        REQUIRE(ParsesToFloat<f64>("1e40", 1e40));
    }
    SECTION("Text that is not a number")
    {
        REQUIRE(ParseFloatError<f64>("") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>(static_cast<const char8*>(nullptr)) == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>("-") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>(".") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>("abc") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>("1.5abc") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>(" 1.5") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>("1.5 ") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>("1e") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>("1e+") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>("1.2.3") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>("1,5") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>("0x10") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>("infinity") == ErrorCode::InvalidArgument);
        REQUIRE(ParseFloatError<f64>("INF") == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("Iterator range constructor", "[String]")
{
    SECTION("Short string")
    {
        const char ref[] = "Hello there";
        StringUtf8 str = StringUtf8::Create(ref + 0, ref + 11).GetValue();
        REQUIRE(str.GetSize() == 11);
        REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
        REQUIRE(strcmp(ref, str.GetData()) == 0);
    }
    SECTION("Short string with allocator")
    {
        MallocAllocator da;
        const char ref[] = "Hello there";
        StringUtf8 str = StringUtf8::Create(ref + 0, ref + 11, &da).GetValue();
        REQUIRE(str.GetSize() == 11);
        REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
        REQUIRE(strcmp(ref, str.GetData()) == 0);
    }
    SECTION("Long string")
    {
        const char ref[] = "Hello there and then some more";
        StringUtf8 str = StringUtf8::Create(ref + 0, ref + 30).GetValue();
        REQUIRE(str.GetSize() == 30);
        REQUIRE(str.GetCapacity() == 31);
        REQUIRE(strcmp(ref, str.GetData()) == 0);
    }
    SECTION("Empty range")
    {
        const char ref[] = "Hello";
        StringUtf8 str = StringUtf8::Create(ref + 0, ref + 0).GetValue();
        REQUIRE(str.GetSize() == 0);
        REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
    }
    SECTION("From string iterators")
    {
        StringUtf8 source("Hello there");
        StringUtf8 str = StringUtf8::Create(source.begin(), source.end()).GetValue();
        REQUIRE(str.GetSize() == 11);
        REQUIRE(str == source);
    }
    SECTION("Partial range from string iterators")
    {
        StringUtf8 source("Hello there");
        StringUtf8 str = StringUtf8::Create(source.begin(), source.begin() + 5).GetValue();
        REQUIRE(str.GetSize() == 5);
        REQUIRE(str == "Hello");
    }
}

TEST_CASE("IsEmpty and empty", "[String]")
{
    SECTION("Default constructed")
    {
        StringUtf8 str;
        REQUIRE(str.IsEmpty());
        REQUIRE(str.empty());
    }
    SECTION("Non-empty short string")
    {
        StringUtf8 str("Hello");
        REQUIRE(!str.IsEmpty());
        REQUIRE(!str.empty());
    }
    SECTION("Non-empty long string")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        REQUIRE(!str.IsEmpty());
        REQUIRE(!str.empty());
    }
    SECTION("After clearing via Resize")
    {
        StringUtf8 str("Hello there");
        REQUIRE(str.Resize(0) == ErrorCode::Success);
        REQUIRE(str.IsEmpty());
        REQUIRE(str.empty());
    }
    SECTION("After move")
    {
        StringUtf8 str("Hello there");
        StringUtf8 other(Move(str));
        REQUIRE(str.IsEmpty());
        REQUIRE(str.empty());
        REQUIRE(!other.IsEmpty());
        REQUIRE(!other.empty());
    }
}

TEST_CASE("TruncateAtNull", "[String]")
{
    SECTION("Short string")
    {
        StringUtf8 str("Hello there");
        REQUIRE(str.Resize(5) == ErrorCode::Success);
        str.TruncateAtNull();
        REQUIRE(str.GetSize() == 5);
        REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
        REQUIRE(str == "Hello");
    }
    SECTION("Long string with extra capacity")
    {
        StringUtf8 str = StringUtf8::Create(200, 0).GetValue();
        REQUIRE(str.GetSize() == 200);
        str.TruncateAtNull();
        REQUIRE(str.GetSize() == 0);
    }
    SECTION("Long string data preserved")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        str.TruncateAtNull();
        REQUIRE(str.GetSize() == 30);
        REQUIRE(str == "Hello there and then some more");
    }
    SECTION("Long string resized smaller")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        REQUIRE(str.Resize(5) == ErrorCode::Success);
        str.TruncateAtNull();
        REQUIRE(str.GetSize() == 5);
        REQUIRE(str == "Hello");
    }
    SECTION("Empty string")
    {
        StringUtf8 str;
        str.TruncateAtNull();
        REQUIRE(str.GetSize() == 0);
        REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
    }
}

TEST_CASE("StripAsciiWhitespace", "[String]")
{
    SECTION("No whitespace")
    {
        StringUtf8 str("Hello");
        str.StripAsciiWhitespace();
        REQUIRE(str == "Hello");
        REQUIRE(str.GetSize() == 5);
    }
    SECTION("Leading spaces")
    {
        StringUtf8 str("   Hello");
        str.StripAsciiWhitespace();
        REQUIRE(str == "Hello");
    }
    SECTION("Trailing spaces")
    {
        StringUtf8 str("Hello   ");
        str.StripAsciiWhitespace();
        REQUIRE(str == "Hello");
    }
    SECTION("Both sides spaces")
    {
        StringUtf8 str("  Hello  ");
        str.StripAsciiWhitespace();
        REQUIRE(str == "Hello");
    }
    SECTION("Tabs")
    {
        StringUtf8 str("\tHello\t");
        str.StripAsciiWhitespace();
        REQUIRE(str == "Hello");
    }
    SECTION("Newlines")
    {
        StringUtf8 str("\nHello\n");
        str.StripAsciiWhitespace();
        REQUIRE(str == "Hello");
    }
    SECTION("Carriage returns")
    {
        StringUtf8 str("\rHello\r");
        str.StripAsciiWhitespace();
        REQUIRE(str == "Hello");
    }
    SECTION("Mixed whitespace")
    {
        StringUtf8 str(" \t\r\nHello world\n\r\t ");
        str.StripAsciiWhitespace();
        REQUIRE(str == "Hello world");
    }
    SECTION("All whitespace")
    {
        StringUtf8 str(" \t\n\r ");
        str.StripAsciiWhitespace();
        REQUIRE(str.GetSize() == 0);
        REQUIRE(str.IsEmpty());
    }
    SECTION("Empty string")
    {
        StringUtf8 str;
        str.StripAsciiWhitespace();
        REQUIRE(str.GetSize() == 0);
    }
    SECTION("Whitespace in the middle preserved")
    {
        StringUtf8 str("  Hello\tthere\nfriend  ");
        str.StripAsciiWhitespace();
        REQUIRE(str == "Hello\tthere\nfriend");
    }
    SECTION("Long string")
    {
        StringUtf8 str = StringUtf8::Create("\n\r  Hello there and then some more  \r\n").GetValue();
        str.StripAsciiWhitespace();
        REQUIRE(str == "Hello there and then some more");
    }
    SECTION("Single character")
    {
        StringUtf8 str(" A ");
        str.StripAsciiWhitespace();
        REQUIRE(str == "A");
    }
    SECTION("Whitespace outside ASCII is kept")
    {
        // U+00A0 NO-BREAK SPACE on both sides.
        StringUtf8 str("\xC2\xA0Hello\xC2\xA0");
        str.StripAsciiWhitespace();
        REQUIRE(str == "\xC2\xA0Hello\xC2\xA0");
    }
}

TEST_CASE("StripAsciiWhitespace of one end", "[String]")
{
    SECTION("Start only")
    {
        StringUtf8 str(" \t Hello \t ");
        str.StripAsciiWhitespaceStart();
        REQUIRE(str == "Hello \t ");
    }
    SECTION("End only")
    {
        StringUtf8 str(" \t Hello \t ");
        str.StripAsciiWhitespaceEnd();
        REQUIRE(str == " \t Hello");
    }
    SECTION("Nothing to strip leaves the string as it was")
    {
        StringUtf8 str("Hello");
        str.StripAsciiWhitespaceStart();
        str.StripAsciiWhitespaceEnd();
        REQUIRE(str == "Hello");
        REQUIRE(str.GetSize() == 5);
    }
    SECTION("All whitespace")
    {
        StringUtf8 start(" \r\n ");
        start.StripAsciiWhitespaceStart();
        REQUIRE(start.IsEmpty());
        StringUtf8 end(" \r\n ");
        end.StripAsciiWhitespaceEnd();
        REQUIRE(end.IsEmpty());
    }
    SECTION("Empty string")
    {
        StringUtf8 str;
        str.StripAsciiWhitespaceStart();
        str.StripAsciiWhitespaceEnd();
        REQUIRE(str.IsEmpty());
    }
    SECTION("Long string keeps its terminator")
    {
        StringUtf8 str = StringUtf8::Create("  Hello there and then some more  ").GetValue();
        str.StripAsciiWhitespaceStart();
        REQUIRE(str == "Hello there and then some more  ");
        REQUIRE(str.GetData()[str.GetSize()] == 0);
        str.StripAsciiWhitespaceEnd();
        REQUIRE(str == "Hello there and then some more");
        REQUIRE(str.GetData()[str.GetSize()] == 0);
    }
}

TEST_CASE("Append with iterator range", "[String]")
{
    SECTION("Short string")
    {
        SECTION("Append from char pointer range")
        {
            StringUtf8 str("Hello");
            const char ref[] = " there";
            ErrorCode err = str.Append(ref + 0, ref + 6);
            REQUIRE(err == ErrorCode::Success);
            REQUIRE(str.GetSize() == 11);
            REQUIRE(str == "Hello there");
        }
        SECTION("Append from string iterators")
        {
            StringUtf8 str("Hello");
            StringUtf8 other(" there");
            ErrorCode err = str.Append(other.begin(), other.end());
            REQUIRE(err == ErrorCode::Success);
            REQUIRE(str.GetSize() == 11);
            REQUIRE(str == "Hello there");
        }
        SECTION("Append empty range")
        {
            StringUtf8 str("Hello");
            const char* ref = "there";
            ErrorCode err = str.Append(ref + 0, ref + 0);
            REQUIRE(err == ErrorCode::Success);
            REQUIRE(str.GetSize() == 5);
            REQUIRE(str == "Hello");
        }
        SECTION("Append triggers resize to long string")
        {
            StringUtf8 str("Hello");
            const char ref[] = " there and then some more";
            ErrorCode err = str.Append(ref + 0, ref + 25);
            REQUIRE(err == ErrorCode::Success);
            REQUIRE(str.GetSize() == 30);
            REQUIRE(str == "Hello there and then some more");
        }
    }
    SECTION("Long string")
    {
        SECTION("Append from char pointer range")
        {
            StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
            const char ref[] = " text";
            ErrorCode err = str.Append(ref + 0, ref + 5);
            REQUIRE(err == ErrorCode::Success);
            REQUIRE(str.GetSize() == 35);
            REQUIRE(str == "Hello there and then some more text");
        }
        SECTION("Append from string iterators")
        {
            StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
            StringUtf8 other(" text");
            ErrorCode err = str.Append(other.begin(), other.end());
            REQUIRE(err == ErrorCode::Success);
            REQUIRE(str.GetSize() == 35);
            REQUIRE(str == "Hello there and then some more text");
        }
    }
}

TEST_CASE("SplitToArray", "[String]")
{
    SECTION("Normal split")
    {
        const StringUtf8 str("Hello there friend");
        const StringUtf8 delimiter(" ");
        const DynamicArray<StringUtf8> result = Opal::SplitToArray(str, delimiter).GetValue();
        REQUIRE(result.GetSize() == 3);
        REQUIRE(*result[0] == "Hello");
        REQUIRE(*result[1] == "there");
        REQUIRE(*result[2] == "friend");
    }
    SECTION("No delimiter found")
    {
        const StringUtf8 str("Hello");
        const StringUtf8 delimiter(" ");
        const DynamicArray<StringUtf8> result = Opal::SplitToArray(str, delimiter).GetValue();
        REQUIRE(result.GetSize() == 1);
        REQUIRE(*result[0] == "Hello");
    }
    SECTION("Empty string")
    {
        const StringUtf8 str("");
        const StringUtf8 delimiter(" ");
        const DynamicArray<StringUtf8> result = Opal::SplitToArray(str, delimiter).GetValue();
        REQUIRE(result.GetSize() == 1);
        REQUIRE(*result[0] == "");
    }
    SECTION("Multiple consecutive delimiters")
    {
        const StringUtf8 str("Hello  there");
        const StringUtf8 delimiter(" ");
        const DynamicArray<StringUtf8> result = Opal::SplitToArray(str, delimiter).GetValue();
        REQUIRE(result.GetSize() == 3);
        REQUIRE(*result[0] == "Hello");
        REQUIRE(*result[1] == "");
        REQUIRE(*result[2] == "there");
    }
    SECTION("Single character delimiter at the end")
    {
        const StringUtf8 str("Hello there ");
        const StringUtf8 delimiter(" ");
        const DynamicArray<StringUtf8> result = Opal::SplitToArray(str, delimiter).GetValue();
        REQUIRE(result.GetSize() == 3);
        REQUIRE(*result[0] == "Hello");
        REQUIRE(*result[1] == "there");
        REQUIRE(*result[2] == "");
    }
    SECTION("Multi code unit delimiter")
    {
        const StringUtf8 str("a::b::c");
        const StringUtf8 delimiter("::");
        const DynamicArray<StringUtf8> result = Opal::SplitToArray(str, delimiter).GetValue();
        REQUIRE(result.GetSize() == 3);
        REQUIRE(*result[0] == "a");
        REQUIRE(*result[1] == "b");
        REQUIRE(*result[2] == "c");
    }
    SECTION("Multi code unit delimiter at the end")
    {
        const StringUtf8 str("a::b::");
        const StringUtf8 delimiter("::");
        const DynamicArray<StringUtf8> result = Opal::SplitToArray(str, delimiter).GetValue();
        REQUIRE(result.GetSize() == 3);
        REQUIRE(*result[0] == "a");
        REQUIRE(*result[1] == "b");
        REQUIRE(*result[2] == "");
    }
    SECTION("Empty delimiter never matches")
    {
        const StringUtf8 str("Hello");
        const StringUtf8 delimiter("");
        const DynamicArray<StringUtf8> result = Opal::SplitToArray(str, delimiter).GetValue();
        REQUIRE(result.GetSize() == 1);
        REQUIRE(*result[0] == "Hello");
    }
}

TEST_CASE("Clone", "[String]")
{
    SECTION("Short string with default allocator")
    {
        StringUtf8 str("Hello there");
        StringUtf8 cloned = str.Clone().GetValue();
        REQUIRE(cloned == str);
        REQUIRE(cloned.GetData() != str.GetData());
        REQUIRE(cloned.GetSize() == 11);
        REQUIRE(cloned.GetCapacity() == StringUtf8::k_sso_capacity);
    }
    SECTION("Short string with custom allocator")
    {
        MallocAllocator da;
        StringUtf8 str("Hello there");
        StringUtf8 cloned = str.Clone(&da).GetValue();
        REQUIRE(cloned == str);
        REQUIRE(cloned.GetData() != str.GetData());
        REQUIRE(&cloned.GetAllocator() == &da);
    }
    SECTION("Long string with default allocator")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        StringUtf8 cloned = str.Clone().GetValue();
        REQUIRE(cloned == str);
        REQUIRE(cloned.GetData() != str.GetData());
        REQUIRE(cloned.GetSize() == 30);
    }
    SECTION("Long string with custom allocator")
    {
        MallocAllocator da;
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        StringUtf8 cloned = str.Clone(&da).GetValue();
        REQUIRE(cloned == str);
        REQUIRE(cloned.GetData() != str.GetData());
        REQUIRE(&cloned.GetAllocator() == &da);
    }
    SECTION("Empty string")
    {
        StringUtf8 str;
        StringUtf8 cloned = str.Clone().GetValue();
        REQUIRE(cloned == str);
        REQUIRE(cloned.GetSize() == 0);
    }
    SECTION("Clone is a deep copy")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        StringUtf8 cloned = str.Clone().GetValue();
        REQUIRE(str.Append(" extra") == ErrorCode::Success);
        REQUIRE(cloned == "Hello there and then some more");
        REQUIRE(str == "Hello there and then some more extra");
    }
}

TEST_CASE("Move assignment cross category", "[String]")
{
    SECTION("Short to long")
    {
        StringUtf8 short_str("Hello");
        StringUtf8 long_str = StringUtf8::Create("Hello there and then some more").GetValue();
        long_str = Move(short_str);
        REQUIRE(long_str.GetSize() == 5);
        REQUIRE(long_str == "Hello");
        REQUIRE(short_str.GetSize() == 0);
    }
    SECTION("Long to short")
    {
        StringUtf8 short_str("Hello");
        StringUtf8 long_str = StringUtf8::Create("Hello there and then some more").GetValue();
        short_str = Move(long_str);
        REQUIRE(short_str.GetSize() == 30);
        REQUIRE(short_str == "Hello there and then some more");
        REQUIRE(long_str.GetSize() == 0);
    }
}

TEST_CASE("Comparison extended", "[String]")
{
    SECTION("Empty vs empty")
    {
        StringUtf8 a;
        StringUtf8 b;
        REQUIRE(a == b);
    }
    SECTION("Empty vs non-empty")
    {
        StringUtf8 a;
        StringUtf8 b("Hello");
        REQUIRE(a != b);
        REQUIRE(b != a);
    }
    SECTION("Self comparison")
    {
        StringUtf8 a("Hello there");
        REQUIRE(a == a);
    }
    SECTION("Different lengths same prefix")
    {
        StringUtf8 a("Hello");
        StringUtf8 b("Hello there");
        REQUIRE(a != b);
    }
    SECTION("Same length different content")
    {
        StringUtf8 a("Hello");
        StringUtf8 b("World");
        REQUIRE(a != b);
    }
}

TEST_CASE("Resize long string", "[String]")
{
    SECTION("Resize to zero")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        REQUIRE(str.Resize(0) == ErrorCode::Success);
        REQUIRE(str.GetSize() == 0);
        REQUIRE(str.GetData() != nullptr);
        REQUIRE(str.GetData()[0] == 0);
    }
    SECTION("New size smaller than old")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        REQUIRE(str.Resize(5) == ErrorCode::Success);
        REQUIRE(str.GetSize() == 5);
        REQUIRE(str == "Hello");
    }
    SECTION("New size larger than old")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        REQUIRE(str.Resize(40) == ErrorCode::Success);
        REQUIRE(str.GetSize() == 40);
        REQUIRE(str.GetData() != nullptr);
        for (u64 i = 0; i < 30; i++)
        {
            REQUIRE(str.GetData()[i] == u8"Hello there and then some more"[i]);
        }
    }
    SECTION("New size larger than old with non-zero value")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        REQUIRE(str.Resize(35, 'x') == ErrorCode::Success);
        REQUIRE(str.GetSize() == 35);
        for (u64 i = 0; i < 30; i++)
        {
            REQUIRE(str.GetData()[i] == u8"Hello there and then some more"[i]);
        }
        for (u64 i = 30; i < 35; i++)
        {
            REQUIRE(str.GetData()[i] == 'x');
        }
    }
}

TEST_CASE("Erase long string", "[String]")
{
    SECTION("Erase with start position and count")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        auto result = str.Erase(5, 6);
        REQUIRE(result.HasValue() == true);
        REQUIRE(str == "Hello and then some more");
    }
    SECTION("Erase all from position")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        auto result = str.Erase(5);
        REQUIRE(result.HasValue() == true);
        REQUIRE(str == "Hello");
    }
    SECTION("Erase with single iterator")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        auto result = str.Erase(str.Begin());
        REQUIRE(result.HasValue() == true);
        REQUIRE(str == "ello there and then some more");
    }
    SECTION("Erase with iterator range")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        auto result = str.Erase(str.Begin() + 5, str.Begin() + 11);
        REQUIRE(result.HasValue() == true);
        REQUIRE(str == "Hello and then some more");
    }
    SECTION("Erase with const iterator range")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        auto result = str.Erase(str.ConstBegin() + 5, str.ConstBegin() + 11);
        REQUIRE(result.HasValue() == true);
        REQUIRE(str == "Hello and then some more");
    }
    SECTION("Erase an empty range at the end")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        auto result = str.Erase(str.End(), str.End());
        REQUIRE(result.HasValue() == true);
        REQUIRE(str == "Hello there and then some more");
        auto const_result = str.Erase(str.ConstEnd(), str.ConstEnd());
        REQUIRE(const_result.HasValue() == true);
        REQUIRE(str == "Hello there and then some more");
    }
}

static_assert(std::random_access_iterator<StringUtf8::reverse_iterator>);
static_assert(std::random_access_iterator<StringUtf8::const_reverse_iterator>);

TEST_CASE("Replace a range", "[String]")
{
    SECTION("Same length")
    {
        StringUtf8 str("Hello there");
        auto result = str.Replace(6, 5, StringUtf8("world"));
        REQUIRE(result.HasValue());
        REQUIRE(str == "Hello world");
        REQUIRE(result.GetValue() == str.Begin() + 6);
    }
    SECTION("Longer replacement")
    {
        StringUtf8 str("Hello there");
        REQUIRE(str.Replace(0, 5, StringUtf8("Greetings")).HasValue());
        REQUIRE(str == "Greetings there");
    }
    SECTION("Shorter replacement")
    {
        StringUtf8 str("Hello there");
        REQUIRE(str.Replace(0, 5, StringUtf8("Hi")).HasValue());
        REQUIRE(str == "Hi there");
        REQUIRE(str.GetSize() == 8);
        REQUIRE(str.GetData()[8] == 0);
    }
    SECTION("Empty replacement erases")
    {
        StringUtf8 str("Hello there");
        REQUIRE(str.Replace(5, 6, StringUtf8("")).HasValue());
        REQUIRE(str == "Hello");
    }
    SECTION("Empty range inserts")
    {
        StringUtf8 str("Hello there");
        REQUIRE(str.Replace(5, 0, StringUtf8(" big")).HasValue());
        REQUIRE(str == "Hello big there");
    }
    SECTION("Count past the end is clamped")
    {
        StringUtf8 str("Hello there");
        REQUIRE(str.Replace(5, 100, StringUtf8("!")).HasValue());
        REQUIRE(str == "Hello!");
    }
    SECTION("At the end of the string")
    {
        StringUtf8 str("Hello");
        REQUIRE(str.Replace(5, 0, StringUtf8(" there")).HasValue());
        REQUIRE(str == "Hello there");
    }
    SECTION("Start past the end")
    {
        StringUtf8 str("Hello");
        auto result = str.Replace(6, 1, StringUtf8("x"));
        REQUIRE(result.HasValue() == false);
        REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
        REQUIRE(str == "Hello");
    }
    SECTION("Null-terminated replacement")
    {
        StringUtf8 str("Hello there");
        REQUIRE(str.Replace(6, 5, "world").HasValue());
        REQUIRE(str == "Hello world");
        REQUIRE(str.Replace(0, 5, "Hi", 2).HasValue());
        REQUIRE(str == "Hi world");
    }
    SECTION("Null replacement is rejected")
    {
        StringUtf8 str("Hello");
        auto result = str.Replace(0, 1, static_cast<const char8*>(nullptr));
        REQUIRE(result.HasValue() == false);
        REQUIRE(result.GetError() == ErrorCode::InvalidArgument);
        REQUIRE(str == "Hello");
    }
    SECTION("Iterator range")
    {
        StringUtf8 str("Hello there");
        auto result = str.Replace(str.ConstBegin() + 6, str.ConstEnd(), StringUtf8("world"));
        REQUIRE(result.HasValue());
        REQUIRE(str == "Hello world");
    }
    SECTION("Reversed iterator range is rejected")
    {
        StringUtf8 str("Hello there");
        auto result = str.Replace(str.ConstEnd(), str.ConstBegin(), StringUtf8("x"));
        REQUIRE(result.HasValue() == false);
        REQUIRE(result.GetError() == ErrorCode::InvalidArgument);
    }
    SECTION("Replacing with the string itself")
    {
        StringUtf8 str("abcd");
        REQUIRE(str.Replace(1, 2, str).HasValue());
        REQUIRE(str == "aabcdd");
    }
    SECTION("Replacing with part of itself")
    {
        StringUtf8 str("abcd");
        REQUIRE(str.Replace(0, 1, str.GetData() + 2, 2).HasValue());
        REQUIRE(str == "cdbcd");
    }
    SECTION("Replacement that forces a reallocation")
    {
        StringUtf8 str("abc");
        REQUIRE(str.Replace(1, 1, "0123456789012345678901234567890123456789").HasValue());
        REQUIRE(str == "a0123456789012345678901234567890123456789c");
    }
}

TEST_CASE("ReplaceAll and ReplaceFirst", "[String]")
{
    SECTION("Every occurrence")
    {
        StringUtf8 str("a,b,c");
        REQUIRE(str.ReplaceAll(StringUtf8(","), StringUtf8(" - ")).GetValue() == 2);
        REQUIRE(str == "a - b - c");
    }
    SECTION("Shorter replacement")
    {
        StringUtf8 str("aXXbXXc");
        REQUIRE(str.ReplaceAll(StringUtf8("XX"), StringUtf8("-")).GetValue() == 2);
        REQUIRE(str == "a-b-c");
    }
    SECTION("Replacement that erases")
    {
        StringUtf8 str("a b c");
        REQUIRE(str.ReplaceAll(StringUtf8(" "), StringUtf8("")).GetValue() == 2);
        REQUIRE(str == "abc");
    }
    SECTION("Needle not found")
    {
        StringUtf8 str("abc");
        REQUIRE(str.ReplaceAll(StringUtf8("x"), StringUtf8("y")).GetValue() == 0);
        REQUIRE(str == "abc");
    }
    SECTION("Empty needle matches nothing")
    {
        StringUtf8 str("abc");
        REQUIRE(str.ReplaceAll(StringUtf8(""), StringUtf8("x")).GetValue() == 0);
        REQUIRE(str == "abc");
    }
    SECTION("A replacement containing the needle does not loop")
    {
        StringUtf8 str("aaa");
        REQUIRE(str.ReplaceAll(StringUtf8("a"), StringUtf8("aa")).GetValue() == 3);
        REQUIRE(str == "aaaaaa");
    }
    SECTION("Overlapping candidates are consumed left to right")
    {
        StringUtf8 str("aaaa");
        REQUIRE(str.ReplaceAll(StringUtf8("aa"), StringUtf8("b")).GetValue() == 2);
        REQUIRE(str == "bb");
    }
    SECTION("Occurrence at the end")
    {
        StringUtf8 str("abc,");
        REQUIRE(str.ReplaceAll(StringUtf8(","), StringUtf8(";")).GetValue() == 1);
        REQUIRE(str == "abc;");
    }
    SECTION("Growing past the inline buffer")
    {
        StringUtf8 str("a.b.c.d");
        REQUIRE(str.ReplaceAll(StringUtf8("."), StringUtf8(" and also ")).GetValue() == 3);
        REQUIRE(str == "a and also b and also c and also d");
    }
    SECTION("Replacing with the string itself")
    {
        StringUtf8 str("aXa");
        REQUIRE(str.ReplaceAll(StringUtf8("X"), str).GetValue() == 1);
        REQUIRE(str == "aaXaa");
    }
    SECTION("First occurrence only")
    {
        StringUtf8 str("a,b,c");
        REQUIRE(str.ReplaceFirst(StringUtf8(","), StringUtf8(";")).GetValue());
        REQUIRE(str == "a;b,c");
    }
    SECTION("First occurrence not found")
    {
        StringUtf8 str("abc");
        REQUIRE(!str.ReplaceFirst(StringUtf8("x"), StringUtf8("y")).GetValue());
        REQUIRE(str == "abc");
    }
    SECTION("First with an empty needle")
    {
        StringUtf8 str("abc");
        REQUIRE(!str.ReplaceFirst(StringUtf8(""), StringUtf8("x")).GetValue());
        REQUIRE(str == "abc");
    }
}

TEST_CASE("Member GetSubString", "[String]")
{
    SECTION("Start position and count")
    {
        const StringUtf8 str("Hello there");
        auto result = str.GetSubString(6, 5);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == "there");
    }
    SECTION("Defaults give back the whole string")
    {
        const StringUtf8 str("Hello");
        REQUIRE(str.GetSubString().GetValue() == "Hello");
        REQUIRE(str.GetSubString(2).GetValue() == "llo");
    }
    SECTION("Count past the end is clamped")
    {
        const StringUtf8 str("Hello");
        REQUIRE(str.GetSubString(2, 100).GetValue() == "llo");
    }
    SECTION("Start at the end")
    {
        const StringUtf8 str("Hello");
        auto result = str.GetSubString(5);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue().IsEmpty());
    }
    SECTION("Start past the end")
    {
        const StringUtf8 str("Hello");
        auto result = str.GetSubString(6);
        REQUIRE(result.HasValue() == false);
        REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
    }
    SECTION("Result owns its own memory")
    {
        const StringUtf8 str = StringUtf8::Create("Hello there and then some more, long enough to be on the heap").GetValue();
        auto result = str.GetSubString(6);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue().GetData() != str.GetData() + 6);
    }
    SECTION("Custom allocator")
    {
        MallocAllocator allocator;
        const StringUtf8 str("Hello there");
        auto result = str.GetSubString(0, 5, &allocator);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == "Hello");
        REQUIRE(&result.GetValue().GetAllocator() == &allocator);
    }
    SECTION("Matches the free function")
    {
        const StringUtf8 str("Hello there");
        REQUIRE(str.GetSubString(6, 5).GetValue() == Opal::GetSubString(str, 6, 5).GetValue());
    }
}

TEST_CASE("Initializer list", "[String]")
{
    SECTION("Construction")
    {
        StringUtf8 str = StringUtf8::Create({'a', 'b', 'c'}).GetValue();
        REQUIRE(str.GetSize() == 3);
        REQUIRE(str == "abc");
        REQUIRE(str.GetData()[3] == 0);
    }
    SECTION("Empty list")
    {
        StringUtf8 str = StringUtf8::Create(std::initializer_list<char8>{}).GetValue();
        REQUIRE(str.IsEmpty());
        REQUIRE(str.GetData()[0] == 0);
    }
    SECTION("List longer than the inline buffer")
    {
        StringUtf8 str = StringUtf8::Create({'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm',
                                             'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z'})
                             .GetValue();
        REQUIRE(str.GetSize() == 26);
        REQUIRE(str == "abcdefghijklmnopqrstuvwxyz");
    }
    SECTION("Construction with an allocator")
    {
        MallocAllocator allocator;
        StringUtf8 str({'a', 'b', 'c'}, &allocator);
        REQUIRE(str == "abc");
        REQUIRE(&str.GetAllocator() == &allocator);
    }
    SECTION("Assign")
    {
        StringUtf8 str("Hello there");
        REQUIRE(str.Assign({'a', 'b'}) == ErrorCode::Success);
        REQUIRE(str.GetSize() == 2);
        REQUIRE(str == "ab");
    }
}

TEST_CASE("Reverse iterators", "[String]")
{
    SECTION("Walk backwards over the code units")
    {
        StringUtf8 str("abcd");
        StringUtf8 reversed;
        for (auto it = str.rbegin(); it != str.rend(); ++it)
        {
            REQUIRE(reversed.Append(*it) == ErrorCode::Success);
        }
        REQUIRE(reversed == "dcba");
    }
    SECTION("Const walk")
    {
        const StringUtf8 str("abcd");
        StringUtf8 reversed;
        for (auto it = str.crbegin(); it != str.crend(); ++it)
        {
            REQUIRE(reversed.Append(*it) == ErrorCode::Success);
        }
        REQUIRE(reversed == "dcba");
        REQUIRE(str.rbegin() == str.crbegin());
    }
    SECTION("Empty string")
    {
        StringUtf8 str;
        REQUIRE(str.rbegin() == str.rend());
    }
    SECTION("Random access")
    {
        StringUtf8 str("abcd");
        auto it = str.rbegin();
        REQUIRE(*it == 'd');
        REQUIRE(it[1] == 'c');
        REQUIRE(*(it + 3) == 'a');
        REQUIRE(str.rend() - str.rbegin() == 4);
        it += 3;
        REQUIRE(*it == 'a');
        it -= 2;
        REQUIRE(*it == 'c');
        REQUIRE(str.rbegin() < str.rend());
    }
    SECTION("The base iterator is one past the code unit")
    {
        StringUtf8 str("abcd");
        auto it = str.rbegin();
        REQUIRE(it.GetBase() == str.end());
        REQUIRE(*(it.GetBase() - 1) == 'd');
    }
    SECTION("Writing through a reverse iterator")
    {
        StringUtf8 str("abcd");
        *str.rbegin() = 'z';
        REQUIRE(str == "abcz");
    }
    SECTION("Standard algorithms")
    {
        StringUtf8 str("hello");
        REQUIRE(std::find(str.crbegin(), str.crend(), 'e') == str.crbegin() + 3);
        std::reverse(str.rbegin(), str.rend());
        REQUIRE(str == "olleh");
    }
}

TEST_CASE("String ordering", "[String]")
{
    SECTION("Equality with a null-terminated string")
    {
        const StringUtf8 str("Hello");
        REQUIRE(str == "Hello");
        REQUIRE(!(str == "Hell"));
        REQUIRE(!(str == "Hello there"));
        REQUIRE(str != "world");
        const StringUtf8 empty;
        REQUIRE(empty == "");
        REQUIRE(empty == static_cast<const char8*>(nullptr));
    }
    SECTION("Ordering against another string")
    {
        REQUIRE(StringUtf8("abc") < StringUtf8("abd"));
        REQUIRE(StringUtf8("abd") > StringUtf8("abc"));
        REQUIRE(StringUtf8("abc") < StringUtf8("abcd"));
        REQUIRE(StringUtf8("abcd") > StringUtf8("abc"));
        REQUIRE(StringUtf8("abc") <= StringUtf8("abc"));
        REQUIRE(StringUtf8("abc") >= StringUtf8("abc"));
        REQUIRE(StringUtf8("") < StringUtf8("a"));
        REQUIRE(!(StringUtf8("") < StringUtf8("")));
    }
    SECTION("Ordering against a null-terminated string")
    {
        const StringUtf8 str("abc");
        REQUIRE(str < "abd");
        REQUIRE(str > "abb");
        REQUIRE(str < "abcd");
        REQUIRE(str >= "abc");
        REQUIRE(str > static_cast<const char8*>(nullptr));
    }
    SECTION("Ordering matches the free Compare function")
    {
        const StringUtf8 first("apple");
        const StringUtf8 second("banana");
        REQUIRE((Opal::Compare(first, second) < 0) == (first < second));
    }
    SECTION("Sorting a range of strings")
    {
        DynamicArray<StringUtf8> strings;
        REQUIRE(strings.PushBack(StringUtf8("pear")) == ErrorCode::Success);
        REQUIRE(strings.PushBack(StringUtf8("apple")) == ErrorCode::Success);
        REQUIRE(strings.PushBack(StringUtf8("orange")) == ErrorCode::Success);
        for (u64 i = 0; i < strings.GetSize(); ++i)
        {
            for (u64 j = i + 1; j < strings.GetSize(); ++j)
            {
                if (*strings[j] < *strings[i])
                {
                    StringUtf8 temp = Move(*strings[i]);
                    *strings[i] = Move(*strings[j]);
                    *strings[j] = Move(temp);
                }
            }
        }
        REQUIRE(*strings[0] == "apple");
        REQUIRE(*strings[1] == "orange");
        REQUIRE(*strings[2] == "pear");
    }
}

TEST_CASE("Clear", "[String]")
{
    SECTION("Small string")
    {
        StringUtf8 str("Hello");
        const u64 old_capacity = str.GetCapacity();
        str.Clear();
        REQUIRE(str.GetSize() == 0);
        REQUIRE(str.IsEmpty());
        REQUIRE(str.GetData()[0] == 0);
        REQUIRE(str.GetCapacity() == old_capacity);
    }
    SECTION("Large string keeps its memory")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more, long enough to be on the heap").GetValue();
        const u64 old_capacity = str.GetCapacity();
        str.Clear();
        REQUIRE(str.IsEmpty());
        REQUIRE(str.GetCapacity() == old_capacity);
        REQUIRE(str.Append("back again") == ErrorCode::Success);
        REQUIRE(str == StringUtf8("back again"));
    }
    SECTION("Already empty")
    {
        StringUtf8 str;
        REQUIRE_NOTHROW(str.Clear());
        REQUIRE(str.IsEmpty());
    }
}

TEST_CASE("String grows where it is on an allocator that can resize a block", "[String]")
{
    LinearAllocator allocator("Arena");
    REQUIRE(allocator.IsValid());
    const u64 mark = allocator.Mark();
    const StringViewUtf8 long_text = "a text that is long enough to be kept on the heap";
    StringUtf8 str = long_text.ToString(&allocator).GetValue();
    const char8* data = str.GetData();
    REQUIRE(allocator.Mark() - mark == str.GetCapacity());

    SECTION("Append leaves no outgrown buffer behind")
    {
        for (i32 i = 0; i < 200; ++i)
        {
            REQUIRE(str.Append(", and more") == ErrorCode::Success);
        }
        REQUIRE(str.GetData() == data);
        REQUIRE(allocator.Mark() - mark == str.GetCapacity());
        REQUIRE(str.GetSize() == long_text.GetSize() + 200 * 10);
        REQUIRE(StartsWith(str, long_text));
        REQUIRE(EndsWith(str, StringViewUtf8(", and more")));
        REQUIRE(str.GetData()[str.GetSize()] == 0);
    }
    SECTION("Reserve and ShrinkToFit")
    {
        REQUIRE(str.Reserve(1000) == ErrorCode::Success);
        REQUIRE(str.GetData() == data);
        REQUIRE(str.GetCapacity() == 1000);
        REQUIRE(allocator.Mark() - mark == 1000);
        REQUIRE(str.ShrinkToFit() == ErrorCode::Success);
        REQUIRE(str.GetData() == data);
        REQUIRE(str.GetCapacity() == long_text.GetSize() + 1);
        REQUIRE(allocator.Mark() - mark == long_text.GetSize() + 1);
        REQUIRE(str == long_text);
    }
    SECTION("Assign of a longer text")
    {
        const StringViewUtf8 longer = "a text that is longer still, so that what was reserved for the first one cannot hold all of it";
        REQUIRE(str.Assign(longer) == ErrorCode::Success);
        REQUIRE(str.GetData() == data);
        REQUIRE(str == longer);
    }
    SECTION("Append of the string to itself")
    {
        REQUIRE(str.Append(str) == ErrorCode::Success);
        REQUIRE(str.GetData() == data);
        REQUIRE(str.GetSize() == 2 * long_text.GetSize());
        REQUIRE(StartsWith(str, long_text));
        REQUIRE(EndsWith(str, long_text));
    }
    SECTION("With another block in the way the string moves, as on any other allocator")
    {
        REQUIRE(allocator.Alloc(8, 8) != nullptr);
        REQUIRE(str.Reserve(1000) == ErrorCode::Success);
        REQUIRE(str.GetData() != data);
        REQUIRE(str == long_text);
    }
}

TEST_CASE("PopBack", "[String]")
{
    SECTION("Removes the last code unit")
    {
        StringUtf8 str("abc");
        REQUIRE(str.PopBack() == ErrorCode::Success);
        REQUIRE(str == StringUtf8("ab"));
        REQUIRE(str.GetSize() == 2);
        REQUIRE(str.GetData()[2] == 0);
    }
    SECTION("Down to empty")
    {
        StringUtf8 str("a");
        REQUIRE(str.PopBack() == ErrorCode::Success);
        REQUIRE(str.IsEmpty());
    }
    SECTION("Empty string reports out of bounds")
    {
        StringUtf8 str;
        REQUIRE(str.PopBack() == ErrorCode::OutOfBounds);
        REQUIRE(str.IsEmpty());
    }
    SECTION("Long string")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more, long enough to be on the heap").GetValue();
        const u64 old_size = str.GetSize();
        REQUIRE(str.PopBack() == ErrorCode::Success);
        REQUIRE(str.GetSize() == old_size - 1);
        REQUIRE(str.GetData()[str.GetSize()] == 0);
    }
}

TEST_CASE("ShrinkToFit", "[String]")
{
    SECTION("Gives up spare capacity")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more, long enough to be on the heap").GetValue();
        const u64 size = str.GetSize();
        REQUIRE(str.Reserve(500) == ErrorCode::Success);
        REQUIRE(str.GetCapacity() == 500);
        REQUIRE(str.ShrinkToFit() == ErrorCode::Success);
        REQUIRE(str.GetCapacity() == size + 1);
        REQUIRE(str.GetSize() == size);
        REQUIRE(str == StringUtf8::Create("Hello there and then some more, long enough to be on the heap").GetValue());
    }
    SECTION("Moves back to inline storage")
    {
        StringUtf8 str;
        REQUIRE(str.Reserve(500) == ErrorCode::Success);
        REQUIRE(str.Append("abc") == ErrorCode::Success);
        REQUIRE(str.ShrinkToFit() == ErrorCode::Success);
        REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
        REQUIRE(str == StringUtf8("abc"));
    }
    SECTION("Small string does nothing")
    {
        StringUtf8 str("abc");
        REQUIRE(str.ShrinkToFit() == ErrorCode::Success);
        REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
        REQUIRE(str == StringUtf8("abc"));
    }
    SECTION("Nothing to give up")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more, long enough to be on the heap").GetValue();
        const u64 old_capacity = str.GetCapacity();
        REQUIRE(str.ShrinkToFit() == ErrorCode::Success);
        REQUIRE(str.GetCapacity() == old_capacity);
    }
}

TEST_CASE("Contains", "[String]")
{
    const StringUtf8 str("Hello there");
    SECTION("String object needle")
    {
        REQUIRE(str.Contains(StringUtf8("there")));
        REQUIRE(str.Contains(StringUtf8("Hello")));
        REQUIRE(!str.Contains(StringUtf8("world")));
        REQUIRE(str.Contains(StringUtf8("")));
    }
    SECTION("Pointer needle")
    {
        REQUIRE(str.Contains("there"));
        REQUIRE(!str.Contains("world"));
        REQUIRE(!str.Contains(static_cast<const char8*>(nullptr)));
    }
    SECTION("Code unit needle")
    {
        REQUIRE(str.Contains('H'));
        REQUIRE(str.Contains('e'));
        REQUIRE(!str.Contains('w'));
    }
    SECTION("Empty string")
    {
        const StringUtf8 empty;
        REQUIRE(!empty.Contains(StringUtf8("a")));
        REQUIRE(!empty.Contains('a'));
    }
}

TEST_CASE("Substring and split on a view", "[String]")
{
    SECTION("GetSubString returns a view into the same buffer")
    {
        const StringUtf8 source("Hello there");
        const StringViewUtf8 view(source);
        auto result = Opal::GetSubString(view, 6, 5);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == StringViewUtf8("there"));
        REQUIRE(result.GetValue().GetData() == source.GetData() + 6);
    }
    SECTION("GetSubString on a view clamps the count and accepts the end")
    {
        const StringUtf8 source("Hello");
        const StringViewUtf8 view(source);
        REQUIRE(Opal::GetSubString(view, 2).GetValue() == StringViewUtf8("llo"));
        REQUIRE(Opal::GetSubString(view, 2, 100).GetValue() == StringViewUtf8("llo"));
        REQUIRE(Opal::GetSubString(view, 5).GetValue().GetSize() == 0);
        REQUIRE(Opal::GetSubString(view, 6).GetError() == ErrorCode::OutOfBounds);
    }
    SECTION("Split produces views")
    {
        const StringUtf8 source("a::b");
        const StringViewUtf8 view(source);
        const Optional<SplitParts<StringViewUtf8>> parts = Opal::Split(view, StringViewUtf8("::")).GetValue();
        REQUIRE(parts.HasValue());
        REQUIRE(parts->before == StringViewUtf8("a"));
        REQUIRE(parts->after == StringViewUtf8("b"));
        REQUIRE(parts->before.GetData() == source.GetData());
        REQUIRE(parts->after.GetData() == source.GetData() + 3);
    }
    SECTION("Split without a match finds nothing")
    {
        const StringUtf8 source("abc");
        const StringViewUtf8 view(source);
        REQUIRE_FALSE(Opal::Split(view, StringViewUtf8("::")).GetValue().HasValue());
    }
    SECTION("SplitToArray produces views")
    {
        const StringUtf8 source("a,b,");
        const StringViewUtf8 view(source);
        const DynamicArray<StringViewUtf8> result = Opal::SplitToArray(view, StringViewUtf8(",")).GetValue();
        REQUIRE(result.GetSize() == 3);
        REQUIRE(*result[0] == StringViewUtf8("a"));
        REQUIRE(*result[1] == StringViewUtf8("b"));
        REQUIRE(result[2]->GetSize() == 0);
        REQUIRE(result[0]->GetData() == source.GetData());
    }
}

TEST_CASE("Empty range operations at the end of a string", "[String]")
{
    SECTION("Assign from the end of another string")
    {
        StringUtf8 str("Hello");
        StringUtf8 other("there");
        REQUIRE(str.Assign(other, other.GetSize()) == ErrorCode::Success);
        REQUIRE(str.IsEmpty());
    }
    SECTION("Assign past the end of another string")
    {
        StringUtf8 str("Hello");
        StringUtf8 other("there");
        REQUIRE(str.Assign(other, other.GetSize() + 1) == ErrorCode::OutOfBounds);
        REQUIRE(str == StringUtf8("Hello"));
    }
    SECTION("An empty needle matches at the end")
    {
        const StringUtf8 str("Hello");
        REQUIRE(Find(str, StringUtf8("")) == 0);
        REQUIRE(Find(str, StringUtf8(""), str.GetSize()) == str.GetSize());
        REQUIRE(Find(str, StringUtf8(""), str.GetSize() + 1) == k_null_opt);
        REQUIRE(Find<StringUtf8>(str, "", str.GetSize()) == str.GetSize());
    }
    SECTION("An empty needle in an empty haystack")
    {
        const StringUtf8 str;
        REQUIRE(Find(str, StringUtf8("")) == 0);
        REQUIRE(Find(str, StringUtf8(""), 1) == k_null_opt);
    }
}

TEST_CASE("Insert long string", "[String]")
{
    SECTION("Insert at beginning with count and value")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        auto result = str.Insert(0, 3, 'X');
        REQUIRE(result.HasValue() == true);
        REQUIRE(str == "XXXHello there and then some more");
    }
    SECTION("Insert in the middle with char pointer")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        auto result = str.Insert(5, " beautiful");
        REQUIRE(result.HasValue() == true);
        REQUIRE(str == "Hello beautiful there and then some more");
    }
    SECTION("Insert at end with string object")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        StringUtf8 suffix(" text");
        auto result = str.Insert(30, suffix);
        REQUIRE(result.HasValue() == true);
        REQUIRE(str == "Hello there and then some more text");
    }
    SECTION("Insert with single iterator")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        auto result = str.Insert(str.Begin(), 'X');
        REQUIRE(result.HasValue() == true);
        REQUIRE(str == "XHello there and then some more");
    }
    SECTION("Insert with iterator range")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        const char insert_text[] = "XXX";
        auto result = str.Insert(str.Begin() + 5, insert_text + 0, insert_text + 3);
        REQUIRE(result.HasValue() == true);
        REQUIRE(str == "HelloXXX there and then some more");
    }
}

TEST_CASE("SSO boundary", "[String]")
{
    SECTION("String at SSO capacity minus one")
    {
        StringUtf8 str = StringUtf8::Create(StringUtf8::k_sso_capacity - 1, 'A').GetValue();
        REQUIRE(str.GetSize() == StringUtf8::k_sso_capacity - 1);
        REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
        for (u64 i = 0; i < str.GetSize(); i++)
        {
            REQUIRE(str.GetData()[i] == 'A');
        }
    }
    SECTION("Append pushes past SSO boundary")
    {
        StringUtf8 str = StringUtf8::Create(StringUtf8::k_sso_capacity - 1, 'A').GetValue();
        REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
        REQUIRE(str.Append('B') == ErrorCode::Success);
        REQUIRE(str.GetSize() == StringUtf8::k_sso_capacity);
        REQUIRE(str.GetCapacity() > StringUtf8::k_sso_capacity);
        REQUIRE(str.GetData()[StringUtf8::k_sso_capacity - 1] == 'B');
    }
    SECTION("Insert at SSO boundary")
    {
        StringUtf8 str = StringUtf8::Create(StringUtf8::k_sso_capacity - 1, 'A').GetValue();
        auto result = str.Insert(0, 1, 'B');
        REQUIRE(result.HasValue() == true);
        REQUIRE(str.GetSize() == StringUtf8::k_sso_capacity);
        REQUIRE(str.GetCapacity() > StringUtf8::k_sso_capacity);
        REQUIRE(str.GetData()[0] == 'B');
    }
    SECTION("Resize from SSO to heap")
    {
        StringUtf8 str("Hello");
        REQUIRE(str.Resize(StringUtf8::k_sso_capacity) == ErrorCode::Success);
        REQUIRE(str.GetSize() == StringUtf8::k_sso_capacity);
        REQUIRE(str.GetCapacity() > StringUtf8::k_sso_capacity);
    }
    SECTION("Assign transitions from SSO to heap")
    {
        StringUtf8 str("Hello");
        REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
        REQUIRE(str.Assign(StringUtf8::k_sso_capacity, 'X') == ErrorCode::Success);
        REQUIRE(str.GetSize() == StringUtf8::k_sso_capacity);
    }
}

TEST_CASE("Reverse long string", "[String]")
{
    SECTION("Full reverse")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        str.ReverseCodeUnits();
        REQUIRE(str == "erom emos neht dna ereht olleH");
    }
    SECTION("Partial reverse")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        str.ReverseCodeUnits(str.begin(), str.begin() + 5);
        REQUIRE(str == "olleH there and then some more");
    }
}

TEST_CASE("Find long string", "[String]")
{
    SECTION("Find with string object")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        StringUtf8 needle("then");
        REQUIRE(Find(str, needle) == 16);
    }
    SECTION("Find with char pointer")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        REQUIRE(Find(str, "some") == 21);
    }
    SECTION("Find character")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        REQUIRE(Find(str, 'a') == 12);
    }
    SECTION("Find not found")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        StringUtf8 needle("xyz");
        REQUIRE(Find(str, needle) == k_null_opt);
    }
}

TEST_CASE("ReverseFind long string", "[String]")
{
    SECTION("Find with string object")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        StringUtf8 needle("the");
        REQUIRE(ReverseFind(str, needle) == 16);
    }
    SECTION("Find with char pointer")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        REQUIRE(ReverseFind(str, "some") == 21);
    }
    SECTION("Find character")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        REQUIRE(ReverseFind(str, 'e') == 29);
    }
}

TEST_CASE("NumberToString with leading zeros", "[String]")
{
    SECTION("8-bit binary with leading zeros")
    {
        StringUtf8 str = NumberToString(static_cast<u8>(5), NumberSystemBase::Binary, true).GetValue();
        REQUIRE(str == "00000101");
    }
    SECTION("16-bit binary with leading zeros")
    {
        StringUtf8 str = NumberToString(static_cast<u16>(5), NumberSystemBase::Binary, true).GetValue();
        REQUIRE(str == "0000000000000101");
    }
    SECTION("32-bit binary with leading zeros")
    {
        StringUtf8 str = NumberToString(static_cast<u32>(1), NumberSystemBase::Binary, true).GetValue();
        REQUIRE(str == "00000000000000000000000000000001");
    }
    SECTION("64-bit binary with leading zeros")
    {
        StringUtf8 str = NumberToString(static_cast<u64>(1), NumberSystemBase::Binary, true).GetValue();
        REQUIRE(str == "0000000000000000000000000000000000000000000000000000000000000001");
    }
    SECTION("Binary without leading zeros")
    {
        StringUtf8 str = NumberToString(static_cast<u8>(5), NumberSystemBase::Binary, false).GetValue();
        REQUIRE(str == "101");
    }
    SECTION("Zero value with leading zeros")
    {
        StringUtf8 str = NumberToString(static_cast<u8>(0), NumberSystemBase::Binary, true).GetValue();
        REQUIRE(str == "00000000");
    }
    SECTION("Hexadecimal with leading zeros")
    {
        REQUIRE(NumberToString(static_cast<u8>(0xAB), NumberSystemBase::Hexadecimal, true).GetValue() == "AB");
        REQUIRE(NumberToString(static_cast<u16>(0xAB), NumberSystemBase::Hexadecimal, true).GetValue() == "00AB");
        REQUIRE(NumberToString(static_cast<u32>(0xAB), NumberSystemBase::Hexadecimal, true).GetValue() == "000000AB");
        REQUIRE(NumberToString(static_cast<u64>(0xAB), NumberSystemBase::Hexadecimal, true).GetValue() == "00000000000000AB");
        REQUIRE(NumberToString(static_cast<u32>(0), NumberSystemBase::Hexadecimal, true).GetValue() == "00000000");
    }
    SECTION("Hexadecimal without leading zeros")
    {
        REQUIRE(NumberToString(static_cast<u32>(0xAB), NumberSystemBase::Hexadecimal, false).GetValue() == "AB");
    }
    SECTION("Octal with leading zeros")
    {
        REQUIRE(NumberToString(static_cast<u8>(5), NumberSystemBase::Octal, true).GetValue() == "005");
        REQUIRE(NumberToString(static_cast<u16>(5), NumberSystemBase::Octal, true).GetValue() == "000005");
        REQUIRE(NumberToString(static_cast<u32>(5), NumberSystemBase::Octal, true).GetValue() == "00000000005");
        REQUIRE(NumberToString(static_cast<u64>(5), NumberSystemBase::Octal, true).GetValue() == "0000000000000000000005");
    }
    SECTION("Octal without leading zeros")
    {
        REQUIRE(NumberToString(static_cast<u32>(5), NumberSystemBase::Octal, false).GetValue() == "5");
    }
    SECTION("A value that already fills the width is unchanged")
    {
        REQUIRE(NumberToString(std::numeric_limits<u32>::max(), NumberSystemBase::Hexadecimal, true).GetValue() == "FFFFFFFF");
        REQUIRE(NumberToString(std::numeric_limits<u32>::max(), NumberSystemBase::Octal, true).GetValue() == "37777777777");
    }
    SECTION("Decimal ignores leading zeros")
    {
        REQUIRE(NumberToString(static_cast<u32>(5), NumberSystemBase::Decimal, true).GetValue() == "5");
    }
}

TEST_CASE("Append long string character", "[String]")
{
    SECTION("Character")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        REQUIRE(str.Append('!') == ErrorCode::Success);
        REQUIRE(str.GetSize() == 31);
        REQUIRE(str == "Hello there and then some more!");
    }
    SECTION("Character triggers resize")
    {
        StringUtf8 str = StringUtf8::Create("Hello there and then some more").GetValue();
        u64 old_capacity = str.GetCapacity();
        REQUIRE(str.Resize(old_capacity - 1) == ErrorCode::Success);
        REQUIRE(str.Append('!') == ErrorCode::Success);
        REQUIRE(str.GetSize() == old_capacity);
    }
}

TEST_CASE("Clonable interface", "[String]")
{
    struct Data : ClonableBase<Data>
    {
        StringUtf8 a;
        StringUtf8 b;
        i32 c = 0;

        OPAL_CLONE_FIELDS(a, b, c);
    };

    Data first;
    first.a = "Hello";
    first.b = "World";
    first.c = 5;
    Data second = first.Clone().GetValue();
    REQUIRE(second.a == "Hello");
    REQUIRE(second.b == "World");
    REQUIRE(second.c == 5);
}

TEST_CASE("Clonable clone is a deep copy", "[String]")
{
    struct Data : ClonableBase<Data>
    {
        StringUtf8 a;
        i32 b = 0;

        OPAL_CLONE_FIELDS(a, b);
    };

    Data original;
    original.a = "Hello";
    original.b = 10;
    Data cloned = original.Clone().GetValue();

    // Mutating the original should not affect the clone.
    original.a = "Changed";
    original.b = 99;

    REQUIRE(cloned.a == "Hello");
    REQUIRE(cloned.b == 10);
    REQUIRE(original.a == "Changed");
    REQUIRE(original.b == 99);
}

TEST_CASE("Clonable with single field", "[String]")
{
    struct Single : ClonableBase<Single>
    {
        StringUtf8 value;

        OPAL_CLONE_FIELDS(value);
    };

    Single original;
    original.value = "OnlyField";
    Single cloned = original.Clone().GetValue();
    REQUIRE(cloned.value == "OnlyField");
}

TEST_CASE("Clonable with POD-only fields", "[String]")
{
    struct PodOnly : ClonableBase<PodOnly>
    {
        i32 x = 0;
        f32 y = 0.0f;
        bool z = false;

        OPAL_CLONE_FIELDS(x, y, z);
    };

    PodOnly original;
    original.x = 42;
    original.y = 3.14f;
    original.z = true;
    PodOnly cloned = original.Clone().GetValue();
    REQUIRE(cloned.x == 42);
    REQUIRE(cloned.y == 3.14f);
    REQUIRE(cloned.z == true);
}

TEST_CASE("Clonable with nested clonable", "[String]")
{
    struct Inner : ClonableBase<Inner>
    {
        StringUtf8 text;
        i32 num = 0;

        OPAL_CLONE_FIELDS(text, num);
    };

    struct Outer : ClonableBase<Outer>
    {
        Inner inner;
        StringUtf8 name;

        OPAL_CLONE_FIELDS(inner, name);
    };

    Outer original;
    original.inner.text = "nested";
    original.inner.num = 7;
    original.name = "outer";
    Outer cloned = original.Clone().GetValue();

    REQUIRE(cloned.inner.text == "nested");
    REQUIRE(cloned.inner.num == 7);
    REQUIRE(cloned.name == "outer");

    // Verify it's a deep copy.
    original.inner.text = "modified";
    original.name = "changed";
    REQUIRE(cloned.inner.text == "nested");
    REQUIRE(cloned.name == "outer");
}

TEST_CASE("Clonable with empty strings", "[String]")
{
    struct Data : ClonableBase<Data>
    {
        StringUtf8 a;
        StringUtf8 b;

        OPAL_CLONE_FIELDS(a, b);
    };

    Data original;
    Data cloned = original.Clone().GetValue();
    REQUIRE(cloned.a == "");
    REQUIRE(cloned.b == "");
}

TEST_CASE("Clonable move semantics", "[String]")
{
    struct Data : ClonableBase<Data>
    {
        StringUtf8 a;
        i32 b;

        OPAL_CLONE_FIELDS(a, b);
    };

    Data first;
    first.a = "Hello";
    first.b = 5;
    Data second = std::move(first);
    REQUIRE(second.a == "Hello");
    REQUIRE(second.b == 5);

    Data third;
    third.a = "World";
    third.b = 10;
    third = std::move(second);
    REQUIRE(third.a == "Hello");
    REQUIRE(third.b == 5);
}

TEST_CASE("Clonable with user-defined constructor", "[String]")
{
    struct Data : ClonableBase<Data>
    {
        StringUtf8 a;
        StringUtf8 b;
        i32 c = 0;

        Data() = default;
        Data(StringUtf8 in_a, StringUtf8 in_b, i32 in_c) : a(std::move(in_a)), b(std::move(in_b)), c(in_c) {}

        OPAL_CLONE_FIELDS(a, b, c);
    };

    Data original("Hello", "World", 42);
    Data cloned = original.Clone().GetValue();
    REQUIRE(cloned.a == "Hello");
    REQUIRE(cloned.b == "World");
    REQUIRE(cloned.c == 42);

    // Verify deep copy.
    original.a = "Changed";
    REQUIRE(cloned.a == "Hello");
}

TEST_CASE("Amortized growth", "[String]")
{
    SECTION("Repeated single code unit appends reallocate rarely")
    {
        StringUtf8 str;
        const char8* previous = str.GetData();
        u64 reallocation_count = 0;
        for (i32 i = 0; i < 2000; ++i)
        {
            REQUIRE(str.Append('x') == ErrorCode::Success);
            if (str.GetData() != previous)
            {
                ++reallocation_count;
                previous = str.GetData();
            }
        }
        REQUIRE(str.GetSize() == 2000);
        REQUIRE(str.GetCapacity() >= 2001);
        REQUIRE(reallocation_count < 32);
        for (u64 i = 0; i < str.GetSize(); ++i)
        {
            REQUIRE(*str[i] == 'x');
        }
        REQUIRE(str.GetData()[str.GetSize()] == 0);
    }
    SECTION("Reserve is still honoured exactly")
    {
        StringUtf8 str;
        REQUIRE(str.Reserve(1000) == ErrorCode::Success);
        REQUIRE(str.GetCapacity() == 1000);
    }
}

TEST_CASE("Substring constructor bounds", "[String]")
{
    SECTION("Position equal to size yields an empty string")
    {
        StringUtf8 source("Hello");
        StringUtf8 str = StringUtf8::Create(source, 5).GetValue();
        REQUIRE(str.GetSize() == 0);
        REQUIRE(str.IsEmpty());
    }
    SECTION("Position past the end is reported")
    {
        StringUtf8 source("Hello");
        REQUIRE(StringUtf8::Create(source, 6).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfBounds);
        REQUIRE(StringUtf8::Create(source, StringUtf8::k_npos).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfBounds);
    }
    SECTION("Empty source")
    {
        StringUtf8 source;
        StringUtf8 str = StringUtf8::Create(source, 0).GetValue();
        REQUIRE(str.IsEmpty());
        REQUIRE(StringUtf8::Create(source, 1).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfBounds);
    }
}

TEST_CASE("Oversized requests are rejected", "[String]")
{
    SECTION("Constructor with count of k_npos")
    {
        REQUIRE(StringUtf8::Create(StringUtf8::k_npos, 'a').GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfMemory);
    }
    SECTION("Pointer constructor with count of k_npos")
    {
        REQUIRE(StringUtf8::Create("abc", StringUtf8::k_npos).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfMemory);
    }
    SECTION("Assign with count of k_npos")
    {
        StringUtf8 str("abc");
        REQUIRE(str.Assign(StringUtf8::k_npos, 'a') == ErrorCode::OutOfMemory);
        REQUIRE(str == "abc");
    }
    SECTION("Resize with a size of k_npos")
    {
        StringUtf8 str("abc");
        REQUIRE(str.Resize(StringUtf8::k_npos) == ErrorCode::OutOfMemory);
        REQUIRE(str == "abc");
    }
    SECTION("Append that would overflow the size")
    {
        StringUtf8 str("abc");
        REQUIRE(str.Append(StringUtf8::k_max_size, 'a') == ErrorCode::OutOfMemory);
        REQUIRE(str == "abc");
    }
    SECTION("A count whose size in bytes wraps around, for a code unit wider than a byte")
    {
        // Times four, this wraps around to four bytes.
        constexpr u64 k_wrapping_count = 0x4000000000000001;
        StringUtf32 str;
        REQUIRE(str.Reserve(k_wrapping_count) == ErrorCode::OutOfMemory);
        REQUIRE(str.Resize(k_wrapping_count) == ErrorCode::OutOfMemory);
        REQUIRE(str.Append(k_wrapping_count, U'a') == ErrorCode::OutOfMemory);
        REQUIRE(StringUtf32::Create(k_wrapping_count, U'a').GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfMemory);
        REQUIRE(str.IsEmpty());
    }
}

TEST_CASE("Null pointer construction", "[String]")
{
    const char8* null_str = nullptr;
    SECTION("Null with a non-zero count is reported")
    {
        REQUIRE(StringUtf8::Create(null_str, 5).GetErrorOr(ErrorCode::Success) == ErrorCode::InvalidArgument);
    }
    SECTION("Null with a zero count is empty")
    {
        StringUtf8 str = StringUtf8::Create(null_str, StringUtf8::size_type{0}).GetValue();
        REQUIRE(str.IsEmpty());
    }
    SECTION("Null null-terminated pointer is empty")
    {
        StringUtf8 str = StringUtf8::Create(static_cast<const char8*>(nullptr)).GetValue();
        REQUIRE(str.IsEmpty());
    }
}

TEST_CASE("Subscript on an empty string reports a sane range", "[String]")
{
    StringUtf8 str;
    REQUIRE(str[0].GetError() == ErrorCode::OutOfBounds);
    const StringUtf8& const_str = str;
    REQUIRE(const_str[0].GetError() == ErrorCode::OutOfBounds);
}

TEST_CASE("Appending and inserting a string into itself", "[String]")
{
    const char8* k_long = "0123456789012345678901234567890123456789";
    const char8* k_long_twice = "01234567890123456789012345678901234567890123456789012345678901234567890123456789";
    SECTION("Append the whole string to itself")
    {
        StringUtf8 str = StringUtf8::Create(k_long).GetValue();
        const StringUtf8::size_type old_capacity = str.GetCapacity();
        REQUIRE(str.Append(str.GetData(), str.GetSize()) == ErrorCode::Success);
        REQUIRE(str.GetCapacity() > old_capacity);
        REQUIRE(str == k_long_twice);
    }
    SECTION("Append a suffix of the string to itself")
    {
        StringUtf8 str = StringUtf8::Create(k_long).GetValue();
        REQUIRE(str.Append(str.GetData() + 30, 10) == ErrorCode::Success);
        REQUIRE(str == "01234567890123456789012345678901234567890123456789");
    }
    SECTION("Append a null-terminated view of the string to itself")
    {
        StringUtf8 str = StringUtf8::Create(k_long).GetValue();
        REQUIRE(str.Append(str.GetData()) == ErrorCode::Success);
        REQUIRE(str == k_long_twice);
    }
    SECTION("Append to a small string that does not reallocate")
    {
        StringUtf8 str("abc");
        REQUIRE(str.Append(str.GetData(), 3) == ErrorCode::Success);
        REQUIRE(str == StringUtf8("abcabc"));
    }
    SECTION("Insert the whole string into itself at the front")
    {
        StringUtf8 str = StringUtf8::Create(k_long).GetValue();
        auto result = str.Insert(0, str.GetData(), str.GetSize());
        REQUIRE(result.HasValue());
        REQUIRE(str == k_long_twice);
    }
    SECTION("Insert a prefix of the string into its own middle")
    {
        StringUtf8 str = StringUtf8::Create(k_long).GetValue();
        auto result = str.Insert(20, str.GetData(), 5);
        REQUIRE(result.HasValue());
        REQUIRE(str == "01234567890123456789" "01234" "01234567890123456789");
    }
    SECTION("Insert into a small string that does not reallocate")
    {
        StringUtf8 str("abc");
        auto result = str.Insert(1, str.GetData(), 2);
        REQUIRE(result.HasValue());
        REQUIRE(str == StringUtf8("aabbc"));
    }
    SECTION("Insert the string object into itself")
    {
        StringUtf8 str = StringUtf8::Create(k_long).GetValue();
        auto result = str.Insert(0, str);
        REQUIRE(result.HasValue());
        REQUIRE(str == k_long_twice);
    }
    SECTION("Insert part of the string object into its own middle")
    {
        StringUtf8 str("abcdef");
        auto result = str.Insert(3, str, 1, 2);
        REQUIRE(result.HasValue());
        REQUIRE(str == StringUtf8("abcbcdef"));
    }
    SECTION("Iterators into the string are rejected")
    {
        StringUtf8 str("abcdef");
        auto result = str.Insert(str.Begin(), str.Begin(), str.Begin() + 2);
        REQUIRE(result.HasValue() == false);
        REQUIRE(result.GetError() == ErrorCode::SelfNotAllowed);
        REQUIRE(str == StringUtf8("abcdef"));

        auto const_result = str.Insert(str.ConstBegin(), str.Begin(), str.Begin() + 2);
        REQUIRE(const_result.HasValue() == false);
        REQUIRE(const_result.GetError() == ErrorCode::SelfNotAllowed);
        REQUIRE(str == StringUtf8("abcdef"));
    }
}

TEST_CASE("Allocation failure is reported", "[String]")
{
    SECTION("Reserve leaves the string as it was")
    {
        FailingAllocator allocator(0);
        StringUtf8 str(&allocator);
        REQUIRE(str.Append("abc") == ErrorCode::Success);
        REQUIRE(str.Reserve(1000) == ErrorCode::OutOfMemory);
        REQUIRE(str == "abc");
        REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
    }
    SECTION("Append leaves the string as it was")
    {
        FailingAllocator allocator(0);
        StringUtf8 str(&allocator);
        REQUIRE(str.Append(k_heap_text) == ErrorCode::OutOfMemory);
        REQUIRE(str.IsEmpty());
    }
    SECTION("Resize leaves the string as it was")
    {
        FailingAllocator allocator(0);
        StringUtf8 str(&allocator);
        REQUIRE(str.Resize(100) == ErrorCode::OutOfMemory);
        REQUIRE(str.IsEmpty());
    }
    SECTION("Assign from another string keeps a buffer it owns")
    {
        // One allocation builds the string, leaving none for the Assign that has to grow it.
        FailingAllocator allocator(1);
        StringUtf8 str = StringUtf8::Create(k_heap_text, &allocator).GetValue();
        const StringUtf8 source = StringUtf8::Create(StringUtf8::k_sso_capacity * 4, 'x').GetValue();
        REQUIRE(str.Assign(source) == ErrorCode::OutOfMemory);
        REQUIRE(str == k_heap_text);
        // The buffer it kept has to be one it still owns, so assigning again works and the
        // destructor frees live storage rather than storage already handed back.
        allocator.AllowNext(1);
        REQUIRE(str.Assign(source) == ErrorCode::Success);
        REQUIRE(str == source);
    }
    SECTION("Assign from a list of code units")
    {
        const std::initializer_list<char8> letters = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm',
                                                      'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z'};
        FailingAllocator allocator(0);
        StringUtf8 str(&allocator);
        REQUIRE(str.Assign(letters) == ErrorCode::OutOfMemory);
        REQUIRE(str.IsEmpty());
        // A list that fits inline needs no memory at all.
        REQUIRE(str.Assign({'a', 'b', 'c'}) == ErrorCode::Success);
        REQUIRE(str == "abc");
    }
    SECTION("ShrinkToFit keeps the buffer it has")
    {
        FailingAllocator allocator(1);
        StringUtf8 str = StringUtf8::Create(k_heap_text, &allocator).GetValue();
        REQUIRE(str.Erase(30).HasValue());
        REQUIRE(str.GetSize() == 30);
        REQUIRE(str.ShrinkToFit() == ErrorCode::OutOfMemory);
        REQUIRE(str.GetCapacity() == 41);
        REQUIRE(str == StringUtf8::Create(k_heap_text, 30).GetValue());
    }
    SECTION("Insert leaves the string as it was")
    {
        FailingAllocator allocator(0);
        StringUtf8 str(&allocator);
        REQUIRE(str.Append("abc") == ErrorCode::Success);
        const auto result = str.Insert(1, StringUtf8::k_sso_capacity * 4, 'x');
        REQUIRE(result.HasValue() == false);
        REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
        REQUIRE(str == "abc");
    }
    SECTION("Replace leaves the string as it was")
    {
        FailingAllocator allocator(0);
        StringUtf8 str(&allocator);
        REQUIRE(str.Append("abc") == ErrorCode::Success);
        const StringUtf8 replacement = StringUtf8::Create(StringUtf8::k_sso_capacity * 4, 'x').GetValue();
        const auto result = str.Replace(0, 1, replacement);
        REQUIRE(result.HasValue() == false);
        REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
        REQUIRE(str == "abc");
    }
    SECTION("ReplaceAll reports the failure")
    {
        FailingAllocator allocator(0);
        StringUtf8 str(&allocator);
        REQUIRE(str.Append("a,b") == ErrorCode::Success);
        const StringUtf8 replacement = StringUtf8::Create(StringUtf8::k_sso_capacity * 4, 'x').GetValue();
        const auto result = str.ReplaceAll(StringUtf8(","), replacement);
        REQUIRE(result.HasValue() == false);
        REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("ReplaceFirst reports the failure")
    {
        FailingAllocator allocator(0);
        StringUtf8 str(&allocator);
        REQUIRE(str.Append("a,b") == ErrorCode::Success);
        const StringUtf8 replacement = StringUtf8::Create(StringUtf8::k_sso_capacity * 4, 'x').GetValue();
        const auto result = str.ReplaceFirst(StringUtf8(","), replacement);
        REQUIRE(result.HasValue() == false);
        REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("Transcode reports the failure of the output string")
    {
        FailingAllocator allocator(0);
        const StringUtf8 input = StringUtf8::Create(k_heap_text).GetValue();
        StringWide output(&allocator);
        REQUIRE(Transcode(input, output) == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("A string built from a literal that fits inside it", "[String]")
{
    SECTION("Takes nothing from the allocator and cannot fail")
    {
        STATIC_REQUIRE(std::is_nothrow_constructible_v<StringUtf8, const char8(&)[4]>);
        NullAllocator null_allocator;
        const StringUtf8 str("abc", &null_allocator);
        REQUIRE(str == "abc");
        REQUIRE(str.GetSize() == 3);
        REQUIRE(str.GetData()[3] == 0);
        REQUIRE(&str.GetAllocator() == &null_allocator);
    }
    SECTION("The longest literal that fits")
    {
        const StringUtf8 str("01234567890123456789012");
        REQUIRE(str.GetSize() == StringUtf8::k_sso_capacity - 1);
        REQUIRE(str.GetCapacity() == StringUtf8::k_sso_capacity);
        REQUIRE(str == "01234567890123456789012");
    }
    SECTION("A longer literal does not compile and goes through Create")
    {
        STATIC_REQUIRE(std::is_constructible_v<StringUtf8, const char8(&)[24]>);
        STATIC_REQUIRE_FALSE(std::is_constructible_v<StringUtf8, const char8(&)[25]>);
        STATIC_REQUIRE_FALSE(std::is_constructible_v<StringUtf8, const char8*>);
        STATIC_REQUIRE_FALSE(std::is_convertible_v<const char8*, StringUtf8>);
        Expected<StringUtf8, ErrorCode> str = StringUtf8::Create("012345678901234567890123");
        REQUIRE(str.HasValue());
        REQUIRE(str.GetValue().GetSize() == 24);
    }
    SECTION("The empty literal")
    {
        const StringUtf8 str("");
        REQUIRE(str.IsEmpty());
        REQUIRE(str.GetData()[0] == 0);
    }
    SECTION("A buffer ends at its first null")
    {
        char8 buffer[16] = {};
        buffer[0] = 'h';
        buffer[1] = 'i';
        const StringUtf8 str(buffer);
        REQUIRE(str.GetSize() == 2);
        REQUIRE(str == "hi");
    }
    SECTION("An array with no null gives all of its code units")
    {
        const char8 letters[3] = {'a', 'b', 'c'};
        const StringUtf8 str(letters);
        REQUIRE(str.GetSize() == 3);
        REQUIRE(str == "abc");
    }
    SECTION("A wide literal")
    {
        STATIC_REQUIRE_FALSE(std::is_constructible_v<StringWide, const char16(&)[StringWide::k_sso_capacity + 1]>);
        const char16 wide_text[] = {'w', 'i', 'd', 'e', 0};
        const StringWide str(wide_text);
        REQUIRE(str.GetSize() == 4);
        REQUIRE(str.GetData()[3] == 'e');
    }
}

TEST_CASE("Create a string and get the failure back", "[String]")
{
    SECTION("Count and value")
    {
        auto str = StringUtf8::Create(StringUtf8::k_sso_capacity * 4, 'a');
        REQUIRE(str.HasValue());
        REQUIRE(str.GetValue().GetSize() == StringUtf8::k_sso_capacity * 4);
        REQUIRE(*str.GetValue()[0] == 'a');
    }
    SECTION("Pointer and count")
    {
        auto str = StringUtf8::Create("Hello there", 5);
        REQUIRE(str.HasValue());
        REQUIRE(str.GetValue() == "Hello");
    }
    SECTION("Null terminated pointer")
    {
        auto str = StringUtf8::Create("Hello there");
        REQUIRE(str.HasValue());
        REQUIRE(str.GetValue() == "Hello there");
    }
    SECTION("Initializer list")
    {
        auto str = StringUtf8::Create({'a', 'b', 'c'});
        REQUIRE(str.HasValue());
        REQUIRE(str.GetValue() == "abc");
    }
    SECTION("Null pointer with a non-zero count is InvalidArgument")
    {
        auto str = StringUtf8::Create(nullptr, 4);
        REQUIRE_FALSE(str.HasValue());
        REQUIRE(str.GetError() == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("Create a string out of memory", "[String]")
{
    NullAllocator null_allocator;
    // Past the small buffer, so the string has to ask the allocator for storage.
    constexpr StringUtf8::size_type k_large = StringUtf8::k_sso_capacity * 4;

    SECTION("Count and value")
    {
        auto str = StringUtf8::Create(k_large, 'a', &null_allocator);
        REQUIRE_FALSE(str.HasValue());
        REQUIRE(str.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("Pointer and count")
    {
        const StringUtf8 source = StringUtf8::Create(k_large, 'a').GetValue();
        auto str = StringUtf8::Create(source.GetData(), source.GetSize(), &null_allocator);
        REQUIRE_FALSE(str.HasValue());
        REQUIRE(str.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("A string that fits the small buffer needs no allocator at all")
    {
        auto str = StringUtf8::Create("abc", &null_allocator);
        REQUIRE(str.HasValue());
        REQUIRE(str.GetValue() == "abc");
    }
}

TEST_CASE("Clone a string on a budgeted allocator", "[String]")
{
    const StringUtf8 source = StringUtf8::Create(StringUtf8::k_sso_capacity * 4, 'a').GetValue();

    SECTION("Copies the contents")
    {
        auto clone = source.Clone();
        REQUIRE(clone.HasValue());
        REQUIRE(clone.GetValue() == source);
    }
    SECTION("Reports a failed allocation")
    {
        NullAllocator null_allocator;
        auto clone = source.Clone(&null_allocator);
        REQUIRE_FALSE(clone.HasValue());
        REQUIRE(clone.GetError() == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("String members take views", "[String]")
{
    // Longer than the small string buffer, so the string lives on the heap and growing it moves it.
    const char* const k_text = "the quick brown fox jumps over the lazy dog";

    SECTION("Append a view of another buffer")
    {
        StringUtf8 str("say: ");
        const StringViewUtf8 source(k_text);
        REQUIRE(str.Append(StringViewUtf8(source.GetData() + 4, 5)) == ErrorCode::Success);
        REQUIRE(str == "say: quick");
    }
    SECTION("Append a view of itself while growing")
    {
        StringUtf8 str = StringUtf8::Create(k_text).GetValue();
        const StringViewUtf8 self(str);
        REQUIRE(str.Append(self) == ErrorCode::Success);
        REQUIRE(str.GetSize() == 2 * StringViewUtf8(k_text).GetSize());
        REQUIRE(Find(str, StringUtf8::Create(k_text).GetValue(), 1) == StringViewUtf8(k_text).GetSize());
    }
    SECTION("Assign a view of part of itself")
    {
        StringUtf8 str = StringUtf8::Create(k_text).GetValue();
        const StringViewUtf8 tail(str.GetData() + 4, 11);
        REQUIRE(str.Assign(tail) == ErrorCode::Success);
        REQUIRE(str == "quick brown");
    }
    SECTION("Insert a view of itself")
    {
        StringUtf8 str = StringUtf8::Create(k_text).GetValue();
        const auto result = str.Insert(0, StringViewUtf8(str.GetData() + 4, 6));
        REQUIRE(result.HasValue());
        REQUIRE(Find(str, StringUtf8("quick the quick")) == 0);
    }
    SECTION("Replace with a view of itself")
    {
        StringUtf8 str("abc");
        const auto replaced = str.ReplaceAll(StringViewUtf8(str.GetData(), 1), StringViewUtf8(str));
        REQUIRE(replaced.HasValue());
        REQUIRE(replaced.GetValue() == 1);
        REQUIRE(str == "abcbc");
    }
    SECTION("Contains and Append take views")
    {
        StringUtf8 str = StringUtf8::Create(k_text).GetValue();
        REQUIRE(str.Contains(StringViewUtf8("lazy dog and more", 8)));
        REQUIRE_FALSE(str.Contains(StringViewUtf8("lazy cat")));
        REQUIRE(str.Append(StringViewUtf8("!!!", 1)) == ErrorCode::Success);
        REQUIRE(str.Back().GetValue() == '!');
    }
    SECTION("An empty view is an empty string")
    {
        StringUtf8 str("abc");
        REQUIRE(str.Append(StringViewUtf8()) == ErrorCode::Success);
        REQUIRE(str.Replace(0, 1, StringViewUtf8()).HasValue());
        REQUIRE(str == "bc");
        REQUIRE(str.Assign(StringViewUtf8()) == ErrorCode::Success);
        REQUIRE(str.IsEmpty());
    }
}

TEST_CASE("String free functions build on the allocator they are given", "[String]")
{
    MallocAllocator allocator;
    const AllocatorBase* given = &allocator;
    const AllocatorBase* defaulted = GetDefaultAllocator();

    SECTION("NumberToString with an integer")
    {
        const StringUtf8 text = NumberToString(42, NumberSystemBase::Decimal, false, &allocator).GetValue();
        REQUIRE(text == "42");
        REQUIRE(&text.GetAllocator() == given);
        REQUIRE(&NumberToString(42).GetValue().GetAllocator() == defaulted);
    }
    SECTION("NumberToString with an integer too long to store inline")
    {
        const StringUtf8 text = NumberToString(static_cast<u64>(1), NumberSystemBase::Binary, true, &allocator).GetValue();
        REQUIRE(text.GetSize() == 64);
        REQUIRE(&text.GetAllocator() == given);
    }
    SECTION("NumberToString with a floating point number")
    {
        const StringUtf8 text = NumberToString(2.5, 1, &allocator).GetValue();
        REQUIRE(text == "2.5");
        REQUIRE(&text.GetAllocator() == given);
        REQUIRE(&NumberToString(0.5, 500, &allocator).GetValue().GetAllocator() == given);
        REQUIRE(&NumberToString(std::numeric_limits<f64>::quiet_NaN(), -1, &allocator).GetValue().GetAllocator() == given);
        REQUIRE(&NumberToString(std::numeric_limits<f64>::infinity(), -1, &allocator).GetValue().GetAllocator() == given);
        REQUIRE(&NumberToString(2.5).GetValue().GetAllocator() == defaulted);
    }
    SECTION("NumberToString takes nothing from the default allocator")
    {
        NullAllocator null_allocator;
        ScopedDefaultAllocator push_default(&null_allocator);
        REQUIRE(NumberToString(static_cast<u64>(1), NumberSystemBase::Binary, true, &allocator).GetValue().GetSize() == 64);
        REQUIRE(NumberToString(0.5, 500, &allocator).GetValue().GetSize() == 502);
    }
    SECTION("GetSubString")
    {
        const StringUtf8 str = StringUtf8::Create(k_heap_text).GetValue();
        const Expected<StringUtf8, ErrorCode> free_result = GetSubString(str, 0, 30, &allocator);
        REQUIRE(free_result.HasValue());
        REQUIRE(&free_result.GetValue().GetAllocator() == given);
        const Expected<StringUtf8, ErrorCode> member_result = str.GetSubString(0, 30, &allocator);
        REQUIRE(member_result.HasValue());
        REQUIRE(&member_result.GetValue().GetAllocator() == given);
    }
    SECTION("Split")
    {
        const StringUtf8 str("left::right");
        const StringUtf8 delimiter("::");
        const Optional<SplitParts<StringUtf8>> parts = Split(str, delimiter, &allocator).GetValue();
        REQUIRE(parts.HasValue());
        REQUIRE(parts->before == "left");
        REQUIRE(parts->after == "right");
        REQUIRE(&parts->before.GetAllocator() == given);
        REQUIRE(&parts->after.GetAllocator() == given);
    }
    SECTION("Split without the delimiter in the string")
    {
        const StringUtf8 str("left::right");
        const StringUtf8 delimiter("##");
        REQUIRE_FALSE(Split(str, delimiter, &allocator).GetValue().HasValue());
    }
    SECTION("Split with no allocator given uses the default one and not the one of the string")
    {
        const StringUtf8 str("left::right", &allocator);
        const Optional<SplitParts<StringUtf8>> parts = Split(str, StringUtf8("::")).GetValue();
        REQUIRE(parts.HasValue());
        REQUIRE(&parts->before.GetAllocator() == defaulted);
        REQUIRE(&parts->after.GetAllocator() == defaulted);
    }
    SECTION("Split of a view takes no memory")
    {
        NullAllocator null_allocator;
        const StringViewUtf8 view("left::right");
        const Optional<SplitParts<StringViewUtf8>> parts = Split(view, StringViewUtf8("::"), &null_allocator).GetValue();
        REQUIRE(parts.HasValue());
        REQUIRE(parts->before == "left");
        REQUIRE(parts->after == "right");
    }
    SECTION("SplitToArray")
    {
        const StringUtf8 str("one,two,three");
        const DynamicArray<StringUtf8> parts = SplitToArray(str, StringUtf8(","), &allocator).GetValue();
        REQUIRE(parts.GetSize() == 3);
        REQUIRE(*parts[2] == "three");
        REQUIRE(&parts.GetAllocator() == given);
        for (const StringUtf8& part : parts)
        {
            REQUIRE(&part.GetAllocator() == given);
        }
    }
}

TEST_CASE("String free functions take a string, a view or a literal as their second string", "[String]")
{
    const StringUtf8 str("left::right::left");
    const StringViewUtf8 view(str);
    const StringUtf8 needle_str("right");
    const StringViewUtf8 needle_view("right");
    const StringUtf8 left("left");

    SECTION("Find")
    {
        REQUIRE(Find(str, needle_view) == 6);
        REQUIRE(Find(view, needle_str) == 6);
        REQUIRE(Find(str, needle_str) == 6);
        REQUIRE(Find(view, needle_view) == 6);
        REQUIRE(Find(str, "right") == 6);
        REQUIRE(Find(view, "right") == 6);
        REQUIRE(Find(str, needle_view, 7) == k_null_opt);
        REQUIRE(Find(view, left, 1) == 13);
    }
    SECTION("Find with a view that stops before a terminator")
    {
        REQUIRE(Find(str, StringViewUtf8("rightmost", 5)) == 6);
        REQUIRE(Find(str, StringViewUtf8("rightmost", 6)) == k_null_opt);
    }
    SECTION("ReverseFind")
    {
        REQUIRE(ReverseFind(str, StringViewUtf8("left")) == 13);
        REQUIRE(ReverseFind(view, left) == 13);
        REQUIRE(ReverseFind(str, left) == 13);
        REQUIRE(ReverseFind(view, StringViewUtf8("left")) == 13);
        REQUIRE(ReverseFind(str, "left") == 13);
        REQUIRE(ReverseFind(str, StringViewUtf8("leftover", 4)) == 13);
        REQUIRE(ReverseFind(str, StringViewUtf8("left"), 5) == 0);
        REQUIRE(ReverseFind(str, StringViewUtf8("middle")) == k_null_opt);
        REQUIRE(ReverseFind(str, StringViewUtf8()) == str.GetSize());
        REQUIRE(ReverseFind(str, StringViewUtf8(), 3) == 3);
    }
    SECTION("StartsWith")
    {
        REQUIRE(StartsWith(str, StringViewUtf8("left")));
        REQUIRE(StartsWith(view, left));
        REQUIRE(StartsWith(str, left));
        REQUIRE(StartsWith(str, "left"));
        REQUIRE(StartsWith(view, "left"));
        REQUIRE(StartsWith(str, StringViewUtf8("leftover", 4)));
        REQUIRE(StartsWith(str, 'l'));
        REQUIRE_FALSE(StartsWith(str, needle_view));
        REQUIRE_FALSE(StartsWith(view, needle_str));
        REQUIRE_FALSE(StartsWith(left, view));
    }
    SECTION("EndsWith")
    {
        REQUIRE(EndsWith(str, StringViewUtf8("left")));
        REQUIRE(EndsWith(view, left));
        REQUIRE(EndsWith(str, left));
        REQUIRE(EndsWith(str, "left"));
        REQUIRE(EndsWith(view, "left"));
        REQUIRE(EndsWith(view, 't'));
        REQUIRE_FALSE(EndsWith(str, needle_view));
        REQUIRE_FALSE(EndsWith(view, needle_str));
        REQUIRE_FALSE(EndsWith(left, view));
    }
    SECTION("An empty prefix or suffix matches anything")
    {
        const char8* no_text = nullptr;
        REQUIRE(StartsWith(str, no_text));
        REQUIRE(EndsWith(str, no_text));
        REQUIRE(StartsWith(view, StringViewUtf8()));
        REQUIRE(EndsWith(view, StringUtf8()));
        REQUIRE(StartsWith(StringUtf8(), ""));
    }
    SECTION("Contains")
    {
        REQUIRE(Contains(str, needle_view));
        REQUIRE(Contains(view, needle_str));
        REQUIRE(Contains(view, needle_view));
        REQUIRE(Contains(view, "right"));
        REQUIRE(str.Contains(needle_view));
        REQUIRE(str.Contains(needle_str));
        REQUIRE_FALSE(Contains(view, StringUtf8("middle")));
        REQUIRE_FALSE(Contains(str, StringViewUtf8("rightmost", 6)));
    }
    SECTION("Compare")
    {
        REQUIRE(Compare(str, view) == 0);
        REQUIRE(Compare(view, str) == 0);
        REQUIRE(Compare(str, "left::right::left") == 0);
        REQUIRE(Compare(str, needle_view) < 0);
        REQUIRE(Compare(view, needle_str) < 0);
        REQUIRE(Compare(needle_str, view) > 0);
        REQUIRE(Compare(left, view) < 0);
        REQUIRE(Compare(view, left) > 0);
    }
    SECTION("Compare over part of each")
    {
        REQUIRE(Compare(str, 6, 5, needle_view).GetValue() == 0);
        REQUIRE(Compare(view, 6, 5, needle_str).GetValue() == 0);
        REQUIRE(Compare(str, 6, 5, needle_view, 0, 5).GetValue() == 0);
        REQUIRE(Compare(str, 6, 5, StringViewUtf8("a right"), 2, StringUtf8::k_npos).GetValue() == 0);
        REQUIRE(Compare(str, 13, StringUtf8::k_npos, left).GetValue() == 0);
        REQUIRE(Compare(str, 6, 5, "right").GetValue() == 0);
        REQUIRE(Compare(str, 6, 5, "rightmost", 5).GetValue() == 0);
        REQUIRE(Compare(str, 6, 5, "rightmost").GetValue() < 0);
        REQUIRE(Compare(str, 17, 0, StringViewUtf8()).GetValue() == 0);
    }
    SECTION("Compare reports a range that does not fit")
    {
        const u64 huge = StringUtf8::k_npos - 1;
        const char8* no_text = nullptr;
        REQUIRE(Compare(str, 18, 0, needle_view).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfBounds);
        REQUIRE(Compare(str, 6, 12, needle_view).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfBounds);
        REQUIRE(Compare(str, 6, huge, needle_view).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfBounds);
        REQUIRE(Compare(str, 0, 4, needle_view, 6, 0).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfBounds);
        REQUIRE(Compare(str, 0, 4, needle_view, 1, huge).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfBounds);
        REQUIRE(Compare(str, 6, huge, "right").GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfBounds);
        REQUIRE(Compare(str, 6, 5, "right", 6).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfBounds);
        REQUIRE(Compare(str, 6, 5, "right", huge).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfBounds);
        REQUIRE(Compare(str, 6, 5, no_text).GetErrorOr(ErrorCode::Success) == ErrorCode::InvalidArgument);
        REQUIRE(Compare(str, 6, 5, no_text, 0).GetErrorOr(ErrorCode::Success) == ErrorCode::InvalidArgument);
    }
    SECTION("Split")
    {
        const Optional<SplitParts<StringUtf8>> from_literal = Split(str, "::").GetValue();
        REQUIRE(from_literal.HasValue());
        REQUIRE(from_literal->before == "left");
        REQUIRE(from_literal->after == "right::left");
        const Optional<SplitParts<StringUtf8>> from_view = Split(str, StringViewUtf8("::right")).GetValue();
        REQUIRE(from_view.HasValue());
        REQUIRE(from_view->before == "left");
        REQUIRE(from_view->after == "::left");

        const Optional<SplitParts<StringViewUtf8>> view_from_string = Split(view, StringUtf8("::")).GetValue();
        REQUIRE(view_from_string.HasValue());
        REQUIRE(view_from_string->before == "left");
        REQUIRE(view_from_string->after == "right::left");
        const Optional<SplitParts<StringViewUtf8>> view_from_literal = Split(view, "::").GetValue();
        REQUIRE(view_from_literal.HasValue());
        REQUIRE(view_from_literal->before == "left");
        REQUIRE_FALSE(Split(view, "").GetValue().HasValue());
    }
    SECTION("SplitToArray")
    {
        const DynamicArray<StringUtf8> parts = SplitToArray(str, "::").GetValue();
        REQUIRE(parts.GetSize() == 3);
        REQUIRE(*parts[1] == "right");

        const DynamicArray<StringViewUtf8> view_parts = SplitToArray(view, StringUtf8("::")).GetValue();
        REQUIRE(view_parts.GetSize() == 3);
        REQUIRE(*view_parts[2] == "left");
    }
}

TEST_CASE("ReverseFind start position is the last place a match may begin", "[String]")
{
    SECTION("One code unit as a string")
    {
        const StringUtf8 str("Hello there");
        REQUIRE(ReverseFind(str, "e", 10) == 10);
        REQUIRE(ReverseFind(str, "e", 9) == 8);
        REQUIRE(ReverseFind(str, "e", 8) == 8);
        REQUIRE(ReverseFind(str, "e", 7) == 1);
        REQUIRE(ReverseFind(str, "e", 1) == 1);
        REQUIRE(ReverseFind(str, "e", 0) == k_null_opt);
    }
    SECTION("String, view and code unit agree at every start position")
    {
        const StringUtf8 str("Hello there");
        const StringViewUtf8 view(str);
        for (u64 start_pos = 0; start_pos <= str.GetSize() + 2; ++start_pos)
        {
            const Optional<u64> expected = ReverseFind(str, 'e', start_pos);
            REQUIRE(ReverseFind(str, "e", start_pos) == expected);
            REQUIRE(ReverseFind(str, StringViewUtf8("e"), start_pos) == expected);
            REQUIRE(ReverseFind(view, StringUtf8("e"), start_pos) == expected);
            REQUIRE(ReverseFind(view, 'e', start_pos) == expected);
        }
    }
    SECTION("Longer needle")
    {
        const StringUtf8 str("Hello Hello there");
        REQUIRE(ReverseFind(str, "Hello", 6) == 6);
        REQUIRE(ReverseFind(str, "Hello", 5) == 0);
        REQUIRE(ReverseFind(str, "Hello", 0) == 0);
        REQUIRE(ReverseFind(str, "there", 20) == 12);
        REQUIRE(ReverseFind(str, "there", 12) == 12);
        REQUIRE(ReverseFind(str, "there", 11) == k_null_opt);
    }
    SECTION("Needle as long as the haystack, or longer")
    {
        const StringUtf8 str("Hello");
        REQUIRE(ReverseFind(str, "Hello") == 0);
        REQUIRE(ReverseFind(str, "Hello", 0) == 0);
        REQUIRE(ReverseFind(str, "Hello!") == k_null_opt);
        REQUIRE(ReverseFind(str, "Hello!", 0) == k_null_opt);
        REQUIRE(ReverseFind(StringUtf8(), "a", 0) == k_null_opt);
    }
    SECTION("Same answer as the standard string gives")
    {
        const std::string reference("Hello Hello there, hello");
        const StringUtf8 str = StringUtf8::Create(reference.c_str()).GetValue();
        const char8* needles[] = {"Hello", "hello", "e", "lo H", "there", "x", "Hello Hello there, hello", ""};
        const auto to_position = [](size_t pos) { return pos == std::string::npos ? Optional<u64>() : Optional<u64>(static_cast<u64>(pos)); };
        for (const char8* needle : needles)
        {
            for (u64 start_pos = 0; start_pos <= str.GetSize() + 2; ++start_pos)
            {
                const Optional<u64> expected = to_position(reference.rfind(needle, static_cast<size_t>(start_pos)));
                REQUIRE(ReverseFind(str, needle, start_pos) == expected);
                REQUIRE(ReverseFind(str, StringViewUtf8(needle), start_pos) == expected);
            }
            REQUIRE(ReverseFind(str, needle) == to_position(reference.rfind(needle)));
        }
    }
}

TEST_CASE("Assign reports a failed allocation and leaves the string as it was", "[String]")
{
    NullAllocator allocator;
    StringUtf8 str(&allocator);
    REQUIRE(str.Assign("short") == ErrorCode::Success);

    SECTION("From a null-terminated string")
    {
        REQUIRE(str.Assign(k_heap_text) == ErrorCode::OutOfMemory);
        REQUIRE(str == "short");
    }
    SECTION("From part of a null-terminated string")
    {
        REQUIRE(str.Assign(k_heap_text, 30) == ErrorCode::OutOfMemory);
        REQUIRE(str == "short");
    }
    SECTION("From pointers used as iterators")
    {
        REQUIRE(str.Assign(k_heap_text, k_heap_text + 40) == ErrorCode::OutOfMemory);
        REQUIRE(str == "short");
    }
    SECTION("From the iterators of a view")
    {
        const StringViewUtf8 source(k_heap_text);
        REQUIRE(str.Assign(source.begin(), source.end()) == ErrorCode::OutOfMemory);
        REQUIRE(str == "short");
    }
    SECTION("What fits inline still assigns")
    {
        const StringViewUtf8 source("fits inline");
        REQUIRE(str.Assign("fits") == ErrorCode::Success);
        REQUIRE(str == "fits");
        REQUIRE(str.Assign(source.begin(), source.end()) == ErrorCode::Success);
        REQUIRE(str == "fits inline");
    }
}

TEST_CASE("Assign from a pointer into the string itself", "[String]")
{
    SECTION("Tail of the string")
    {
        StringUtf8 str("Hello there");
        REQUIRE(str.Assign(str.GetData() + 6) == ErrorCode::Success);
        REQUIRE(str == "there");
    }
    SECTION("Part of the string")
    {
        StringUtf8 str("Hello there");
        REQUIRE(str.Assign(str.GetData() + 1, 4) == ErrorCode::Success);
        REQUIRE(str == "ello");
    }
    SECTION("Tail of a string on the heap")
    {
        StringUtf8 str = StringUtf8::Create(k_heap_text).GetValue();
        REQUIRE(str.Assign(str.GetData() + 30) == ErrorCode::Success);
        REQUIRE(str == "0123456789");
    }
}

TEST_CASE("Append a code unit of the string itself", "[String]")
{
    SECTION("Inline string with no room left")
    {
        StringUtf8 str = StringUtf8::Create(StringUtf8::k_sso_capacity - 1, 'a').GetValue();
        *str[0] = 'z';
        REQUIRE(str.Append(*str[0]) == ErrorCode::Success);
        REQUIRE(str.GetSize() == StringUtf8::k_sso_capacity);
        REQUIRE(*str[0] == 'z');
        REQUIRE(*str[StringUtf8::k_sso_capacity - 1] == 'z');
    }
    SECTION("Heap string with no room left")
    {
        StringUtf8 str = StringUtf8::Create(k_heap_text).GetValue();
        REQUIRE(str.GetCapacity() == str.GetSize() + 1);
        *str[0] = 'z';
        REQUIRE(str.Append(*str[0]) == ErrorCode::Success);
        REQUIRE(str.GetSize() == 41);
        REQUIRE(*str[40] == 'z');
    }
    SECTION("Last code unit, taken through Back")
    {
        StringUtf8 str = StringUtf8::Create(k_heap_text).GetValue();
        REQUIRE(str.Append(str.Back().GetValue()) == ErrorCode::Success);
        REQUIRE(*str[40] == '9');
        REQUIRE(*str[39] == '9');
    }
    SECTION("Through an iterator")
    {
        StringUtf8 str = StringUtf8::Create(k_heap_text).GetValue();
        REQUIRE(str.Append(*(str.begin() + 5)) == ErrorCode::Success);
        REQUIRE(*str[40] == '5');
    }
}

TEST_CASE("Iterator range constructor reads through the iterators", "[String]")
{
    SECTION("Reverse iterators of an inline string")
    {
        const StringUtf8 source("Hello there");
        const StringUtf8 reversed = StringUtf8::Create(source.rbegin(), source.rend()).GetValue();
        REQUIRE(reversed == "ereht olleH");
    }
    SECTION("Reverse iterators of a string on the heap")
    {
        const StringUtf8 source = StringUtf8::Create(k_heap_text).GetValue();
        const StringUtf8 reversed = StringUtf8::Create(source.rbegin(), source.rend()).GetValue();
        REQUIRE(reversed == "9876543210987654321098765432109876543210");
    }
    SECTION("Reverse iterators of a string that can be changed")
    {
        StringUtf8 source("abc");
        const StringUtf8 reversed = StringUtf8::Create(source.rbegin(), source.rend()).GetValue();
        REQUIRE(reversed == "cba");
    }
    SECTION("Part of a reversed range")
    {
        const StringUtf8 source("Hello there");
        const StringUtf8 reversed = StringUtf8::Create(source.rbegin(), source.rbegin() + 5).GetValue();
        REQUIRE(reversed == "ereht");
    }
    SECTION("Iterators of a view")
    {
        const StringViewUtf8 view("Hello there", 5);
        const StringUtf8 str = StringUtf8::Create(view.begin(), view.end()).GetValue();
        REQUIRE(str == "Hello");
    }
    SECTION("Empty range")
    {
        const char8* nothing = nullptr;
        const StringUtf8 from_null = StringUtf8::Create(nothing, nothing).GetValue();
        REQUIRE(from_null.IsEmpty());

        const StringUtf8 source("Hello");
        const StringUtf8 from_same = StringUtf8::Create(source.begin(), source.begin()).GetValue();
        REQUIRE(from_same.IsEmpty());
        const StringUtf8 from_end = StringUtf8::Create(source.end(), source.end()).GetValue();
        REQUIRE(from_end.IsEmpty());
    }
    SECTION("End before start")
    {
        const char8* text = "Hello there";
        REQUIRE(StringUtf8::Create(text + 5, text).GetErrorOr(ErrorCode::Success) == ErrorCode::InvalidArgument);
    }
    SECTION("Given allocator")
    {
        MallocAllocator allocator;
        const StringUtf8 source = StringUtf8::Create(k_heap_text).GetValue();
        const StringUtf8 reversed = StringUtf8::Create(source.rbegin(), source.rend(), &allocator).GetValue();
        REQUIRE(&reversed.GetAllocator() == &allocator);
        REQUIRE(reversed.GetSize() == 40);
    }
    SECTION("Allocator with nothing left")
    {
        NullAllocator allocator;
        const StringUtf8 source = StringUtf8::Create(k_heap_text).GetValue();
        REQUIRE(StringUtf8::Create(source.rbegin(), source.rend(), &allocator).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("A const iterator of a string gives a pointer to const", "[String]")
{
    STATIC_REQUIRE(std::is_same_v<StringUtf8::const_iterator::pointer, const char8*>);
    STATIC_REQUIRE(std::is_same_v<StringUtf8::iterator::pointer, char8*>);
    STATIC_REQUIRE(std::is_same_v<StringUtf8::const_reverse_iterator::pointer, const char8*>);
    STATIC_REQUIRE(std::is_same_v<StringViewUtf8::const_iterator::pointer, const char8*>);

    const StringUtf8 str("Hello");
    STATIC_REQUIRE(std::is_same_v<decltype(str.cbegin().operator->()), const char8*>);
    STATIC_REQUIRE(std::is_same_v<decltype(str.begin().operator->()), const char8*>);
    REQUIRE(*str.cbegin().operator->() == 'H');
    REQUIRE(str.cend() - str.cbegin() == 5);
}

TEST_CASE("Append part of a view from its end", "[String]")
{
    StringUtf8 str("Hello");
    const StringViewUtf8 other(" there");

    SECTION("The end of the view is a position, with nothing after it")
    {
        REQUIRE(str.Append(other, other.GetSize()) == ErrorCode::Success);
        REQUIRE(str == "Hello");
        REQUIRE(str.Append(other, other.GetSize(), 0) == ErrorCode::Success);
        REQUIRE(str == "Hello");
    }
    SECTION("Empty view")
    {
        REQUIRE(str.Append(StringViewUtf8(), 0) == ErrorCode::Success);
        REQUIRE(str.Append(StringUtf8(), 0) == ErrorCode::Success);
        REQUIRE(str == "Hello");
    }
    SECTION("Past the end")
    {
        REQUIRE(str.Append(other, other.GetSize() + 1) == ErrorCode::OutOfBounds);
        REQUIRE(str.Append(other, other.GetSize(), 1) == ErrorCode::OutOfBounds);
        REQUIRE(str.Append(StringViewUtf8(), 1) == ErrorCode::OutOfBounds);
        REQUIRE(str == "Hello");
    }
    SECTION("From inside the view")
    {
        REQUIRE(str.Append(other, 1) == ErrorCode::Success);
        REQUIRE(str == "Hellothere");
    }
}

TEST_CASE("Transcode refuses input stored in the output string", "[String]")
{
    SECTION("View of the whole output, on the heap")
    {
        StringUtf8 text = StringUtf8::Create("caf\xC3\xA9 and enough text after it to live on the heap").GetValue();
        const StringUtf8 before = text.Clone().GetValue();
        REQUIRE(Transcode(StringViewUtf8(text), text) == ErrorCode::SelfNotAllowed);
        REQUIRE(text == before);
        REQUIRE(Transcode(StringViewUtf8(text), text, InvalidSequencePolicy::Replace) == ErrorCode::SelfNotAllowed);
        REQUIRE(text == before);
    }
    SECTION("The output itself")
    {
        StringUtf8 text = StringUtf8::Create("caf\xC3\xA9 and enough text after it to live on the heap").GetValue();
        const StringUtf8 before = text.Clone().GetValue();
        REQUIRE(Transcode(text, text) == ErrorCode::SelfNotAllowed);
        REQUIRE(text == before);
    }
    SECTION("View of part of the output")
    {
        StringUtf8 text = StringUtf8::Create("caf\xC3\xA9 and enough text after it to live on the heap").GetValue();
        const StringUtf8 before = text.Clone().GetValue();
        REQUIRE(Transcode(StringViewUtf8(text.GetData() + 6, 3), text) == ErrorCode::SelfNotAllowed);
        REQUIRE(text == before);
    }
    SECTION("Output stored inline")
    {
        StringUtf8 text("abc");
        REQUIRE(Transcode(StringViewUtf8(text), text) == ErrorCode::SelfNotAllowed);
        REQUIRE(text == "abc");
    }
    SECTION("Another string is fine")
    {
        const StringUtf8 text = StringUtf8::Create("caf\xC3\xA9 and enough text after it to live on the heap").GetValue();
        StringUtf8 output;
        REQUIRE(Transcode(StringViewUtf8(text), output) == ErrorCode::Success);
        REQUIRE(output == text);
        StringUtf8 small_output("previous");
        REQUIRE(Transcode(StringUtf8("abc"), small_output) == ErrorCode::Success);
        REQUIRE(small_output == "abc");
    }
}

TEST_CASE("GetSubString reports a failed allocation", "[String]")
{
    NullAllocator allocator;
    const StringUtf8 str = StringUtf8::Create(k_heap_text).GetValue();

    SECTION("Free function")
    {
        Expected<StringUtf8, ErrorCode> result = GetSubString(str, 0, 30, &allocator);
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("Member function")
    {
        Expected<StringUtf8, ErrorCode> result = str.GetSubString(5, 30, &allocator);
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("A part that fits inline needs no memory")
    {
        Expected<StringUtf8, ErrorCode> result = GetSubString(str, 0, 10, &allocator);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == "0123456789");
    }
    SECTION("A position past the end is still the error reported")
    {
        REQUIRE(GetSubString(str, 41, 30, &allocator).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfBounds);
    }
}

TEST_CASE("Split reports a part it could not allocate", "[String]")
{
    NullAllocator allocator;
    const StringUtf8 str = StringUtf8::Create("a first part too long to store inline::a second part too long to store inline").GetValue();

    SECTION("Split")
    {
        REQUIRE(Split(str, "::", &allocator).GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("Split without the delimiter in the string needs no memory")
    {
        REQUIRE_FALSE(Split(str, "##", &allocator).GetValue().HasValue());
    }
    SECTION("SplitToArray")
    {
        REQUIRE(SplitToArray(str, "::", &allocator).GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("Parts that fit inline need no memory")
    {
        const StringUtf8 short_str("left::right");
        const Optional<SplitParts<StringUtf8>> parts = Split(short_str, "::", &allocator).GetValue();
        REQUIRE(parts.HasValue());
        REQUIRE(parts->before == "left");
        REQUIRE(parts->after == "right");
    }
}

TEST_CASE("Create from part of another string", "[String]")
{
    const StringUtf8 source("Hello there");

    SECTION("From a position")
    {
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(source, 6);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == "there");
    }
    SECTION("From the start")
    {
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(source, 0);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == source);
    }
    SECTION("From the end")
    {
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(source, source.GetSize());
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue().IsEmpty());
    }
    SECTION("Past the end")
    {
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(source, source.GetSize() + 1);
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == ErrorCode::OutOfBounds);
    }
    SECTION("Given allocator")
    {
        MallocAllocator allocator;
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(StringUtf8::Create(k_heap_text).GetValue(), 5, &allocator);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue().GetSize() == 35);
        REQUIRE(&result.GetValue().GetAllocator() == &allocator);
    }
    SECTION("Allocator with nothing left")
    {
        NullAllocator allocator;
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(StringUtf8::Create(k_heap_text).GetValue(), 5, &allocator);
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("Same text as the constructor gives")
    {
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(source, 3);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == StringUtf8::Create(source, 3).GetValue());
    }
}

TEST_CASE("Create from iterators", "[String]")
{
    const StringUtf8 source("Hello there");

    SECTION("Pointers")
    {
        const char8* text = "Hello there";
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(text, text + 5);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == "Hello");
    }
    SECTION("Iterators of a string")
    {
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(source.begin() + 6, source.end());
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == "there");
    }
    SECTION("Reverse iterators")
    {
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(source.rbegin(), source.rend());
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == "ereht olleH");
    }
    SECTION("Empty range")
    {
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(source.begin(), source.begin());
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue().IsEmpty());
    }
    SECTION("End before start")
    {
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(source.end(), source.begin());
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == ErrorCode::InvalidArgument);
    }
    SECTION("Given allocator")
    {
        MallocAllocator allocator;
        const StringUtf8 long_source = StringUtf8::Create(k_heap_text).GetValue();
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(long_source.rbegin(), long_source.rend(), &allocator);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue().GetSize() == 40);
        REQUIRE(&result.GetValue().GetAllocator() == &allocator);
    }
    SECTION("Allocator with nothing left")
    {
        NullAllocator allocator;
        const StringUtf8 long_source = StringUtf8::Create(k_heap_text).GetValue();
        Expected<StringUtf8, ErrorCode> result = StringUtf8::Create(long_source.begin(), long_source.end(), &allocator);
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("NumberToString reports a failed allocation", "[String]")
{
    SECTION("Allocator with nothing left")
    {
        NullAllocator allocator;
        REQUIRE(NumberToString(static_cast<u64>(1), NumberSystemBase::Binary, true, &allocator).GetErrorOr(ErrorCode::Success) ==
                ErrorCode::OutOfMemory);
        REQUIRE(NumberToString(0.5, 500, &allocator).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfMemory);
        REQUIRE(NumberToString(1e300, 2, &allocator).GetErrorOr(ErrorCode::Success) == ErrorCode::OutOfMemory);
    }
    SECTION("Text that fits inline needs no memory")
    {
        NullAllocator allocator;
        Expected<StringUtf8, ErrorCode> integer = NumberToString(-1234567890, NumberSystemBase::Decimal, false, &allocator);
        REQUIRE(integer.HasValue());
        REQUIRE(integer.GetValue() == "-1234567890");
        Expected<StringUtf8, ErrorCode> smallest =
            NumberToString(std::numeric_limits<i64>::min(), NumberSystemBase::Decimal, false, &allocator);
        REQUIRE(smallest.HasValue());
        REQUIRE(smallest.GetValue() == "-9223372036854775808");
        Expected<StringUtf8, ErrorCode> real = NumberToString(2.5, 3, &allocator);
        REQUIRE(real.HasValue());
        REQUIRE(real.GetValue() == "2.500");
        REQUIRE(NumberToString(std::numeric_limits<f64>::infinity(), -1, &allocator).HasValue());
    }
    SECTION("Given allocator")
    {
        MallocAllocator allocator;
        Expected<StringUtf8, ErrorCode> integer = NumberToString(static_cast<u64>(1), NumberSystemBase::Binary, true, &allocator);
        REQUIRE(integer.HasValue());
        REQUIRE(&integer.GetValue().GetAllocator() == &allocator);
        Expected<StringUtf8, ErrorCode> real = NumberToString(0.5, 500, &allocator);
        REQUIRE(real.HasValue());
        REQUIRE(real.GetValue().GetSize() == 502);
        REQUIRE(&real.GetValue().GetAllocator() == &allocator);
    }
}

TEST_CASE("Split to a range", "[String]")
{
    auto collect = [](StringViewUtf8 text, StringViewUtf8 delimiter)
    {
        DynamicArray<StringViewUtf8> parts;
        for (const StringViewUtf8 part : SplitToRange(text, delimiter))
        {
            REQUIRE(parts.PushBack(part) == ErrorCode::Success);
        }
        return parts;
    };

    SECTION("Gives the parts SplitToArray gives")
    {
        for (const char* text : {"a,b,c", "a,,b", ",a,", "", ",", "abc", "a,b,"})
        {
            const DynamicArray<StringViewUtf8> parts = collect(text, ",");
            Expected<DynamicArray<StringViewUtf8>, ErrorCode> expected = SplitToArray(StringViewUtf8(text), ",");
            REQUIRE(expected.HasValue());
            REQUIRE(parts.GetSize() == expected.GetValue().GetSize());
            for (u64 i = 0; i < parts.GetSize(); ++i)
            {
                REQUIRE(parts.GetUnchecked(i) == expected.GetValue().GetUnchecked(i));
            }
        }
    }
    SECTION("A delimiter longer than one code unit")
    {
        const DynamicArray<StringViewUtf8> parts = collect("one::two::three", "::");
        REQUIRE(parts.GetSize() == 3);
        REQUIRE(parts.GetUnchecked(2) == "three");
    }
    SECTION("An empty delimiter gives the whole string")
    {
        const DynamicArray<StringViewUtf8> parts = collect("abc", "");
        REQUIRE(parts.GetSize() == 1);
        REQUIRE(parts.GetUnchecked(0) == "abc");
    }
    SECTION("Parts are views into the string")
    {
        const StringUtf8 text = StringUtf8::Create("left=right, and more text").GetValue();
        for (const StringViewUtf8 part : SplitToRange(text, "="))
        {
            REQUIRE(part.GetData() >= text.GetData());
            REQUIRE(part.GetData() + part.GetSize() <= text.GetData() + text.GetSize());
        }
    }
}

TEST_CASE("Strip whitespace from a view", "[String]")
{
    const StringViewUtf8 text = " \t key = value \r\n";
    REQUIRE(StripAsciiWhitespace(text) == "key = value");
    REQUIRE(StripAsciiWhitespaceStart(text) == "key = value \r\n");
    REQUIRE(StripAsciiWhitespaceEnd(text) == " \t key = value");
    REQUIRE(StripAsciiWhitespace(StringViewUtf8(" \n\t ")).IsEmpty());
    REQUIRE(StripAsciiWhitespace(StringViewUtf8("")).IsEmpty());

    const StringUtf8 owned = StringUtf8::Create("  a string that stays as it is  ").GetValue();
    REQUIRE(StripAsciiWhitespace(owned) == "a string that stays as it is");
    REQUIRE(owned.GetSize() == 32);
}

TEST_CASE("ASCII case", "[String]")
{
    SECTION("Lower and upper, in place")
    {
        StringUtf8 text("Hello, World 42");
        ToAsciiLower(text);
        REQUIRE(text == "hello, world 42");
        ToAsciiUpper(text);
        REQUIRE(text == "HELLO, WORLD 42");
    }
    SECTION("Leaves code units outside ASCII as they are")
    {
        // "Ä" is 0xC3 0x84 in UTF-8.
        StringUtf8 text("A\xC3\x84z");
        ToAsciiLower(text);
        REQUIRE(text == "a\xC3\x84z");
        ToAsciiUpper(text);
        REQUIRE(text == "A\xC3\x84Z");
    }
    SECTION("Comparison")
    {
        REQUIRE(EqualsIgnoringAsciiCase(StringViewUtf8("Content-Type"), "content-type"));
        REQUIRE(!EqualsIgnoringAsciiCase(StringViewUtf8("Content-Type"), "content-typ"));
        REQUIRE(!EqualsIgnoringAsciiCase(StringViewUtf8("a["), "A{"));
        const StringUtf8 owned("PNG");
        REQUIRE(EqualsIgnoringAsciiCase(owned, "png"));
    }
}

TEST_CASE("Join", "[String]")
{
    SECTION("A braced list")
    {
        Expected<StringUtf8, ErrorCode> joined = Join({"a", "b", "c"}, ", ");
        REQUIRE(joined.HasValue());
        REQUIRE(joined.GetValue() == "a, b, c");
    }
    SECTION("An array of strings, and the parts of a split")
    {
        Expected<DynamicArray<StringUtf8>, ErrorCode> parts = SplitToArray(StringUtf8("x/y/z"), "/");
        REQUIRE(parts.HasValue());
        Expected<StringUtf8, ErrorCode> joined = Join(parts.GetValue(), "\\");
        REQUIRE(joined.HasValue());
        REQUIRE(joined.GetValue() == "x\\y\\z");
    }
    SECTION("Nothing and one part")
    {
        const DynamicArray<StringViewUtf8> none;
        REQUIRE(Join(none, ",").GetValue().IsEmpty());
        REQUIRE(Join({"only"}, ",").GetValue() == "only");
    }
    SECTION("Appending to a string keeps what it held")
    {
        StringUtf8 text("list: ");
        REQUIRE(AppendJoined(text, {"one", "two"}, " | ") == ErrorCode::Success);
        REQUIRE(text == "list: one | two");
    }
    SECTION("A string that cannot grow is left as it was")
    {
        NullAllocator allocator;
        StringUtf8 text(&allocator);
        REQUIRE(AppendJoined(text, {"a part long enough", "to need memory"}, " and ") == ErrorCode::OutOfMemory);
        REQUIRE(text.IsEmpty());
        REQUIRE(Join({"a part long enough", "to need memory"}, " ", &allocator).GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("Wide strings")
    {
        const char16 a[] = {'a', 0};
        const char16 b[] = {'b', 0};
        const char16 separator[] = {'+', 0};
        Expected<StringWide, ErrorCode> joined = Join<StringWide>({StringViewWide(a), StringViewWide(b)}, StringViewWide(separator));
        REQUIRE(joined.HasValue());
        REQUIRE(joined.GetValue().GetSize() == 3);
        REQUIRE(*joined.GetValue()[1] == '+');
    }
}
