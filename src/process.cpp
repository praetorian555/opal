#include "opal/process.h"

#include <stdio.h>
#include <string.h>

#include <utility>

#if defined(OPAL_PLATFORM_WINDOWS)
#include <Windows.h>
#undef GetEnvironmentVariable
#undef CreateFile
#undef DeleteFile
#undef CreateDirectory
#elif defined(OPAL_PLATFORM_POSIX)
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#if defined(OPAL_PLATFORM_MACOS)
#include <sys/sysctl.h>
#else
#include <sys/syscall.h>
#endif
#endif

#include "opal/allocator.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/in-place-string.h"
#include "opal/file-system.h"
#include "opal/paths.h"
#include "opal/scope-guard.h"
#include "opal/threading/atomic.h"
#include "opal/time.h"
#include "opal/try.h"
#include "opal/os-error.h"
#include "platform-path.h"
#include "work-allocator.h"

#if defined(OPAL_PLATFORM_POSIX)
extern char** environ;
#endif

namespace
{

using namespace Opal;

#if defined(OPAL_PLATFORM_WINDOWS)
constexpr char8 k_path_list_separator = ';';
#else
constexpr char8 k_path_list_separator = ':';
#endif

bool IsSeparator(char8 c)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

bool HasSeparator(StringViewUtf8 path)
{
    for (u64 i = 0; i < path.GetSize(); ++i)
    {
        if (IsSeparator(path.GetUnchecked(i)))
        {
            return true;
        }
    }
    return false;
}

#if defined(OPAL_PLATFORM_WINDOWS)
bool HasExtension(StringViewUtf8 name)
{
    for (u64 i = name.GetSize(); i > 0; --i)
    {
        const char8 c = name.GetUnchecked(i - 1);
        if (c == '.')
        {
            return true;
        }
        if (IsSeparator(c))
        {
            return false;
        }
    }
    return false;
}
#endif

bool IsExecutableFile(StringViewUtf8 path)
{
    if (!IsFile(path))
    {
        return false;
    }
#if defined(OPAL_PLATFORM_POSIX)
    Opal::Impl::NativePath native_path;
    return Opal::Impl::ToNativePath(path, native_path) == ErrorCode::Success && access(native_path.data, X_OK) == 0;
#else
    return true;
#endif
}

/** Name of an environment entry: what precedes the first '=' after the first character, which Windows allows to be '='. */
StringViewUtf8 EntryName(StringViewUtf8 entry)
{
    for (u64 i = 1; i < entry.GetSize(); ++i)
    {
        if (entry.GetUnchecked(i) == '=')
        {
            return StringViewUtf8(entry.GetData(), i);
        }
    }
    return StringViewUtf8();
}

bool NamesEqual(StringViewUtf8 a, StringViewUtf8 b)
{
    if (a.GetSize() != b.GetSize())
    {
        return false;
    }
    for (u64 i = 0; i < a.GetSize(); ++i)
    {
#if defined(OPAL_PLATFORM_WINDOWS)
        // Environment names are case-insensitive on Windows.
        const auto lower = [](char8 c) { return c >= 'A' && c <= 'Z' ? static_cast<char8>(c - 'A' + 'a') : c; };
        if (lower(a.GetUnchecked(i)) != lower(b.GetUnchecked(i)))
        {
            return false;
        }
#else
        if (a.GetUnchecked(i) != b.GetUnchecked(i))
        {
            return false;
        }
#endif
    }
    return true;
}

/** The PATH the child will see when the description sets one, or an empty view to use the parent's. */
StringViewUtf8 ChildSearchPath(const ProcessDesc& desc)
{
    for (const StringViewUtf8& entry : desc.environment)
    {
        if (NamesEqual(EntryName(entry), "PATH"))
        {
            return StringViewUtf8(entry.GetData() + 5, entry.GetSize() - 5);
        }
    }
    return StringViewUtf8();
}

ErrorCode ValidateEnvironment(const ProcessDesc& desc)
{
    for (const StringViewUtf8& entry : desc.environment)
    {
        if (EntryName(entry).GetSize() == 0)
        {
            return ErrorCode::InvalidArgument;
        }
    }
    return ErrorCode::Success;
}

/**
 * The inherited environment with the description's entries applied, as UTF-8 "NAME=VALUE" strings.
 */
ErrorCode BuildEnvironment(const ProcessDesc& desc, DynamicArray<StringUtf8>& out_entries)
{
    if (desc.inherit_environment)
    {
#if defined(OPAL_PLATFORM_WINDOWS)
        wchar_t* block = GetEnvironmentStringsW();
        if (block == nullptr)
        {
            return RecordOSFailure();
        }
        ErrorCode err = ErrorCode::Success;
        for (const wchar_t* cursor = block; *cursor != L'\0' && err == ErrorCode::Success; cursor += wcslen(cursor) + 1)
        {
            StringUtf8 entry(&out_entries.GetAllocator());
            err = Transcode(StringViewWide(cursor), entry);
            if (err == ErrorCode::Success)
            {
                err = out_entries.PushBack(Move(entry));
            }
        }
        FreeEnvironmentStringsW(block);
        if (err != ErrorCode::Success)
        {
            return err;
        }
#else
        for (char** cursor = environ; *cursor != nullptr; ++cursor)
        {
            Expected<StringUtf8, ErrorCode> entry = StringViewUtf8(*cursor).ToString(&out_entries.GetAllocator());
            if (!entry.HasValue())
            {
                return entry.GetError();
            }
            if (const ErrorCode err = out_entries.PushBack(Move(entry).GetValue()); err != ErrorCode::Success)
            {
                return err;
            }
        }
#endif
    }
    for (const StringViewUtf8& entry : desc.environment)
    {
        const StringViewUtf8 name = EntryName(entry);
        Expected<StringUtf8, ErrorCode> copy = entry.ToString(&out_entries.GetAllocator());
        if (!copy.HasValue())
        {
            return copy.GetError();
        }
        bool replaced = false;
        for (StringUtf8& existing : out_entries)
        {
            if (NamesEqual(EntryName(existing), name))
            {
                existing = Move(copy).GetValue();
                replaced = true;
                break;
            }
        }
        if (!replaced)
        {
            if (const ErrorCode err = out_entries.PushBack(Move(copy).GetValue()); err != ErrorCode::Success)
            {
                return err;
            }
        }
    }
    return ErrorCode::Success;
}

#if defined(OPAL_PLATFORM_WINDOWS)

HANDLE ToHandle(u64 value)
{
    return reinterpret_cast<HANDLE>(static_cast<uintptr_t>(value));
}

u64 FromHandle(HANDLE handle)
{
    return static_cast<u64>(reinterpret_cast<uintptr_t>(handle));
}

/** Append an argument quoted so CommandLineToArgvW and the C runtime read it back unchanged. */
ErrorCode AppendQuotedArgument(StringUtf8& command_line, StringViewUtf8 argument)
{
    bool needs_quotes = argument.GetSize() == 0;
    for (u64 i = 0; i < argument.GetSize() && !needs_quotes; ++i)
    {
        const char8 c = argument.GetUnchecked(i);
        needs_quotes = c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '"';
    }
    if (!needs_quotes)
    {
        return command_line.Append(argument);
    }
    ErrorCode err = command_line.Append('"');
    u64 backslashes = 0;
    for (u64 i = 0; i < argument.GetSize() && err == ErrorCode::Success; ++i)
    {
        const char8 c = argument.GetUnchecked(i);
        if (c == '\\')
        {
            ++backslashes;
            continue;
        }
        const u64 count = c == '"' ? backslashes * 2 + 1 : backslashes;
        for (u64 b = 0; b < count && err == ErrorCode::Success; ++b)
        {
            err = command_line.Append('\\');
        }
        backslashes = 0;
        if (err == ErrorCode::Success)
        {
            err = command_line.Append(c);
        }
    }
    for (u64 b = 0; b < backslashes * 2 && err == ErrorCode::Success; ++b)
    {
        err = command_line.Append('\\');
    }
    if (err == ErrorCode::Success)
    {
        err = command_line.Append('"');
    }
    return err;
}

/** Overlapped read state of one captured stream. */
struct PipeState
{
    static constexpr DWORD k_buffer_size = 64 * 1024;

    AllocatorBase* allocator = nullptr;
    OVERLAPPED overlapped = {};
    bool read_pending = false;
    u8 buffer[k_buffer_size];
};

/** Child-side handles made for one spawn, closed in the parent once the child has its copies. */
struct ChildHandles
{
    HANDLE handles[4] = {};
    u32 count = 0;

    ~ChildHandles()
    {
        for (u32 i = 0; i < count; ++i)
        {
            CloseHandle(handles[i]);
        }
    }

    void Add(HANDLE handle) { handles[count++] = handle; }
};

Atomic<u64> g_pipe_counter{0};

/** Make a pipe whose read end the parent reads with overlapped I/O and whose write end the child inherits. */
ErrorCode CreateCapturePipe(HANDLE& out_read, HANDLE& out_write)
{
    wchar_t name[96] = {};
    swprintf_s(name, L"\\\\.\\pipe\\opal-process-%lu-%llu", GetCurrentProcessId(),
               static_cast<unsigned long long>(g_pipe_counter.FetchAdd(1)));
    out_read = CreateNamedPipeW(name, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, PipeState::k_buffer_size,
                                PipeState::k_buffer_size, 0, nullptr);
    if (out_read == INVALID_HANDLE_VALUE)
    {
        return RecordOSFailure();
    }
    auto close_read = MakeScopeGuard(
        [&out_read]
        {
            CloseHandle(out_read);
            out_read = INVALID_HANDLE_VALUE;
        });
    SECURITY_ATTRIBUTES inheritable = {sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    out_write = CreateFileW(name, GENERIC_WRITE, 0, &inheritable, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out_write == INVALID_HANDLE_VALUE)
    {
        return RecordOSFailure();
    }
    close_read.Dismiss();
    return ErrorCode::Success;
}

HANDLE OpenNullDevice()
{
    SECURITY_ATTRIBUTES inheritable = {sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    return CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inheritable, OPEN_EXISTING, 0, nullptr);
}

/** An inheritable duplicate of one of the parent's standard handles, or the null device when the parent has none. */
HANDLE DuplicateStandardHandle(DWORD which)
{
    const HANDLE source = GetStdHandle(which);
    HANDLE duplicate = nullptr;
    if (source == nullptr || source == INVALID_HANDLE_VALUE ||
        DuplicateHandle(GetCurrentProcess(), source, GetCurrentProcess(), &duplicate, 0, TRUE, DUPLICATE_SAME_ACCESS) == 0)
    {
        return OpenNullDevice();
    }
    return duplicate;
}

void FreePipeState(PipeState* state, HANDLE handle)
{
    if (state == nullptr)
    {
        return;
    }
    if (state->read_pending)
    {
        DWORD transferred = 0;
        CancelIoEx(handle, &state->overlapped);
        GetOverlappedResult(handle, &state->overlapped, &transferred, TRUE);
    }
    if (state->overlapped.hEvent != nullptr)
    {
        CloseHandle(state->overlapped.hEvent);
    }
    Delete(state->allocator, state);
}

#endif

}  // namespace

/*************************************************************************************************/
/** Free functions *******************************************************************************/
/*************************************************************************************************/

Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::GetEnvironmentVariable(StringViewUtf8 name, AllocatorBase* allocator)
{
    using Result = Expected<StringUtf8, ErrorCode>;
    Impl::PathWork work(allocator);
#if defined(OPAL_PLATFORM_WINDOWS)
    StringWide name_wide(&work);
    if (const ErrorCode err = Transcode(name, name_wide); err != ErrorCode::Success)
    {
        return Result(err == ErrorCode::OutOfMemory ? ErrorCode::OutOfMemory : ErrorCode::InvalidArgument);
    }
    SetLastError(ERROR_SUCCESS);
    const DWORD size_needed = GetEnvironmentVariableW(name_wide.GetData(), nullptr, 0);
    if (size_needed == 0)
    {
        if (GetLastError() == ERROR_ENVVAR_NOT_FOUND)
        {
            return Result(ErrorCode::NotFound);
        }
        return Result(StringUtf8(allocator));
    }
    StringWide value_wide(&work);
    if (const ErrorCode err = value_wide.Resize(size_needed, L'\0'); err != ErrorCode::Success)
    {
        return Result(err);
    }
    const DWORD written = GetEnvironmentVariableW(name_wide.GetData(), value_wide.GetData(), size_needed);
    if (written == 0 && GetLastError() == ERROR_ENVVAR_NOT_FOUND)
    {
        return Result(ErrorCode::NotFound);
    }
    if (written >= size_needed)
    {
        return Result(RecordOSFailure(0));
    }
    if (const ErrorCode err = value_wide.Resize(written); err != ErrorCode::Success)
    {
        return Result(err);
    }
    StringUtf8 value(allocator);
    if (const ErrorCode err = Transcode(value_wide, value); err != ErrorCode::Success)
    {
        return Result(err == ErrorCode::OutOfMemory ? ErrorCode::OutOfMemory : RecordOSFailure(0));
    }
    return Result(Move(value));
#elif defined(OPAL_PLATFORM_POSIX)
    Expected<StringUtf8, ErrorCode> name_terminated = name.ToString(&work);
    if (!name_terminated.HasValue())
    {
        return Result(name_terminated.GetError());
    }
    const char* value = getenv(name_terminated.GetValue().GetData());
    if (value == nullptr)
    {
        return Result(ErrorCode::NotFound);
    }
    return StringViewUtf8(value).ToString(allocator);
#else
#error "Platform not supported"
#endif
}

Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::LocateExecutable(StringViewUtf8 name, StringViewUtf8 search_path,
                                                                         AllocatorBase* allocator)
{
    using Result = Expected<StringUtf8, ErrorCode>;
    StringUtf8 file_name(allocator);
    ErrorCode err = file_name.Append(name);
#if defined(OPAL_PLATFORM_WINDOWS)
    if (err == ErrorCode::Success && !HasExtension(name))
    {
        err = file_name.Append(".exe");
    }
#endif
    if (err != ErrorCode::Success)
    {
        return Result(err);
    }
    if (file_name.IsEmpty())
    {
        return Result(ErrorCode::PathNotFound);
    }
    if (HasSeparator(file_name))
    {
        return IsExecutableFile(file_name) ? Result(Move(file_name)) : Result(ErrorCode::PathNotFound);
    }

    Impl::WorkAllocator<4096> work(allocator);
    StringUtf8 parent_path(&work);
    if (search_path.GetSize() == 0)
    {
        Expected<StringUtf8, ErrorCode> path_variable = GetEnvironmentVariable("PATH", &work);
        if (!path_variable.HasValue())
        {
            return Result(path_variable.GetError() == ErrorCode::NotFound ? ErrorCode::PathNotFound : path_variable.GetError());
        }
        parent_path = Move(path_variable).GetValue();
        search_path = parent_path;
    }

    u64 start = 0;
    while (start <= search_path.GetSize())
    {
        u64 end = start;
        while (end < search_path.GetSize() && search_path.GetUnchecked(end) != k_path_list_separator)
        {
            ++end;
        }
        const StringViewUtf8 directory(search_path.GetData() + start, end - start);
        if (directory.GetSize() > 0)
        {
            Expected<StringUtf8, ErrorCode> candidate = Paths::Combine(&work, directory, file_name);
            if (!candidate.HasValue())
            {
                return Result(candidate.GetError());
            }
            if (IsExecutableFile(candidate.GetValue()))
            {
                return candidate.GetValue().Clone(allocator);
            }
        }
        start = end + 1;
    }
    return Result(ErrorCode::PathNotFound);
}

Opal::Expected<Opal::ProcessResult, Opal::ErrorCode> Opal::RunProcess(const ProcessDesc& desc)
{
    Expected<Process, ErrorCode> process = Process::Spawn(desc);
    if (!process.HasValue())
    {
        return Expected<ProcessResult, ErrorCode>(process.GetError());
    }
    return process.GetValue().Wait();
}

/*************************************************************************************************/
/** Process **************************************************************************************/
/*************************************************************************************************/

Opal::Process::~Process()
{
    Release();
}

Opal::Process::Process(Process&& other) noexcept
    : m_process(other.m_process),
      m_job(other.m_job),
      m_id(other.m_id),
      m_exited(other.m_exited),
      m_was_killed(other.m_was_killed),
      m_exit_code(other.m_exit_code),
      m_stdout(other.m_stdout),
      m_stderr(other.m_stderr),
      m_stdout_text(Move(other.m_stdout_text)),
      m_stderr_text(Move(other.m_stderr_text))
{
    other.m_process = k_no_handle;
    other.m_job = k_no_handle;
    other.m_id = 0;
    other.m_stdout = Pipe{};
    other.m_stderr = Pipe{};
}

Opal::Process& Opal::Process::operator=(Process&& other) noexcept
{
    if (this != &other)
    {
        Release();
        m_process = other.m_process;
        m_job = other.m_job;
        m_id = other.m_id;
        m_exited = other.m_exited;
        m_was_killed = other.m_was_killed;
        m_exit_code = other.m_exit_code;
        m_stdout = other.m_stdout;
        m_stderr = other.m_stderr;
        m_stdout_text = Move(other.m_stdout_text);
        m_stderr_text = Move(other.m_stderr_text);
        other.m_process = k_no_handle;
        other.m_job = k_no_handle;
        other.m_id = 0;
        other.m_stdout = Pipe{};
        other.m_stderr = Pipe{};
    }
    return *this;
}

bool Opal::Process::IsValid() const
{
    return m_process != k_no_handle;
}

Opal::u32 Opal::Process::GetId() const
{
    return IsValid() ? m_id : 0;
}

Opal::Expected<Opal::ProcessResult, Opal::ErrorCode> Opal::Process::Wait()
{
    return WaitImpl(false, 0);
}

Opal::Expected<Opal::ProcessResult, Opal::ErrorCode> Opal::Process::WaitFor(u64 timeout_ms)
{
    return WaitImpl(true, timeout_ms);
}

#if defined(OPAL_PLATFORM_WINDOWS)

/*************************************************************************************************/
/** Windows **************************************************************************************/
/*************************************************************************************************/

namespace
{

/** Issue reads on a captured stream until one is left pending or the stream closes, appending what arrives. */
ErrorCode PumpPipe(u64& handle_value, void*& state_value, StringUtf8& sink, u64 no_handle)
{
    PipeState* state = static_cast<PipeState*>(state_value);
    const HANDLE handle = ToHandle(handle_value);
    auto close_pipe = MakeScopeGuard(
        [&]
        {
            FreePipeState(state, handle);
            CloseHandle(handle);
            handle_value = no_handle;
            state_value = nullptr;
        });

    if (state->read_pending)
    {
        DWORD transferred = 0;
        if (GetOverlappedResult(handle, &state->overlapped, &transferred, FALSE) == 0)
        {
            const DWORD error = GetLastError();
            if (error == ERROR_IO_INCOMPLETE)
            {
                close_pipe.Dismiss();
                return ErrorCode::Success;
            }
            state->read_pending = false;
            return error == ERROR_BROKEN_PIPE ? ErrorCode::Success : RecordOSFailure(static_cast<i32>(error));
        }
        state->read_pending = false;
        OPAL_TRY(sink.Append(reinterpret_cast<const char8*>(state->buffer), transferred));
    }

    while (true)
    {
        ResetEvent(state->overlapped.hEvent);
        if (ReadFile(handle, state->buffer, PipeState::k_buffer_size, nullptr, &state->overlapped) == 0)
        {
            const DWORD error = GetLastError();
            if (error == ERROR_IO_PENDING)
            {
                state->read_pending = true;
                close_pipe.Dismiss();
                return ErrorCode::Success;
            }
            return error == ERROR_BROKEN_PIPE ? ErrorCode::Success : RecordOSFailure(static_cast<i32>(error));
        }
        DWORD transferred = 0;
        if (GetOverlappedResult(handle, &state->overlapped, &transferred, FALSE) == 0)
        {
            return RecordOSFailure();
        }
        OPAL_TRY(sink.Append(reinterpret_cast<const char8*>(state->buffer), transferred));
    }
}

}  // namespace

Opal::Expected<Opal::Process, Opal::ErrorCode> Opal::Process::Spawn(const ProcessDesc& desc)
{
    using Result = Expected<Process, ErrorCode>;
    if (desc.stdout_mode == ProcessOutput::MergeWithStdout)
    {
        return Result(ErrorCode::InvalidArgument);
    }
    if (const ErrorCode err = ValidateEnvironment(desc); err != ErrorCode::Success)
    {
        return Result(err);
    }

    Impl::WorkAllocator<8192> work(desc.allocator);
    Expected<StringUtf8, ErrorCode> executable = LocateExecutable(desc.executable, ChildSearchPath(desc), &work);
    if (!executable.HasValue())
    {
        return Result(executable.GetError());
    }

    StringUtf8 command_line(&work);
    ErrorCode err = AppendQuotedArgument(command_line, executable.GetValue());
    for (const StringViewUtf8& argument : desc.arguments)
    {
        if (err == ErrorCode::Success)
        {
            err = command_line.Append(' ');
        }
        if (err == ErrorCode::Success)
        {
            err = AppendQuotedArgument(command_line, argument);
        }
    }
    StringWide command_line_wide(&work);
    StringWide executable_wide(&work);
    StringWide working_directory_wide(&work);
    if (err == ErrorCode::Success)
    {
        err = Transcode(command_line, command_line_wide);
    }
    if (err == ErrorCode::Success)
    {
        err = Transcode(executable.GetValue(), executable_wide);
    }
    if (err == ErrorCode::Success && desc.working_directory.GetSize() > 0)
    {
        err = Transcode(desc.working_directory, working_directory_wide);
    }
    if (err != ErrorCode::Success)
    {
        return Result(err == ErrorCode::OutOfMemory ? ErrorCode::OutOfMemory : ErrorCode::InvalidArgument);
    }
    constexpr u64 k_max_command_line = 32767;
    if (command_line_wide.GetSize() >= k_max_command_line)
    {
        return Result(ErrorCode::InvalidArgument);
    }

    StringWide environment_block(&work);
    const bool custom_environment = !desc.inherit_environment || desc.environment.GetSize() > 0;
    if (custom_environment)
    {
        DynamicArray<StringUtf8> entries(&work);
        err = BuildEnvironment(desc, entries);
        for (const StringUtf8& entry : entries)
        {
            StringWide entry_wide(&work);
            if (err == ErrorCode::Success)
            {
                err = Transcode(entry, entry_wide);
            }
            if (err == ErrorCode::Success)
            {
                err = environment_block.Append(entry_wide);
            }
            if (err == ErrorCode::Success)
            {
                err = environment_block.Append(L'\0');
            }
        }
        if (err == ErrorCode::Success && entries.IsEmpty())
        {
            err = environment_block.Append(L'\0');
        }
        if (err == ErrorCode::Success)
        {
            err = environment_block.Append(L'\0');
        }
        if (err != ErrorCode::Success)
        {
            return Result(err == ErrorCode::OutOfMemory ? ErrorCode::OutOfMemory : ErrorCode::InvalidArgument);
        }
    }

    ChildHandles child_handles;
    HANDLE stdout_read = INVALID_HANDLE_VALUE;
    HANDLE stderr_read = INVALID_HANDLE_VALUE;
    auto close_reads = MakeScopeGuard(
        [&]
        {
            if (stdout_read != INVALID_HANDLE_VALUE)
            {
                CloseHandle(stdout_read);
            }
            if (stderr_read != INVALID_HANDLE_VALUE)
            {
                CloseHandle(stderr_read);
            }
        });

    const HANDLE stdin_child = OpenNullDevice();
    if (stdin_child == INVALID_HANDLE_VALUE)
    {
        return Result(RecordOSFailure());
    }
    child_handles.Add(stdin_child);

    const auto make_output = [&](ProcessOutput mode, DWORD standard, HANDLE& out_read, HANDLE& out_child) -> ErrorCode
    {
        switch (mode)
        {
            case ProcessOutput::Capture:
            {
                if (const ErrorCode pipe_err = CreateCapturePipe(out_read, out_child); pipe_err != ErrorCode::Success)
                {
                    return pipe_err;
                }
                break;
            }
            case ProcessOutput::Inherit:
                out_child = DuplicateStandardHandle(standard);
                break;
            case ProcessOutput::Discard:
                out_child = OpenNullDevice();
                break;
            case ProcessOutput::MergeWithStdout:
                return ErrorCode::InvalidArgument;
        }
        if (out_child == INVALID_HANDLE_VALUE)
        {
            return RecordOSFailure();
        }
        child_handles.Add(out_child);
        return ErrorCode::Success;
    };

    HANDLE stdout_child = INVALID_HANDLE_VALUE;
    HANDLE stderr_child = INVALID_HANDLE_VALUE;
    err = make_output(desc.stdout_mode, STD_OUTPUT_HANDLE, stdout_read, stdout_child);
    if (err == ErrorCode::Success)
    {
        if (desc.stderr_mode == ProcessOutput::MergeWithStdout)
        {
            stderr_child = stdout_child;
        }
        else
        {
            err = make_output(desc.stderr_mode, STD_ERROR_HANDLE, stderr_read, stderr_child);
        }
    }
    if (err != ErrorCode::Success)
    {
        return Result(err);
    }

    // Only the child's own standard handles are inherited, so spawns running in parallel do not leak pipe ends into each other.
    HANDLE inherited[3] = {stdin_child, stdout_child, stderr_child};
    const DWORD inherited_count = stderr_child == stdout_child ? 2 : 3;
    SIZE_T attribute_size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attribute_size);
    DynamicArray<u8> attribute_storage(&work);
    if (attribute_storage.Resize(attribute_size) != ErrorCode::Success)
    {
        return Result(ErrorCode::OutOfMemory);
    }
    auto* attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attribute_storage.GetData());
    if (InitializeProcThreadAttributeList(attributes, 1, 0, &attribute_size) == 0)
    {
        return Result(RecordOSFailure());
    }
    OPAL_DEFER { DeleteProcThreadAttributeList(attributes); };
    if (UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited, inherited_count * sizeof(HANDLE), nullptr,
                                  nullptr) == 0)
    {
        return Result(RecordOSFailure());
    }

    STARTUPINFOEXW startup_info = {};
    startup_info.StartupInfo.cb = sizeof(STARTUPINFOEXW);
    startup_info.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup_info.StartupInfo.hStdInput = stdin_child;
    startup_info.StartupInfo.hStdOutput = stdout_child;
    startup_info.StartupInfo.hStdError = stderr_child;
    startup_info.lpAttributeList = attributes;

    PROCESS_INFORMATION process_info = {};
    const BOOL created = CreateProcessW(executable_wide.GetData(), command_line_wide.GetData(), nullptr, nullptr, TRUE,
                                        CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT | CREATE_SUSPENDED,
                                        custom_environment ? environment_block.GetData() : nullptr,
                                        working_directory_wide.IsEmpty() ? nullptr : working_directory_wide.GetData(),
                                        &startup_info.StartupInfo, &process_info);
    const DWORD create_error = GetLastError();
    if (created == 0)
    {
        const bool missing = create_error == ERROR_FILE_NOT_FOUND || create_error == ERROR_PATH_NOT_FOUND || create_error == ERROR_DIRECTORY;
        return Result(missing ? ErrorCode::PathNotFound : RecordOSFailure(static_cast<i32>(create_error)));
    }
    close_reads.Dismiss();

    // The job holds every process the child starts, so Kill reaches descendants. A parent that cannot nest jobs gets a process
    // without one, and Kill then ends only the child.
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (job != nullptr && AssignProcessToJobObject(job, process_info.hProcess) == 0)
    {
        CloseHandle(job);
        job = nullptr;
    }
    ResumeThread(process_info.hThread);
    CloseHandle(process_info.hThread);

    Process process;
    process.m_stdout_text = StringUtf8(desc.allocator);
    process.m_stderr_text = StringUtf8(desc.allocator);
    process.m_process = FromHandle(process_info.hProcess);
    process.m_job = job != nullptr ? FromHandle(job) : k_no_handle;
    process.m_id = process_info.dwProcessId;

    const auto attach = [&](HANDLE read, Pipe& pipe, StringUtf8& sink) -> ErrorCode
    {
        if (read == INVALID_HANDLE_VALUE)
        {
            return ErrorCode::Success;
        }
        AllocatorBase* allocator = desc.allocator != nullptr ? desc.allocator : GetDefaultAllocator();
        PipeState* state = New<PipeState>(allocator);
        if (state == nullptr)
        {
            CloseHandle(read);
            return ErrorCode::OutOfMemory;
        }
        state->allocator = allocator;
        state->overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        pipe.handle = FromHandle(read);
        pipe.state = state;
        if (state->overlapped.hEvent == nullptr)
        {
            return RecordOSFailure();
        }
        return PumpPipe(pipe.handle, pipe.state, sink, k_no_handle);
    };
    err = attach(stdout_read, process.m_stdout, process.m_stdout_text);
    stdout_read = INVALID_HANDLE_VALUE;
    const ErrorCode stderr_err = attach(stderr_read, process.m_stderr, process.m_stderr_text);
    stderr_read = INVALID_HANDLE_VALUE;
    if (err == ErrorCode::Success)
    {
        err = stderr_err;
    }
    if (err != ErrorCode::Success)
    {
        return Result(err);
    }
    return Result(Move(process));
}

Opal::ErrorCode Opal::Process::Kill()
{
    if (!IsValid())
    {
        return ErrorCode::InvalidArgument;
    }
    if (m_exited || WaitForSingleObject(ToHandle(m_process), 0) == WAIT_OBJECT_0)
    {
        return ErrorCode::Success;
    }
    const BOOL killed = m_job != k_no_handle ? TerminateJobObject(ToHandle(m_job), 1) : TerminateProcess(ToHandle(m_process), 1);
    if (killed == 0)
    {
        return RecordOSFailure();
    }
    m_was_killed = true;
    return ErrorCode::Success;
}

Opal::Expected<Opal::ProcessResult, Opal::ErrorCode> Opal::Process::WaitImpl(bool has_timeout, u64 timeout_ms)
{
    using Result = Expected<ProcessResult, ErrorCode>;
    if (!IsValid())
    {
        return Result(ErrorCode::InvalidArgument);
    }
    const ULONGLONG deadline = GetTickCount64() + timeout_ms;
    bool deadline_passed = false;
    while (!m_exited || m_stdout.handle != k_no_handle || m_stderr.handle != k_no_handle)
    {
        if (deadline_passed)
        {
            return Result(ErrorCode::TimedOut);
        }
        HANDLE handles[3] = {};
        u32 kinds[3] = {};
        DWORD count = 0;
        if (m_stdout.handle != k_no_handle)
        {
            handles[count] = static_cast<PipeState*>(m_stdout.state)->overlapped.hEvent;
            kinds[count++] = 0;
        }
        if (m_stderr.handle != k_no_handle)
        {
            handles[count] = static_cast<PipeState*>(m_stderr.state)->overlapped.hEvent;
            kinds[count++] = 1;
        }
        if (!m_exited)
        {
            handles[count] = ToHandle(m_process);
            kinds[count++] = 2;
        }
        DWORD wait_ms = INFINITE;
        if (has_timeout)
        {
            const ULONGLONG now = GetTickCount64();
            wait_ms = now >= deadline ? 0 : static_cast<DWORD>(deadline - now);
        }
        const DWORD signaled = WaitForMultipleObjects(count, handles, FALSE, wait_ms);
        if (signaled == WAIT_TIMEOUT)
        {
            return Result(ErrorCode::TimedOut);
        }
        if (signaled >= WAIT_OBJECT_0 + count)
        {
            return Result(RecordOSFailure());
        }
        const u32 kind = kinds[signaled - WAIT_OBJECT_0];
        deadline_passed = has_timeout && GetTickCount64() >= deadline;
        if (kind == 2)
        {
            DWORD exit_code = 0;
            if (GetExitCodeProcess(ToHandle(m_process), &exit_code) == 0)
            {
                return Result(RecordOSFailure());
            }
            m_exit_code = static_cast<i32>(exit_code);
            m_exited = true;
            continue;
        }
        Pipe& stream = kind == 0 ? m_stdout : m_stderr;
        StringUtf8& sink = kind == 0 ? m_stdout_text : m_stderr_text;
        if (const ErrorCode err = PumpPipe(stream.handle, stream.state, sink, k_no_handle); err != ErrorCode::Success)
        {
            return Result(err);
        }
    }

    ProcessResult result;
    result.exit_code = m_exit_code;
    result.was_killed = m_was_killed;
    result.stdout_text = Move(m_stdout_text);
    result.stderr_text = Move(m_stderr_text);
    Release();
    return Result(Move(result));
}

void Opal::Process::Release()
{
    if (m_process != k_no_handle && !m_exited && WaitForSingleObject(ToHandle(m_process), 0) == WAIT_TIMEOUT)
    {
        if (m_job != k_no_handle)
        {
            TerminateJobObject(ToHandle(m_job), 1);
        }
        else
        {
            TerminateProcess(ToHandle(m_process), 1);
        }
    }
    for (Pipe* stream : {&m_stdout, &m_stderr})
    {
        if (stream->handle != k_no_handle)
        {
            FreePipeState(static_cast<PipeState*>(stream->state), ToHandle(stream->handle));
            CloseHandle(ToHandle(stream->handle));
        }
        *stream = Pipe{};
    }
    if (m_job != k_no_handle)
    {
        CloseHandle(ToHandle(m_job));
    }
    if (m_process != k_no_handle)
    {
        CloseHandle(ToHandle(m_process));
    }
    m_process = k_no_handle;
    m_job = k_no_handle;
    m_id = 0;
    m_exited = false;
    m_was_killed = false;
    m_exit_code = 0;
    m_stdout_text = StringUtf8();
    m_stderr_text = StringUtf8();
}

#elif defined(OPAL_PLATFORM_POSIX)

/*************************************************************************************************/
/** Linux ****************************************************************************************/
/*************************************************************************************************/

namespace
{

i32 ToFd(u64 value)
{
    return static_cast<i32>(value);
}

bool Contains(const DynamicArray<pid_t>& pids, pid_t pid)
{
    for (const pid_t candidate : pids)
    {
        if (candidate == pid)
        {
            return true;
        }
    }
    return false;
}

#if defined(OPAL_PLATFORM_MACOS)
/** Every running process and its parent, from the kernel's process table. */
void ListProcesses(DynamicArray<pid_t>& pids, DynamicArray<pid_t>& parents)
{
    int request[] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL};
    DynamicArray<kinfo_proc> processes(&pids.GetAllocator());
    size_t size = 0;
    // The table can grow between asking for its size and reading it, so there is room for a few more and a retry.
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        if (sysctl(request, 3, nullptr, &size, nullptr, 0) != 0)
        {
            return;
        }
        if (processes.Resize(size / sizeof(kinfo_proc) + 16) != ErrorCode::Success)
        {
            return;
        }
        size = processes.GetSize() * sizeof(kinfo_proc);
        if (sysctl(request, 3, processes.GetData(), &size, nullptr, 0) == 0)
        {
            break;
        }
        if (errno != ENOMEM)
        {
            return;
        }
        size = 0;
    }
    for (u64 i = 0; i < size / sizeof(kinfo_proc); ++i)
    {
        if (pids.PushBack(processes.GetUnchecked(i).kp_proc.p_pid) != ErrorCode::Success ||
            parents.PushBack(processes.GetUnchecked(i).kp_eproc.e_ppid) != ErrorCode::Success)
        {
            return;
        }
    }
}
#else
/** Every running process and its parent, following the parent links in /proc. */
void ListProcesses(DynamicArray<pid_t>& pids, DynamicArray<pid_t>& parents)
{
    DIR* proc = opendir("/proc");
    if (proc == nullptr)
    {
        return;
    }
    while (const dirent* entry = readdir(proc))
    {
        char* end = nullptr;
        const long pid = strtol(entry->d_name, &end, 10);
        if (end == entry->d_name || *end != '\0')
        {
            continue;
        }
        InPlaceStringUtf8<63> path;
        if (AppendFormat(path, "/proc/{}/stat", pid) != ErrorCode::Success)
        {
            continue;
        }
        const i32 fd = open(*path, O_RDONLY | O_CLOEXEC);
        if (fd < 0)
        {
            continue;
        }
        InPlaceStringUtf8<511> stat;
        const ssize_t size = read(fd, stat.GetData(), stat.GetCapacity());
        close(fd);
        if (size > 0)
        {
            stat.SetSize(static_cast<u64>(size));
        }
        // The command name is in parentheses and may hold spaces or parentheses itself, so the fields after it start at the last ')'.
        const char* name_end = stat.IsEmpty() ? nullptr : strrchr(*stat, ')');
        char state = 0;
        int parent = 0;
        if (name_end == nullptr || sscanf(name_end + 1, " %c %d", &state, &parent) != 2)
        {
            continue;
        }
        if (pids.PushBack(static_cast<pid_t>(pid)) != ErrorCode::Success || parents.PushBack(static_cast<pid_t>(parent)) != ErrorCode::Success)
        {
            break;
        }
    }
    closedir(proc);
}
#endif

/** Add to tree every process whose parent is already in it. */
void CollectDescendants(DynamicArray<pid_t>& tree)
{
    DynamicArray<pid_t> pids(&tree.GetAllocator());
    DynamicArray<pid_t> parents(&tree.GetAllocator());
    ListProcesses(pids, parents);

    for (bool grew = true; grew;)
    {
        grew = false;
        for (u64 i = 0; i < pids.GetSize(); ++i)
        {
            if (Contains(tree, parents.GetUnchecked(i)) && !Contains(tree, pids.GetUnchecked(i)) &&
                tree.PushBack(pids.GetUnchecked(i)) == ErrorCode::Success)
            {
                grew = true;
            }
        }
    }
}

/**
 * Kill a child's process group and every process descended from it. A descendant started through Process leads a group of its
 * own, so the group alone does not reach it. Processes are stopped as they are found, so none can fork between being found and
 * being killed.
 */
void KillTree(pid_t root)
{
    Opal::Impl::WorkAllocator<16384> work(nullptr);
    DynamicArray<pid_t> tree(&work);
    if (tree.PushBack(root) == ErrorCode::Success)
    {
        for (u64 known = 0; known != tree.GetSize();)
        {
            known = tree.GetSize();
            for (const pid_t pid : tree)
            {
                kill(pid, SIGSTOP);
            }
            CollectDescendants(tree);
        }
    }
    kill(-root, SIGKILL);
    for (const pid_t pid : tree)
    {
        kill(pid, SIGKILL);
    }
}

/** Read everything a non-blocking stream has, closing it on end of file. */
ErrorCode DrainPipe(u64& handle, StringUtf8& sink, u64 no_handle)
{
    char8 buffer[64 * 1024];
    while (true)
    {
        const ssize_t count = read(ToFd(handle), buffer, sizeof(buffer));
        if (count > 0)
        {
            if (const ErrorCode err = sink.Append(buffer, static_cast<u64>(count)); err != ErrorCode::Success)
            {
                return err;
            }
            continue;
        }
        if (count < 0 && errno == EINTR)
        {
            continue;
        }
        if (count < 0 && errno == EAGAIN)
        {
            return ErrorCode::Success;
        }
        const ErrorCode result = count == 0 ? ErrorCode::Success : RecordOSFailure();
        close(ToFd(handle));
        handle = no_handle;
        return result;
    }
}

i32 DecodeStatus(int status)
{
    if (WIFEXITED(status))
    {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status))
    {
        return 128 + WTERMSIG(status);
    }
    return -1;
}

/** Null-terminated copies of strings, and the pointer array execve-style calls take. */
struct CStringArray
{
    DynamicArray<StringUtf8> storage;
    DynamicArray<char*> pointers;

    explicit CStringArray(AllocatorBase* allocator) : storage(allocator), pointers(allocator) {}

    ErrorCode Add(StringViewUtf8 value)
    {
        Expected<StringUtf8, ErrorCode> copy = value.ToString(&storage.GetAllocator());
        if (!copy.HasValue())
        {
            return copy.GetError();
        }
        return storage.PushBack(Move(copy).GetValue());
    }

    ErrorCode Finish()
    {
        for (StringUtf8& value : storage)
        {
            if (const ErrorCode err = pointers.PushBack(value.GetData()); err != ErrorCode::Success)
            {
                return err;
            }
        }
        return pointers.PushBack(nullptr);
    }
};

/** Open a pipe whose ends are closed on exec. @return 0, or -1 with errno set. */
int OpenPipe(i32 (&fds)[2])
{
#if defined(OPAL_PLATFORM_MACOS)
    // macOS has no pipe2. A child spawned meanwhile does not inherit the ends, since StartChild closes what it does not hand on.
    if (pipe(fds) != 0)
    {
        return -1;
    }
    fcntl(fds[0], F_SETFD, FD_CLOEXEC);
    fcntl(fds[1], F_SETFD, FD_CLOEXEC);
    return 0;
#else
    return pipe2(fds, O_CLOEXEC);
#endif
}

/** What a child sets up before it runs: the descriptors it takes as stdin, stdout and stderr, -1 to keep its parent's, and where it runs. */
struct ChildSetup
{
    i32 streams[3] = {-1, -1, -1};
    const char* working_directory = nullptr;
};

#if defined(__ANDROID__) && __ANDROID_API__ < 34
/** Report errno to the parent through @p status_fd and end the child. */
[[noreturn]] void FailChild(i32 status_fd)
{
    const int error = errno;
    (void)write(status_fd, &error, sizeof(error));
    _exit(127);
}
#endif

/**
 * Start @p path as the leader of its own process group, with default signal handling and no signal blocked, after @p setup.
 * @return 0, or the errno that kept the child from starting.
 */
int StartChild(pid_t& pid, const char* path, const ChildSetup& setup, char* const* argv, char* const* envp)
{
#if defined(__ANDROID__) && __ANDROID_API__ < 34
    // Bionic has posix_spawn_file_actions_addchdir_np from API 34 only, so below it the child is forked and does what
    // posix_spawn would. A pipe closed on exec tells the parent whether the exec happened, and if not, why.
    i32 status_pipe[2] = {-1, -1};
    if (OpenPipe(status_pipe) != 0)
    {
        return errno;
    }
    pid = fork();
    if (pid < 0)
    {
        const int error = errno;
        close(status_pipe[0]);
        close(status_pipe[1]);
        return error;
    }
    if (pid == 0)
    {
        // Only async-signal-safe calls from here on: the parent may have other threads.
        close(status_pipe[0]);
        setpgid(0, 0);
        struct sigaction default_action = {};
        default_action.sa_handler = SIG_DFL;
        for (int signal = 1; signal < NSIG; ++signal)
        {
            if (signal != SIGKILL && signal != SIGSTOP)
            {
                sigaction(signal, &default_action, nullptr);
            }
        }
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, nullptr);
        for (i32 fd = 0; fd < 3; ++fd)
        {
            if (setup.streams[fd] >= 0 && dup2(setup.streams[fd], fd) < 0)
            {
                FailChild(status_pipe[1]);
            }
        }
        if (setup.working_directory != nullptr && chdir(setup.working_directory) != 0)
        {
            FailChild(status_pipe[1]);
        }
        execve(path, argv, envp);
        FailChild(status_pipe[1]);
    }
    close(status_pipe[1]);
    int error = 0;
    ssize_t count = 0;
    do
    {
        count = read(status_pipe[0], &error, sizeof(error));
    } while (count < 0 && errno == EINTR);
    close(status_pipe[0]);
    if (count == static_cast<ssize_t>(sizeof(error)))
    {
        waitpid(pid, nullptr, 0);
        return error;
    }
    return 0;
#else
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    for (i32 fd = 0; fd < 3; ++fd)
    {
        if (setup.streams[fd] >= 0)
        {
            posix_spawn_file_actions_adddup2(&actions, setup.streams[fd], fd);
        }
#if defined(OPAL_PLATFORM_MACOS)
        else
        {
            posix_spawn_file_actions_addinherit_np(&actions, fd);
        }
#endif
    }
    if (setup.working_directory != nullptr)
    {
        posix_spawn_file_actions_addchdir_np(&actions, setup.working_directory);
    }

    posix_spawnattr_t attributes;
    posix_spawnattr_init(&attributes);
    int flags = POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF;
#if defined(OPAL_PLATFORM_MACOS)
    // Only the three streams reach the child, so a descriptor another thread has not yet marked close-on-exec stays behind.
    flags |= POSIX_SPAWN_CLOEXEC_DEFAULT;
#endif
    posix_spawnattr_setflags(&attributes, static_cast<short>(flags));
    posix_spawnattr_setpgroup(&attributes, 0);
    sigset_t signals;
    sigemptyset(&signals);
    posix_spawnattr_setsigmask(&attributes, &signals);
    sigfillset(&signals);
    sigdelset(&signals, SIGKILL);
    sigdelset(&signals, SIGSTOP);
    posix_spawnattr_setsigdefault(&attributes, &signals);

    const int error = posix_spawn(&pid, path, &actions, &attributes, argv, envp);
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attributes);
    return error;
#endif
}

}  // namespace

Opal::Expected<Opal::Process, Opal::ErrorCode> Opal::Process::Spawn(const ProcessDesc& desc)
{
    using Result = Expected<Process, ErrorCode>;
    if (desc.stdout_mode == ProcessOutput::MergeWithStdout)
    {
        return Result(ErrorCode::InvalidArgument);
    }
    if (const ErrorCode err = ValidateEnvironment(desc); err != ErrorCode::Success)
    {
        return Result(err);
    }
    Impl::WorkAllocator<8192> work(desc.allocator);
    Expected<StringUtf8, ErrorCode> executable = LocateExecutable(desc.executable, ChildSearchPath(desc), &work);
    if (!executable.HasValue())
    {
        return Result(executable.GetError());
    }

    CStringArray argv(&work);
    ErrorCode err = argv.Add(desc.executable);
    for (const StringViewUtf8& argument : desc.arguments)
    {
        if (err == ErrorCode::Success)
        {
            err = argv.Add(argument);
        }
    }
    if (err == ErrorCode::Success)
    {
        err = argv.Finish();
    }
    CStringArray envp(&work);
    if (err == ErrorCode::Success)
    {
        err = BuildEnvironment(desc, envp.storage);
    }
    if (err == ErrorCode::Success)
    {
        err = envp.Finish();
    }
    StringUtf8 working_directory(&work);
    if (err == ErrorCode::Success && desc.working_directory.GetSize() > 0)
    {
        err = working_directory.Append(desc.working_directory);
    }
    if (err != ErrorCode::Success)
    {
        return Result(err);
    }

    i32 null_fd = open("/dev/null", O_RDWR | O_CLOEXEC);
    if (null_fd < 0)
    {
        return Result(RecordOSFailure());
    }
    i32 stdout_pipe[2] = {-1, -1};
    i32 stderr_pipe[2] = {-1, -1};
    const auto close_all = [&]()
    {
        for (i32 fd : {null_fd, stdout_pipe[0], stdout_pipe[1], stderr_pipe[0], stderr_pipe[1]})
        {
            if (fd >= 0)
            {
                close(fd);
            }
        }
    };
    if ((desc.stdout_mode == ProcessOutput::Capture && OpenPipe(stdout_pipe) != 0) ||
        (desc.stderr_mode == ProcessOutput::Capture && OpenPipe(stderr_pipe) != 0))
    {
        const ErrorCode failure = RecordOSFailure();
        close_all();
        return Result(failure);
    }

    ChildSetup setup;
    setup.streams[0] = null_fd;
    switch (desc.stdout_mode)
    {
        case ProcessOutput::Capture:
            setup.streams[1] = stdout_pipe[1];
            break;
        case ProcessOutput::Discard:
            setup.streams[1] = null_fd;
            break;
        default:
            break;
    }
    switch (desc.stderr_mode)
    {
        case ProcessOutput::Capture:
            setup.streams[2] = stderr_pipe[1];
            break;
        case ProcessOutput::Discard:
            setup.streams[2] = null_fd;
            break;
        case ProcessOutput::MergeWithStdout:
            setup.streams[2] = 1;
            break;
        default:
            break;
    }
    if (!working_directory.IsEmpty())
    {
        setup.working_directory = working_directory.GetData();
    }

    // The child leads its own process group, so Kill reaches everything it starts, and starts with default signal handling.
    pid_t pid = 0;
    const int spawn_error = StartChild(pid, executable.GetValue().GetData(), setup, argv.pointers.GetData(), envp.pointers.GetData());
    if (spawn_error != 0)
    {
        close_all();
        return Result(spawn_error == ENOENT || spawn_error == ENOTDIR ? ErrorCode::PathNotFound : RecordOSFailure(spawn_error));
    }

    close(null_fd);
    null_fd = -1;
    if (stdout_pipe[1] >= 0)
    {
        close(stdout_pipe[1]);
        stdout_pipe[1] = -1;
    }
    if (stderr_pipe[1] >= 0)
    {
        close(stderr_pipe[1]);
        stderr_pipe[1] = -1;
    }

    Process process;
    process.m_stdout_text = StringUtf8(desc.allocator);
    process.m_stderr_text = StringUtf8(desc.allocator);
    process.m_process = static_cast<u64>(pid);
    process.m_id = static_cast<u32>(pid);
    // A pidfd lets one poll wait for the exit and the streams together; kernels before 5.3 fall back to polling the exit.
#if defined(SYS_pidfd_open)
    const long pidfd = syscall(SYS_pidfd_open, pid, 0);
#else
    const long pidfd = -1;
#endif
    process.m_job = pidfd >= 0 ? static_cast<u64>(pidfd) : k_no_handle;
    for (auto [read_fd, stream] : {std::pair{stdout_pipe[0], &process.m_stdout}, std::pair{stderr_pipe[0], &process.m_stderr}})
    {
        if (read_fd >= 0)
        {
            fcntl(read_fd, F_SETFL, fcntl(read_fd, F_GETFL) | O_NONBLOCK);
            stream->handle = static_cast<u64>(read_fd);
        }
    }
    return Result(Move(process));
}

Opal::ErrorCode Opal::Process::Kill()
{
    if (!IsValid())
    {
        return ErrorCode::InvalidArgument;
    }
    if (!m_exited)
    {
        int status = 0;
        if (waitpid(static_cast<pid_t>(m_process), &status, WNOHANG) == static_cast<pid_t>(m_process))
        {
            m_exit_code = DecodeStatus(status);
            m_exited = true;
        }
    }
    if (m_exited)
    {
        return ErrorCode::Success;
    }
    KillTree(static_cast<pid_t>(m_process));
    m_was_killed = true;
    return ErrorCode::Success;
}

Opal::Expected<Opal::ProcessResult, Opal::ErrorCode> Opal::Process::WaitImpl(bool has_timeout, u64 timeout_ms)
{
    using Result = Expected<ProcessResult, ErrorCode>;
    if (!IsValid())
    {
        return Result(ErrorCode::InvalidArgument);
    }
    const f64 deadline = GetMilliSeconds() + static_cast<f64>(timeout_ms);
    const pid_t pid = static_cast<pid_t>(m_process);
    bool deadline_passed = false;
    while (true)
    {
        if (!m_exited)
        {
            int status = 0;
            const pid_t reaped = waitpid(pid, &status, WNOHANG);
            if (reaped == pid)
            {
                m_exit_code = DecodeStatus(status);
                m_exited = true;
            }
            else if (reaped < 0 && errno != EINTR)
            {
                return Result(RecordOSFailure());
            }
        }
        if (m_exited && m_stdout.handle == k_no_handle && m_stderr.handle == k_no_handle)
        {
            break;
        }
        if (deadline_passed)
        {
            return Result(ErrorCode::TimedOut);
        }

        pollfd fds[3] = {};
        Pipe* streams[3] = {};
        nfds_t count = 0;
        for (Pipe* stream : {&m_stdout, &m_stderr})
        {
            if (stream->handle != k_no_handle)
            {
                fds[count] = pollfd{ToFd(stream->handle), POLLIN, 0};
                streams[count++] = stream;
            }
        }
        const bool poll_exit = !m_exited && m_job != k_no_handle;
        if (poll_exit)
        {
            fds[count++] = pollfd{ToFd(m_job), POLLIN, 0};
        }

        i32 wait_ms = -1;
        if (has_timeout)
        {
            const f64 remaining = deadline - GetMilliSeconds();
            wait_ms = remaining <= 0 ? 0 : static_cast<i32>(remaining) + 1;
        }
        if (!m_exited && !poll_exit)
        {
            wait_ms = wait_ms < 0 || wait_ms > 10 ? 10 : wait_ms;
        }
        const int ready = poll(fds, count, wait_ms);
        if (ready < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            return Result(RecordOSFailure());
        }
        for (nfds_t i = 0; i < count; ++i)
        {
            if (streams[i] != nullptr && fds[i].revents != 0)
            {
                StringUtf8& sink = streams[i] == &m_stdout ? m_stdout_text : m_stderr_text;
                if (const ErrorCode err = DrainPipe(streams[i]->handle, sink, k_no_handle); err != ErrorCode::Success)
                {
                    return Result(err);
                }
            }
        }
        deadline_passed = has_timeout && GetMilliSeconds() >= deadline;
    }

    ProcessResult result;
    result.exit_code = m_exit_code;
    result.was_killed = m_was_killed;
    result.stdout_text = Move(m_stdout_text);
    result.stderr_text = Move(m_stderr_text);
    Release();
    return Result(Move(result));
}

void Opal::Process::Release()
{
    if (m_process != k_no_handle && !m_exited)
    {
        const pid_t pid = static_cast<pid_t>(m_process);
        int status = 0;
        if (waitpid(pid, &status, WNOHANG) != pid)
        {
            KillTree(pid);
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
            {
            }
        }
    }
    for (Pipe* stream : {&m_stdout, &m_stderr})
    {
        if (stream->handle != k_no_handle)
        {
            close(ToFd(stream->handle));
        }
        *stream = Pipe{};
    }
    if (m_job != k_no_handle)
    {
        close(ToFd(m_job));
    }
    m_process = k_no_handle;
    m_job = k_no_handle;
    m_id = 0;
    m_exited = false;
    m_was_killed = false;
    m_exit_code = 0;
    m_stdout_text = StringUtf8();
    m_stderr_text = StringUtf8();
}

#else
#error "Platform not supported"
#endif
