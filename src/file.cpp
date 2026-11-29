#include "opal/file.h"

#include "opal/defines.h"
#include "opal/os-error.h"
#include "opal/threading/atomic.h"
#include "opal/try.h"
#include "file-transfer.h"
#include "platform-path.h"
#include "work-allocator.h"

#if defined(OPAL_PLATFORM_WINDOWS)
#include <Windows.h>
#elif defined(OPAL_PLATFORM_POSIX)
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace
{

using namespace Opal;

constexpr u64 k_default_transfer_piece_size = u64{1} << 30;
Atomic<u64> g_transfer_piece_size{k_default_transfer_piece_size};

/** The most bytes one system call is handed: what is left, capped at the piece size, which keeps it below a 32-bit count. */
u64 GetTransferPiece(u64 remaining)
{
    const u64 piece_size = g_transfer_piece_size.Load();
    return remaining < piece_size ? remaining : piece_size;
}

#if defined(OPAL_PLATFORM_WINDOWS)
HANDLE ToHandle(u64 handle)
{
    return reinterpret_cast<HANDLE>(static_cast<uintptr_t>(handle));
}

u64 FromHandle(HANDLE handle)
{
    return static_cast<u64>(reinterpret_cast<uintptr_t>(handle));
}

OVERLAPPED AtOffset(u64 offset)
{
    OVERLAPPED overlapped = {};
    overlapped.Offset = static_cast<DWORD>(offset & 0xFFFFFFFFull);
    overlapped.OffsetHigh = static_cast<DWORD>(offset >> 32);
    return overlapped;
}

/** One ReadFile, at the position or at an offset. Zero at the end of the file. */
Expected<u64, ErrorCode> ReadOnce(u64 handle, u8* data, u64 size, OVERLAPPED* at)
{
    using Result = Expected<u64, ErrorCode>;
    DWORD read_count = 0;
    if (ReadFile(ToHandle(handle), data, static_cast<DWORD>(GetTransferPiece(size)), &read_count, at) == 0)
    {
        const DWORD error = GetLastError();
        if (error == ERROR_HANDLE_EOF)
        {
            return Result(u64{0});
        }
        return Result(RecordOSFailure(static_cast<i32>(error)));
    }
    return Result(u64{read_count});
}

/** One WriteFile, at the position or at an offset. */
Expected<u64, ErrorCode> WriteOnce(u64 handle, const u8* data, u64 size, OVERLAPPED* at)
{
    using Result = Expected<u64, ErrorCode>;
    DWORD written_count = 0;
    if (WriteFile(ToHandle(handle), data, static_cast<DWORD>(GetTransferPiece(size)), &written_count, at) == 0)
    {
        return Result(RecordOSFailure());
    }
    if (written_count == 0)
    {
        return Result(RecordOSFailure(ERROR_WRITE_FAULT));
    }
    return Result(u64{written_count});
}

/** Write all of the data at the end of the file, each piece finding the end and writing in one step. */
ErrorCode AppendAll(u64 handle, ArrayView<const u8> data)
{
    u64 done = 0;
    while (done < data.GetSize())
    {
        OVERLAPPED at_end = AtOffset(~u64{0});
        OPAL_TRY_LET(const u64 written_count, WriteOnce(handle, data.GetData() + done, data.GetSize() - done, &at_end));
        done += written_count;
    }
    return ErrorCode::Success;
}
#elif defined(OPAL_PLATFORM_POSIX)
i32 ToFd(u64 handle)
{
    return static_cast<i32>(handle);
}

/** One read or pread, retried when a signal interrupts it. Zero at the end of the file. */
Expected<u64, ErrorCode> ReadOnce(u64 handle, u8* data, u64 size, const off_t* at)
{
    using Result = Expected<u64, ErrorCode>;
    while (true)
    {
        const u64 piece = GetTransferPiece(size);
        const ssize_t read_count = at != nullptr ? pread(ToFd(handle), data, piece, *at) : read(ToFd(handle), data, piece);
        if (read_count >= 0)
        {
            return Result(static_cast<u64>(read_count));
        }
        if (errno != EINTR)
        {
            return Result(RecordOSFailure());
        }
    }
}

/** One write or pwrite, retried when a signal interrupts it. */
Expected<u64, ErrorCode> WriteOnce(u64 handle, const u8* data, u64 size, const off_t* at)
{
    using Result = Expected<u64, ErrorCode>;
    while (true)
    {
        const u64 piece = GetTransferPiece(size);
        const ssize_t written_count = at != nullptr ? pwrite(ToFd(handle), data, piece, *at) : write(ToFd(handle), data, piece);
        if (written_count > 0)
        {
            return Result(static_cast<u64>(written_count));
        }
        if (written_count == 0)
        {
            return Result(RecordOSFailure(EIO));
        }
        if (errno != EINTR)
        {
            return Result(RecordOSFailure());
        }
    }
}
#endif

/** One read at the position, or at an offset when `at` is not null. */
Expected<u64, ErrorCode> ReadPiece(u64 handle, u8* data, u64 size, const u64* at)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    if (at == nullptr)
    {
        return ReadOnce(handle, data, size, nullptr);
    }
    OVERLAPPED overlapped = AtOffset(*at);
    return ReadOnce(handle, data, size, &overlapped);
#else
    if (at == nullptr)
    {
        return ReadOnce(handle, data, size, nullptr);
    }
    const off_t offset = static_cast<off_t>(*at);
    return ReadOnce(handle, data, size, &offset);
#endif
}

Expected<u64, ErrorCode> WritePiece(u64 handle, const u8* data, u64 size, const u64* at)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    if (at == nullptr)
    {
        return WriteOnce(handle, data, size, nullptr);
    }
    OVERLAPPED overlapped = AtOffset(*at);
    return WriteOnce(handle, data, size, &overlapped);
#else
    if (at == nullptr)
    {
        return WriteOnce(handle, data, size, nullptr);
    }
    const off_t offset = static_cast<off_t>(*at);
    return WriteOnce(handle, data, size, &offset);
#endif
}

/** Read until the buffer is full, at the position or from an offset. */
ErrorCode ReadAll(u64 handle, ArrayView<u8> buffer, const u64* at)
{
    u64 done = 0;
    while (done < buffer.GetSize())
    {
        const u64 offset = at != nullptr ? *at + done : 0;
        OPAL_TRY_LET(const u64 read_count,
                     ReadPiece(handle, buffer.GetData() + done, buffer.GetSize() - done, at != nullptr ? &offset : nullptr));
        if (read_count == 0)
        {
            return ErrorCode::EndOfFile;
        }
        done += read_count;
    }
    return ErrorCode::Success;
}

/** Write until all of the data is written, at the position or from an offset. */
ErrorCode WriteAll(u64 handle, ArrayView<const u8> data, const u64* at)
{
    u64 done = 0;
    while (done < data.GetSize())
    {
        const u64 offset = at != nullptr ? *at + done : 0;
        OPAL_TRY_LET(const u64 written_count,
                     WritePiece(handle, data.GetData() + done, data.GetSize() - done, at != nullptr ? &offset : nullptr));
        done += written_count;
    }
    return ErrorCode::Success;
}

}  // namespace

Opal::u64 Opal::Impl::SetFileTransferPieceSize(u64 size)
{
    return g_transfer_piece_size.Exchange(size == 0 ? k_default_transfer_piece_size : size);
}

Opal::Expected<Opal::File, Opal::ErrorCode> Opal::File::Open(StringViewUtf8 path, const FileOpenDesc& desc)
{
    using Result = Expected<File, ErrorCode>;
    if (desc.access == FileAccess::Read && (desc.append || desc.creation == FileCreation::CreateOrTruncate))
    {
        return Result(ErrorCode::InvalidArgument);
    }
    File file;
    file.m_append = desc.append;
#if defined(OPAL_PLATFORM_WINDOWS)
    Impl::PathWork work(nullptr);
    StringWide path_wide(&work);
    if (const ErrorCode error = Impl::ToWidePath(path, path_wide); error != ErrorCode::Success)
    {
        return Result(error == ErrorCode::OutOfMemory ? ErrorCode::OutOfMemory : ErrorCode::InvalidArgument);
    }

    DWORD access = 0;
    switch (desc.access)
    {
        case FileAccess::Read:
            access = GENERIC_READ;
            break;
        case FileAccess::Write:
            access = GENERIC_WRITE;
            break;
        case FileAccess::ReadWrite:
            access = GENERIC_READ | GENERIC_WRITE;
            break;
    }
    DWORD creation = OPEN_EXISTING;
    switch (desc.creation)
    {
        case FileCreation::OpenExisting:
            creation = OPEN_EXISTING;
            break;
        case FileCreation::CreateNew:
            creation = CREATE_NEW;
            break;
        case FileCreation::CreateOrTruncate:
            creation = CREATE_ALWAYS;
            break;
        case FileCreation::OpenOrCreate:
            creation = OPEN_ALWAYS;
            break;
    }
    constexpr DWORD k_share_mode = FILE_SHARE_DELETE | FILE_SHARE_READ | FILE_SHARE_WRITE;
    const HANDLE handle = CreateFileW(path_wide.GetData(), access, k_share_mode, nullptr, creation, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
    {
        const DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
        {
            return Result(ErrorCode::PathNotFound);
        }
        if (error == ERROR_FILE_EXISTS)
        {
            return Result(ErrorCode::AlreadyExists);
        }
        return Result(RecordOSFailure(static_cast<i32>(error)));
    }
    file.m_handle = FromHandle(handle);
#elif defined(OPAL_PLATFORM_POSIX)
    Impl::NativePath native_path;
    OPAL_TRY(Impl::ToNativePath(path, native_path));

    int flags = desc.append ? O_CLOEXEC | O_APPEND : O_CLOEXEC;
    switch (desc.access)
    {
        case FileAccess::Read:
            flags |= O_RDONLY;
            break;
        case FileAccess::Write:
            flags |= O_WRONLY;
            break;
        case FileAccess::ReadWrite:
            flags |= O_RDWR;
            break;
    }
    switch (desc.creation)
    {
        case FileCreation::OpenExisting:
            break;
        case FileCreation::CreateNew:
            flags |= O_CREAT | O_EXCL;
            break;
        case FileCreation::CreateOrTruncate:
            flags |= O_CREAT | O_TRUNC;
            break;
        case FileCreation::OpenOrCreate:
            flags |= O_CREAT;
            break;
    }
    int fd = -1;
    do
    {
        fd = open(native_path.data, flags, 0666);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0)
    {
        if (errno == ENOENT || errno == ENOTDIR)
        {
            return Result(ErrorCode::PathNotFound);
        }
        if (errno == EEXIST)
        {
            return Result(ErrorCode::AlreadyExists);
        }
        return Result(RecordOSFailure());
    }
    file.m_handle = static_cast<u64>(fd);
#if defined(OPAL_PLATFORM_WEB)
    // Node on a Windows host opens a directory for writing as well.
    const bool can_be_directory = true;
#else
    // A directory opens for reading and then fails every read; opening it for writing fails in open already.
    const bool can_be_directory = desc.access == FileAccess::Read;
#endif
    if (can_be_directory)
    {
        struct stat info = {};
        if (fstat(fd, &info) != 0)
        {
            return Result(RecordOSFailure());
        }
        if (S_ISDIR(info.st_mode))
        {
            return Result(RecordOSFailure(EISDIR));
        }
    }
#else
#error "Platform not supported"
#endif
    return Result(Move(file));
}

Opal::File::File(File&& other) noexcept : m_handle(other.m_handle), m_append(other.m_append)
{
    other.m_handle = k_no_handle;
    other.m_append = false;
}

Opal::File& Opal::File::operator=(File&& other) noexcept
{
    if (this != &other)
    {
        (void)Close();
        m_handle = other.m_handle;
        m_append = other.m_append;
        other.m_handle = k_no_handle;
        other.m_append = false;
    }
    return *this;
}

Opal::File::~File()
{
    (void)Close();
}

Opal::Expected<Opal::u64, Opal::ErrorCode> Opal::File::Read(ArrayView<u8> buffer)
{
    using Result = Expected<u64, ErrorCode>;
    if (!IsValid())
    {
        return Result(ErrorCode::InvalidArgument);
    }
    if (buffer.IsEmpty())
    {
        return Result(u64{0});
    }
    return ReadPiece(m_handle, buffer.GetData(), buffer.GetSize(), nullptr);
}

Opal::ErrorCode Opal::File::ReadExact(ArrayView<u8> buffer)
{
    if (!IsValid())
    {
        return ErrorCode::InvalidArgument;
    }
    return ReadAll(m_handle, buffer, nullptr);
}

Opal::ErrorCode Opal::File::Write(ArrayView<const u8> data)
{
    if (!IsValid())
    {
        return ErrorCode::InvalidArgument;
    }
#if defined(OPAL_PLATFORM_WINDOWS)
    if (m_append)
    {
        return AppendAll(m_handle, data);
    }
#endif
    return WriteAll(m_handle, data, nullptr);
}

Opal::Expected<Opal::u64, Opal::ErrorCode> Opal::File::ReadAt(u64 offset, ArrayView<u8> buffer)
{
    using Result = Expected<u64, ErrorCode>;
    if (!IsValid())
    {
        return Result(ErrorCode::InvalidArgument);
    }
    if (buffer.IsEmpty())
    {
        return Result(u64{0});
    }
    return ReadPiece(m_handle, buffer.GetData(), buffer.GetSize(), &offset);
}

Opal::ErrorCode Opal::File::ReadExactAt(u64 offset, ArrayView<u8> buffer)
{
    if (!IsValid())
    {
        return ErrorCode::InvalidArgument;
    }
    return ReadAll(m_handle, buffer, &offset);
}

Opal::ErrorCode Opal::File::WriteAt(u64 offset, ArrayView<const u8> data)
{
    if (!IsValid() || m_append)
    {
        return ErrorCode::InvalidArgument;
    }
    return WriteAll(m_handle, data, &offset);
}

Opal::Expected<Opal::u64, Opal::ErrorCode> Opal::File::Seek(i64 offset, SeekOrigin origin)
{
    using Result = Expected<u64, ErrorCode>;
    if (!IsValid())
    {
        return Result(ErrorCode::InvalidArgument);
    }
#if defined(OPAL_PLATFORM_WINDOWS)
    const DWORD method = origin == SeekOrigin::Begin ? FILE_BEGIN : origin == SeekOrigin::Current ? FILE_CURRENT : FILE_END;
    LARGE_INTEGER distance;
    distance.QuadPart = offset;
    LARGE_INTEGER position;
    if (SetFilePointerEx(ToHandle(m_handle), distance, &position, method) == 0)
    {
        return Result(RecordOSFailure());
    }
    return Result(static_cast<u64>(position.QuadPart));
#elif defined(OPAL_PLATFORM_POSIX)
    const int whence = origin == SeekOrigin::Begin ? SEEK_SET : origin == SeekOrigin::Current ? SEEK_CUR : SEEK_END;
    const off_t position = lseek(ToFd(m_handle), static_cast<off_t>(offset), whence);
    if (position < 0)
    {
        return Result(RecordOSFailure());
    }
    return Result(static_cast<u64>(position));
#endif
}

Opal::Expected<Opal::u64, Opal::ErrorCode> Opal::File::GetSize() const
{
    using Result = Expected<u64, ErrorCode>;
    if (!IsValid())
    {
        return Result(ErrorCode::InvalidArgument);
    }
#if defined(OPAL_PLATFORM_WINDOWS)
    LARGE_INTEGER size;
    if (GetFileSizeEx(ToHandle(m_handle), &size) == 0)
    {
        return Result(RecordOSFailure());
    }
    return Result(static_cast<u64>(size.QuadPart));
#elif defined(OPAL_PLATFORM_POSIX)
    struct stat info = {};
    if (fstat(ToFd(m_handle), &info) != 0)
    {
        return Result(RecordOSFailure());
    }
    return Result(static_cast<u64>(info.st_size));
#endif
}

Opal::ErrorCode Opal::File::SetSize(u64 size)
{
    if (!IsValid())
    {
        return ErrorCode::InvalidArgument;
    }
#if defined(OPAL_PLATFORM_WINDOWS)
    FILE_END_OF_FILE_INFO info = {};
    info.EndOfFile.QuadPart = static_cast<LONGLONG>(size);
    if (SetFileInformationByHandle(ToHandle(m_handle), FileEndOfFileInfo, &info, sizeof(info)) == 0)
    {
        return RecordOSFailure();
    }
    return ErrorCode::Success;
#elif defined(OPAL_PLATFORM_POSIX)
    while (ftruncate(ToFd(m_handle), static_cast<off_t>(size)) != 0)
    {
        if (errno != EINTR)
        {
            return RecordOSFailure();
        }
    }
    return ErrorCode::Success;
#endif
}

Opal::ErrorCode Opal::File::Flush()
{
    if (!IsValid())
    {
        return ErrorCode::InvalidArgument;
    }
#if defined(OPAL_PLATFORM_WINDOWS)
    return FlushFileBuffers(ToHandle(m_handle)) != 0 ? ErrorCode::Success : RecordOSFailure();
#elif defined(OPAL_PLATFORM_POSIX)
#if defined(OPAL_PLATFORM_MACOS)
    // fsync there hands the data to the drive without waiting for the drive to write it. Not every file system has the full form.
    if (fcntl(ToFd(m_handle), F_FULLFSYNC) == 0)
    {
        return ErrorCode::Success;
    }
#endif
    return fsync(ToFd(m_handle)) == 0 ? ErrorCode::Success : RecordOSFailure();
#endif
}

Opal::ErrorCode Opal::File::Close()
{
    if (!IsValid())
    {
        return ErrorCode::Success;
    }
    const u64 handle = m_handle;
    m_handle = k_no_handle;
    m_append = false;
#if defined(OPAL_PLATFORM_WINDOWS)
    return CloseHandle(ToHandle(handle)) != 0 ? ErrorCode::Success : RecordOSFailure();
#elif defined(OPAL_PLATFORM_POSIX)
    // The descriptor is gone even when close reports EINTR, so it is not closed again.
    return close(ToFd(handle)) == 0 || errno == EINTR ? ErrorCode::Success : RecordOSFailure();
#endif
}
