#pragma once

#include "opal/container/expected.h"
#include "opal/container/string-view.h"
#include "opal/container/string.h"
#include "opal/error-codes.h"
#include "opal/export.h"
#include "opal/time.h"

// A function here that takes a path reports one longer than the platform accepts as ErrorCode::InvalidArgument, or false for the
// ones that return bool.

namespace Opal
{

/**
 * @brief Creates a file.
 * @param path Path to file to create.
 * @param fail_if_already_exists If false, a path that is already taken is reported as success. Default value is false.
 * @note Takes no memory for a path of ordinary length. One too long for the buffer inside the call, about a thousand UTF-16 code
 * units on Windows, takes memory from the default allocator.
 * @return ErrorCode::Success, ErrorCode::PathNotFound when the parent directory does not exist,
 *         ErrorCode::AlreadyExists when something is already on the path and fail_if_already_exists is set, or
 *         ErrorCode::OSFailure for any other failure.
 */
[[nodiscard]] OPAL_API ErrorCode CreateFile(StringViewUtf8 path, bool fail_if_already_exists = false);

/**
 * @brief Deletes a file.
 * @param path Path to the file to delete.
 * @note Takes no memory for a path of ordinary length. One too long for the buffer inside the call, about a thousand UTF-16 code
 * units on Windows, takes memory from the default allocator.
 * @return ErrorCode::Success, ErrorCode::PathNotFound when the path does not exist, or ErrorCode::OSFailure for any
 *         other failure.
 */
[[nodiscard]] OPAL_API ErrorCode DeleteFile(StringViewUtf8 path);

/**
 * @brief Creates a directory at a specified path.
 * @param path Path on which to create a directory.
 * @param fail_if_already_exists If false, a path that is already taken is reported as success. Default value is false.
 * @note Takes no memory for a path of ordinary length. One too long for the buffer inside the call, about a thousand UTF-16 code
 * units on Windows, takes memory from the default allocator.
 * @return ErrorCode::Success, ErrorCode::PathNotFound when the parent directory does not exist,
 *         ErrorCode::AlreadyExists when something is already on the path and fail_if_already_exists is set, or
 *         ErrorCode::OSFailure for any other failure.
 */
[[nodiscard]] OPAL_API ErrorCode CreateDirectory(StringViewUtf8 path, bool fail_if_already_exists = false);

/**
 * @brief Deletes a directory.
 * @param path Path to the directory.
 * @note Takes no memory for a path of ordinary length. One too long for the buffer inside the call, about a thousand UTF-16 code
 * units on Windows, takes memory from the default allocator.
 * @return ErrorCode::Success, ErrorCode::PathNotFound when the path does not exist, ErrorCode::NotEmpty when the
 *         directory still has contents, or ErrorCode::OSFailure for any other failure.
 */
[[nodiscard]] OPAL_API ErrorCode DeleteDirectory(StringViewUtf8 path);

/**
 * @brief Creates a directory and every missing directory above it.
 * @param path Path of the directory to create.
 * @note Takes no memory for a path of ordinary length. One too long for the buffer inside the call, about a thousand UTF-16 code
 * units on Windows, takes memory from the default allocator.
 * @return ErrorCode::Success, also when the directory already exists, ErrorCode::AlreadyExists when a file is on the path,
 *         ErrorCode::PathNotFound when a directory above it cannot be created, ErrorCode::OutOfMemory, or
 *         ErrorCode::OSFailure for any other failure.
 */
[[nodiscard]] OPAL_API ErrorCode CreateDirectories(StringViewUtf8 path);

/**
 * @brief Renames a file, replacing the destination if it exists. Readers of the destination see either the old file or the new
 * one, never a partial file, when both paths are on the same volume.
 * @param from Path of the file to rename.
 * @param to New path of the file.
 * @note Takes no memory for a path of ordinary length. One too long for the buffer inside the call, about a thousand UTF-16 code
 * units on Windows, takes memory from the default allocator.
 * @return ErrorCode::Success, ErrorCode::PathNotFound when the source or the destination's directory does not exist, or
 *         ErrorCode::OSFailure for any other failure, including a destination another process holds open without allowing
 *         deletion (Windows).
 */
[[nodiscard]] OPAL_API ErrorCode RenameFile(StringViewUtf8 from, StringViewUtf8 to);

/**
 * @brief Check if the path exists.
 * @param path Path to check.
 * @note Takes no memory for a path of ordinary length. One too long for the buffer inside the call, about a thousand UTF-16 code
 * units on Windows, takes memory from the default allocator.
 * @return True if the path is known to exist. False when it does not, and also for every failure to find out, such as a path
 * the operating system will not let the program look at. GetFileStatus returns the failure.
 */
OPAL_API bool Exists(StringViewUtf8 path);

/**
 * @brief Check if specified path is a directory.
 * @param path Path to check.
 * @note Takes no memory for a path of ordinary length. One too long for the buffer inside the call, about a thousand UTF-16 code
 * units on Windows, takes memory from the default allocator.
 * @return True if the path is known to be a directory. False when it is not, when it does not exist, and for every failure
 * to find out. GetFileStatus returns the failure.
 */
OPAL_API bool IsDirectory(StringViewUtf8 path);

/**
 * @brief Check if specified path is a file.
 * @param path Path to check.
 * @note Takes no memory for a path of ordinary length. One too long for the buffer inside the call, about a thousand UTF-16 code
 * units on Windows, takes memory from the default allocator.
 * @return True if the path is known to be a file. False when it is not, when it does not exist, and for every failure to
 * find out. GetFileStatus returns the failure.
 */
OPAL_API bool IsFile(StringViewUtf8 path);

/** What the file system records about a file or directory. */
struct FileStatus
{
    /** The time the entry was last written to. For a directory, entries being added, removed or renamed directly in it. */
    DateTime modified;
    /** Size in bytes. Zero for a directory. */
    u64 size = 0;
    bool is_directory = false;
};

/**
 * @brief Read the status of a file or directory.
 * @param path Path to the file or directory.
 * @return The status, ErrorCode::PathNotFound when nothing is on the path, ErrorCode::InvalidArgument for a path the platform
 *         does not accept, ErrorCode::OutOfMemory when the path could not be converted, or ErrorCode::OSFailure.
 */
[[nodiscard]] OPAL_API Expected<FileStatus, ErrorCode> GetFileStatus(StringViewUtf8 path);

struct DirectoryContentsDesc
{
    bool include_directories = true;
    bool recursive = false;
};

struct DirectoryEntry
{
    StringUtf8 path;
    /** True for a directory. Every other kind of entry, a device or a socket among them, is listed with false. */
    bool is_directory = false;
    /** Status of the entry as the listing saw it. */
    FileStatus status;
};

/**
 * @brief Collect paths to directories or files that are inside the specified directory.
 * @param path Path to the directory.
 * @param desc Descriptor used to configure the search.
 * @param allocator Allocator for the result, the paths in it and the list of directories still to visit. If nullptr, the
 * default allocator is used.
 * @return Array of DirectoryEntry objects, ErrorCode::PathNotFound when the path does not exist,
 *         ErrorCode::NotDirectory when the path is not a directory, ErrorCode::OutOfMemory when the result could not
 *         be grown, or ErrorCode::OSFailure for any other failure. A directory the listing reaches but cannot read, a
 *         subdirectory included, fails the whole call. On Linux and macOS a symbolic link is listed as what it points to, and one
 *         that points nowhere as an entry that is not a directory.
 */
[[nodiscard]] OPAL_API Expected<DynamicArray<DirectoryEntry>, ErrorCode> CollectDirectoryContents(StringViewUtf8 path,
                                                                                                  const DirectoryContentsDesc& desc = {},
                                                                                                  AllocatorBase* allocator = nullptr);

/**
 * @brief Read the entire contents of a file as a UTF-8 string.
 * @param path Path to the file to read.
 * @param allocator Allocator for the result. If nullptr, the default allocator is used.
 * @return String containing the file contents, ErrorCode::PathNotFound when the file does not exist or its path goes through
 *         something that is not a directory, ErrorCode::InvalidArgument for a path the platform does not accept,
 *         ErrorCode::OutOfMemory, ErrorCode::EndOfFile when the file got shorter while it was read, or ErrorCode::OSFailure for any
 *         other failure, a path that names a directory among them.
 */
[[nodiscard]] OPAL_API Expected<StringUtf8, ErrorCode> ReadFileAsString(StringViewUtf8 path, AllocatorBase* allocator = nullptr);

/**
 * @brief Read the entire contents of a file as a byte array.
 * @param path Path to the file to read.
 * @param allocator Allocator for the result. If nullptr, the default allocator is used.
 * @return Array of bytes containing the file contents, ErrorCode::PathNotFound when the file does not exist or its path goes
 *         through something that is not a directory, ErrorCode::InvalidArgument for a path the platform does not accept,
 *         ErrorCode::OutOfMemory, ErrorCode::EndOfFile when the file got shorter while it was read, or ErrorCode::OSFailure for any
 *         other failure, a path that names a directory among them.
 */
[[nodiscard]] OPAL_API Expected<DynamicArray<u8>, ErrorCode> ReadFileAsBytes(StringViewUtf8 path, AllocatorBase* allocator = nullptr);

/**
 * @brief Write a string to a file, replacing any existing content. Creates the file if it does not exist.
 * @param path Path to the file to write.
 * @param content String content to write.
 * @return ErrorCode::Success, ErrorCode::PathNotFound when the parent directory does not exist, ErrorCode::InvalidArgument for
 *         a path the platform does not accept, ErrorCode::OutOfMemory when the path could not be converted, or
 *         ErrorCode::OSFailure for any other failure.
 */
[[nodiscard]] OPAL_API ErrorCode WriteStringToFile(StringViewUtf8 path, StringViewUtf8 content);

/**
 * @brief Write a string to a file only when it differs from what the file holds, replacing the file in one step so readers never
 * see a partial write. An unchanged file keeps its modification time.
 * @param path Path to the file to write.
 * @param content String content to write.
 * @return True when the file was written, false when it already held the content, ErrorCode::PathNotFound when the parent
 *         directory does not exist, ErrorCode::OutOfMemory, or ErrorCode::OSFailure for any other failure.
 */
[[nodiscard]] OPAL_API Expected<bool, ErrorCode> WriteStringToFileIfChanged(StringViewUtf8 path, StringViewUtf8 content);

/**
 * @brief Write bytes to a file, replacing any existing content. Creates the file if it does not exist.
 * @param path Path to the file to write.
 * @param content Byte data to write.
 * @return ErrorCode::Success, ErrorCode::PathNotFound when the parent directory does not exist, ErrorCode::InvalidArgument for
 *         a path the platform does not accept, ErrorCode::OutOfMemory when the path could not be converted, or
 *         ErrorCode::OSFailure for any other failure.
 */
[[nodiscard]] OPAL_API ErrorCode WriteBytesToFile(StringViewUtf8 path, ArrayView<const u8> content);

/**
 * @brief Append a string to a file. Creates the file if it does not exist.
 * @param path Path to the file to append to.
 * @param content String content to append.
 * @return ErrorCode::Success, ErrorCode::PathNotFound when the parent directory does not exist, ErrorCode::InvalidArgument for
 *         a path the platform does not accept, ErrorCode::OutOfMemory when the path could not be converted, or
 *         ErrorCode::OSFailure for any other failure.
 */
[[nodiscard]] OPAL_API ErrorCode AppendStringToFile(StringViewUtf8 path, StringViewUtf8 content);

/**
 * @brief Append bytes to a file. Creates the file if it does not exist.
 * @param path Path to the file to append to.
 * @param content Byte data to append.
 * @return ErrorCode::Success, ErrorCode::PathNotFound when the parent directory does not exist, ErrorCode::InvalidArgument for
 *         a path the platform does not accept, ErrorCode::OutOfMemory when the path could not be converted, or
 *         ErrorCode::OSFailure for any other failure.
 */
[[nodiscard]] OPAL_API ErrorCode AppendBytesToFile(StringViewUtf8 path, ArrayView<const u8> content);

}  // namespace Opal