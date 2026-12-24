#include <filesystem>

#include "test-helpers.h"

#include "opal/paths.h"

using namespace Opal;

#if defined(OPAL_PLATFORM_WINDOWS)
#define PATH_SEPARATOR "\\"
#else
#define PATH_SEPARATOR "/"
#endif

namespace
{
// The sections below that are not about failure unwrap through these; the failure sections assert on the code.
StringUtf8 CwdOrFail()
{
    Expected<StringUtf8, ErrorCode> result = Paths::GetCurrentWorkingDirectory();
    REQUIRE(result.HasValue());
    return std::move(result).GetValue();
}

// Under Node on Windows the working directory is a C:\ path, which POSIX path handling does not read as absolute.
void SkipOnWindowsHost([[maybe_unused]] const StringUtf8& cwd)
{
#if defined(OPAL_PLATFORM_WEB)
    if (cwd.GetSize() >= 2 && *cwd[1] == ':')
    {
        SKIP("Running under Node on Windows");
    }
#endif
}

StringUtf8 NormalizeOrFail(StringViewUtf8 path)
{
    Expected<StringUtf8, ErrorCode> result = Paths::NormalizePath(path);
    REQUIRE(result.HasValue());
    return std::move(result).GetValue();
}

StringUtf8 UnderDirectory(const StringUtf8& directory, const char8* relative_path)
{
    StringUtf8 path = directory.Clone().GetValue();
    REQUIRE(path.Append(PATH_SEPARATOR) == ErrorCode::Success);
    REQUIRE(path.Append(relative_path) == ErrorCode::Success);
    return path;
}
}  // namespace

TEST_CASE("Get current working directory", "[Paths]")
{
    SECTION("No memory")
    {
        NullAllocator allocator;
        ScopedDefaultAllocator pd(&allocator);
        REQUIRE(Paths::GetCurrentWorkingDirectory().GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("All good")
    {
        StringUtf8 cwd;
        cwd = CwdOrFail();
        REQUIRE(cwd.GetSize() > 0);

        const std::u8string ref_path = std::filesystem::current_path().u8string();
        const StringUtf8 ref_path_utf8 =
            StringUtf8::Create(reinterpret_cast<const char8*>(ref_path.c_str()), ref_path.size()).GetValue();
        REQUIRE(cwd == ref_path_utf8);
    }
}

TEST_CASE("Set current working directory", "[Paths]")
{
    SECTION("Takes no memory")
    {
        NullAllocator allocator;
        ScopedDefaultAllocator pd(&allocator);
        const ErrorCode error = Paths::SetCurrentWorkingDirectory("no-such-directory/b/c/d");
        REQUIRE(error != ErrorCode::Success);
        REQUIRE(error != ErrorCode::OutOfMemory);
    }
    SECTION("All good")
    {
        StringUtf8 cwd;
        cwd = CwdOrFail();
        REQUIRE(cwd.GetSize() > 0);
        SkipOnWindowsHost(cwd);

        auto new_path = std::move(cwd);
        REQUIRE(new_path.Append("\\..") == ErrorCode::Success);
        REQUIRE(Paths::SetCurrentWorkingDirectory(new_path) == ErrorCode::Success);

        (void)new_path.Erase(ReverseFind(new_path, "\\").GetValue());
        (void)new_path.Erase(ReverseFind(new_path, PATH_SEPARATOR).GetValue());
        StringUtf8 new_cwd;
        new_cwd = CwdOrFail();
        REQUIRE(new_cwd.GetSize() > 0);
        REQUIRE(new_cwd == new_path);
    }
}

TEST_CASE("Normalize path", "[Paths]")
{
    SECTION("No memory")
    {
        NullAllocator allocator;
        ScopedDefaultAllocator pd(&allocator);
        REQUIRE(Paths::NormalizePath("a/b/c/d/long-enough-to-leave-inline-storage").GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("Empty path")
    {
        StringUtf8 normalized;
        normalized = NormalizeOrFail("");
        REQUIRE(normalized == "");
    }
    SECTION("Absolute path root")
    {
        StringUtf8 normalized;
        normalized = NormalizeOrFail("/");
        REQUIRE(normalized == PATH_SEPARATOR);
        normalized = NormalizeOrFail("\\");
        REQUIRE(normalized == PATH_SEPARATOR);
#if defined(OPAL_PLATFORM_WINDOWS)
        normalized = NormalizeOrFail("C://");
        REQUIRE(normalized == "C:" PATH_SEPARATOR);
        normalized = NormalizeOrFail("C:\\\\");
        REQUIRE(normalized == "C:" PATH_SEPARATOR);
#endif
    }
    SECTION("Absolute path with separators")
    {
#if defined(OPAL_PLATFORM_WINDOWS)
        StringUtf8 normalized;
        normalized = NormalizeOrFail("C:/Users/\\//test//");
        REQUIRE(normalized == "C:" PATH_SEPARATOR "Users" PATH_SEPARATOR "test");

        normalized = NormalizeOrFail("/Users/\\//test//");
        REQUIRE(normalized == PATH_SEPARATOR "Users" PATH_SEPARATOR "test");
#else
        StringUtf8 normalized;
        normalized = NormalizeOrFail("/Users/\\//test//");
        REQUIRE(normalized == PATH_SEPARATOR "Users" PATH_SEPARATOR "test");
#endif
    }
    SECTION("With symlinks")
    {
#if defined(OPAL_PLATFORM_WINDOWS)
        StringUtf8 normalized;
        normalized = NormalizeOrFail("C:/Users/..//test//");
        REQUIRE(normalized == "C:" PATH_SEPARATOR "test");

        normalized = NormalizeOrFail("C:/Users/test/test/../..//test//");
        REQUIRE(normalized == "C:" PATH_SEPARATOR "Users" PATH_SEPARATOR "test");

        normalized = NormalizeOrFail("C:/Users/a/../b/..//test//");
        REQUIRE(normalized == "C:" PATH_SEPARATOR "Users" PATH_SEPARATOR "test");

        normalized = NormalizeOrFail("C:/..//test//");
        REQUIRE(normalized == "C:" PATH_SEPARATOR "test");
#else
        StringUtf8 normalized;
        normalized = NormalizeOrFail("/Users/..//test//");
        REQUIRE(normalized == PATH_SEPARATOR "test");

        normalized = NormalizeOrFail("/Users/test/test/../..//test//");
        REQUIRE(normalized == PATH_SEPARATOR "Users" PATH_SEPARATOR "test");

        normalized = NormalizeOrFail("/Users/a/../b/..//test//");
        REQUIRE(normalized == PATH_SEPARATOR "Users" PATH_SEPARATOR "test");

        normalized = NormalizeOrFail("/..//test//");
        REQUIRE(normalized == PATH_SEPARATOR "test");
#endif
    }
    SECTION("Relative paths")
    {
        StringUtf8 cwd;
        cwd = CwdOrFail();
        SkipOnWindowsHost(cwd);

        StringUtf8 normalized;
        normalized = NormalizeOrFail("test//");
        REQUIRE(normalized == UnderDirectory(cwd, "test"));

        normalized = NormalizeOrFail("test/test//");
        REQUIRE(normalized == UnderDirectory(cwd, "test" PATH_SEPARATOR "test"));

        normalized = NormalizeOrFail("test/test/../..//test//");
        REQUIRE(normalized == UnderDirectory(cwd, "test"));

        normalized = NormalizeOrFail("test/a/../b/..//test//");
        REQUIRE(normalized == UnderDirectory(cwd, "test" PATH_SEPARATOR "test"));

        normalized = NormalizeOrFail("test/.");
        REQUIRE(normalized == UnderDirectory(cwd, "test"));

        normalized = NormalizeOrFail("test/./");
        REQUIRE(normalized == UnderDirectory(cwd, "test"));

        normalized = NormalizeOrFail(".");
        REQUIRE(normalized == cwd);
    }
    SECTION("Current directory components in an absolute path")
    {
#if defined(OPAL_PLATFORM_WINDOWS)
#define PATH_ROOT "C:" PATH_SEPARATOR
#else
#define PATH_ROOT PATH_SEPARATOR
#endif
        CHECK(NormalizeOrFail(PATH_ROOT "x/./data") == PATH_ROOT "x" PATH_SEPARATOR "data");
        CHECK(NormalizeOrFail(PATH_ROOT "x/./y/./data") == PATH_ROOT "x" PATH_SEPARATOR "y" PATH_SEPARATOR "data");
        CHECK(NormalizeOrFail(PATH_ROOT "x/././data") == PATH_ROOT "x" PATH_SEPARATOR "data");
        CHECK(NormalizeOrFail(PATH_ROOT "././x") == PATH_ROOT "x");
        CHECK(NormalizeOrFail(PATH_ROOT "x/./.") == PATH_ROOT "x");
        CHECK(NormalizeOrFail(PATH_ROOT "x/.//.//") == PATH_ROOT "x");
        CHECK(NormalizeOrFail(PATH_ROOT ".") == PATH_ROOT);
        CHECK(NormalizeOrFail(PATH_ROOT "./.") == PATH_ROOT);
        CHECK(NormalizeOrFail(PATH_ROOT "x/././../data") == PATH_ROOT "data");
        CHECK(NormalizeOrFail(PATH_ROOT "x/y/./.././../data") == PATH_ROOT "data");
        CHECK(NormalizeOrFail(PATH_ROOT "x/.././.") == PATH_ROOT);
#undef PATH_ROOT
    }
    SECTION("Names that hold dots are kept")
    {
        CHECK(NormalizeOrFail("/.git/a./.b/...") == PATH_SEPARATOR ".git" PATH_SEPARATOR "a." PATH_SEPARATOR ".b" PATH_SEPARATOR "...");
    }
    SECTION("Current directory components in a relative path")
    {
        const StringUtf8 cwd = CwdOrFail();
        SkipOnWindowsHost(cwd);

        CHECK(NormalizeOrFail("./x/./data") == UnderDirectory(cwd, "x" PATH_SEPARATOR "data"));
        CHECK(NormalizeOrFail("x/././../data") == UnderDirectory(cwd, "data"));
        CHECK(NormalizeOrFail("././.") == cwd);
    }
}

TEST_CASE("Get parent path", "[Paths]")
{
    SECTION("Parent of empty path")
    {
        auto parent = Paths::GetParentPath("");
        REQUIRE(parent == "");
    }
    SECTION("Parent of root")
    {
        auto parent = Paths::GetParentPath("/");
        REQUIRE(parent == "/");

#if defined(OPAL_PLATFORM_WINDOWS)
        parent = Paths::GetParentPath("C:/");
        REQUIRE(parent == "C:/");
#endif
    }
    SECTION("Parent of an entry in the root")
    {
        auto parent = Paths::GetParentPath("/Users");
        REQUIRE(parent == "/");

        parent = Paths::GetParentPath("\\Users");
        REQUIRE(parent == "\\");

#if defined(OPAL_PLATFORM_WINDOWS)
        parent = Paths::GetParentPath("C:/Users");
        REQUIRE(parent == "C:/");

        parent = Paths::GetParentPath("C:\\Users");
        REQUIRE(parent == "C:\\");
#else
        parent = Paths::GetParentPath("C:/Users");
        REQUIRE(parent == "C:");
#endif
    }
    SECTION("Views the text it is given")
    {
        const StringUtf8 path = StringUtf8::Create("some/directory/file.txt").GetValue();
        const StringViewUtf8 parent = Paths::GetParentPath(path);
        const StringViewUtf8 file_name = Paths::GetFileName(path);
        const StringViewUtf8 stem = Paths::GetStem(path);
        const StringViewUtf8 extension = Paths::GetExtension(path);
        REQUIRE(parent.GetData() == path.GetData());
        REQUIRE(parent.GetSize() == 14);
        REQUIRE(file_name.GetData() == path.GetData() + 15);
        REQUIRE(stem.GetData() == file_name.GetData());
        REQUIRE(stem.GetSize() == 4);
        REQUIRE(extension.GetData() == path.GetData() + 19);
        REQUIRE(extension.GetSize() == 4);
    }
    SECTION("Parent of a file")
    {
#if defined(OPAL_PLATFORM_WINDOWS)
        auto parent = Paths::GetParentPath("C:/Users/test.txt");
        REQUIRE(parent == "C:/Users");

        parent = Paths::GetParentPath("C:/Users/test");
        REQUIRE(parent == "C:/Users");

        parent = Paths::GetParentPath("C:/Users/test/");
        REQUIRE(parent == "C:/Users/test");
#else
        auto parent = Paths::GetParentPath("/Users/test.txt");
        REQUIRE(parent == "/Users");

        parent = Paths::GetParentPath("/Users/test");
        REQUIRE(parent == "/Users");

        parent = Paths::GetParentPath("/Users/test/");
        REQUIRE(parent == "/Users/test");
#endif
    }
}

TEST_CASE("Is path absolute", "[Paths]")
{
    SECTION("Empty string")
    {
        REQUIRE(!Paths::IsPathAbsolute(""));
    }
    SECTION("Relative paths")
    {
        REQUIRE(!Paths::IsPathAbsolute("test"));
        REQUIRE(!Paths::IsPathAbsolute("test/test"));
        REQUIRE(!Paths::IsPathAbsolute("test/test/../..//test//"));
        REQUIRE(!Paths::IsPathAbsolute("test/a/../b/..//test//"));
    }
    SECTION("Absolute paths")
    {
        REQUIRE(Paths::IsPathAbsolute("/"));
#if defined(OPAL_PLATFORM_WINDOWS)
        REQUIRE(Paths::IsPathAbsolute("C:/"));
        REQUIRE(Paths::IsPathAbsolute("C:/Users/test.txt"));
        REQUIRE(Paths::IsPathAbsolute("C:/Users/test"));
        REQUIRE(Paths::IsPathAbsolute("C:/Users/test/"));
#endif
    }
}

TEST_CASE("Get file name", "[Paths]")
{
    SECTION("Reads only the viewed text")
    {
        const StringViewUtf8 path("dir/file.txt/more");
        auto file_name = Paths::GetFileName(StringViewUtf8(path.GetData(), 12));
        REQUIRE(file_name == "file.txt");

        auto parent = Paths::GetParentPath(StringViewUtf8(path.GetData(), 12));
        REQUIRE(parent == "dir");
    }
    SECTION("Relative paths")
    {
        auto file_name = Paths::GetFileName("test");
        REQUIRE(file_name == "test");

        file_name = Paths::GetFileName("test/test2");
        REQUIRE(file_name == "test2");

        file_name = Paths::GetFileName("test/");
        REQUIRE(file_name == "");

        file_name = Paths::GetFileName("test/..");
        REQUIRE(file_name == "..");

        file_name = Paths::GetFileName("test/.");
        REQUIRE(file_name == ".");
    }
    SECTION("Absolute paths")
    {
#if defined(OPAL_PLATFORM_WINDOWS)
        auto file_name = Paths::GetFileName("C:/Users/test.txt");
        REQUIRE(file_name == "test.txt");

        file_name = Paths::GetFileName("C:/Users/test");
        REQUIRE(file_name == "test");

        file_name = Paths::GetFileName("C:/Users/test/");
        REQUIRE(file_name == "");

        file_name = Paths::GetFileName("C:/Users/test/..");
        REQUIRE(file_name == "..");

        file_name = Paths::GetFileName("C:/Users/test/.");
        REQUIRE(file_name == ".");
#else
        auto file_name = Paths::GetFileName("/Users/test.txt");
        REQUIRE(file_name == "test.txt");

        file_name = Paths::GetFileName("/Users/test");
        REQUIRE(file_name == "test");

        file_name = Paths::GetFileName("/Users/test/");
        REQUIRE(file_name == "");

        file_name = Paths::GetFileName("/Users/test/..");
        REQUIRE(file_name == "..");

        file_name = Paths::GetFileName("/Users/test/.");
        REQUIRE(file_name == ".");
#endif
    }
}

TEST_CASE("Get stem", "[Paths]")
{
    SECTION("Normal file names")
    {
        auto stem = Paths::GetStem("test.txt");
        REQUIRE(stem == "test");

        stem = Paths::GetStem("test");
        REQUIRE(stem == "test");

        stem = Paths::GetStem("test/test2");
        REQUIRE(stem == "test2");

        stem = Paths::GetStem("test/");
        REQUIRE(stem == "");

        stem = Paths::GetStem("test/..");
        REQUIRE(stem == "..");

        stem = Paths::GetStem("test/..txt");
        REQUIRE(stem == ".");

        stem = Paths::GetStem("test/.");
        REQUIRE(stem == ".");

        stem = Paths::GetStem("test/.ignore");
        REQUIRE(stem == ".ignore");

        stem = Paths::GetStem("test/foo.bar.baz");
        REQUIRE(stem == "foo.bar");
    }
}

TEST_CASE("Get extension", "[Paths]")
{
    SECTION("Normal paths")
    {
        auto extension = Paths::GetExtension("test.txt");
        REQUIRE(extension == ".txt");

        extension = Paths::GetExtension("test");
        REQUIRE(extension == "");

        extension = Paths::GetExtension("test/test2");
        REQUIRE(extension == "");

        extension = Paths::GetExtension("test/");
        REQUIRE(extension == "");

        extension = Paths::GetExtension("test/..");
        REQUIRE(extension == "");

        extension = Paths::GetExtension("test/..txt");
        REQUIRE(extension == ".txt");

        extension = Paths::GetExtension("test/.");
        REQUIRE(extension == "");

        extension = Paths::GetExtension("test/.ignore");
        REQUIRE(extension == "");

        extension = Paths::GetExtension("test/foo.bar.baz");
        REQUIRE(extension == ".baz");
    }
}

TEST_CASE("Combining paths", "[Paths]")
{
    auto result = Paths::Combine("a", "b", "c");
    REQUIRE(result.HasValue());
#if defined(OPAL_PLATFORM_WINDOWS)
    REQUIRE(result.GetValue() == "a\\b\\c");
#else
    REQUIRE(result.GetValue() == "a/b/c");
#endif

    result = Paths::Combine("a", "b", "c", "");
    REQUIRE(result.HasValue());
#if defined(OPAL_PLATFORM_WINDOWS)
    REQUIRE(result.GetValue() == "a\\b\\c\\");
#else
    REQUIRE(result.GetValue() == "a/b/c/");
#endif

    result = Paths::Combine();
    REQUIRE(result.HasValue());
    REQUIRE(result.GetValue() == "");

    result = Paths::Combine("a/", "b");
    REQUIRE(result.HasValue());
    REQUIRE(result.GetValue() == "a/b");

    result = Paths::Combine("a\\", "b");
    REQUIRE(result.HasValue());
    REQUIRE(result.GetValue() == "a\\b");

    result = Paths::Combine("a/", "b\\", "c");
    REQUIRE(result.HasValue());
    REQUIRE(result.GetValue() == "a/b\\c");

    result = Paths::Combine("a/", "");
    REQUIRE(result.HasValue());
    REQUIRE(result.GetValue() == "a/");

    NullAllocator allocator;
    ScopedDefaultAllocator pd(&allocator);
    result = Paths::Combine("aaaaaaaaaa", "bbbbbbbbbb", "cccccccccc");
    REQUIRE(!result.HasValue());
    REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
}
