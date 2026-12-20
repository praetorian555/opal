#pragma once

#include "opal/container/array-view.h"
#include "opal/container/expected.h"
#include "opal/container/string-view.h"
#include "opal/error-codes.h"
#include "opal/export.h"
#include "opal/types.h"

OPAL_START_EXPORTED_TYPES

namespace Opal
{

/** What an open file can be used for. */
enum class FileAccess : u8
{
    Read,
    Write,
    ReadWrite,
};

/** What opening a file does when the file exists, and when it does not. */
enum class FileCreation : u8
{
    /** Open the file, which has to exist: ErrorCode::PathNotFound when it does not. */
    OpenExisting,
    /** Create the file, which must not exist: ErrorCode::AlreadyExists when it does. */
    CreateNew,
    /** Create the file, or empty it when it exists. Needs FileAccess::Write or FileAccess::ReadWrite. */
    CreateOrTruncate,
    /** Open the file, or create it empty when it does not exist. */
    OpenOrCreate,
};

/** Where an offset given to File::Seek counts from. */
enum class SeekOrigin : u8
{
    Begin,
    Current,
    End,
};

struct FileOpenDesc
{
    FileAccess access = FileAccess::Read;
    FileCreation creation = FileCreation::OpenExisting;
    /**
     * Every Write goes to the end of the file, wherever the position is, and finds the end and writes in one step, so several
     * writers, in this process or others, add to one file without writing over each other. Needs FileAccess::Write or
     * FileAccess::ReadWrite. WriteAt is not available on such a file.
     */
    bool append = false;
};

/**
 * An open file, read and written as bytes straight through the operating system, with no buffering of its own: each call is a
 * system call, so read and write in large blocks. Closed when destroyed. Move-only.
 *
 * Read, Write and Seek share the file's position, so one File is used by one thread at a time through them. ReadAt and WriteAt
 * name their offset and can be called from several threads at once; after one, the position is unspecified until the next Seek.
 *
 * A File that was not opened, was moved from or was closed is invalid, and every operation on it returns
 * ErrorCode::InvalidArgument, except Close, which has nothing to do and succeeds. An OS failure is ErrorCode::OSFailure, with its reason recorded for GetLastOSError.
 */
class OPAL_API File
{
public:
    /** An invalid File, which opens nothing. */
    File() noexcept = default;

    /**
     * Open a file.
     * @param path Path to the file.
     * @param desc What the file is opened for, and what to do when it exists or does not.
     * @return The open file; ErrorCode::PathNotFound when it has to exist and does not, or its path goes through something that
     *         does not exist or is not a directory; ErrorCode::AlreadyExists for FileCreation::CreateNew on a file that exists;
     *         ErrorCode::InvalidArgument for FileOpenDesc::append or FileCreation::CreateOrTruncate with FileAccess::Read, or for a
     *         path the OS cannot be given: not valid UTF-8 on Windows, too long elsewhere; ErrorCode::OutOfMemory when the path
     *         could not be converted for the OS; or ErrorCode::OSFailure, which is also what a directory gives.
     */
    [[nodiscard]] static Expected<File, ErrorCode> Open(StringViewUtf8 path, const FileOpenDesc& desc = {});

    File(const File&) = delete;
    File& operator=(const File&) = delete;
    File(File&& other) noexcept;
    File& operator=(File&& other) noexcept;

    /** Closes the file. A failure to close is not reported here; call Close to see it. */
    ~File();

    [[nodiscard]] bool IsValid() const { return m_handle != k_no_handle; }

    /**
     * Read from the position into a buffer, and move the position past what was read.
     * @return How many bytes were read: up to the size of the buffer, fewer when the file ends first or the OS hands back less, and
     *         zero at the end of the file.
     */
    [[nodiscard]] Expected<u64, ErrorCode> Read(ArrayView<u8> buffer);

    /**
     * Fill a buffer from the position, reading as many times as it takes.
     * @return ErrorCode::Success, or ErrorCode::EndOfFile when the file ends before the buffer is full. On failure the position has
     *         moved past whatever was read.
     */
    [[nodiscard]] ErrorCode ReadExact(ArrayView<u8> buffer);

    /**
     * Write all of the data at the position, or at the end of the file when it was opened with FileOpenDesc::append, and move the
     * position past it. Data too large for one system call goes in several, and another writer's data can land between them.
     * On failure a leading part of the data may have been written, and the position has moved past that part.
     */
    [[nodiscard]] ErrorCode Write(ArrayView<const u8> data);

    /**
     * Read from an offset into a buffer, without going through the position.
     * @return How many bytes were read: zero at or past the end of the file.
     */
    [[nodiscard]] Expected<u64, ErrorCode> ReadAt(u64 offset, ArrayView<u8> buffer);

    /** Fill a buffer from an offset. @return ErrorCode::Success, or ErrorCode::EndOfFile when the file ends first. */
    [[nodiscard]] ErrorCode ReadExactAt(u64 offset, ArrayView<u8> buffer);

    /**
     * Write all of the data at an offset, extending the file when it reaches past its end.
     * @return ErrorCode::Success, or ErrorCode::InvalidArgument on a file opened with FileOpenDesc::append, which writes nothing.
     *         On any other failure a leading part of the data may have been written.
     */
    [[nodiscard]] ErrorCode WriteAt(u64 offset, ArrayView<const u8> data);

    /**
     * Move the position.
     * @return The new position, counted from the start of the file. A position before the start is an OS failure.
     */
    [[nodiscard]] Expected<u64, ErrorCode> Seek(i64 offset, SeekOrigin origin);

    /** @return The size of the file in bytes. */
    [[nodiscard]] Expected<u64, ErrorCode> GetSize() const;

    /** Cut the file to a size, or extend it with zero bytes. The position is left where it was. */
    [[nodiscard]] ErrorCode SetSize(u64 size);

    /** Wait until what was written has reached the storage device. */
    [[nodiscard]] ErrorCode Flush();

    /**
     * Close the file, which is invalid afterwards whether or not closing succeeded.
     * @return ErrorCode::Success, or ErrorCode::OSFailure when the OS reports a failure, which can be a write that did not reach the
     *         file.
     */
    ErrorCode Close();

private:
    static constexpr u64 k_no_handle = ~u64{0};

    u64 m_handle = k_no_handle;
    bool m_append = false;
};

}  // namespace Opal

OPAL_END_EXPORTED_TYPES
