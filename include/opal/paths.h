#pragma once

#include "opal/container/string-view.h"
#include "opal/container/string.h"
#include "opal/export.h"

namespace Opal::Paths
{

/**
 * @brief Get current working directory.
 * @param allocator Allocator for the result. If nullptr, the default allocator is used.
 * @return Path to the current working directory, ErrorCode::OutOfMemory when the result could not be grown, or
 *         ErrorCode::OSFailure when the OS would not report it.
 */
[[nodiscard]] OPAL_API Expected<StringUtf8, ErrorCode> GetCurrentWorkingDirectory(AllocatorBase* allocator = nullptr);

/**
 * @brief Set current working directory.
 * @note Not thread-safe.
 * @param path Path to the new working directory. This must be an existing directory.
 * @return ErrorCode::Success, ErrorCode::OutOfMemory when normalizing the path could not allocate, or
 *         ErrorCode::OSFailure when the OS would not accept it.
 */
[[nodiscard]] OPAL_API ErrorCode SetCurrentWorkingDirectory(StringViewUtf8 path);

/**
 * @brief Get the absolute path of the running executable.
 * @param allocator Allocator for the result. If nullptr, the default allocator is used.
 * @return Path to the executable, ErrorCode::OutOfMemory when the result could not be grown, or ErrorCode::OSFailure when the OS
 *         would not report it.
 */
[[nodiscard]] OPAL_API Expected<StringUtf8, ErrorCode> GetExecutablePath(AllocatorBase* allocator = nullptr);

/**
 * @brief Normalize the path. This will remove redundant separators, switch separators with preferred separators, resolve relative paths,
 * remove trailing separators, resolve symlinks (..), etc.
 * @param path Path to normalize.
 * @param allocator Allocator for the result. If nullptr, the default allocator is used.
 * @return Normalized path, ErrorCode::OutOfMemory when it could not be built, or ErrorCode::OSFailure when a relative
 *         path needed the working directory and the OS would not report it.
 */
[[nodiscard]] OPAL_API Expected<StringUtf8, ErrorCode> NormalizePath(StringViewUtf8 path, AllocatorBase* allocator = nullptr);

/**
 * @brief Check if the path is absolute.
 * @param path Path to check.
 * @return True if the path is absolute, otherwise false.
 */
OPAL_API bool IsPathAbsolute(StringViewUtf8 path);

/*
 * GetFileName, GetStem, GetExtension and GetParentPath return a part of the path they are given, as a view of its text. The view is
 * valid as long as that text is. Both separators are recognised on every platform.
 */

/**
 * @brief Get name of the file with the extension from the path.
 * @param path Path to the file.
 * @return Everything after the last separator, the whole path when it has none, or an empty view when it ends in one.
 */
[[nodiscard]] OPAL_API StringViewUtf8 GetFileName(StringViewUtf8 path);

/**
 * @brief Get name of the file without the extension from the path.
 * @param path Path to the file.
 * @return The file name up to its last dot. A name with no dot, a name whose only dot starts it, and ".." are returned whole.
 */
[[nodiscard]] OPAL_API StringViewUtf8 GetStem(StringViewUtf8 path);

/**
 * @brief Get extension of the file from the path.
 * @param path Path to the file.
 * @return The file name from its last dot on, the dot included, or an empty view where GetStem returns the whole name.
 */
[[nodiscard]] OPAL_API StringViewUtf8 GetExtension(StringViewUtf8 path);

/**
 * @brief Get parent path of the file from the path.
 * @param path Path to the file.
 * @return Everything before the last separator, the separator included when it is the root's ("/", "C:/"), or an empty view when
 *         the path has no separator.
 */
[[nodiscard]] OPAL_API StringViewUtf8 GetParentPath(StringViewUtf8 path);

/**
 * @brief Combine paths, inserting a separator between components that do not already have one.
 * @tparam Args Types of path components. It needs to be types compatible with StringUtf8.
 * @param allocator Allocator for the result. If nullptr, the default allocator is used. Pass a typed pointer: a bare nullptr literal
 * cannot be told from a path.
 * @param args Path components.
 * @return Combined path, or ErrorCode::OutOfMemory when it could not be grown.
 */
template <typename... Args>
    requires(Opal::Constructible<Args, Opal::StringViewUtf8> && ...)
[[nodiscard]] Expected<StringUtf8, ErrorCode> Combine(AllocatorBase* allocator, Args&&... args);

/**
 * @brief Combine paths on the default allocator, inserting a separator between components that do not already have one.
 * @param args Path components.
 * @return Combined path, or ErrorCode::OutOfMemory when it could not be grown.
 */
template <typename... Args>
    requires(Opal::Constructible<Args, Opal::StringViewUtf8> && ...)
[[nodiscard]] Expected<StringUtf8, ErrorCode> Combine(Args&&... args);

}  // namespace Opal::Paths

OPAL_START_DISABLE_WARNINGS
OPAL_DISABLE_WARNING("-Wunused-value")
template <typename... Args>
    requires(Opal::Constructible<Args, Opal::StringViewUtf8> && ...)
Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::Paths::Combine(Args&&... args)
{
    AllocatorBase* default_allocator = nullptr;
    return Combine(default_allocator, Forward<Args>(args)...);
}

template <typename... Args>
    requires(Opal::Constructible<Args, Opal::StringViewUtf8> && ...)
Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::Paths::Combine(AllocatorBase* allocator, Args&&... args)
{
    StringUtf8 result(allocator);
    ErrorCode error = ErrorCode::Success;

    // Combine() with no components never calls the lambda.
    OPAL_DISABLE_WARNING("-Wunused-but-set-variable")
    auto append = [&result, &error](const auto& part)
    {
        if (error != ErrorCode::Success) [[unlikely]]
        {
            return;
        }
        StringViewUtf8 part_view(part);
        if (result.IsEmpty())
        {
            error = result.Append(part_view.GetData(), part_view.GetSize());
            return;
        }
        if (result.Back().GetValue() != '/' && result.Back().GetValue() != '\\')
        {
#if defined(OPAL_PLATFORM_WINDOWS)
            constexpr StringUtf8::value_type k_separator = '\\';
#elif defined(OPAL_PLATFORM_POSIX)
            constexpr StringUtf8::value_type k_separator = '/';
#else
            constexpr StringUtf8::value_type k_separator = '/';
#endif
            error = result.Append(k_separator);
            if (error != ErrorCode::Success) [[unlikely]]
            {
                return;
            }
        }
        error = result.Append(part_view.GetData(), part_view.GetSize());
    };

    (append(args), ...);
    if (error != ErrorCode::Success) [[unlikely]]
    {
        return Expected<StringUtf8, ErrorCode>(error);
    }
    return Expected<StringUtf8, ErrorCode>(Move(result));
}
OPAL_END_DISABLE_WARNINGS
