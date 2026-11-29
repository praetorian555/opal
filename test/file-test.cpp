#include "test-helpers.h"

#include "../src/file-transfer.h"

#include "opal/container/dynamic-array.h"
#include "opal/container/string.h"
#include "opal/file-system.h"
#include "opal/file.h"
#include "opal/os-error.h"
#include "opal/paths.h"
#include "opal/scope-guard.h"
#include "opal/threading/thread.h"

using namespace Opal;

namespace
{

/** A path in the working directory, removed when the test ends however it ends. */
class TempFile
{
public:
    explicit TempFile(const char* name) : m_path(MakePath(name)) { (void)DeleteFile(m_path); }
    ~TempFile() { (void)DeleteFile(m_path); }
    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;

    [[nodiscard]] const StringUtf8& GetPath() const { return m_path; }

private:
    static StringUtf8 MakePath(const char* name)
    {
#if defined(OPAL_PLATFORM_WEB)
        // Under Node on Windows the working directory is a C:\ path, which POSIX path handling does not read as absolute.
        return Paths::Combine(".", name).GetValue();
#else
        return Paths::Combine(Paths::GetCurrentWorkingDirectory().GetValue(), name).GetValue();
#endif
    }

    StringUtf8 m_path;
};

ArrayView<const u8> Bytes(const char* text)
{
    return ArrayView<const u8>(reinterpret_cast<const u8*>(text), StringViewUtf8(text).GetSize());
}

StringViewUtf8 Text(const DynamicArray<u8>& bytes, u64 size)
{
    return StringViewUtf8(reinterpret_cast<const char8*>(bytes.GetData()), size);
}

File OpenOrFail(const StringUtf8& path, FileAccess access, FileCreation creation)
{
    Expected<File, ErrorCode> file = File::Open(path, FileOpenDesc{.access = access, .creation = creation});
    REQUIRE(file.HasValue());
    return Move(file.GetValue());
}

}  // namespace

TEST_CASE("Opening a file", "[File]")
{
    TempFile temp("file-test-open.bin");

    SECTION("A file that has to exist and does not")
    {
        REQUIRE(File::Open(temp.GetPath()).GetError() == ErrorCode::PathNotFound);
        const StringUtf8 in_missing = Paths::Combine(temp.GetPath(), "below-a-file-that-is-not-there.bin").GetValue();
        REQUIRE(File::Open(in_missing, {.access = FileAccess::Write, .creation = FileCreation::CreateOrTruncate}).GetError() ==
                ErrorCode::PathNotFound);
    }
    SECTION("A path that goes through a file")
    {
        REQUIRE(WriteStringToFile(temp.GetPath(), "a file, not a directory") == ErrorCode::Success);
        const StringUtf8 below_a_file = Paths::Combine(temp.GetPath(), "below-a-file.bin").GetValue();
        REQUIRE(File::Open(below_a_file).GetError() == ErrorCode::PathNotFound);
        REQUIRE(File::Open(below_a_file, {.access = FileAccess::Write, .creation = FileCreation::CreateOrTruncate}).GetError() ==
                ErrorCode::PathNotFound);
    }
    SECTION("A path the OS cannot be given")
    {
#if defined(OPAL_PLATFORM_WINDOWS)
        const char8 not_utf8[] = {'a', static_cast<char8>(0xFF), static_cast<char8>(0xFE), 'b'};
        REQUIRE(File::Open(StringViewUtf8(not_utf8, 4)).GetError() == ErrorCode::InvalidArgument);
#else
        StringUtf8 too_long;
        REQUIRE(too_long.Resize(64 * 1024, 'a') == ErrorCode::Success);
        REQUIRE(File::Open(too_long).GetError() == ErrorCode::InvalidArgument);
#endif
    }
    SECTION("A directory")
    {
        REQUIRE(File::Open(".").GetError() == ErrorCode::OSFailure);
        REQUIRE(GetLastOSError() != 0);
        REQUIRE(File::Open(".", {.access = FileAccess::ReadWrite}).GetError() == ErrorCode::OSFailure);
        REQUIRE(ReadFileAsBytes(".").GetError() == ErrorCode::OSFailure);
    }
    SECTION("Emptying a file opened for reading only is refused, and the file is left alone")
    {
        REQUIRE(WriteStringToFile(temp.GetPath(), "kept") == ErrorCode::Success);
        REQUIRE(File::Open(temp.GetPath(), {.access = FileAccess::Read, .creation = FileCreation::CreateOrTruncate}).GetError() ==
                ErrorCode::InvalidArgument);
        REQUIRE(*ReadFileAsString(temp.GetPath()) == "kept");
    }
    SECTION("CreateNew fails on a file that exists")
    {
        File created = OpenOrFail(temp.GetPath(), FileAccess::Write, FileCreation::CreateNew);
        REQUIRE(created.IsValid());
        REQUIRE(File::Open(temp.GetPath(), {.access = FileAccess::Write, .creation = FileCreation::CreateNew}).GetError() ==
                ErrorCode::AlreadyExists);
    }
    SECTION("OpenOrCreate keeps what is there, CreateOrTruncate empties it")
    {
        REQUIRE(WriteStringToFile(temp.GetPath(), "kept") == ErrorCode::Success);
        {
            File file = OpenOrFail(temp.GetPath(), FileAccess::ReadWrite, FileCreation::OpenOrCreate);
            REQUIRE(*file.GetSize() == 4);
        }
        File file = OpenOrFail(temp.GetPath(), FileAccess::ReadWrite, FileCreation::CreateOrTruncate);
        REQUIRE(*file.GetSize() == 0);
    }
    SECTION("A file opened for reading cannot be written")
    {
        REQUIRE(WriteStringToFile(temp.GetPath(), "read only") == ErrorCode::Success);
        File file = OpenOrFail(temp.GetPath(), FileAccess::Read, FileCreation::OpenExisting);
        REQUIRE(file.Write(Bytes("x")) == ErrorCode::OSFailure);
        REQUIRE(GetLastOSError() != 0);
    }
}

TEST_CASE("Reading and writing at the position", "[File]")
{
    TempFile temp("file-test-position.bin");
    File file = OpenOrFail(temp.GetPath(), FileAccess::ReadWrite, FileCreation::CreateOrTruncate);
    REQUIRE(file.Write(Bytes("hello, ")) == ErrorCode::Success);
    REQUIRE(file.Write(Bytes("world")) == ErrorCode::Success);
    REQUIRE(*file.GetSize() == 12);

    REQUIRE(*file.Seek(0, SeekOrigin::Begin) == 0);
    DynamicArray<u8> buffer = DynamicArray<u8>::Create(32).GetValue();

    SECTION("Read gives what there is, then zero at the end")
    {
        Expected<u64, ErrorCode> read_count = file.Read(ArrayView<u8>(buffer));
        REQUIRE(read_count.HasValue());
        REQUIRE(Text(buffer, read_count.GetValue()) == "hello, world");
        REQUIRE(*file.Read(ArrayView<u8>(buffer)) == 0);
    }
    SECTION("ReadExact fills the buffer, or reports the end of the file")
    {
        REQUIRE(file.ReadExact(ArrayView<u8>(buffer.GetData(), 5)) == ErrorCode::Success);
        REQUIRE(Text(buffer, 5) == "hello");
        REQUIRE(file.ReadExact(ArrayView<u8>(buffer.GetData(), 10)) == ErrorCode::EndOfFile);
    }
    SECTION("Seek from each origin")
    {
        REQUIRE(*file.Seek(7, SeekOrigin::Begin) == 7);
        REQUIRE(*file.Seek(2, SeekOrigin::Current) == 9);
        REQUIRE(*file.Seek(-5, SeekOrigin::End) == 7);
        REQUIRE(file.ReadExact(ArrayView<u8>(buffer.GetData(), 5)) == ErrorCode::Success);
        REQUIRE(Text(buffer, 5) == "world");
        REQUIRE(file.Seek(-100, SeekOrigin::Begin).GetError() == ErrorCode::OSFailure);
    }
    SECTION("Writing over the middle")
    {
        REQUIRE(*file.Seek(7, SeekOrigin::Begin) == 7);
        REQUIRE(file.Write(Bytes("WORLD")) == ErrorCode::Success);
        REQUIRE(file.Flush() == ErrorCode::Success);
        REQUIRE(file.Close() == ErrorCode::Success);
        REQUIRE(*ReadFileAsString(temp.GetPath()) == "hello, WORLD");
    }
}

TEST_CASE("Reading and writing at an offset", "[File]")
{
    TempFile temp("file-test-offset.bin");
    File file = OpenOrFail(temp.GetPath(), FileAccess::ReadWrite, FileCreation::CreateOrTruncate);
    REQUIRE(file.WriteAt(0, Bytes("0123456789")) == ErrorCode::Success);
    DynamicArray<u8> buffer = DynamicArray<u8>::Create(16).GetValue();

    REQUIRE(file.ReadExactAt(3, ArrayView<u8>(buffer.GetData(), 4)) == ErrorCode::Success);
    REQUIRE(Text(buffer, 4) == "3456");
    REQUIRE(*file.ReadAt(8, ArrayView<u8>(buffer)) == 2);
    REQUIRE(*file.ReadAt(10, ArrayView<u8>(buffer)) == 0);
    REQUIRE(*file.ReadAt(1000, ArrayView<u8>(buffer)) == 0);
    REQUIRE(file.ReadExactAt(8, ArrayView<u8>(buffer.GetData(), 4)) == ErrorCode::EndOfFile);

    REQUIRE(file.WriteAt(12, Bytes("AB")) == ErrorCode::Success);
    REQUIRE(*file.GetSize() == 14);
    REQUIRE(file.ReadExactAt(10, ArrayView<u8>(buffer.GetData(), 4)) == ErrorCode::Success);
    REQUIRE(buffer.GetUnchecked(0) == 0);
    REQUIRE(buffer.GetUnchecked(1) == 0);
    REQUIRE(Text(buffer, 4).GetData()[2] == 'A');
}

TEST_CASE("Appending to a file", "[File]")
{
    TempFile temp("file-test-append.bin");
    const FileOpenDesc desc{.access = FileAccess::Write, .creation = FileCreation::OpenOrCreate, .append = true};

    SECTION("Two writers add to one file without writing over each other")
    {
        REQUIRE(WriteStringToFile(temp.GetPath(), "start,") == ErrorCode::Success);
        Expected<File, ErrorCode> first = File::Open(temp.GetPath(), desc);
        Expected<File, ErrorCode> second = File::Open(temp.GetPath(), desc);
        REQUIRE(first.HasValue());
        REQUIRE(second.HasValue());
        REQUIRE(first.GetValue().Write(Bytes("one,")) == ErrorCode::Success);
        REQUIRE(second.GetValue().Write(Bytes("two,")) == ErrorCode::Success);
        REQUIRE(first.GetValue().Write(Bytes("three")) == ErrorCode::Success);
        REQUIRE(first.GetValue().Close() == ErrorCode::Success);
        REQUIRE(second.GetValue().Close() == ErrorCode::Success);
        REQUIRE(*ReadFileAsString(temp.GetPath()) == "start,one,two,three");
    }
    SECTION("A write goes to the end wherever the position is, in pieces too")
    {
        const u64 piece_size = GENERATE(as<u64>{}, 0, 2);
        REQUIRE(WriteStringToFile(temp.GetPath(), "start,") == ErrorCode::Success);
        Expected<File, ErrorCode> file = File::Open(temp.GetPath(), desc);
        REQUIRE(file.HasValue());
        REQUIRE(*file.GetValue().Seek(0, SeekOrigin::Begin) == 0);
        const u64 previous = Impl::SetFileTransferPieceSize(piece_size);
        const ErrorCode write_error = file.GetValue().Write(Bytes("the end"));
        (void)Impl::SetFileTransferPieceSize(previous);
        REQUIRE(write_error == ErrorCode::Success);
        REQUIRE(*file.GetValue().Seek(0, SeekOrigin::Current) == 13);
        REQUIRE(file.GetValue().Close() == ErrorCode::Success);
        REQUIRE(*ReadFileAsString(temp.GetPath()) == "start,the end");
    }
    SECTION("The whole-file appends go through it")
    {
        REQUIRE(AppendStringToFile(temp.GetPath(), "created,") == ErrorCode::Success);
        REQUIRE(AppendBytesToFile(temp.GetPath(), Bytes("added")) == ErrorCode::Success);
        REQUIRE(*ReadFileAsString(temp.GetPath()) == "created,added");
    }
    SECTION("WriteAt is refused, and so is opening for reading only")
    {
        Expected<File, ErrorCode> file = File::Open(temp.GetPath(), desc);
        REQUIRE(file.HasValue());
        REQUIRE(file.GetValue().WriteAt(0, Bytes("x")) == ErrorCode::InvalidArgument);
        REQUIRE(File::Open(temp.GetPath(), {.access = FileAccess::Read, .append = true}).GetError() == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("Reading at offsets from several threads", "[File]")
{
    OPAL_SKIP_WITHOUT_THREADS();
    TempFile temp("file-test-threads.bin");
    constexpr u64 k_block = 4096;
    constexpr u64 k_thread_count = 4;
    DynamicArray<u8> content = DynamicArray<u8>::Create(k_block * k_thread_count).GetValue();
    for (u64 i = 0; i < content.GetSize(); ++i)
    {
        content.GetUnchecked(i) = static_cast<u8>(i / k_block + 1);
    }
    REQUIRE(WriteBytesToFile(temp.GetPath(), ArrayView<const u8>(content.GetData(), content.GetSize())) == ErrorCode::Success);

    File file = OpenOrFail(temp.GetPath(), FileAccess::Read, FileCreation::OpenExisting);
    u64 mismatches[k_thread_count] = {};
    DynamicArray<ThreadHandle> threads;
    for (u64 t = 0; t < k_thread_count; ++t)
    {
        Expected<ThreadHandle, ErrorCode> thread = CreateThread(
            [&file, &mismatches, t]
            {
                u8 block[k_block];
                for (i32 round = 0; round < 20; ++round)
                {
                    if (file.ReadExactAt(t * k_block, ArrayView<u8>(block, k_block)) != ErrorCode::Success)
                    {
                        ++mismatches[t];
                        continue;
                    }
                    for (const u8 byte : block)
                    {
                        mismatches[t] += byte == static_cast<u8>(t + 1) ? 0 : 1;
                    }
                }
            });
        REQUIRE(thread.HasValue());
        REQUIRE(threads.PushBack(thread.GetValue()) == ErrorCode::Success);
    }
    for (const ThreadHandle& thread : threads)
    {
        JoinThread(thread);
    }
    for (const u64 count : mismatches)
    {
        REQUIRE(count == 0);
    }
}

TEST_CASE("Changing the size of a file", "[File]")
{
    TempFile temp("file-test-size.bin");
    File file = OpenOrFail(temp.GetPath(), FileAccess::ReadWrite, FileCreation::CreateOrTruncate);
    REQUIRE(file.Write(Bytes("abcdefgh")) == ErrorCode::Success);
    REQUIRE(*file.Seek(2, SeekOrigin::Begin) == 2);

    REQUIRE(file.SetSize(4) == ErrorCode::Success);
    REQUIRE(*file.GetSize() == 4);
    REQUIRE(*file.Seek(0, SeekOrigin::Current) == 2);

    REQUIRE(file.SetSize(6) == ErrorCode::Success);
    DynamicArray<u8> buffer = DynamicArray<u8>::Create(6).GetValue();
    REQUIRE(file.ReadExactAt(0, ArrayView<u8>(buffer)) == ErrorCode::Success);
    REQUIRE(Text(buffer, 4) == "abcd");
    REQUIRE(buffer.GetUnchecked(4) == 0);
    REQUIRE(buffer.GetUnchecked(5) == 0);
}

TEST_CASE("An invalid file", "[File]")
{
    File file;
    REQUIRE(!file.IsValid());
    u8 byte = 0;
    REQUIRE(file.Read(ArrayView<u8>(&byte, 1)).GetError() == ErrorCode::InvalidArgument);
    REQUIRE(file.Write(ArrayView<const u8>(&byte, 1)) == ErrorCode::InvalidArgument);
    REQUIRE(file.GetSize().GetError() == ErrorCode::InvalidArgument);
    REQUIRE(file.Close() == ErrorCode::Success);

    TempFile temp("file-test-moved.bin");
    File opened = OpenOrFail(temp.GetPath(), FileAccess::Write, FileCreation::CreateOrTruncate);
    File moved = Move(opened);
    REQUIRE(!opened.IsValid());
    REQUIRE(moved.IsValid());
    REQUIRE(opened.Write(ArrayView<const u8>(&byte, 1)) == ErrorCode::InvalidArgument);
    REQUIRE(moved.Close() == ErrorCode::Success);
    REQUIRE(!moved.IsValid());
    REQUIRE(moved.Close() == ErrorCode::Success);
}

TEST_CASE("Reads and writes go in pieces", "[File]")
{
    TempFile temp("file-test-pieces.bin");
    const u64 piece_size = GENERATE(as<u64>{}, 1, 3, 64);
    const u64 previous = Impl::SetFileTransferPieceSize(piece_size);
    OPAL_DEFER
    {
        (void)Impl::SetFileTransferPieceSize(previous);
    };

    DynamicArray<u8> content = DynamicArray<u8>::Create(200).GetValue();
    for (u64 i = 0; i < content.GetSize(); ++i)
    {
        content.GetUnchecked(i) = static_cast<u8>(i * 7);
    }
    File file = OpenOrFail(temp.GetPath(), FileAccess::ReadWrite, FileCreation::CreateOrTruncate);
    const ErrorCode write_error = file.Write(ArrayView<const u8>(content.GetData(), content.GetSize()));
    const ErrorCode write_at_error = file.WriteAt(150, ArrayView<const u8>(content.GetData(), 100));
    DynamicArray<u8> read_back = DynamicArray<u8>::Create(250).GetValue();
    const ErrorCode read_error = file.ReadExactAt(0, ArrayView<u8>(read_back));
    const Expected<u64, ErrorCode> single = file.ReadAt(0, ArrayView<u8>(read_back));

    REQUIRE(write_error == ErrorCode::Success);
    REQUIRE(write_at_error == ErrorCode::Success);
    REQUIRE(read_error == ErrorCode::Success);
    REQUIRE(single.GetValue() == (piece_size < 250 ? piece_size : 250));
    for (u64 i = 0; i < 150; ++i)
    {
        REQUIRE(read_back.GetUnchecked(i) == static_cast<u8>(i * 7));
    }
    for (u64 i = 0; i < 100; ++i)
    {
        REQUIRE(read_back.GetUnchecked(150 + i) == static_cast<u8>(i * 7));
    }
}
