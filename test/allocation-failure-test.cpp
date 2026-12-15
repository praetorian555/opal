#include "allocation-failure.h"

#include "opal/container/deque.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/hash-map.h"
#include "opal/container/hash-set.h"
#include "opal/container/in-place-array.h"
#include "opal/container/json-reader.h"
#include "opal/container/json-writer.h"
#include "opal/container/scope-ptr.h"
#include "opal/container/shared-ptr.h"
#include "opal/container/string-format.h"
#include "opal/container/string.h"
#include "opal/file-system.h"
#include "opal/file.h"
#include "opal/logging.h"
#include "opal/os-error.h"
#include "opal/paths.h"
#if !defined(OPAL_PLATFORM_WEB)
#include "opal/process.h"
#endif
#include "opal/program-arguments.h"
#include "opal/sort.h"
#include "opal/threading/thread.h"

using namespace Opal;

namespace
{

constexpr i32 k_element_count = 20;

/** Text long enough that a string has to take memory to hold it, different for each `index`. */
Expected<StringUtf8, ErrorCode> MakeText(i32 index, AllocatorBase* allocator)
{
    OPAL_TRY_LET(StringUtf8 text, StringUtf8::Create("a text too long to be stored inline in a string, number ", allocator));
    OPAL_TRY(text.Append(static_cast<char8>('a' + (index % 26))));
    OPAL_TRY(text.Append(static_cast<char8>('a' + (index / 26))));
    return text;
}

bool HoldsTexts(const DynamicArray<StringUtf8>& array, i32 first, i32 count)
{
    if (array.GetSize() != static_cast<u64>(count))
    {
        return false;
    }
    MallocAllocator heap;
    for (i32 i = 0; i < count; ++i)
    {
        Expected<StringUtf8, ErrorCode> expected = MakeText(first + i, &heap);
        if (!expected.HasValue() || !(*array[static_cast<u64>(i)] == expected.GetValue()))
        {
            return false;
        }
    }
    return true;
}

ErrorCode FillWithTexts(DynamicArray<StringUtf8>& array, i32 count)
{
    for (i32 i = 0; i < count; ++i)
    {
        OPAL_TRY_LET(StringUtf8 text, MakeText(i, &array.GetAllocator()));
        OPAL_TRY(array.PushBack(Move(text)));
    }
    return ErrorCode::Success;
}

}  // namespace

TEST_CASE("DynamicArray recovers from every failed allocation", "[AllocationFailure]")
{
    SECTION("PushBack")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                DynamicArray<StringUtf8> array(&allocator);
                for (i32 i = 0; i < k_element_count; ++i)
                {
                    Expected<StringUtf8, ErrorCode> text = MakeText(i, &allocator);
                    if (!text.HasValue())
                    {
                        return false;
                    }
                    if (array.PushBack(Move(text.GetValue())) != ErrorCode::Success)
                    {
                        CHECK(HoldsTexts(array, 0, i));
                        return false;
                    }
                }
                return HoldsTexts(array, 0, k_element_count);
            });
    }
    SECTION("Clone")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                DynamicArray<StringUtf8> array(&allocator);
                if (FillWithTexts(array, k_element_count) != ErrorCode::Success)
                {
                    return false;
                }
                Expected<DynamicArray<StringUtf8>, ErrorCode> clone = array.Clone();
                CHECK(HoldsTexts(array, 0, k_element_count));
                return clone.HasValue() && HoldsTexts(clone.GetValue(), 0, k_element_count);
            });
    }
    SECTION("Append leaves the array as it was")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                DynamicArray<StringUtf8> array(&allocator);
                DynamicArray<StringUtf8> source(&allocator);
                if (FillWithTexts(array, 3) != ErrorCode::Success || FillWithTexts(source, k_element_count) != ErrorCode::Success)
                {
                    return false;
                }
                if (array.Append(source) != ErrorCode::Success)
                {
                    CHECK(HoldsTexts(array, 0, 3));
                    return false;
                }
                return array.GetSize() == 3 + k_element_count;
            });
    }
    SECTION("Assign leaves the array empty")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                DynamicArray<StringUtf8> array(&allocator);
                Expected<StringUtf8, ErrorCode> value = MakeText(7, &allocator);
                if (!value.HasValue() || FillWithTexts(array, 3) != ErrorCode::Success)
                {
                    return false;
                }
                if (array.Assign(k_element_count, value.GetValue()) != ErrorCode::Success)
                {
                    CHECK(array.IsEmpty());
                    return false;
                }
                return array.GetSize() == k_element_count;
            });
    }
    SECTION("Assign of one of its own elements leaves the array empty")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                DynamicArray<StringUtf8> array(&allocator);
                if (FillWithTexts(array, 3) != ErrorCode::Success)
                {
                    return false;
                }
                if (array.Assign(k_element_count, array.GetUnchecked(1)) != ErrorCode::Success)
                {
                    CHECK(array.IsEmpty());
                    return false;
                }
                return array.GetSize() == k_element_count;
            });
    }
    SECTION("Resize with a value leaves the array as it was")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                DynamicArray<StringUtf8> array(&allocator);
                Expected<StringUtf8, ErrorCode> value = MakeText(7, &allocator);
                if (!value.HasValue() || FillWithTexts(array, 3) != ErrorCode::Success)
                {
                    return false;
                }
                if (array.Resize(k_element_count, value.GetValue()) != ErrorCode::Success)
                {
                    CHECK(HoldsTexts(array, 0, 3));
                    return false;
                }
                return array.GetSize() == k_element_count;
            });
    }
    SECTION("Insert in the middle")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                DynamicArray<StringUtf8> array(&allocator);
                if (FillWithTexts(array, 4) != ErrorCode::Success)
                {
                    return false;
                }
                for (i32 i = 0; i < k_element_count; ++i)
                {
                    Expected<StringUtf8, ErrorCode> text = MakeText(100 + i, &allocator);
                    if (!text.HasValue())
                    {
                        return false;
                    }
                    const u64 size_before = array.GetSize();
                    if (!array.Insert(array.cbegin() + 2, Move(text.GetValue())).HasValue())
                    {
                        CHECK(array.GetSize() == size_before);
                        return false;
                    }
                }
                return array.GetSize() == 4 + k_element_count;
            });
    }
    SECTION("Create with a count and a value")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                Expected<StringUtf8, ErrorCode> value = MakeText(1, &allocator);
                if (!value.HasValue())
                {
                    return false;
                }
                Expected<DynamicArray<StringUtf8>, ErrorCode> array =
                    DynamicArray<StringUtf8>::Create(k_element_count, value.GetValue(), &allocator);
                return array.HasValue() && array.GetValue().GetSize() == k_element_count;
            });
    }
}

TEST_CASE("Deque recovers from every failed allocation", "[AllocationFailure]")
{
    SECTION("PushBack and PushFront")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                Expected<Deque<StringUtf8>, ErrorCode> created = Deque<StringUtf8>::Create(&allocator);
                if (!created.HasValue())
                {
                    return false;
                }
                Deque<StringUtf8>& deque = created.GetValue();
                for (i32 i = 0; i < k_element_count; ++i)
                {
                    Expected<StringUtf8, ErrorCode> text = MakeText(i, &allocator);
                    if (!text.HasValue())
                    {
                        return false;
                    }
                    const u64 size_before = deque.GetSize();
                    const ErrorCode pushed = i % 2 == 0 ? deque.PushBack(Move(text.GetValue())) : deque.PushFront(Move(text.GetValue()));
                    if (pushed != ErrorCode::Success)
                    {
                        CHECK(deque.GetSize() == size_before);
                        return false;
                    }
                }
                return deque.GetSize() == k_element_count;
            });
    }
    SECTION("Clone")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                Expected<Deque<StringUtf8>, ErrorCode> created = Deque<StringUtf8>::Create(&allocator);
                if (!created.HasValue())
                {
                    return false;
                }
                Deque<StringUtf8>& deque = created.GetValue();
                for (i32 i = 0; i < k_element_count; ++i)
                {
                    Expected<StringUtf8, ErrorCode> text = MakeText(i, &allocator);
                    if (!text.HasValue() || deque.PushBack(Move(text.GetValue())) != ErrorCode::Success)
                    {
                        return false;
                    }
                }
                Expected<Deque<StringUtf8>, ErrorCode> clone = deque.Clone();
                return clone.HasValue() && clone.GetValue().GetSize() == k_element_count;
            });
    }
}

TEST_CASE("HashMap and HashSet recover from every failed allocation", "[AllocationFailure]")
{
    SECTION("HashMap Insert")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                HashMap<StringUtf8, StringUtf8> map(&allocator);
                for (i32 i = 0; i < k_element_count; ++i)
                {
                    Expected<StringUtf8, ErrorCode> key = MakeText(i, &allocator);
                    Expected<StringUtf8, ErrorCode> value = MakeText(i + 50, &allocator);
                    if (!key.HasValue() || !value.HasValue())
                    {
                        return false;
                    }
                    const u64 size_before = map.GetSize();
                    if (map.Insert(Move(key.GetValue()), Move(value.GetValue())) != ErrorCode::Success)
                    {
                        CHECK(map.GetSize() == size_before);
                        return false;
                    }
                }
                return map.GetSize() == k_element_count;
            });
    }
    SECTION("HashMap GetOrInsert")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                Expected<StringUtf8, ErrorCode> probe = MakeText(0, &allocator);
                if (!probe.HasValue())
                {
                    return false;
                }
                HashMap<StringUtf8, i32> map(&allocator);
                for (i32 i = 0; i < 2 * k_element_count; ++i)
                {
                    Expected<StringUtf8, ErrorCode> key = MakeText(i % k_element_count, &allocator);
                    if (!key.HasValue())
                    {
                        return false;
                    }
                    const u64 size_before = map.GetSize();
                    Expected<i32&, ErrorCode> count = map.GetOrInsert(Move(key.GetValue()));
                    if (!count.HasValue())
                    {
                        CHECK(map.GetSize() == size_before);
                        return false;
                    }
                    ++count.GetValue();
                }
                return map.GetSize() == k_element_count && *map.GetValue(probe.GetValue()) == 2;
            });
    }
    SECTION("HashMap GetOrInsert by a view")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                HashMap<StringUtf8, i32> map(&allocator);
                const StringViewUtf8 text = "a list of words, some of them long enough to need memory, some of them seen twice";
                for (const StringViewUtf8 word : SplitToRange(text, " "))
                {
                    const u64 size_before = map.GetSize();
                    Expected<i32&, ErrorCode> count = map.GetOrInsert(word);
                    if (!count.HasValue())
                    {
                        CHECK(map.GetSize() == size_before);
                        return false;
                    }
                    ++count.GetValue();
                }
                return *map.GetValue("of") == 3 && *map.GetValue("them") == 2;
            });
    }
    SECTION("HashSet Insert by a view")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                HashSet<StringUtf8> words(&allocator);
                const StringViewUtf8 text = "a list of words, some of them long enough to need memory, some of them seen twice";
                for (const StringViewUtf8 word : SplitToRange(text, " "))
                {
                    const u64 size_before = words.GetSize();
                    if (words.Insert(word) != ErrorCode::Success)
                    {
                        CHECK(words.GetSize() == size_before);
                        return false;
                    }
                }
                return words.GetSize() == 13 && words.Contains("twice");
            });
    }
    SECTION("HashMap GetOrInsertWith")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                HashMap<i32, StringUtf8> names(&allocator);
                for (i32 i = 0; i < k_element_count; ++i)
                {
                    const u64 size_before = names.GetSize();
                    Expected<StringUtf8&, ErrorCode> name = names.GetOrInsertWith(
                        i,
                        [i, &allocator]() -> Expected<Pair<i32, StringUtf8>, ErrorCode>
                        {
                            OPAL_TRY_LET(StringUtf8 text, MakeText(i, &allocator));
                            return Pair<i32, StringUtf8>{i, Move(text)};
                        });
                    if (!name.HasValue())
                    {
                        CHECK(names.GetSize() == size_before);
                        return false;
                    }
                }
                return names.GetSize() == static_cast<u64>(k_element_count);
            });
    }
    SECTION("HashMap Clone and ToArrayOfKeys")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                HashMap<StringUtf8, StringUtf8> map(&allocator);
                for (i32 i = 0; i < k_element_count; ++i)
                {
                    Expected<StringUtf8, ErrorCode> key = MakeText(i, &allocator);
                    Expected<StringUtf8, ErrorCode> value = MakeText(i + 50, &allocator);
                    if (!key.HasValue() || !value.HasValue() ||
                        map.Insert(Move(key.GetValue()), Move(value.GetValue())) != ErrorCode::Success)
                    {
                        return false;
                    }
                }
                Expected<HashMap<StringUtf8, StringUtf8>, ErrorCode> clone = map.Clone();
                if (!clone.HasValue())
                {
                    return false;
                }
                Expected<DynamicArray<StringUtf8>, ErrorCode> keys = clone.GetValue().ToArrayOfKeys();
                return keys.HasValue() && keys.GetValue().GetSize() == k_element_count;
            });
    }
    SECTION("HashSet Insert, Clone and ToArray")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                HashSet<StringUtf8> set(&allocator);
                for (i32 i = 0; i < k_element_count; ++i)
                {
                    Expected<StringUtf8, ErrorCode> key = MakeText(i, &allocator);
                    if (!key.HasValue())
                    {
                        return false;
                    }
                    const u64 size_before = set.GetSize();
                    if (set.Insert(Move(key.GetValue())) != ErrorCode::Success)
                    {
                        CHECK(set.GetSize() == size_before);
                        return false;
                    }
                }
                Expected<HashSet<StringUtf8>, ErrorCode> clone = set.Clone();
                if (!clone.HasValue())
                {
                    return false;
                }
                Expected<DynamicArray<StringUtf8>, ErrorCode> keys = clone.GetValue().ToArray();
                return keys.HasValue() && keys.GetValue().GetSize() == k_element_count;
            });
    }
}

TEST_CASE("Strings recover from every failed allocation", "[AllocationFailure]")
{
    SECTION("Append, Insert and Clone")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                StringUtf8 text(&allocator);
                for (i32 i = 0; i < k_element_count; ++i)
                {
                    const u64 size_before = text.GetSize();
                    if (text.Append("some more text, ") != ErrorCode::Success)
                    {
                        CHECK(text.GetSize() == size_before);
                        return false;
                    }
                }
                const u64 size_before = text.GetSize();
                if (!text.Insert(text.GetSize() / 2, StringViewUtf8("inserted in the middle of it all")).HasValue())
                {
                    CHECK(text.GetSize() == size_before);
                    return false;
                }
                Expected<StringUtf8, ErrorCode> clone = text.Clone();
                return clone.HasValue() && clone.GetValue() == text;
            });
    }
    SECTION("Transcode to UTF-16 and back")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                Expected<StringUtf8, ErrorCode> source =
                    StringUtf8::Create("text with \xC4\x8D\xC4\x87\xC5\xBE and \xF0\x9F\x98\x80, long enough to need memory", &allocator);
                if (!source.HasValue())
                {
                    return false;
                }
                StringWide wide(&allocator);
                if (Transcode(source.GetValue(), wide) != ErrorCode::Success)
                {
                    return false;
                }
                StringUtf8 back(&allocator);
                return Transcode(wide, back) == ErrorCode::Success && back == source.GetValue();
            });
    }
    SECTION("NumberToString")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                Expected<StringUtf8, ErrorCode> integer = NumberToString(i64{-1234567890123}, NumberSystemBase::Decimal, false, &allocator);
                Expected<StringUtf8, ErrorCode> real = NumberToString(f64{12345.678}, 3, &allocator);
                return integer.HasValue() && real.HasValue();
            });
    }
    SECTION("SplitToArray")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                Expected<StringUtf8, ErrorCode> source = StringUtf8::Create(
                    "first part that is long enough,second part that is long enough,third part that is long enough", &allocator);
                if (!source.HasValue())
                {
                    return false;
                }
                Expected<DynamicArray<StringUtf8>, ErrorCode> parts = SplitToArray<StringUtf8>(source.GetValue(), ",", &allocator);
                return parts.HasValue() && parts.GetValue().GetSize() == 3;
            });
    }
}

TEST_CASE("JSON recovers from every failed allocation", "[AllocationFailure]")
{
    static constexpr const char8* k_json = R"({
        "name": "a name that is long enough to take memory",
        "escaped": "line\none\ttab \"quoted\" é and more text after it",
        "numbers": [1, 2, 3, 4.5, -6, 7e3, 8, 9, 10, 11, 12, 13],
        "nested": {"a": {"b": {"c": [true, false, null, "deep"]}}},
        "list": [{"x": 1}, {"y": 2}, {"z": [3, 4, 5]}]
    })";

    SECTION("Parse")
    {
        CheckEachAllocationFailing(
            [](AllocatorBase& allocator)
            {
                Expected<JsonReader, JsonParseError> reader = JsonReader::Parse(k_json, &allocator);
                if (!reader.HasValue())
                {
                    CHECK(reader.GetError().code == ErrorCode::OutOfMemory);
                    return false;
                }
                return reader.GetValue().GetRoot().GetSize() == 5;
            });
    }
    SECTION("Serialize")
    {
        MallocAllocator heap;
        Expected<JsonReader, JsonParseError> reader = JsonReader::Parse(k_json, &heap);
        REQUIRE(reader.HasValue());
        CheckEachAllocationFailing(
            [&reader](AllocatorBase& allocator)
            {
                JsonWriteOptions options;
                options.pretty = true;
                Expected<StringUtf8, ErrorCode> compact = JsonWriter::Serialize(reader.GetValue().GetRoot(), &allocator);
                Expected<StringUtf8, ErrorCode> pretty = JsonWriter::Serialize(reader.GetValue().GetRoot(), options, &allocator);
                return compact.HasValue() && pretty.HasValue();
            });
    }
}

TEST_CASE("Paths recover from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase& allocator)
        {
            Expected<StringUtf8, ErrorCode> normalized =
                Paths::NormalizePath("some/long/path/../with/./parts/to/remove/../file.txt", &allocator);
            Expected<StringUtf8, ErrorCode> combined =
                Paths::Combine(&allocator, "a directory with a long name", "another one", "file.txt");
            return normalized.HasValue() && combined.HasValue();
        });
}

TEST_CASE("DescribeOSError recovers from every failed allocation", "[AllocationFailure]")
{
    for (const i32 code : {0, 2, 0x7654321})
    {
        CheckEachAllocationFailing([code](AllocatorBase& allocator) { return DescribeOSError(code, &allocator).HasValue(); });
    }
}

TEST_CASE("StableSort recovers from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase& allocator)
        {
            DynamicArray<StringUtf8> names(&allocator);
            for (i32 i = k_element_count; i > 0; --i)
            {
                Expected<StringUtf8, ErrorCode> name = MakeText(i, &allocator);
                if (!name.HasValue() || names.PushBack(Move(name.GetValue())) != ErrorCode::Success)
                {
                    return false;
                }
            }
            if (StableSort(names, Less{}, &allocator) != ErrorCode::Success)
            {
                CHECK(names.GetSize() == static_cast<u64>(k_element_count));
                return false;
            }
            for (u64 i = 1; i < names.GetSize(); ++i)
            {
                CHECK(!(names.GetUnchecked(i) < names.GetUnchecked(i - 1)));
            }
            return true;
        });
}

TEST_CASE("Join recovers from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase& allocator)
        {
            StringUtf8 text(&allocator);
            if (AppendJoined(text, {"a first part long enough to need memory", "a second", "a third"}, ", ") != ErrorCode::Success)
            {
                CHECK(text.IsEmpty());
                return false;
            }
            Expected<StringUtf8, ErrorCode> joined = Join({"another list", "of parts", "joined on the allocator"}, " / ", &allocator);
            return joined.HasValue() && text.GetSize() == 58;
        });
}

TEST_CASE("File recovers from every failed allocation", "[AllocationFailure]")
{
#if defined(OPAL_PLATFORM_WEB)
    const StringUtf8 path = Paths::Combine(".", "allocation-failure-file.bin").GetValue();
#else
    const StringUtf8 path = Paths::Combine(Paths::GetCurrentWorkingDirectory().GetValue(), "allocation-failure-file.bin").GetValue();
#endif
    CheckEachAllocationFailing(
        [&path](AllocatorBase&)
        {
            Expected<File, ErrorCode> file =
                File::Open(path, {.access = FileAccess::ReadWrite, .creation = FileCreation::CreateOrTruncate});
            if (!file.HasValue())
            {
                CHECK(file.GetError() == ErrorCode::OutOfMemory);
                return false;
            }
            const u8 data[] = {1, 2, 3};
            u8 read_back[3] = {};
            return file.GetValue().Write(ArrayView<const u8>(data)) == ErrorCode::Success &&
                   file.GetValue().ReadExactAt(0, ArrayView<u8>(read_back)) == ErrorCode::Success && read_back[2] == 3;
        });
    (void)DeleteFile(path);
}

TEST_CASE("Logger recovers from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase& allocator)
        {
            Logger logger;
            bool succeeded = true;
            for (i32 i = 0; i < k_element_count; ++i)
            {
                Expected<StringUtf8, ErrorCode> category = MakeText(i, &allocator);
                succeeded = succeeded && category.HasValue() && logger.RegisterCategory(category.GetValue()) == ErrorCode::Success;
            }
            succeeded = succeeded && logger.SetPattern("[<level>] <category>: <message> and a long tail\n") == ErrorCode::Success;
            SharedPtr<LogSink> sink = MakeShared<LogSink, ConsoleSink>(&allocator);
            succeeded = succeeded && sink.IsValid() && logger.AddSink(sink) == ErrorCode::Success;
            return succeeded;
        });
}

TEST_CASE("ProgramArgumentsBuilder recovers from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase&)
        {
            StringUtf8 name;
            StringUtf8 quoted;
            i32 count = 0;
            DynamicArray<StringUtf8> rest;
            ProgramArgumentsBuilder builder;
            builder.SetSilent(true)
                .AddProgramDescription("A program with a description long enough to take memory")
                .AddArgument("name", "The name, with a description long enough to take memory", Ref(name), false)
                .AddArgument("quoted", "A value in quotes, with a description long enough to take memory", Ref(quoted), true)
                .AddArgument("count", "How many, with a description long enough to take memory", Ref(count), true)
                .AddPositional("rest", "Everything else, described at enough length to take memory", Ref(rest), true);
            const StringViewUtf8 arguments[] = {"name=a value long enough to take memory",
                                                "quoted=\"a quoted value long enough to take memory\"", "count=12",
                                                "one positional argument", "another positional argument"};
            const ProgramArgumentsResult result = builder.Build("program", ArrayView<const StringViewUtf8>(arguments));
            if (result != ProgramArgumentsResult::Success)
            {
                INFO(builder.GetError().GetData());
                CHECK(result == ProgramArgumentsResult::OutOfMemory);
                return false;
            }
            return count == 12 && rest.GetSize() == 2 && quoted == "a quoted value long enough to take memory";
        });
}

TEST_CASE("Building JSON values recovers from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase& allocator)
        {
            Expected<JsonValue, ErrorCode> object = JsonValue::MakeObject(&allocator);
            if (!object.HasValue())
            {
                return false;
            }
            for (i32 i = 0; i < k_element_count; ++i)
            {
                Expected<JsonValue, ErrorCode> array = JsonValue::MakeArray(&allocator);
                if (!array.HasValue() || array.GetValue().PushBack(JsonValue::MakeNumber(i64{i})) != ErrorCode::Success ||
                    array.GetValue().PushBack(JsonValue::MakeString("a string value")) != ErrorCode::Success)
                {
                    return false;
                }
                const u64 size_before = object.GetValue().GetSize();
                static constexpr const char8* k_keys[] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j",
                                                          "k", "l", "m", "n", "o", "p", "q", "r", "s", "t"};
                if (object.GetValue().Insert(k_keys[i], Move(array.GetValue())) != ErrorCode::Success)
                {
                    CHECK(object.GetValue().GetSize() == size_before);
                    return false;
                }
            }
            Expected<StringUtf8, ErrorCode> text = JsonWriter::Serialize(object.GetValue(), &allocator);
            return text.HasValue() && object.GetValue().GetSize() == k_element_count;
        });
}

TEST_CASE("Format recovers from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase& allocator)
        {
            Expected<StringUtf8, ErrorCode> text =
                Format(&allocator, "{} and {} make {:.2f}, written out at enough length to take memory", 1, 2, 3.0);
            if (!text.HasValue())
            {
                return false;
            }
            const u64 size_before = text.GetValue().GetSize();
            if (AppendFormat(text.GetValue(), " and then {} more words to append to it", 5) != ErrorCode::Success)
            {
                CHECK(text.GetValue().GetSize() == size_before);
                return false;
            }
            return true;
        });
}

TEST_CASE("Reading a file recovers from every failed allocation", "[AllocationFailure]")
{
    const char8* path = "allocation-failure-test-file.txt";
    REQUIRE(WriteStringToFile(path, "the contents of a file, long enough that reading it takes memory") == ErrorCode::Success);
    CheckEachAllocationFailing(
        [path](AllocatorBase&)
        {
            Expected<StringUtf8, ErrorCode> text = ReadFileAsString(path);
            Expected<DynamicArray<u8>, ErrorCode> bytes = ReadFileAsBytes(path);
            if (text.HasValue())
            {
                CHECK(text.GetValue().GetSize() == 64);
            }
            return text.HasValue() && bytes.HasValue();
        });
    REQUIRE(DeleteFile(path) == ErrorCode::Success);
}

TEST_CASE("ScopePtr::Create and SharedPtr::Create recover from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase& allocator)
        {
            Expected<ScopePtr<StringUtf8>, ErrorCode> scoped = ScopePtr<StringUtf8>::Create(&allocator);
            Expected<SharedPtr<StringUtf8>, ErrorCode> shared = SharedPtr<StringUtf8>::Create(&allocator);
            if (scoped.HasValue())
            {
                CHECK(scoped.GetValue().IsValid());
            }
            if (shared.HasValue())
            {
                CHECK(shared.GetValue().IsValid());
            }
            return scoped.HasValue() && shared.HasValue();
        });
}

TEST_CASE("SharedPtr recovers from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase& allocator)
        {
            SharedPtr<StringUtf8> first = MakeShared<StringUtf8>(&allocator);
            if (!first.IsValid() || first->Append("a string long enough to take memory of its own") != ErrorCode::Success)
            {
                return false;
            }
            SharedPtr<StringUtf8> second = first.Clone();
            return second.IsValid() && *second.Get() == *first.Get();
        });
}

TEST_CASE("ProgramArgumentsBuilder reports invalid input or running out of memory, never half a message", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase&)
        {
            StringUtf8 name;
            ProgramArgumentsBuilder builder;
            builder.SetSilent(true).AddArgument("name", "The name, with a description long enough to take memory", Ref(name), false);
            const StringViewUtf8 arguments[] = {"an-argument-nobody-defined-with-a-name-long-enough-to-take-memory"};
            const ProgramArgumentsResult result = builder.Build("program", ArrayView<const StringViewUtf8>(arguments));
            if (result == ProgramArgumentsResult::OutOfMemory)
            {
                CHECK(builder.GetError().IsEmpty());
                return false;
            }
            CHECK(result == ProgramArgumentsResult::InvalidArgument);
            return Find(builder.GetError(), "an-argument-nobody-defined").HasValue();
        });
}

TEST_CASE("ProgramArgumentsBuilder help text recovers from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase&)
        {
            StringUtf8 name;
            i32 count = 0;
            DynamicArray<StringUtf8> rest;
            ProgramArgumentsBuilder builder;
            builder.AddProgramDescription("A program with a description long enough to take memory")
                .AddUsageExample("program name=value count=3 and a usage example long enough to take memory")
                .AddArgument("name", "The name, with a description long enough to take memory", Ref(name), false)
                .AddArgument("count", "How many, with a description long enough to take memory", Ref(count), true)
                .AddPositional("rest", "Everything else, described at enough length to take memory", Ref(rest), true);
            Expected<StringUtf8, ErrorCode> help = builder.GetHelpText();
            return help.HasValue() && Find(help.GetValue(), "How many").HasValue();
        });
}

TEST_CASE("InPlaceArray Clone recovers from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase& allocator)
        {
            InPlaceArray<StringUtf8, 4> array;
            for (i32 i = 0; i < 4; ++i)
            {
                Expected<StringUtf8, ErrorCode> text = MakeText(i, &allocator);
                if (!text.HasValue())
                {
                    return false;
                }
                *array[static_cast<u64>(i)] = Move(text.GetValue());
            }
            Expected<InPlaceArray<StringUtf8, 4>, ErrorCode> clone = array.Clone(&allocator);
            return clone.HasValue() && clone->GetUnchecked(3) == *array[3];
        });
}

TEST_CASE("InPlaceArray Create recovers from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing(
        [](AllocatorBase& allocator)
        {
            Expected<StringUtf8, ErrorCode> first = MakeText(0, &allocator);
            Expected<StringUtf8, ErrorCode> second = MakeText(1, &allocator);
            if (!first.HasValue() || !second.HasValue())
            {
                return false;
            }
            const Expected<InPlaceArray<StringUtf8, 3>, ErrorCode> array =
                InPlaceArray<StringUtf8, 3>::Create({Move(first.GetValue()), Move(second.GetValue())}, &allocator);
            if (!array.HasValue())
            {
                CHECK(array.GetError() == ErrorCode::OutOfMemory);
                return false;
            }
            MallocAllocator heap;
            return array->GetUnchecked(0) == MakeText(0, &heap).GetValue() && array->GetUnchecked(1) == MakeText(1, &heap).GetValue() &&
                   array->GetUnchecked(2).IsEmpty();
        });
}

TEST_CASE("GetCpuInfo recovers from every failed allocation", "[AllocationFailure]")
{
    CheckEachAllocationFailing([](AllocatorBase& allocator) { return GetCpuInfo(&allocator).HasValue(); });
}

TEST_CASE("Functions that return memory take it from the allocator they are given", "[AllocationFailure]")
{
    NullAllocator none;
    REQUIRE_FALSE(GetCpuInfo(&none).HasValue());
    REQUIRE_FALSE(Paths::GetCurrentWorkingDirectory(&none).HasValue());
    REQUIRE_FALSE(Paths::NormalizePath("some/relative/path/that/is/long/enough", &none).HasValue());
    REQUIRE_FALSE(Paths::Combine(&none, "a directory with a long name", "file.txt").HasValue());
#if !defined(OPAL_PLATFORM_WEB)
    REQUIRE_FALSE(GetEnvironmentVariable("PATH", &none).HasValue());
#endif

    const char8* path = "allocation-failure-allocator-file.txt";
    REQUIRE(WriteStringToFile(path, "contents long enough that reading them takes memory of their own") == ErrorCode::Success);
    REQUIRE_FALSE(ReadFileAsString(path, &none).HasValue());
    REQUIRE_FALSE(ReadFileAsBytes(path, &none).HasValue());
    REQUIRE(DeleteFile(path) == ErrorCode::Success);

    HashSet<i32> set;
    REQUIRE(set.Insert(1) == ErrorCode::Success);
    REQUIRE_FALSE(set.ToArray(&none).HasValue());
    HashMap<i32, i32> map;
    REQUIRE(map.Insert(1, 2) == ErrorCode::Success);
    REQUIRE_FALSE(map.ToArrayOfKeys(&none).HasValue());

    ProgramArgumentsBuilder builder;
    builder.AddProgramDescription("A program with a description long enough to need memory");
    REQUIRE_FALSE(builder.GetHelpText(&none).HasValue());
}
