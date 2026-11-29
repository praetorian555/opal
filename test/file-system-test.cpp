#include "opal/file-system.h"

#include <stdio.h>

#if defined(OPAL_PLATFORM_POSIX)
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "opal/paths.h"
#include "opal/container/hash-set.h"
#include "opal/container/hash-map.h"

#include "test-helpers.h"

#include "../src/file-transfer.h"

using namespace Opal;

namespace
{

void WriteDataToFile(const StringUtf8& path, const void* data, Opal::u64 size)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    FILE* f = nullptr;
    fopen_s(&f, *path, "wb");
#else
    FILE* f = fopen(*path, "wb");
#endif
    REQUIRE(f != nullptr);
    fwrite(data, 1, size, f);
    fclose(f);
}

// Unwrap the success case so the tests that are not about failure stay about what they read back.
StringUtf8 CwdOrFail()
{
#if defined(OPAL_PLATFORM_WEB)
    // Under Node on Windows the working directory is a C:\ path, which POSIX path handling does not read as absolute, and these tests
    // only want a directory to write in. A browser's working directory is "/".
    return StringUtf8(".");
#else
    Expected<StringUtf8, ErrorCode> result = Paths::GetCurrentWorkingDirectory();
    REQUIRE(result.HasValue());
    return std::move(result).GetValue();
#endif
}

template <typename... Args>
StringUtf8 CombineOrFail(Args&&... args)
{
    Expected<StringUtf8, ErrorCode> result = Paths::Combine(std::forward<Args>(args)...);
    REQUIRE(result.HasValue());
    return std::move(result).GetValue();
}

StringUtf8 ReadStringOrFail(const StringUtf8& path)
{
    Expected<StringUtf8, ErrorCode> result = ReadFileAsString(path);
    REQUIRE(result.HasValue());
    return std::move(result).GetValue();
}

DynamicArray<u8> ReadBytesOrFail(const StringUtf8& path)
{
    Expected<DynamicArray<u8>, ErrorCode> result = ReadFileAsBytes(path);
    REQUIRE(result.HasValue());
    return std::move(result).GetValue();
}

DynamicArray<DirectoryEntry> CollectOrFail(StringUtf8 path, const DirectoryContentsDesc& desc = {})
{
    Expected<DynamicArray<DirectoryEntry>, ErrorCode> result = CollectDirectoryContents(std::move(path), desc);
    REQUIRE(result.HasValue());
    return std::move(result).GetValue();
}

/**
 * Remembers every path a test builds and removes whatever still exists when the scope ends.
 *
 * A failed REQUIRE aborts the rest of the section, so a test that creates a file and deletes it on the last line
 * leaves that file behind the moment anything before it fails. The next run then fails on its own
 * REQUIRE(!Exists(path)) precondition and reports a defect in code that is fine. This guard makes the leftovers go
 * away regardless of where a section stops.
 */
class ScopedTestPaths
{
public:
    ScopedTestPaths() = default;
    ScopedTestPaths(const ScopedTestPaths&) = delete;
    ScopedTestPaths& operator=(const ScopedTestPaths&) = delete;

    ~ScopedTestPaths()
    {
        // Reverse order, so a directory is only reached once the entries registered under it are gone.
        for (u64 i = m_paths.GetSize(); i > 0; --i)
        {
            const StringUtf8& path = *m_paths[i - 1];
            if (!Exists(path))
            {
                continue;
            }
            if (IsDirectory(path))
            {
                (void)DeleteDirectory(path);
            }
            else
            {
                (void)DeleteFile(path);
            }
        }
    }

    /** Combine the parts into a path and remember it for cleanup. */
    template <typename... Args>
    StringUtf8 Path(Args&&... args)
    {
        StringUtf8 path = CombineOrFail(std::forward<Args>(args)...);
        REQUIRE(m_paths.PushBack(path.Clone().GetValue()) == ErrorCode::Success);
        return path;
    }

private:
    DynamicArray<StringUtf8> m_paths;
};

/** Lowers how many bytes a whole-file read or write hands the OS at once, for the length of a scope. */
class ScopedTransferPieceSize
{
public:
    explicit ScopedTransferPieceSize(u64 size) : m_previous(Impl::SetFileTransferPieceSize(size)) {}
    ScopedTransferPieceSize(const ScopedTransferPieceSize&) = delete;
    ScopedTransferPieceSize& operator=(const ScopedTransferPieceSize&) = delete;
    ~ScopedTransferPieceSize() { (void)Impl::SetFileTransferPieceSize(m_previous); }

private:
    u64 m_previous;
};

DynamicArray<u8> MakePattern(u64 size, u8 seed)
{
    DynamicArray<u8> bytes;
    REQUIRE(bytes.Resize(size, static_cast<u8>(0)) == ErrorCode::Success);
    for (u64 i = 0; i < size; ++i)
    {
        bytes.GetUnchecked(i) = static_cast<u8>((i * 31 + seed) & 0xFF);
    }
    return bytes;
}

bool HoldsPattern(const DynamicArray<u8>& bytes, u64 offset, u64 size, u8 seed)
{
    for (u64 i = 0; i < size; ++i)
    {
        if (bytes.GetUnchecked(offset + i) != static_cast<u8>((i * 31 + seed) & 0xFF))
        {
            return false;
        }
    }
    return true;
}

}  // namespace

TEST_CASE("Whole-file reads and writes go in pieces", "[FileSystem]")
{
    ScopedTestPaths temp;
    const StringUtf8 directory = CwdOrFail();
    const u64 piece_size = GENERATE(as<u64>{}, 1, 7, 64);
    const ScopedTransferPieceSize scoped_piece_size(piece_size);

    SECTION("Bytes")
    {
        const StringUtf8 file_path = temp.Path(directory, "transfer-pieces.bin");
        const DynamicArray<u8> first = MakePattern(100, 3);
        const DynamicArray<u8> second = MakePattern(45, 9);
        REQUIRE(WriteBytesToFile(file_path, ArrayView<const u8>(first.GetData(), first.GetSize())) == ErrorCode::Success);
        REQUIRE(AppendBytesToFile(file_path, ArrayView<const u8>(second.GetData(), second.GetSize())) == ErrorCode::Success);

        const DynamicArray<u8> read_back = ReadBytesOrFail(file_path);
        REQUIRE(read_back.GetSize() == 145);
        REQUIRE(HoldsPattern(read_back, 0, 100, 3));
        REQUIRE(HoldsPattern(read_back, 100, 45, 9));
    }
    SECTION("Text")
    {
        const StringUtf8 file_path = temp.Path(directory, "transfer-pieces.txt");
        const StringViewUtf8 text = "The quick brown fox jumps over the lazy dog, and then once more.";
        REQUIRE(WriteStringToFile(file_path, text) == ErrorCode::Success);
        REQUIRE(AppendStringToFile(file_path, text) == ErrorCode::Success);

        const StringUtf8 read_back = ReadStringOrFail(file_path);
        REQUIRE(read_back.GetSize() == 2 * text.GetSize());
        REQUIRE(StringViewUtf8(read_back.GetData(), text.GetSize()) == text);
        REQUIRE(StringViewUtf8(read_back.GetData() + text.GetSize(), text.GetSize()) == text);
    }
}

// Writes a file of just over 4 GiB, so it takes 8 GiB of disk and 4 GiB of memory: run it by name or with [LargeFile].
TEST_CASE("Whole-file reads and writes past 4 GiB", "[.][LargeFile]")
{
    ScopedTestPaths temp;
    const StringUtf8 directory = CwdOrFail();
    const StringUtf8 source_path = temp.Path(directory, "large-file-source.bin");
    const StringUtf8 copy_path = temp.Path(directory, "large-file-copy.bin");
    constexpr u64 k_size = (u64{4} << 30) + 4096;

    // The OS fills the skipped range with zeros, so only the tail is written.
    const DynamicArray<u8> tail = MakePattern(4096, 5);
#if defined(OPAL_PLATFORM_WINDOWS)
    FILE* file = nullptr;
    fopen_s(&file, *source_path, "wb");
    REQUIRE(file != nullptr);
    REQUIRE(_fseeki64(file, static_cast<i64>(k_size - tail.GetSize()), SEEK_SET) == 0);
#else
    FILE* file = fopen(*source_path, "wb");
    REQUIRE(file != nullptr);
    REQUIRE(fseeko(file, static_cast<off_t>(k_size - tail.GetSize()), SEEK_SET) == 0);
#endif
    REQUIRE(fwrite(tail.GetData(), 1, tail.GetSize(), file) == tail.GetSize());
    fclose(file);

    {
        const DynamicArray<u8> whole = ReadBytesOrFail(source_path);
        REQUIRE(whole.GetSize() == k_size);
        REQUIRE(HoldsPattern(whole, k_size - tail.GetSize(), tail.GetSize(), 5));
        REQUIRE(WriteBytesToFile(copy_path, ArrayView<const u8>(whole.GetData(), whole.GetSize())) == ErrorCode::Success);
    }

    const u8 marker[] = {0xAB, 0xCD};
    REQUIRE(AppendBytesToFile(copy_path, ArrayView<const u8>(marker)) == ErrorCode::Success);
    Expected<FileStatus, ErrorCode> status = GetFileStatus(copy_path);
    REQUIRE(status.HasValue());
    REQUIRE(status.GetValue().size == k_size + sizeof(marker));

    const DynamicArray<u8> copy = ReadBytesOrFail(copy_path);
    REQUIRE(copy.GetSize() == k_size + sizeof(marker));
    REQUIRE(HoldsPattern(copy, k_size - tail.GetSize(), tail.GetSize(), 5));
    REQUIRE(copy.GetUnchecked(k_size) == 0xAB);
    REQUIRE(copy.GetUnchecked(k_size + 1) == 0xCD);
}

TEST_CASE("Exists", "[FileSystem]")
{
    SECTION("Empty path")
    {
        auto exists = Exists("");
        REQUIRE(!exists);
    }
    SECTION("Non-existing paths")
    {
        auto exists = Exists("this-does-not-exist");
        REQUIRE(!exists);
    }
    SECTION("Existing paths")
    {
        auto exists = Exists(".");
        REQUIRE(exists);
    }
}

TEST_CASE("Creating and deleting a file", "[FileSystem]")
{
    ScopedTestPaths temp;
    StringUtf8 path;
    path = CwdOrFail();
    SECTION("Create and delete a file")
    {
        path = temp.Path(path, "example.txt");
        REQUIRE(!Opal::Exists(path));
        REQUIRE(CreateFile(path) == ErrorCode::Success);
        REQUIRE(Opal::Exists(path));
        REQUIRE(DeleteFile(path) == ErrorCode::Success);
        REQUIRE(!Opal::Exists(path));
    }
    SECTION("Try to create a file if part of the path does not exist")
    {
        path = temp.Path(path, "test-dir", "example.txt");
        REQUIRE(!Exists(path));
        REQUIRE(CreateFile(path) == ErrorCode::PathNotFound);
    }
    SECTION("Try to create a file that already exists")
    {
        path = temp.Path(path, "example.txt");
        REQUIRE(!Exists(path));
        REQUIRE(CreateFile(path) == ErrorCode::Success);
        REQUIRE(Exists(path));
        REQUIRE(CreateFile(path, true) == ErrorCode::AlreadyExists);
        REQUIRE(CreateFile(path) == ErrorCode::Success);
        REQUIRE(DeleteFile(path) == ErrorCode::Success);
        REQUIRE(!Opal::Exists(path));
    }
    SECTION("Try to delete non-existent file")
    {
        path = temp.Path(path, "example.txt");
        REQUIRE(!Exists(path));
        REQUIRE(DeleteFile(path) == ErrorCode::PathNotFound);
    }
}

TEST_CASE("Creating and destroying directory", "[FileSystem]")
{
    ScopedTestPaths temp;
    StringUtf8 path;
    path = CwdOrFail();
    SECTION("Create and delete a directory")
    {
        path = temp.Path(path, "test-dir");
        REQUIRE(!Opal::Exists(path));
        REQUIRE(CreateDirectory(path) == ErrorCode::Success);
        REQUIRE(Opal::Exists(path));
        REQUIRE(DeleteDirectory(path) == ErrorCode::Success);
        REQUIRE(!Opal::Exists(path));
    }
    SECTION("Try to create a directory if part of the path does not exist")
    {
        path = temp.Path(path, "test-dir");
        REQUIRE(!Opal::Exists(path));
        path = temp.Path(path, "test-dir-2");
        REQUIRE(!Opal::Exists(path));
        REQUIRE(CreateDirectory(path) == ErrorCode::PathNotFound);
        REQUIRE(!Opal::Exists(path));
    }
    SECTION("Try to create a directory that already exist")
    {
        path = temp.Path(path, "test-dir");
        REQUIRE(!Opal::Exists(path));
        REQUIRE(CreateDirectory(path) == ErrorCode::Success);
        REQUIRE(Opal::Exists(path));
        REQUIRE(CreateDirectory(path, true) == ErrorCode::AlreadyExists);
        REQUIRE(CreateDirectory(path) == ErrorCode::Success);
        REQUIRE(Opal::Exists(path));
        REQUIRE(DeleteDirectory(path) == ErrorCode::Success);
        REQUIRE(!Opal::Exists(path));
    }
    SECTION("Try to delete non-existent directory")
    {
        path = temp.Path(path, "test-dir");
        REQUIRE(!Opal::Exists(path));
        REQUIRE(DeleteDirectory(path) == ErrorCode::PathNotFound);
        REQUIRE(!Opal::Exists(path));
    }
    SECTION("Try to delete non-empty directory")
    {
        path = temp.Path(path, "test-dir");
        REQUIRE(!Opal::Exists(path));
        REQUIRE(CreateDirectory(path) == ErrorCode::Success);
        REQUIRE(Opal::Exists(path));
        const StringUtf8 file_path = temp.Path(path, "test-file");
        REQUIRE(!Opal::Exists(file_path));
        REQUIRE(CreateFile(file_path) == ErrorCode::Success);
        REQUIRE(Opal::Exists(file_path));
        REQUIRE(DeleteDirectory(path) == ErrorCode::NotEmpty);
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
        REQUIRE(DeleteDirectory(path) == ErrorCode::Success);
    }
}

template<> struct std::hash<Opal::StringUtf8> {
    size_t operator()(const Opal::StringUtf8& s) const noexcept {
        return Opal::Hash::CalcRawArray(reinterpret_cast<const Opal::u8*>(s.GetData()), s.GetSize());
    }
};

TEST_CASE("Iterate over directory contents", "[FileSystem]")
{
    ScopedTestPaths temp;
    StringUtf8 path;
    path = CwdOrFail();
    SECTION("Directory doesn't exist")
    {
        path = temp.Path(path, "test-dir");
        REQUIRE(!Opal::Exists(path));
        REQUIRE(Opal::CollectDirectoryContents(std::move(path)).GetError() == ErrorCode::PathNotFound);
    }
    SECTION("Path is not to directory")
    {
        path = temp.Path( path, "test-dir");
        REQUIRE(!Opal::Exists(path));
        REQUIRE(CreateFile(path) == ErrorCode::Success);
        REQUIRE(Opal::Exists(path));
        REQUIRE(Opal::CollectDirectoryContents(path.Clone().GetValue()).GetError() == ErrorCode::NotDirectory);
        REQUIRE(DeleteFile(path) == ErrorCode::Success);
    }
    SECTION("Collect child contents, no recursive search")
    {
        HashSet<StringUtf8> dir_paths;
        HashMap<StringUtf8, bool> path_types;
        path = temp.Path(path, "test-dir");
        REQUIRE(!Opal::Exists(path));
        REQUIRE(CreateDirectory(path) == ErrorCode::Success);
        REQUIRE(Opal::Exists(path));
        StringUtf8 first_file = temp.Path(path, "test-file");
        REQUIRE(dir_paths.Insert(first_file.Clone().GetValue()) == ErrorCode::Success);
        REQUIRE(path_types.Insert(first_file.Clone().GetValue(), false) == ErrorCode::Success);
        REQUIRE(!Opal::Exists(first_file));
        REQUIRE(CreateFile(first_file) == ErrorCode::Success);
        StringUtf8 another_dir = temp.Path( path, "another-dir");
        REQUIRE(dir_paths.Insert(another_dir.Clone().GetValue()) == ErrorCode::Success);
        REQUIRE(path_types.Insert(another_dir.Clone().GetValue(), true) == ErrorCode::Success);
        REQUIRE(CreateDirectory(another_dir) == ErrorCode::Success);
        REQUIRE(Opal::Exists(another_dir));
        const StringUtf8 another_file = temp.Path(another_dir, "another-file");
        REQUIRE(dir_paths.Insert(another_file.Clone().GetValue()) == ErrorCode::Success);
        REQUIRE(path_types.Insert(another_file.Clone().GetValue(), false) == ErrorCode::Success);
        REQUIRE(CreateFile(another_file) == ErrorCode::Success);
        REQUIRE(Opal::Exists(another_file));
        DynamicArray<DirectoryEntry> children;
        children = CollectOrFail(path.Clone().GetValue());
        REQUIRE(children.GetSize() == 2);
        for (const DirectoryEntry& e : children)
        {
            REQUIRE(dir_paths.Contains(e.path));
            REQUIRE(*path_types.GetValue(e.path) == e.is_directory);
            REQUIRE(dir_paths.Erase(e.path) == ErrorCode::Success);
            REQUIRE(path_types.Erase(e.path) == ErrorCode::Success);
        }
        REQUIRE(DeleteFile(first_file) == ErrorCode::Success);
        REQUIRE(DeleteFile(another_file) == ErrorCode::Success);
        REQUIRE(DeleteDirectory(another_dir) == ErrorCode::Success);
        REQUIRE(DeleteDirectory(path) == ErrorCode::Success);
        REQUIRE(!Opal::Exists(path));
    }
    SECTION("Collect child contents, do recursive search")
    {
        HashSet<StringUtf8> dir_paths;
        HashMap<StringUtf8, bool> path_types;
        path = temp.Path(path, "test-dir");
        REQUIRE(!Opal::Exists(path));
        REQUIRE(CreateDirectory(path) == ErrorCode::Success);
        REQUIRE(Opal::Exists(path));
        StringUtf8 first_file = temp.Path(path, "test-file");
        REQUIRE(dir_paths.Insert(first_file.Clone().GetValue()) == ErrorCode::Success);
        REQUIRE(path_types.Insert(first_file.Clone().GetValue(), false) == ErrorCode::Success);
        REQUIRE(!Opal::Exists(first_file));
        REQUIRE(CreateFile(first_file) == ErrorCode::Success);
        StringUtf8 another_dir = temp.Path(path, "another-dir");
        REQUIRE(dir_paths.Insert(another_dir.Clone().GetValue()) == ErrorCode::Success);
        REQUIRE(path_types.Insert(another_dir.Clone().GetValue(), true) == ErrorCode::Success);
        REQUIRE(CreateDirectory(another_dir) == ErrorCode::Success);
        REQUIRE(Opal::Exists(another_dir));
        const StringUtf8 another_file = temp.Path( another_dir, "another-file");
        REQUIRE(dir_paths.Insert(another_file.Clone().GetValue()) == ErrorCode::Success);
        REQUIRE(path_types.Insert(another_file.Clone().GetValue(), false) == ErrorCode::Success);
        REQUIRE(CreateFile(another_file) == ErrorCode::Success);
        REQUIRE(Opal::Exists(another_file));
        DynamicArray<DirectoryEntry> children;
        children = CollectOrFail(path.Clone().GetValue(), {.recursive = true});
        REQUIRE(children.GetSize() == 3);
        for (const DirectoryEntry& e : children)
        {
            REQUIRE(dir_paths.Contains(e.path));
            REQUIRE(*path_types.GetValue(e.path) == e.is_directory);
            REQUIRE(dir_paths.Erase(e.path) == ErrorCode::Success);
            REQUIRE(path_types.Erase(e.path) == ErrorCode::Success);
        }
        REQUIRE(DeleteFile(first_file) == ErrorCode::Success);
        REQUIRE(DeleteFile(another_file) == ErrorCode::Success);
        REQUIRE(DeleteDirectory(another_dir) == ErrorCode::Success);
        REQUIRE(DeleteDirectory(path) == ErrorCode::Success);
        REQUIRE(!Opal::Exists(path));
    }
    SECTION("Collect child contents, do recursive search, ignore directories")
    {
        HashSet<StringUtf8> dir_paths;
        HashMap<StringUtf8, bool> path_types;
        path = temp.Path(path, "test-dir");
        REQUIRE(!Opal::Exists(path));
        REQUIRE(CreateDirectory(path) == ErrorCode::Success);
        REQUIRE(Opal::Exists(path));
        StringUtf8 first_file = temp.Path(path, "test-file");
        REQUIRE(dir_paths.Insert(first_file.Clone().GetValue()) == ErrorCode::Success);
        REQUIRE(path_types.Insert(first_file.Clone().GetValue(), false) == ErrorCode::Success);
        REQUIRE(!Opal::Exists(first_file));
        REQUIRE(CreateFile(first_file) == ErrorCode::Success);
        StringUtf8 another_dir = temp.Path(path, "another-dir");
        REQUIRE(dir_paths.Insert(another_dir.Clone().GetValue()) == ErrorCode::Success);
        REQUIRE(path_types.Insert(another_dir.Clone().GetValue(), true) == ErrorCode::Success);
        REQUIRE(CreateDirectory(another_dir) == ErrorCode::Success);
        REQUIRE(Opal::Exists(another_dir));
        const StringUtf8 another_file = temp.Path(another_dir, "another-file");
        REQUIRE(dir_paths.Insert(another_file.Clone().GetValue()) == ErrorCode::Success);
        REQUIRE(path_types.Insert(another_file.Clone().GetValue(), false) == ErrorCode::Success);
        REQUIRE(CreateFile(another_file) == ErrorCode::Success);
        REQUIRE(Opal::Exists(another_file));
        DynamicArray<DirectoryEntry> children;
        children = CollectOrFail(path.Clone().GetValue(), {.include_directories = false, .recursive = true});
        REQUIRE(children.GetSize() == 2);
        for (const DirectoryEntry& e : children)
        {
            REQUIRE(dir_paths.Contains(e.path));
            REQUIRE(*path_types.GetValue(e.path) == e.is_directory);
            REQUIRE(dir_paths.Erase(e.path) == ErrorCode::Success);
            REQUIRE(path_types.Erase(e.path) == ErrorCode::Success);
        }
        REQUIRE(DeleteFile(first_file) == ErrorCode::Success);
        REQUIRE(DeleteFile(another_file) == ErrorCode::Success);
        REQUIRE(DeleteDirectory(another_dir) == ErrorCode::Success);
        REQUIRE(DeleteDirectory(path) == ErrorCode::Success);
        REQUIRE(!Opal::Exists(path));
    }
}

TEST_CASE("ReadFileAsString", "[FileSystem]")
{
    ScopedTestPaths temp;
    StringUtf8 path;
    path = CwdOrFail();

    SECTION("Read non-existent file")
    {
        StringUtf8 file_path = temp.Path(path, "non-existent-file.txt");
        REQUIRE(!Exists(file_path));
        REQUIRE(ReadFileAsString(file_path).GetError() == ErrorCode::PathNotFound);
    }
    SECTION("Read empty file")
    {
        StringUtf8 file_path = temp.Path(path, "empty-file.txt");
        REQUIRE(CreateFile(file_path) == ErrorCode::Success);
        StringUtf8 content;
        content = ReadStringOrFail(file_path);
        REQUIRE(content.IsEmpty());
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
    SECTION("Read file with content")
    {
        StringUtf8 file_path = temp.Path(path, "test-read.txt");
        REQUIRE(!Exists(file_path));

        const char* expected = "Hello, Opal!";
        WriteDataToFile(file_path, expected, strlen(expected));

        StringUtf8 content;
        content = ReadStringOrFail(file_path);
        REQUIRE(content == expected);
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
    SECTION("Read file with multiple lines")
    {
        StringUtf8 file_path = temp.Path(path, "test-multiline.txt");
        REQUIRE(!Exists(file_path));

        const char* expected = "line1\nline2\nline3\n";
        WriteDataToFile(file_path, expected, strlen(expected));

        StringUtf8 content;
        content = ReadStringOrFail(file_path);
        REQUIRE(content == expected);
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
}

TEST_CASE("ReadFileAsBytes", "[FileSystem]")
{
    ScopedTestPaths temp;
    StringUtf8 path;
    path = CwdOrFail();

    SECTION("Read non-existent file")
    {
        StringUtf8 file_path = temp.Path(path, "non-existent-file.bin");
        REQUIRE(!Exists(file_path));
        REQUIRE(ReadFileAsBytes(file_path).GetError() == ErrorCode::PathNotFound);
    }
    SECTION("Read empty file")
    {
        StringUtf8 file_path = temp.Path(path, "empty-file.bin");
        REQUIRE(CreateFile(file_path) == ErrorCode::Success);
        DynamicArray<u8> content;
        content = ReadBytesOrFail(file_path);
        REQUIRE(content.IsEmpty());
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
    SECTION("Read file with content")
    {
        StringUtf8 file_path = temp.Path(path, "test-read.bin");
        REQUIRE(!Exists(file_path));

        const u8 expected[] = {0x48, 0x65, 0x6C, 0x6C, 0x6F};
        WriteDataToFile(file_path, expected, sizeof(expected));

        DynamicArray<u8> content;
        content = ReadBytesOrFail(file_path);
        REQUIRE(content.GetSize() == sizeof(expected));
        for (u64 i = 0; i < sizeof(expected); ++i)
        {
            REQUIRE(*content[i] == expected[i]);
        }
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
    SECTION("Read file with binary data")
    {
        StringUtf8 file_path = temp.Path(path, "test-binary.bin");
        REQUIRE(!Exists(file_path));

        const u8 expected[] = {0x00, 0xFF, 0x01, 0xFE, 0x80};
        WriteDataToFile(file_path, expected, sizeof(expected));

        DynamicArray<u8> content;
        content = ReadBytesOrFail(file_path);
        REQUIRE(content.GetSize() == sizeof(expected));
        for (u64 i = 0; i < sizeof(expected); ++i)
        {
            REQUIRE(*content[i] == expected[i]);
        }
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
}

TEST_CASE("WriteStringToFile", "[FileSystem]")
{
    ScopedTestPaths temp;
    StringUtf8 path;
    path = CwdOrFail();

    SECTION("Write to non-existent directory")
    {
        StringUtf8 file_path = temp.Path(path, "no-such-dir", "file.txt");
        REQUIRE(WriteStringToFile(file_path, StringUtf8("data")) == ErrorCode::PathNotFound);
    }
    SECTION("Path is read only up to the end of the view")
    {
        StringUtf8 file_path = temp.Path(path, "write-view.txt");
        StringUtf8 padded = file_path.Clone().GetValue();
        REQUIRE(padded.Append("-not-part-of-the-path") == ErrorCode::Success);
        const StringViewUtf8 view(padded.GetData(), file_path.GetSize());

        REQUIRE(WriteStringToFile(view, StringViewUtf8("view")) == ErrorCode::Success);
        REQUIRE(IsFile(file_path));
        REQUIRE(ReadStringOrFail(file_path) == "view");
    }
#if defined(OPAL_PLATFORM_POSIX)
    SECTION("Path longer than the platform accepts")
    {
        const StringUtf8 too_long = StringUtf8::Create(PATH_MAX, 'a').GetValue();
        REQUIRE(WriteStringToFile(too_long, StringViewUtf8("data")) == ErrorCode::InvalidArgument);
        REQUIRE_FALSE(IsFile(too_long));
    }
#endif
    SECTION("Write creates new file")
    {
        StringUtf8 file_path = temp.Path(path, "write-new.txt");
        REQUIRE(!Exists(file_path));

        StringUtf8 content("Hello, Opal!");
        REQUIRE(WriteStringToFile(file_path, content) == ErrorCode::Success);
        REQUIRE(Exists(file_path));

        StringUtf8 read_back;
        read_back = ReadStringOrFail(file_path);
        REQUIRE(read_back == content);
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
    SECTION("Write overwrites existing file")
    {
        StringUtf8 file_path = temp.Path(path, "write-overwrite.txt");

        REQUIRE(WriteStringToFile(file_path, StringUtf8("original content")) == ErrorCode::Success);
        REQUIRE(WriteStringToFile(file_path, StringUtf8("new")) == ErrorCode::Success);

        StringUtf8 read_back;
        read_back = ReadStringOrFail(file_path);
        REQUIRE(read_back == "new");
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
    SECTION("Write empty string")
    {
        StringUtf8 file_path = temp.Path(path, "write-empty.txt");

        REQUIRE(WriteStringToFile(file_path, StringUtf8()) == ErrorCode::Success);
        REQUIRE(Exists(file_path));

        StringUtf8 read_back;
        read_back = ReadStringOrFail(file_path);
        REQUIRE(read_back.IsEmpty());
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
}

TEST_CASE("WriteBytesToFile", "[FileSystem]")
{
    ScopedTestPaths temp;
    StringUtf8 path;
    path = CwdOrFail();

    SECTION("Write to non-existent directory")
    {
        StringUtf8 file_path = temp.Path(path, "no-such-dir", "file.bin");
        const u8 data[] = {0x01};
        REQUIRE(WriteBytesToFile(file_path, ArrayView<const u8>(data)) == ErrorCode::PathNotFound);
    }
    SECTION("Write and read back bytes")
    {
        StringUtf8 file_path = temp.Path(path, "write-bytes.bin");
        REQUIRE(!Exists(file_path));

        const u8 expected[] = {0x00, 0xFF, 0x42, 0x80};
        REQUIRE(WriteBytesToFile(file_path, ArrayView<const u8>(expected)) == ErrorCode::Success);

        DynamicArray<u8> read_back;
        read_back = ReadBytesOrFail(file_path);
        REQUIRE(read_back.GetSize() == sizeof(expected));
        for (u64 i = 0; i < sizeof(expected); ++i)
        {
            REQUIRE(*read_back[i] == expected[i]);
        }
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
    SECTION("Write overwrites existing bytes")
    {
        StringUtf8 file_path = temp.Path(path, "write-bytes-over.bin");

        const u8 original[] = {0x01, 0x02, 0x03, 0x04, 0x05};
        REQUIRE(WriteBytesToFile(file_path, ArrayView<const u8>(original)) == ErrorCode::Success);

        const u8 replacement[] = {0xAA, 0xBB};
        REQUIRE(WriteBytesToFile(file_path, ArrayView<const u8>(replacement)) == ErrorCode::Success);

        DynamicArray<u8> read_back;
        read_back = ReadBytesOrFail(file_path);
        REQUIRE(read_back.GetSize() == sizeof(replacement));
        REQUIRE(*read_back[0] == 0xAA);
        REQUIRE(*read_back[1] == 0xBB);
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
}

TEST_CASE("AppendStringToFile", "[FileSystem]")
{
    ScopedTestPaths temp;
    StringUtf8 path;
    path = CwdOrFail();

    SECTION("Append to non-existent directory")
    {
        StringUtf8 file_path = temp.Path(path, "no-such-dir", "file.txt");
        REQUIRE(AppendStringToFile(file_path, StringUtf8("data")) == ErrorCode::PathNotFound);
    }
    SECTION("Append creates new file")
    {
        StringUtf8 file_path = temp.Path(path, "append-new.txt");
        REQUIRE(!Exists(file_path));

        REQUIRE(AppendStringToFile(file_path, StringUtf8("Hello")) == ErrorCode::Success);
        REQUIRE(Exists(file_path));

        StringUtf8 read_back;
        read_back = ReadStringOrFail(file_path);
        REQUIRE(read_back == "Hello");
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
    SECTION("Append adds to existing content")
    {
        StringUtf8 file_path = temp.Path(path, "append-existing.txt");

        REQUIRE(WriteStringToFile(file_path, StringUtf8("Hello")) == ErrorCode::Success);
        REQUIRE(AppendStringToFile(file_path, StringUtf8(", World!")) == ErrorCode::Success);

        StringUtf8 read_back;
        read_back = ReadStringOrFail(file_path);
        REQUIRE(read_back == "Hello, World!");
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
    SECTION("Multiple appends")
    {
        StringUtf8 file_path = temp.Path(path, "append-multi.txt");

        REQUIRE(AppendStringToFile(file_path, StringUtf8("line1\n")) == ErrorCode::Success);
        REQUIRE(AppendStringToFile(file_path, StringUtf8("line2\n")) == ErrorCode::Success);
        REQUIRE(AppendStringToFile(file_path, StringUtf8("line3\n")) == ErrorCode::Success);

        StringUtf8 read_back;
        read_back = ReadStringOrFail(file_path);
        REQUIRE(read_back == "line1\nline2\nline3\n");
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
}

TEST_CASE("AppendBytesToFile", "[FileSystem]")
{
    ScopedTestPaths temp;
    StringUtf8 path;
    path = CwdOrFail();

    SECTION("Append to non-existent directory")
    {
        StringUtf8 file_path = temp.Path(path, "no-such-dir", "file.bin");
        const u8 data[] = {0x01};
        REQUIRE(AppendBytesToFile(file_path, ArrayView<const u8>(data)) == ErrorCode::PathNotFound);
    }
    SECTION("Append creates new file")
    {
        StringUtf8 file_path = temp.Path(path, "append-bytes-new.bin");
        REQUIRE(!Exists(file_path));

        const u8 data[] = {0x01, 0x02};
        REQUIRE(AppendBytesToFile(file_path, ArrayView<const u8>(data)) == ErrorCode::Success);

        DynamicArray<u8> read_back;
        read_back = ReadBytesOrFail(file_path);
        REQUIRE(read_back.GetSize() == sizeof(data));
        REQUIRE(*read_back[0] == 0x01);
        REQUIRE(*read_back[1] == 0x02);
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
    SECTION("Append adds to existing bytes")
    {
        StringUtf8 file_path = temp.Path(path, "append-bytes-existing.bin");

        const u8 first[] = {0xAA, 0xBB};
        REQUIRE(WriteBytesToFile(file_path, ArrayView<const u8>(first)) == ErrorCode::Success);

        const u8 second[] = {0xCC, 0xDD};
        REQUIRE(AppendBytesToFile(file_path, ArrayView<const u8>(second)) == ErrorCode::Success);

        DynamicArray<u8> read_back;
        read_back = ReadBytesOrFail(file_path);
        REQUIRE(read_back.GetSize() == 4);
        REQUIRE(*read_back[0] == 0xAA);
        REQUIRE(*read_back[1] == 0xBB);
        REQUIRE(*read_back[2] == 0xCC);
        REQUIRE(*read_back[3] == 0xDD);
        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    }
}

TEST_CASE("File system and the default allocator", "[FileSystem]")
{
    ScopedTestPaths temp;
    const StringUtf8 cwd = CwdOrFail();
    const StringUtf8 file_path = temp.Path(cwd, "out-of-memory-probe.txt");
    const StringUtf8 renamed_path = temp.Path(cwd, "out-of-memory-renamed.txt");
    const StringUtf8 directory_path = temp.Path(cwd, "out-of-memory-directory");
    // Long enough that reading it back cannot fit in a string's inline storage.
    StringUtf8 contents;
    REQUIRE(contents.Resize(256, 'x') == ErrorCode::Success);
    REQUIRE(WriteStringToFile(file_path, contents) == ErrorCode::Success);

    SECTION("A result that goes to the default allocator reports the failure")
    {
        NullAllocator allocator;
        ScopedDefaultAllocator pd(&allocator);
        REQUIRE(ReadFileAsString(file_path).GetError() == ErrorCode::OutOfMemory);
        REQUIRE(ReadFileAsBytes(file_path).GetError() == ErrorCode::OutOfMemory);
        REQUIRE(CollectDirectoryContents(cwd).GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("A call that returns no memory takes none")
    {
        NullAllocator allocator;
        ScopedDefaultAllocator pd(&allocator);
        REQUIRE(Exists(file_path));
        REQUIRE(IsFile(file_path));
        REQUIRE_FALSE(IsDirectory(file_path));
        REQUIRE(IsDirectory(cwd));
        REQUIRE(GetFileStatus(file_path).HasValue());
        REQUIRE(GetLastFileModifiedTime(file_path).HasValue());

        const u8 data[] = {0x01, 0x02};
        REQUIRE(WriteBytesToFile(file_path, ArrayView<const u8>(data)) == ErrorCode::Success);
        REQUIRE(AppendBytesToFile(file_path, ArrayView<const u8>(data)) == ErrorCode::Success);
        REQUIRE(WriteStringToFile(file_path, "first") == ErrorCode::Success);
        REQUIRE(AppendStringToFile(file_path, " second") == ErrorCode::Success);

        Expected<bool, ErrorCode> written = WriteStringToFileIfChanged(file_path, "first second");
        REQUIRE(written.HasValue());
        REQUIRE_FALSE(written.GetValue());
        written = WriteStringToFileIfChanged(file_path, "something else");
        REQUIRE(written.HasValue());
        REQUIRE(written.GetValue());

        REQUIRE(RenameFile(file_path, renamed_path) == ErrorCode::Success);
        REQUIRE_FALSE(Exists(file_path));
        REQUIRE(RenameFile(renamed_path, file_path) == ErrorCode::Success);

        REQUIRE(CreateDirectory(directory_path) == ErrorCode::Success);
        REQUIRE(CreateDirectories(directory_path) == ErrorCode::Success);
        REQUIRE(DeleteDirectory(directory_path) == ErrorCode::Success);

        REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
        REQUIRE(CreateFile(file_path) == ErrorCode::Success);
    }
    SECTION("The allocator a call is given covers what the call needs")
    {
        const StringUtf8 nested_path = CombineOrFail(directory_path, "nested");
        const StringUtf8 nested_file_path = CombineOrFail(nested_path, "file.txt");
        REQUIRE(CreateDirectories(nested_path) == ErrorCode::Success);
        REQUIRE(WriteStringToFile(nested_file_path, "x") == ErrorCode::Success);
        {
            MallocAllocator own;
            NullAllocator refusing;
            ScopedDefaultAllocator pd(&refusing);

            Expected<StringUtf8, ErrorCode> text = ReadFileAsString(file_path, &own);
            REQUIRE(text.HasValue());
            REQUIRE(text.GetValue().GetSize() == 256);
            REQUIRE(ReadFileAsBytes(file_path, &own).HasValue());

            Expected<DynamicArray<DirectoryEntry>, ErrorCode> entries =
                CollectDirectoryContents(directory_path, {.include_directories = true, .recursive = true}, &own);
            REQUIRE(entries.HasValue());
            REQUIRE(entries.GetValue().GetSize() == 2);
            REQUIRE(CollectDirectoryContents(cwd, {}, &own).HasValue());

            REQUIRE(Paths::GetCurrentWorkingDirectory(&own).HasValue());
            REQUIRE(Paths::NormalizePath("some/../relative/./path", &own).HasValue());
            REQUIRE(Paths::NormalizePath(file_path, &own).HasValue());
        }
        REQUIRE(DeleteFile(nested_file_path) == ErrorCode::Success);
        REQUIRE(DeleteDirectory(nested_path) == ErrorCode::Success);
        REQUIRE(DeleteDirectory(directory_path) == ErrorCode::Success);
    }

    REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
}

TEST_CASE("GetFileStatus", "[FileSystem]")
{
    const StringUtf8 file_path = CombineOrFail(CwdOrFail(), "file-status-test.txt");
    REQUIRE(WriteStringToFile(file_path, "twelve bytes") == ErrorCode::Success);

    Expected<FileStatus, ErrorCode> file_status = GetFileStatus(file_path);
    REQUIRE(file_status.HasValue());
    REQUIRE(file_status.GetValue().size == 12);
    REQUIRE_FALSE(file_status.GetValue().is_directory);
    Expected<DateTime, ErrorCode> modified = GetLastFileModifiedTime(file_path);
    REQUIRE(modified.HasValue());
    REQUIRE(file_status.GetValue().modified == modified.GetValue());

    Expected<FileStatus, ErrorCode> directory_status = GetFileStatus(CwdOrFail());
    REQUIRE(directory_status.HasValue());
    REQUIRE(directory_status.GetValue().is_directory);
    REQUIRE(directory_status.GetValue().size == 0);

    Expected<FileStatus, ErrorCode> missing = GetFileStatus(CombineOrFail(CwdOrFail(), "file-status-missing.txt"));
    REQUIRE_FALSE(missing.HasValue());
    REQUIRE(missing.GetError() == ErrorCode::PathNotFound);

    REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
}

TEST_CASE("CollectDirectoryContents reports entry status", "[FileSystem]")
{
    const StringUtf8 root = CombineOrFail(CwdOrFail(), "status-listing-test");
    REQUIRE(CreateDirectories(CombineOrFail(root, "nested")) == ErrorCode::Success);
    const StringUtf8 file_path = CombineOrFail(root, "five.txt");
    REQUIRE(WriteStringToFile(file_path, "12345") == ErrorCode::Success);

    const DynamicArray<DirectoryEntry> entries = CollectOrFail(root.Clone().GetValue());
    REQUIRE(entries.GetSize() == 2);
    for (const DirectoryEntry& entry : entries)
    {
        Expected<FileStatus, ErrorCode> status = GetFileStatus(entry.path);
        REQUIRE(status.HasValue());
        REQUIRE(entry.status.is_directory == entry.is_directory);
        REQUIRE(entry.status.size == (entry.is_directory ? 0 : 5));
        REQUIRE(entry.status.modified == status.GetValue().modified);
    }

    REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    REQUIRE(DeleteDirectory(CombineOrFail(root, "nested")) == ErrorCode::Success);
    REQUIRE(DeleteDirectory(root) == ErrorCode::Success);
}

#if defined(OPAL_PLATFORM_LINUX) || defined(OPAL_PLATFORM_MACOS)
TEST_CASE("CollectDirectoryContents lists entries that are neither files nor directories", "[FileSystem]")
{
    // Under /tmp rather than the working directory, which may be on a file system that has no FIFOs, a Windows drive under WSL for one.
    const StringUtf8 root = CombineOrFail("/tmp", "opal-special-entries-listing-test");
    REQUIRE(CreateDirectories(root) == ErrorCode::Success);
    const StringUtf8 fifo_path = CombineOrFail(root, "fifo");
    const StringUtf8 link_path = CombineOrFail(root, "dangling-link");
    REQUIRE(mkfifo(*fifo_path, 0600) == 0);
    REQUIRE(symlink("no-such-target", *link_path) == 0);

    const DynamicArray<DirectoryEntry> entries = CollectOrFail(root.Clone().GetValue());
    REQUIRE(entries.GetSize() == 2);
    for (const DirectoryEntry& entry : entries)
    {
        REQUIRE_FALSE(entry.is_directory);
        REQUIRE((entry.path == fifo_path || entry.path == link_path));
    }

    REQUIRE(unlink(*fifo_path) == 0);
    REQUIRE(unlink(*link_path) == 0);
    REQUIRE(DeleteDirectory(root) == ErrorCode::Success);
}
#endif

TEST_CASE("CreateDirectories", "[FileSystem]")
{
    const StringUtf8 root = CombineOrFail(CwdOrFail(), "create-directories-test");
    const StringUtf8 deepest = CombineOrFail(root, "a", "b", "c");
    REQUIRE(CreateDirectories(deepest) == ErrorCode::Success);
    REQUIRE(IsDirectory(deepest));
    REQUIRE(CreateDirectories(deepest) == ErrorCode::Success);

    const StringUtf8 file_path = CombineOrFail(root, "a", "file.txt");
    REQUIRE(WriteStringToFile(file_path, "x") == ErrorCode::Success);
    REQUIRE(CreateDirectories(file_path) == ErrorCode::AlreadyExists);
    REQUIRE(CreateDirectories(CombineOrFail(file_path, "below")) != ErrorCode::Success);

    REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
    REQUIRE(DeleteDirectory(deepest) == ErrorCode::Success);
    REQUIRE(DeleteDirectory(CombineOrFail(root, "a", "b")) == ErrorCode::Success);
    REQUIRE(DeleteDirectory(CombineOrFail(root, "a")) == ErrorCode::Success);
    REQUIRE(DeleteDirectory(root) == ErrorCode::Success);
}

TEST_CASE("RenameFile", "[FileSystem]")
{
    const StringUtf8 from = CombineOrFail(CwdOrFail(), "rename-from.txt");
    const StringUtf8 to = CombineOrFail(CwdOrFail(), "rename-to.txt");
    REQUIRE(WriteStringToFile(from, "new") == ErrorCode::Success);
    REQUIRE(WriteStringToFile(to, "old") == ErrorCode::Success);

    REQUIRE(RenameFile(from, to) == ErrorCode::Success);
    REQUIRE_FALSE(Exists(from));
    REQUIRE(ReadStringOrFail(to) == "new");
    REQUIRE(RenameFile(from, to) == ErrorCode::PathNotFound);

    REQUIRE(DeleteFile(to) == ErrorCode::Success);
}

TEST_CASE("WriteStringToFileIfChanged", "[FileSystem]")
{
    const StringUtf8 file_path = CombineOrFail(CwdOrFail(), "write-if-changed.txt");
    [[maybe_unused]] const ErrorCode removed = DeleteFile(file_path);

    Expected<bool, ErrorCode> written = WriteStringToFileIfChanged(file_path, "first");
    REQUIRE(written.HasValue());
    REQUIRE(written.GetValue());
    REQUIRE(ReadStringOrFail(file_path) == "first");

    Expected<DateTime, ErrorCode> before = GetLastFileModifiedTime(file_path);
    REQUIRE(before.HasValue());
    Expected<bool, ErrorCode> same = WriteStringToFileIfChanged(file_path, "first");
    REQUIRE(same.HasValue());
    REQUIRE_FALSE(same.GetValue());
    Expected<DateTime, ErrorCode> after = GetLastFileModifiedTime(file_path);
    REQUIRE(after.HasValue());
    REQUIRE(after.GetValue() == before.GetValue());

    Expected<bool, ErrorCode> changed = WriteStringToFileIfChanged(file_path, "second, longer");
    REQUIRE(changed.HasValue());
    REQUIRE(changed.GetValue());
    REQUIRE(ReadStringOrFail(file_path) == "second, longer");

    // No temporary file is left next to the target.
    const DynamicArray<DirectoryEntry> entries = CollectOrFail(CwdOrFail());
    for (const DirectoryEntry& entry : entries)
    {
        REQUIRE_FALSE(Find(entry.path, "write-if-changed.txt.tmp").HasValue());
    }

    Expected<bool, ErrorCode> missing_parent =
        WriteStringToFileIfChanged(CombineOrFail(CwdOrFail(), "no-such-directory", "file.txt"), "x");
    REQUIRE_FALSE(missing_parent.HasValue());
    REQUIRE(missing_parent.GetError() == ErrorCode::PathNotFound);

    REQUIRE(DeleteFile(file_path) == ErrorCode::Success);
}
