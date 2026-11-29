#include "opal/file-system.h"
#include "opal/file.h"
#include "opal/scope-guard.h"
#include "opal/try.h"

#include <stdio.h>
#include <string.h>

#include "opal/paths.h"

#if defined(OPAL_PLATFORM_WINDOWS)
#include <Windows.h>
#undef CreateFile
#undef DeleteFile
#undef CreateDirectory
#elif defined(OPAL_PLATFORM_POSIX)
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include "opal/container/dynamic-array.h"
#include "opal/container/in-place-string.h"
#include "opal/threading/atomic.h"
#include "opal/os-error.h"
#include "platform-path.h"
#include "work-allocator.h"

#if defined(OPAL_PLATFORM_WINDOWS)
using Opal::Impl::ToWidePath;
#elif defined(OPAL_PLATFORM_POSIX)
using Opal::Impl::NativePath;
using Opal::Impl::ToNativePath;
#endif

namespace
{

#if defined(OPAL_PLATFORM_WINDOWS)
// 100-nanosecond intervals between the FILETIME epoch (1601-01-01) and the Unix epoch.
constexpr Opal::i64 k_filetime_epoch_offset = 116'444'736'000'000'000;

Opal::FileStatus ToFileStatus(const FILETIME& last_write, DWORD size_high, DWORD size_low, DWORD attributes)
{
    ULARGE_INTEGER ticks;
    ticks.LowPart = last_write.dwLowDateTime;
    ticks.HighPart = last_write.dwHighDateTime;
    const bool is_directory = (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    return Opal::FileStatus{.modified = Opal::DateTime{(static_cast<Opal::i64>(ticks.QuadPart) - k_filetime_epoch_offset) * 100},
                            .size = is_directory ? 0 : (static_cast<Opal::u64>(size_high) << 32) | size_low,
                            .is_directory = is_directory};
}
#elif defined(OPAL_PLATFORM_POSIX)
Opal::FileStatus ToFileStatus(const struct stat& info)
{
    const bool is_directory = S_ISDIR(info.st_mode);
#if defined(OPAL_PLATFORM_MACOS)
    const struct timespec& modified = info.st_mtimespec;
#else
    const struct timespec& modified = info.st_mtim;
#endif
    return Opal::FileStatus{
        .modified = Opal::DateTime{static_cast<Opal::i64>(modified.tv_sec) * 1'000'000'000 + static_cast<Opal::i64>(modified.tv_nsec)},
        .size = is_directory ? 0 : static_cast<Opal::u64>(info.st_size),
        .is_directory = is_directory};
}
#endif

}  // namespace

Opal::ErrorCode Opal::CreateFile(StringViewUtf8 path, bool fail_if_already_exists)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    Impl::PathWork work(nullptr);
    StringWide path_wide(&work);
    OPAL_TRY(ToWidePath(path, path_wide));

    constexpr DWORD k_access = GENERIC_READ | GENERIC_WRITE;
    constexpr DWORD k_shared_mode = FILE_SHARE_DELETE | FILE_SHARE_READ | FILE_SHARE_WRITE;
    constexpr DWORD k_creation_flags = CREATE_NEW;

    HANDLE file_handle =
        CreateFileW(path_wide.GetData(), k_access, k_shared_mode, nullptr, k_creation_flags, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file_handle != INVALID_HANDLE_VALUE)
    {
        CloseHandle(file_handle);
        return ErrorCode::Success;
    }
    const DWORD win32_err = GetLastError();
    if (win32_err == ERROR_PATH_NOT_FOUND)
    {
        return ErrorCode::PathNotFound;
    }
    if (win32_err == ERROR_FILE_EXISTS)
    {
        return fail_if_already_exists ? ErrorCode::AlreadyExists : ErrorCode::Success;
    }
    return RecordOSFailure(static_cast<i32>(win32_err));
#elif defined(OPAL_PLATFORM_POSIX)
    NativePath native_path;
    if (const ErrorCode error = ToNativePath(path, native_path); error != ErrorCode::Success)
    {
        return error;
    }
    const i32 flags = O_CREAT | O_EXCL;
    i32 fd = open(native_path.data, flags, 0644);
    if (fd != -1)
    {
        close(fd);
        return ErrorCode::Success;
    }
    if (errno == EEXIST)
    {
        return fail_if_already_exists ? ErrorCode::AlreadyExists : ErrorCode::Success;
    }
    if (errno == ENOENT)
    {
        return ErrorCode::PathNotFound;
    }
    return RecordOSFailure();
#else
#error "Platform not supported"
#endif
}

Opal::ErrorCode Opal::DeleteFile(StringViewUtf8 path)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    Impl::PathWork work(nullptr);
    StringWide path_wide(&work);
    OPAL_TRY(ToWidePath(path, path_wide));
    if (DeleteFileW(path_wide.GetData()) != 0)
    {
        return ErrorCode::Success;
    }
    const DWORD win32_error = GetLastError();
    if (win32_error == ERROR_FILE_NOT_FOUND)
    {
        return ErrorCode::PathNotFound;
    }
    return RecordOSFailure(static_cast<i32>(win32_error));
#elif defined(OPAL_PLATFORM_POSIX)
    NativePath native_path;
    if (const ErrorCode error = ToNativePath(path, native_path); error != ErrorCode::Success)
    {
        return error;
    }
    i32 result = remove(native_path.data);
    if (result == 0)
    {
        return ErrorCode::Success;
    }
    if (errno == ENOENT)
    {
        return ErrorCode::PathNotFound;
    }
    return RecordOSFailure();
#else
#error "Platform not supported"
#endif
}

Opal::ErrorCode Opal::CreateDirectory(StringViewUtf8 path, bool fail_if_already_exists)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    Impl::PathWork work(nullptr);
    StringWide path_wide(&work);
    OPAL_TRY(ToWidePath(path, path_wide));
    const BOOL result = CreateDirectoryW(*path_wide, nullptr);
    if (result != 0)
    {
        return ErrorCode::Success;
    }
    const DWORD error = GetLastError();
    if (error == ERROR_ALREADY_EXISTS)
    {
        return fail_if_already_exists ? ErrorCode::AlreadyExists : ErrorCode::Success;
    }
    if (error == ERROR_PATH_NOT_FOUND)
    {
        return ErrorCode::PathNotFound;
    }
    return RecordOSFailure(static_cast<i32>(error));
#elif defined(OPAL_PLATFORM_POSIX)
    NativePath native_path;
    if (const ErrorCode error = ToNativePath(path, native_path); error != ErrorCode::Success)
    {
        return error;
    }
    if (mkdir(native_path.data, 0777) == 0)
    {
        return ErrorCode::Success;
    }
    if (errno == EEXIST)
    {
        return fail_if_already_exists ? ErrorCode::AlreadyExists : ErrorCode::Success;
    }
    if (errno == ENOENT)
    {
        return ErrorCode::PathNotFound;
    }
    return RecordOSFailure();
#else
#error "Platform not supported"
#endif
}

Opal::ErrorCode Opal::DeleteDirectory(StringViewUtf8 path)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    Impl::PathWork work(nullptr);
    StringWide path_wide(&work);
    OPAL_TRY(ToWidePath(path, path_wide));
    const BOOL status = RemoveDirectoryW(*path_wide);
    if (status != 0)
    {
        return ErrorCode::Success;
    }
    const DWORD win32_err = GetLastError();
    if (win32_err == ERROR_FILE_NOT_FOUND)
    {
        return ErrorCode::PathNotFound;
    }
    if (win32_err == ERROR_DIR_NOT_EMPTY)
    {
        return ErrorCode::NotEmpty;
    }
    return RecordOSFailure(static_cast<i32>(win32_err));
#elif defined(OPAL_PLATFORM_POSIX)
    NativePath native_path;
    if (const ErrorCode error = ToNativePath(path, native_path); error != ErrorCode::Success)
    {
        return error;
    }
    if (rmdir(native_path.data) == 0)
    {
        return ErrorCode::Success;
    }
    if (errno == ENOENT)
    {
        return ErrorCode::PathNotFound;
    }
    if (errno == ENOTEMPTY)
    {
        return ErrorCode::NotEmpty;
    }
    return RecordOSFailure();
#else
#error "Platform not supported"
#endif
}

bool Opal::Exists(StringViewUtf8 path)
{
    if (path.IsEmpty())
    {
        return false;
    }
    Impl::PathWork work(nullptr);
    Expected<StringUtf8, ErrorCode> normalized = Paths::NormalizePath(path, &work);
    if (!normalized.HasValue())
    {
        return false;
    }
    const StringUtf8& result = normalized.GetValue();

#if defined(OPAL_PLATFORM_WINDOWS)
    StringWide path_wide(&work);
    const ErrorCode err = ToWidePath(result, path_wide);
    if (err != ErrorCode::Success)
    {
        return false;
    }
    const DWORD attributes = GetFileAttributesW(path_wide.GetData());
    return (attributes != INVALID_FILE_ATTRIBUTES);
#elif defined(OPAL_PLATFORM_POSIX)
    if (access(*result, F_OK) == 0)
    {
        return true;
    }
    return false;
#else
#error "Platform not supported"
#endif
}

bool Opal::IsDirectory(StringViewUtf8 path)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    Impl::PathWork work(nullptr);
    StringWide path_wide(&work);
    const ErrorCode err = ToWidePath(path, path_wide);
    if (err != ErrorCode::Success)
    {
        return false;
    }
    const DWORD attributes = GetFileAttributesW(path_wide.GetData());
    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        return false;
    }
    return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
#elif defined(OPAL_PLATFORM_POSIX)
    NativePath native_path;
    if (ToNativePath(path, native_path) != ErrorCode::Success)
    {
        return false;
    }
    struct stat buff;
    if (stat(native_path.data, &buff) == 0)
    {
        return S_ISDIR(buff.st_mode) != 0;
    }
    return false;
#else
#error "Platform not supported"
#endif
}

bool Opal::IsFile(StringViewUtf8 path)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    Impl::PathWork work(nullptr);
    StringWide path_wide(&work);
    const ErrorCode err = ToWidePath(path, path_wide);
    if (err != ErrorCode::Success)
    {
        return false;
    }
    const DWORD attributes = GetFileAttributesW(path_wide.GetData());
    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        return false;
    }
    return (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
#elif defined(OPAL_PLATFORM_POSIX)
    NativePath native_path;
    if (ToNativePath(path, native_path) != ErrorCode::Success)
    {
        return false;
    }
    struct stat buff;
    if (stat(native_path.data, &buff) == 0)
    {
        return S_ISREG(buff.st_mode) != 0;
    }
    return false;
#else
#error "Platform not supported"
#endif
}

Opal::Expected<Opal::DynamicArray<Opal::DirectoryEntry>, Opal::ErrorCode> Opal::CollectDirectoryContents(StringViewUtf8 path,
                                                                                                         const DirectoryContentsDesc& desc,
                                                                                                         AllocatorBase* allocator)
{
    using Result = Expected<DynamicArray<DirectoryEntry>, ErrorCode>;
#if defined(OPAL_PLATFORM_WINDOWS)
    Impl::PathWork work(allocator);
    StringWide path_wide(&work);
    ErrorCode err = ToWidePath(path, path_wide);
    if (err != ErrorCode::Success)
    {
        return Result(err);
    }
    const DWORD attributes = GetFileAttributesW(path_wide.GetData());
    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        return Result(ErrorCode::PathNotFound);
    }
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
    {
        return Result(ErrorCode::NotDirectory);
    }

    DynamicArray<StringWide> directories(allocator);
    if (directories.PushBack(Move(path_wide)) != ErrorCode::Success) [[unlikely]]
    {
        return Result(ErrorCode::OutOfMemory);
    }

    DynamicArray<DirectoryEntry> out_contents(allocator);
    while (!directories.IsEmpty())
    {
        const StringWide dir_wide = Move(*directories.Back());
        (void)directories.PopBack();

        StringWide pattern(&work);
        OPAL_TRY(pattern.Append(dir_wide));
        OPAL_TRY(pattern.Append(L"\\*"));

        WIN32_FIND_DATAW find_data;
        HANDLE find_handle = FindFirstFileW(*pattern, &find_data);
        if (find_handle == INVALID_HANDLE_VALUE)
        {
            const DWORD find_error = GetLastError();
            // What a directory with no entries at all reports, which only the root of a drive can be.
            if (find_error == ERROR_FILE_NOT_FOUND)
            {
                continue;
            }
            if (find_error == ERROR_PATH_NOT_FOUND)
            {
                return Result(ErrorCode::PathNotFound);
            }
            if (find_error == ERROR_DIRECTORY)
            {
                return Result(ErrorCode::NotDirectory);
            }
            return Result(RecordOSFailure(static_cast<i32>(find_error)));
        }
        ErrorCode walk_err = ErrorCode::Success;
        do
        {
            // A view, so that skipping the two special entries costs no allocation and cannot fail.
            const StringViewWide child_name_wide(find_data.cFileName);
            if (child_name_wide == L"." || child_name_wide == L"..")
            {
                continue;
            }
            StringWide child_path_wide(&work);
            err = child_path_wide.Append(dir_wide);
            if (err == ErrorCode::Success)
            {
                err = child_path_wide.Append(L'\\');
            }
            if (err == ErrorCode::Success)
            {
                err = child_path_wide.Append(find_data.cFileName);
            }
            if (err != ErrorCode::Success) [[unlikely]]
            {
                walk_err = err;
                break;
            }
            StringUtf8 child_path(allocator);
            err = child_path.Resize(child_path_wide.GetSize(), '\0');
            if (err == ErrorCode::Success)
            {
                err = Transcode(child_path_wide, child_path);
            }
            if (err != ErrorCode::Success)
            {
                walk_err = err;
                break;
            }
            const bool is_directory = (find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            const FileStatus status =
                ToFileStatus(find_data.ftLastWriteTime, find_data.nFileSizeHigh, find_data.nFileSizeLow, find_data.dwFileAttributes);
            if (is_directory && desc.include_directories)
            {
                if (out_contents.PushBack({.path = std::move(child_path), .is_directory = true, .status = status}) != ErrorCode::Success)
                    [[unlikely]]
                {
                    walk_err = ErrorCode::OutOfMemory;
                    break;
                }
            }
            if (!is_directory)
            {
                if (out_contents.PushBack({.path = std::move(child_path), .is_directory = false, .status = status}) != ErrorCode::Success)
                    [[unlikely]]
                {
                    walk_err = ErrorCode::OutOfMemory;
                    break;
                }
            }
            if (desc.recursive && is_directory)
            {
                if (directories.PushBack(Move(child_path_wide)) != ErrorCode::Success) [[unlikely]]
                {
                    walk_err = ErrorCode::OutOfMemory;
                    break;
                }
            }
        } while (FindNextFileW(find_handle, &find_data) != 0);
        if (walk_err == ErrorCode::Success)
        {
            const DWORD next_error = GetLastError();
            if (next_error != ERROR_NO_MORE_FILES)
            {
                walk_err = RecordOSFailure(static_cast<i32>(next_error));
            }
        }
        FindClose(find_handle);
        if (walk_err != ErrorCode::Success)
        {
            return Result(walk_err);
        }
    }
    return Result(Move(out_contents));
#elif defined(OPAL_PLATFORM_POSIX)
    DynamicArray<StringUtf8> directories(allocator);
    StringUtf8 root_path(allocator);
    if (root_path.Append(path) != ErrorCode::Success || directories.PushBack(Move(root_path)) != ErrorCode::Success) [[unlikely]]
    {
        return Result(ErrorCode::OutOfMemory);
    }

    DynamicArray<DirectoryEntry> out_contents(allocator);

    while (!directories.IsEmpty())
    {
        StringUtf8 dir_path = std::move(*directories.Back());
        (void)directories.PopBack();
        DIR* dir = opendir(*dir_path);
        if (dir == nullptr)
        {
            if (errno == ENOENT)
            {
                return Result(ErrorCode::PathNotFound);
            }
            if (errno == ENOTDIR)
            {
                return Result(ErrorCode::NotDirectory);
            }
            return Result(RecordOSFailure());
        }

        ErrorCode walk_err = ErrorCode::Success;
        while (true)
        {
            // readdir returns null both at the end and on failure, and only a failure sets errno.
            errno = 0;
            const struct dirent* entry = readdir(dir);
            if (entry == nullptr)
            {
                if (errno != 0)
                {
                    walk_err = RecordOSFailure();
                }
                break;
            }
            StringViewUtf8 entry_name(entry->d_name);
            if (entry_name == "." || entry_name == "..")
            {
                continue;
            }

            Expected<StringUtf8, ErrorCode> combined = Paths::Combine(allocator, dir_path, entry_name);
            if (!combined.HasValue()) [[unlikely]]
            {
                walk_err = combined.GetError();
                break;
            }
            StringUtf8 entry_path = std::move(combined).GetValue();
            struct stat statbuf;
            // A symbolic link is listed as what it points to. One that points nowhere is listed as itself.
            if (stat(*entry_path, &statbuf) != 0 && (errno != ENOENT || lstat(*entry_path, &statbuf) != 0))
            {
                // Gone since the directory was read.
                if (errno == ENOENT)
                {
                    continue;
                }
                walk_err = RecordOSFailure();
                break;
            }
            if (!S_ISDIR(statbuf.st_mode))
            {
                if (out_contents.PushBack({.path = std::move(entry_path), .is_directory = false, .status = ToFileStatus(statbuf)}) !=
                    ErrorCode::Success) [[unlikely]]
                {
                    walk_err = ErrorCode::OutOfMemory;
                    break;
                }
                continue;
            }
            if (desc.include_directories)
            {
                Expected<StringUtf8, ErrorCode> path_copy = entry_path.Clone(allocator);
                if (!path_copy.HasValue() ||
                    out_contents.PushBack({.path = Move(path_copy).GetValue(), .is_directory = true, .status = ToFileStatus(statbuf)}) !=
                        ErrorCode::Success) [[unlikely]]
                {
                    walk_err = ErrorCode::OutOfMemory;
                    break;
                }
            }
            if (desc.recursive)
            {
                if (directories.PushBack(std::move(entry_path)) != ErrorCode::Success) [[unlikely]]
                {
                    walk_err = ErrorCode::OutOfMemory;
                    break;
                }
            }
        }
        closedir(dir);
        if (walk_err != ErrorCode::Success)
        {
            return Result(walk_err);
        }
    }
    return Result(Move(out_contents));
#else
#error "Platform not supported"
#endif
}

Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::ReadFileAsString(StringViewUtf8 path, AllocatorBase* allocator)
{
    OPAL_TRY_LET(File file, File::Open(path));
    OPAL_TRY_LET(const u64 size, file.GetSize());
    StringUtf8 result(allocator);
    OPAL_TRY(result.Resize(size, '\0'));
    OPAL_TRY(file.ReadExact(ArrayView<u8>(reinterpret_cast<u8*>(result.GetData()), result.GetSize())));
    return result;
}

Opal::Expected<Opal::DynamicArray<Opal::u8>, Opal::ErrorCode> Opal::ReadFileAsBytes(StringViewUtf8 path, AllocatorBase* allocator)
{
    OPAL_TRY_LET(File file, File::Open(path));
    OPAL_TRY_LET(const u64 size, file.GetSize());
    DynamicArray<u8> result(allocator);
    OPAL_TRY(result.Resize(size, static_cast<u8>(0)));
    OPAL_TRY(file.ReadExact(ArrayView<u8>(result.GetData(), result.GetSize())));
    return result;
}

namespace
{

Opal::ErrorCode WriteToFile(Opal::StringViewUtf8 path, Opal::ArrayView<const Opal::u8> data, bool append)
{
    using namespace Opal;
    const FileOpenDesc desc{.access = FileAccess::Write,
                            .creation = append ? FileCreation::OpenOrCreate : FileCreation::CreateOrTruncate,
                            .append = append};
    OPAL_TRY_LET(File file, File::Open(path, desc));
    OPAL_TRY(file.Write(data));
    return file.Close();
}

}  // namespace

Opal::ErrorCode Opal::WriteStringToFile(StringViewUtf8 path, StringViewUtf8 content)
{
    return WriteToFile(path, AsBytes(content), false);
}

Opal::ErrorCode Opal::WriteBytesToFile(StringViewUtf8 path, ArrayView<const u8> content)
{
    return WriteToFile(path, content, false);
}

Opal::ErrorCode Opal::AppendStringToFile(StringViewUtf8 path, StringViewUtf8 content)
{
    return WriteToFile(path, AsBytes(content), true);
}

Opal::ErrorCode Opal::AppendBytesToFile(StringViewUtf8 path, ArrayView<const u8> content)
{
    return WriteToFile(path, content, true);
}

Opal::Expected<Opal::FileStatus, Opal::ErrorCode> Opal::GetFileStatus(StringViewUtf8 path)
{
    using Result = Expected<FileStatus, ErrorCode>;
#if defined(OPAL_PLATFORM_WINDOWS)
    Impl::PathWork work(nullptr);
    StringWide path_wide(&work);
    const ErrorCode transcode_err = ToWidePath(path, path_wide);
    if (transcode_err != ErrorCode::Success)
    {
        return Result(transcode_err == ErrorCode::OutOfMemory ? ErrorCode::OutOfMemory : ErrorCode::InvalidArgument);
    }
    WIN32_FILE_ATTRIBUTE_DATA attributes = {};
    if (GetFileAttributesExW(path_wide.GetData(), GetFileExInfoStandard, &attributes) == 0)
    {
        const DWORD win32_err = GetLastError();
        const bool missing = win32_err == ERROR_FILE_NOT_FOUND || win32_err == ERROR_PATH_NOT_FOUND;
        return Result(missing ? ErrorCode::PathNotFound : RecordOSFailure(static_cast<i32>(win32_err)));
    }
    return Result(ToFileStatus(attributes.ftLastWriteTime, attributes.nFileSizeHigh, attributes.nFileSizeLow, attributes.dwFileAttributes));
#elif defined(OPAL_PLATFORM_POSIX)
    NativePath native_path;
    if (const ErrorCode error = ToNativePath(path, native_path); error != ErrorCode::Success)
    {
        return Result(error);
    }
    struct stat info = {};
    if (stat(native_path.data, &info) != 0)
    {
        return Result(errno == ENOENT || errno == ENOTDIR ? ErrorCode::PathNotFound : RecordOSFailure());
    }
    return Result(ToFileStatus(info));
#else
#error "Platform not supported"
#endif
}

Opal::ErrorCode Opal::CreateDirectories(StringViewUtf8 path)
{
    if (IsDirectory(path))
    {
        return ErrorCode::Success;
    }
    if (Exists(path))
    {
        return ErrorCode::AlreadyExists;
    }
    // Intermediate failures are ignored: a root, drive or share prefix cannot be created but exists, and a prefix that truly
    // could not be made shows up as PathNotFound on the next level.
    for (u64 i = 1; i < path.GetSize(); ++i)
    {
        const char8 c = path.GetUnchecked(i);
        if (c != '/' && c != '\\')
        {
            continue;
        }
        if (i == 2 && path.GetUnchecked(1) == ':')
        {
            continue;
        }
        const StringViewUtf8 prefix(path.GetData(), i);
        if (!IsDirectory(prefix))
        {
            [[maybe_unused]] const ErrorCode ignored = CreateDirectory(prefix);
        }
    }
    const ErrorCode err = CreateDirectory(path, false);
    if (err == ErrorCode::Success && !IsDirectory(path))
    {
        return ErrorCode::AlreadyExists;
    }
    return err;
}

Opal::ErrorCode Opal::RenameFile(StringViewUtf8 from, StringViewUtf8 to)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    Impl::WorkAllocator<4096> work(nullptr);
    StringWide from_wide(&work);
    StringWide to_wide(&work);
    ErrorCode err = ToWidePath(from, from_wide);
    if (err == ErrorCode::Success)
    {
        err = ToWidePath(to, to_wide);
    }
    if (err != ErrorCode::Success)
    {
        return err;
    }
    if (MoveFileExW(from_wide.GetData(), to_wide.GetData(), MOVEFILE_REPLACE_EXISTING) != 0)
    {
        return ErrorCode::Success;
    }
    const DWORD win32_err = GetLastError();
    if (win32_err == ERROR_FILE_NOT_FOUND || win32_err == ERROR_PATH_NOT_FOUND)
    {
        return ErrorCode::PathNotFound;
    }
    return RecordOSFailure(static_cast<i32>(win32_err));
#elif defined(OPAL_PLATFORM_POSIX)
    NativePath from_native;
    NativePath to_native;
    ErrorCode err = ToNativePath(from, from_native);
    if (err == ErrorCode::Success)
    {
        err = ToNativePath(to, to_native);
    }
    if (err != ErrorCode::Success)
    {
        return err;
    }
    if (rename(from_native.data, to_native.data) == 0)
    {
        return ErrorCode::Success;
    }
    return errno == ENOENT ? ErrorCode::PathNotFound : RecordOSFailure();
#else
#error "Platform not supported"
#endif
}

namespace
{

/** Whether the file at the path can be read and holds exactly the given bytes. */
bool FileHolds(Opal::StringViewUtf8 path, Opal::StringViewUtf8 content)
{
    using namespace Opal;
    Expected<File, ErrorCode> opened = File::Open(path);
    if (!opened.HasValue())
    {
        return false;
    }
    File& file = opened.GetValue();
    const Expected<u64, ErrorCode> size = file.GetSize();
    if (!size.HasValue() || size.GetValue() != content.GetSize())
    {
        return false;
    }
    u8 chunk[4096];
    u64 compared = 0;
    while (compared < content.GetSize())
    {
        const u64 left = content.GetSize() - compared;
        const u64 count = left < sizeof(chunk) ? left : sizeof(chunk);
        if (file.ReadExact(ArrayView<u8>(chunk, count)) != ErrorCode::Success || memcmp(chunk, content.GetData() + compared, count) != 0)
        {
            return false;
        }
        compared += count;
    }
    return true;
}

}  // namespace

Opal::Expected<bool, Opal::ErrorCode> Opal::WriteStringToFileIfChanged(StringViewUtf8 path, StringViewUtf8 content)
{
    using Result = Expected<bool, ErrorCode>;
    if (FileHolds(path, content))
    {
        return Result(false);
    }

    static Atomic<u64> s_temp_counter{0};
#if defined(OPAL_PLATFORM_WINDOWS)
    const u64 process_id = GetCurrentProcessId();
#elif defined(OPAL_PLATFORM_POSIX)
    const u64 process_id = static_cast<u64>(getpid());
#endif
    InPlaceStringUtf8<63> suffix;
    OPAL_TRY(AppendFormat(suffix, ".tmp.{}.{}", process_id, s_temp_counter.FetchAdd(1)));
    Impl::PathWork work(nullptr);
    StringUtf8 temp_path(&work);
    OPAL_TRY(temp_path.Append(path));
    OPAL_TRY(temp_path.Append(suffix.GetView()));

    auto remove_temp = MakeScopeGuard([&temp_path] { (void)DeleteFile(temp_path); });
    OPAL_TRY(WriteStringToFile(temp_path, content));
    OPAL_TRY(RenameFile(temp_path, path));
    remove_temp.Dismiss();
    return Result(true);
}
