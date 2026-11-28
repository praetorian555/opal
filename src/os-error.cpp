#include "opal/os-error.h"

#include "opal/container/in-place-string.h"
#include "opal/container/string-format.h"
#include "opal/container/string-view.h"

#if defined(OPAL_PLATFORM_WINDOWS)
#include <Windows.h>
#elif defined(OPAL_PLATFORM_POSIX)
#include <errno.h>
#include <string.h>
#endif

namespace
{

thread_local Opal::i32 t_last_os_error = 0;

// Drops what ends a message but says nothing: a line break, trailing spaces and a closing period.
template <typename CodeUnit>
Opal::u64 TrimMessageEnd(const CodeUnit* text, Opal::u64 size)
{
    while (size > 0 && (text[size - 1] == '\r' || text[size - 1] == '\n' || text[size - 1] == ' ' || text[size - 1] == '.'))
    {
        --size;
    }
    return size;
}

#if defined(OPAL_PLATFORM_POSIX)
// strerror_r is the XSI one returning int on musl and macOS, and the GNU one returning the message on glibc with _GNU_SOURCE.
[[maybe_unused]] const char* PickMessage(int result, const char* buffer)
{
    return result == 0 ? buffer : nullptr;
}

[[maybe_unused]] const char* PickMessage(const char* result, const char*)
{
    return result;
}
#endif

}  // namespace

Opal::ErrorCode Opal::RecordOSFailure(i32 code)
{
    t_last_os_error = code;
    return ErrorCode::OSFailure;
}

Opal::ErrorCode Opal::RecordOSFailure()
{
#if defined(OPAL_PLATFORM_WINDOWS)
    return RecordOSFailure(static_cast<i32>(GetLastError()));
#elif defined(OPAL_PLATFORM_POSIX)
    return RecordOSFailure(errno);
#else
#error "Platform not supported"
#endif
}

Opal::i32 Opal::GetLastOSError()
{
    return t_last_os_error;
}

Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::DescribeOSError(i32 code, AllocatorBase* allocator)
{
    if (code == 0)
    {
        return StringViewUtf8("No error number was given").ToString(allocator);
    }
#if defined(OPAL_PLATFORM_WINDOWS)
    InPlaceStringWide<511> buffer;
    constexpr DWORD k_flags = FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_MAX_WIDTH_MASK;
    const DWORD room = static_cast<DWORD>(buffer.GetCapacity() + 1);
    buffer.SetSize(FormatMessageW(k_flags, nullptr, static_cast<DWORD>(code), 0, buffer.GetData(), room, nullptr));
    buffer.SetSize(TrimMessageEnd(buffer.GetData(), buffer.GetSize()));
    if (buffer.IsEmpty())
    {
        return Format(allocator, "Unknown error {}", code);
    }
    using Result = Expected<StringUtf8, ErrorCode>;
    StringUtf8 message(allocator);
    const ErrorCode error = Transcode(buffer, message, InvalidSequencePolicy::Replace);
    if (error != ErrorCode::Success)
    {
        return Result(error);
    }
    return Result(Move(message));
#elif defined(OPAL_PLATFORM_POSIX)
    InPlaceStringUtf8<255> buffer;
    const char* message = PickMessage(strerror_r(code, buffer.GetData(), buffer.GetCapacity() + 1), buffer.GetData());
    if (message == nullptr || message[0] == '\0')
    {
        return Format(allocator, "Unknown error {}", code);
    }
    return StringViewUtf8(message, TrimMessageEnd(message, StringViewUtf8(message).GetSize())).ToString(allocator);
#else
#error "Platform not supported"
#endif
}
