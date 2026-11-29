#include "opal/paths.h"

#include "opal/container/in-place-string.h"
#include "opal/defines.h"
#include "opal/try.h"
#include "opal/os-error.h"
#include "work-allocator.h"

#if defined(OPAL_PLATFORM_WINDOWS)
#include <Windows.h>
#elif defined(OPAL_PLATFORM_POSIX)
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <unistd.h>
#if defined(OPAL_PLATFORM_MACOS)
#include <mach-o/dyld.h>
#endif
#endif

namespace
{

// Index of the last separator of either kind, or nothing when the path has none.
Opal::Optional<Opal::StringViewUtf8::size_type> FindLastSeparator(Opal::StringViewUtf8 path)
{
    Opal::Optional<Opal::StringViewUtf8::size_type> backslash = Opal::ReverseFind(path, '\\');
    Opal::Optional<Opal::StringViewUtf8::size_type> slash = Opal::ReverseFind(path, '/');
    if (!backslash.HasValue())
    {
        return slash;
    }
    if (!slash.HasValue())
    {
        return backslash;
    }
    return backslash.GetValue() > slash.GetValue() ? Opal::Move(backslash) : Opal::Move(slash);
}

// Index of the dot that starts the extension of a file name, or its size when it has none.
Opal::StringViewUtf8::size_type FindExtensionDot(Opal::StringViewUtf8 file_name)
{
    const Opal::Optional<Opal::StringViewUtf8::size_type> found = Opal::ReverseFind(file_name, '.');
    if (!found.HasValue() || found.GetValue() == 0 || file_name == "..")
    {
        return file_name.GetSize();
    }
    return found.GetValue();
}

}  // namespace

Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::Paths::GetCurrentWorkingDirectory(AllocatorBase* allocator)
{
    using Result = Expected<StringUtf8, ErrorCode>;
#if defined(OPAL_PLATFORM_WINDOWS)
    const DWORD size_needed = GetCurrentDirectoryW(0, nullptr);
    if (size_needed == 0)
    {
        return Result(RecordOSFailure());
    }
    Impl::PathWork work(allocator);
    StringWide buffer(&work);
    ErrorCode err = buffer.Resize(static_cast<StringWide::size_type>(size_needed - 1), L'\0');
    if (err != ErrorCode::Success)
    {
        return Result(err);
    }
    const DWORD written_size = GetCurrentDirectoryW(size_needed, buffer.GetData());
    if (written_size == 0)
    {
        return Result(RecordOSFailure());
    }
    StringUtf8 out_path(allocator);
    err = out_path.Resize(MAX_PATH, '\0');
    if (err != ErrorCode::Success)
    {
        return Result(err);
    }
    err = Transcode(buffer, out_path);
    if (err != ErrorCode::Success)
    {
        return Result(err);
    }
    return Result(Move(out_path));
#elif defined(OPAL_PLATFORM_POSIX)
    InPlaceStringUtf8<PATH_MAX - 1> current;
    if (getcwd(current.GetData(), current.GetCapacity() + 1) == nullptr)
    {
        return Result(RecordOSFailure());
    }
    current.TruncateAtNull();
    return current.GetView().ToString(allocator);
#else
#error "Platform not supported"
#endif
}

Opal::ErrorCode Opal::Paths::SetCurrentWorkingDirectory(StringViewUtf8 path)
{
    Impl::PathWork work(nullptr);
    Expected<StringUtf8, ErrorCode> normalized_path = NormalizePath(path, &work);
    if (!normalized_path.HasValue())
    {
        return normalized_path.GetError();
    }

#if defined(OPAL_PLATFORM_WINDOWS)
    StringWide path_wide(&work);
    ErrorCode err = path_wide.Resize(MAX_PATH, 0);
    if (err != ErrorCode::Success)
    {
        return err;
    }
    err = Transcode(normalized_path.GetValue(), path_wide);
    if (err != ErrorCode::Success)
    {
        return err;
    }
    const BOOL result = SetCurrentDirectoryW(*path_wide);
    if (result == 0)
    {
        return RecordOSFailure();
    }
    return ErrorCode::Success;
#elif defined(OPAL_PLATFORM_POSIX)
    if (chdir(*normalized_path.GetValue()) == -1)
    {
        return RecordOSFailure();
    }
    return ErrorCode::Success;
#else
#error "Platform not supported"
#endif
}

Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::Paths::NormalizePath(StringViewUtf8 path, AllocatorBase* allocator)
{
    using Result = Expected<StringUtf8, ErrorCode>;
    // Records the first failed append; every later one is skipped and the code is returned at the next checkpoint.
    ErrorCode append_error = ErrorCode::Success;
    auto Append = [&append_error](StringUtf8& target, const auto& value)
    {
        if (append_error == ErrorCode::Success) [[likely]]
        {
            if constexpr (k_is_same_value<decltype(value), const StringViewUtf8&>)
            {
                append_error = target.Append(value.GetData(), value.GetSize());
            }
            else
            {
                append_error = target.Append(value);
            }
        }
    };

#if defined(OPAL_PLATFORM_WINDOWS)
    constexpr StringUtf8::value_type k_preferred_separator = '\\';
#elif defined(OPAL_PLATFORM_POSIX)
    constexpr StringUtf8::value_type k_preferred_separator = '/';
#else
#error "Platform not supported"
#endif

    if (path.IsEmpty())
    {
        return Result(StringUtf8(allocator));
    }

    Impl::PathWork work(allocator);
    StringUtf8 original_path(&work);
    Append(original_path, path);
    if (append_error != ErrorCode::Success) [[unlikely]]
    {
        return Result(append_error);
    }

    // If path is not absolute we need to make it absolute
    if (!IsPathAbsolute(path))
    {
        // If the path is relative, attach the current working directory to it before normalization
        Expected<StringUtf8, ErrorCode> current_working_directory = GetCurrentWorkingDirectory(&work);
        if (!current_working_directory.HasValue())
        {
            return Result(current_working_directory.GetError());
        }
        (void)original_path.Erase();
        Append(original_path, current_working_directory.GetValue());
        Append(original_path, k_preferred_separator);
        Append(original_path, path);
        if (append_error != ErrorCode::Success) [[unlikely]]
        {
            return Result(append_error);
        }
    }

    bool prev_is_separator = false;
    StringUtf8::size_type start = 0;
    StringUtf8 root(allocator);

#if defined(OPAL_PLATFORM_WINDOWS)
    // Figure out what is the root of the path and where does the relative part starts if the path starts with disk name and colon
    if (original_path.GetSize() >= 2 && original_path.GetUnchecked(1) == ':')
    {
        // Path is absolute and starts with a drive letter
        Append(root, original_path.GetUnchecked(0));
        Append(root, original_path.GetUnchecked(1));
        Append(root, k_preferred_separator);
        prev_is_separator = true;
        start = 2;
    }
#endif

#if defined(OPAL_PLATFORM_POSIX) || defined(OPAL_PLATFORM_WINDOWS)
    // Figure out what is the root of the path and where does the relative part starts if the path starts with a separator
    if (original_path.GetSize() >= 1 && (original_path.GetUnchecked(0) == '\\' || original_path.GetUnchecked(0) == '/'))
    {
        // Path is absolute but starts only with a separator
        Append(root, k_preferred_separator);
        prev_is_separator = true;
        start = 1;
    }
#endif
    if (append_error != ErrorCode::Success) [[unlikely]]
    {
        return Result(append_error);
    }

    StringUtf8 relative(&work);
    // Remove redundant separators and switch to using preferred separators
    for (StringUtf8::size_type i = start; i < original_path.GetSize(); ++i)
    {
        if (original_path.GetUnchecked(i) == '\\' || original_path.GetUnchecked(i) == '/')
        {
            if (prev_is_separator)
            {
                continue;
            }

            prev_is_separator = true;
            Append(relative, k_preferred_separator);
        }
        else
        {
            prev_is_separator = false;
            Append(relative, original_path.GetUnchecked(i));
        }
    }

    StringUtf8 pattern(&work);
    Append(pattern, k_preferred_separator);
    Append(pattern, '.');
    Append(pattern, k_preferred_separator);
    if (append_error != ErrorCode::Success) [[unlikely]]
    {
        return Result(append_error);
    }
    if (const Optional<StringUtf8::size_type> found = Find(relative, pattern); found.HasValue())
    {
        const StringUtf8::size_type pos = found.GetValue();
        // Remove ./
        if (pos + 3 < relative.GetSize())
        {
            (void)relative.Erase(pos + 1, 2);
        }
        else
        {
            (void)relative.Erase(pos);
        }
    }
    if (relative.GetSize() > 1 && relative.GetUnchecked(0) == '.' && relative.GetUnchecked(1) == k_preferred_separator)
    {
        (void)relative.Erase(0, 2);
    }
    if (relative.GetSize() > 1 && *(relative.End() - 1) == '.' && *(relative.End() - 2) == k_preferred_separator)
    {
        (void)relative.Erase(relative.GetSize() - 2, 2);
    }

    // If there is a separator at the end of the path, remove it
    if (!relative.IsEmpty() && relative.Back().GetValue() == k_preferred_separator)
    {
        (void)relative.Erase(relative.End() - 1);
    }

    // Points to either separator, the first element in the relative path or one after last element in the relative path
    StringUtf8::size_type end = relative.GetSize();
    StringUtf8::size_type erase_end = 0;

    i32 skip_count = 0;

    while (end != 0)
    {
        // component_start either points to the separator or to the first element in the relative path
        const StringUtf8::size_type component_start = ReverseFind(relative, k_preferred_separator, end - 1).GetValueOr(0);
        const bool is_not_first_char = component_start != 0;

        // Here we want to compare from the first char after the separator to the end of the component, which is either
        // the last element before next separator or the last element in the relative path
        const StringUtf8::size_type compare_start = is_not_first_char ? component_start + 1 : 0;
        const StringUtf8::size_type compare_count = is_not_first_char ? end - component_start - 1 : end;
        auto compare_result = Compare(relative, compare_start, compare_count, "..");
        OPAL_ASSERT(compare_result.HasValue(), "This must always succeed");
        if (compare_result.GetValue() == 0)
        {
            ++skip_count;
            if (skip_count == 1)
            {
                erase_end = end;
            }
        }
        else
        {
            if (skip_count == 1)
            {
                const StringUtf8::size_type erase_count = is_not_first_char ? erase_end - component_start : erase_end + 1;
                (void)relative.Erase(component_start, erase_count);
            }
            if (skip_count != 0)
            {
                --skip_count;
            }
        }
        end = component_start;
    }
    if (skip_count > 0)
    {
        const StringUtf8::size_type erase_count = erase_end + 1;
        (void)relative.Erase(0, erase_count);
    }
    Append(root, relative);
    if (append_error != ErrorCode::Success) [[unlikely]]
    {
        return Result(append_error);
    }
    return Result(Move(root));
}

bool Opal::Paths::IsPathAbsolute(StringViewUtf8 path)
{
    if (path.IsEmpty())
    {
        return false;
    }
#if defined(OPAL_PLATFORM_WINDOWS)
    if (path.GetSize() >= 2 && path.GetUnchecked(1) == ':')
    {
        return true;
    }
    if (path.GetSize() >= 1 && (path.GetUnchecked(0) == '\\' || path.GetUnchecked(0) == '/'))
    {
        return true;
    }
    return false;
#elif defined(OPAL_PLATFORM_POSIX)
    if (path.GetSize() >= 1 && (path.GetUnchecked(0) == '\\' || path.GetUnchecked(0) == '/'))
    {
        return true;
    }
    return false;
#else
#error "Platform not supported"
#endif
}
Opal::StringViewUtf8 Opal::Paths::GetFileName(StringViewUtf8 path)
{
    const Optional<StringViewUtf8::size_type> found = FindLastSeparator(path);
    if (!found.HasValue())
    {
        return path;
    }
    const StringViewUtf8::size_type start = found.GetValue() + 1;
    return StringViewUtf8(path.GetData() + start, path.GetSize() - start);
}

Opal::StringViewUtf8 Opal::Paths::GetStem(StringViewUtf8 path)
{
    const StringViewUtf8 file_name = GetFileName(path);
    const StringViewUtf8::size_type dot = FindExtensionDot(file_name);
    return StringViewUtf8(file_name.GetData(), dot);
}

Opal::StringViewUtf8 Opal::Paths::GetExtension(StringViewUtf8 path)
{
    const StringViewUtf8 file_name = GetFileName(path);
    const StringViewUtf8::size_type dot = FindExtensionDot(file_name);
    return StringViewUtf8(file_name.GetData() + dot, file_name.GetSize() - dot);
}

Opal::StringViewUtf8 Opal::Paths::GetParentPath(StringViewUtf8 path)
{
    const Optional<StringViewUtf8::size_type> found = FindLastSeparator(path);
    if (!found.HasValue())
    {
        return StringViewUtf8(path.GetData(), 0);
    }
    const StringViewUtf8::size_type last_separator = found.GetValue();
#if defined(OPAL_PLATFORM_WINDOWS)
    const bool is_root = last_separator == 0 || (last_separator == 2 && path.GetUnchecked(1) == ':');
#else
    const bool is_root = last_separator == 0;
#endif
    return StringViewUtf8(path.GetData(), is_root ? last_separator + 1 : last_separator);
}

Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::Paths::GetExecutablePath(AllocatorBase* allocator)
{
    using Result = Expected<StringUtf8, ErrorCode>;
#if defined(OPAL_PLATFORM_WINDOWS)
    Impl::PathWork work(allocator);
    StringWide buffer(&work);
    for (DWORD capacity = MAX_PATH;; capacity *= 2)
    {
        ErrorCode err = buffer.Resize(capacity, L'\0');
        if (err != ErrorCode::Success)
        {
            return Result(err);
        }
        const DWORD written = GetModuleFileNameW(nullptr, buffer.GetData(), capacity);
        if (written == 0)
        {
            return Result(RecordOSFailure());
        }
        if (written < capacity)
        {
            err = buffer.Resize(written);
            StringUtf8 out_path(allocator);
            if (err == ErrorCode::Success)
            {
                err = Transcode(buffer, out_path);
            }
            if (err != ErrorCode::Success)
            {
                return Result(err == ErrorCode::OutOfMemory ? ErrorCode::OutOfMemory : RecordOSFailure(0));
            }
            return Result(Move(out_path));
        }
        if (capacity >= 32768)
        {
            return Result(RecordOSFailure());
        }
    }
#elif defined(OPAL_PLATFORM_MACOS)
    InPlaceStringUtf8<PATH_MAX - 1> path;
    uint32_t size = static_cast<uint32_t>(path.GetCapacity() + 1);
    if (_NSGetExecutablePath(path.GetData(), &size) != 0)
    {
        return Result(RecordOSFailure(ENAMETOOLONG));
    }
    path.TruncateAtNull();
    // The path may go through symbolic links or hold "..", which /proc/self/exe on Linux never does. realpath writes up to PATH_MAX.
    InPlaceStringUtf8<PATH_MAX - 1> resolved;
    if (realpath(*path, resolved.GetData()) == nullptr)
    {
        return Result(RecordOSFailure());
    }
    resolved.TruncateAtNull();
    return resolved.GetView().ToString(allocator);
#elif defined(OPAL_PLATFORM_LINUX)
    InPlaceStringUtf8<PATH_MAX - 1> path;
    const ssize_t written = readlink("/proc/self/exe", path.GetData(), path.GetCapacity() + 1);
    if (written <= 0 || static_cast<u64>(written) > path.GetCapacity())
    {
        return Result(written < 0 ? RecordOSFailure() : RecordOSFailure(ENAMETOOLONG));
    }
    path.SetSize(static_cast<u64>(written));
    return path.GetView().ToString(allocator);
#elif defined(OPAL_PLATFORM_WEB)
    // A page has no executable on any file system it can see.
    (void)allocator;
    return Result(ErrorCode::NotImplemented);
#else
#error "Platform not supported"
#endif
}
