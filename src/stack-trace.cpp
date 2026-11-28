#include "opal/stack-trace.h"

#include <stdint.h>
#include <stdio.h>

#include "opal/defines.h"

#if defined(OPAL_PLATFORM_WINDOWS)
#include <Windows.h>

OPAL_START_DISABLE_WARNINGS
OPAL_DISABLE_MSVC_WARNING(4091)
#include <DbgHelp.h>
OPAL_END_DISABLE_WARNINGS
#elif defined(OPAL_PLATFORM_POSIX) && !defined(OPAL_PLATFORM_WEB)
#include <cxxabi.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <unwind.h>
#endif

namespace
{

using namespace Opal;

/** Turn what snprintf returned into the number of code units it left in a buffer of the given size. */
u64 GetWrittenSize(int snprintf_result, u64 text_size)
{
    if (snprintf_result < 0)
    {
        return 0;
    }
    const u64 wanted = static_cast<u64>(snprintf_result);
    return wanted < text_size ? wanted : text_size - 1;
}

#if defined(OPAL_PLATFORM_WINDOWS)

// The symbol functions of the debug help library are not safe to call from two threads at once.
SRWLOCK g_symbol_lock = SRWLOCK_INIT;
bool g_are_symbols_loaded = false;

#elif defined(OPAL_PLATFORM_POSIX) && !defined(OPAL_PLATFORM_WEB)

struct WalkState
{
    void** frames;
    u32 max_frame_count;
    u32 skip_frame_count;
    u32 frame_count;
};

_Unwind_Reason_Code RecordFrame(_Unwind_Context* context, void* argument)
{
    WalkState* state = static_cast<WalkState*>(argument);
    const uintptr_t address = _Unwind_GetIP(context);
    if (address == 0)
    {
        return _URC_END_OF_STACK;
    }
    if (state->skip_frame_count > 0)
    {
        --state->skip_frame_count;
        return _URC_NO_REASON;
    }
    if (state->frame_count == state->max_frame_count)
    {
        return _URC_END_OF_STACK;
    }
    state->frames[state->frame_count++] = reinterpret_cast<void*>(address);
    return _URC_NO_REASON;
}

#endif

}  // namespace

#if defined(OPAL_PLATFORM_WINDOWS)

Opal::u32 Opal::CaptureStackTrace(void** out_frames, u32 max_frame_count, u32 skip_frame_count)
{
    if (out_frames == nullptr || max_frame_count == 0)
    {
        return 0;
    }
    return RtlCaptureStackBackTrace(skip_frame_count + 1, max_frame_count, out_frames, nullptr);
}

Opal::u64 Opal::DescribeStackFrame(const void* frame, char8* out_text, u64 text_size)
{
    if (out_text == nullptr || text_size == 0)
    {
        return 0;
    }
    out_text[0] = 0;
    const size_t size = static_cast<size_t>(text_size);
    const DWORD64 address = reinterpret_cast<DWORD64>(frame);
    const HANDLE process = GetCurrentProcess();

    constexpr u64 k_max_name_size = 512;
    char symbol_storage[sizeof(SYMBOL_INFO) + k_max_name_size] = {};
    SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(symbol_storage);
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol->MaxNameLen = static_cast<ULONG>(k_max_name_size - 1);
    DWORD64 symbol_offset = 0;
    IMAGEHLP_LINE64 line = {};
    line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);
    DWORD line_offset = 0;

    AcquireSRWLockExclusive(&g_symbol_lock);
    if (!g_are_symbols_loaded)
    {
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        SymInitialize(process, nullptr, TRUE);
        g_are_symbols_loaded = true;
    }
    const bool has_symbol = SymFromAddr(process, address, &symbol_offset, symbol) != FALSE;
    const bool has_line = SymGetLineFromAddr64(process, address, &line_offset, &line) != FALSE;
    ReleaseSRWLockExclusive(&g_symbol_lock);

    if (has_symbol && has_line)
    {
        const unsigned long line_number = line.LineNumber;
        return GetWrittenSize(snprintf(out_text, size, "%s (%s:%lu)", symbol->Name, line.FileName, line_number), text_size);
    }
    if (has_symbol)
    {
        const unsigned long long offset = symbol_offset;
        return GetWrittenSize(snprintf(out_text, size, "%s + 0x%llx", symbol->Name, offset), text_size);
    }

    HMODULE module = nullptr;
    char module_path[MAX_PATH] = {};
    const DWORD flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
    if (GetModuleHandleExA(flags, static_cast<LPCSTR>(frame), &module) != FALSE && GetModuleFileNameA(module, module_path, MAX_PATH) != 0)
    {
        const unsigned long long offset = address - reinterpret_cast<DWORD64>(module);
        return GetWrittenSize(snprintf(out_text, size, "%s+0x%llx", module_path, offset), text_size);
    }
    const unsigned long long printed_address = address;
    return GetWrittenSize(snprintf(out_text, size, "0x%llx", printed_address), text_size);
}

#elif defined(OPAL_PLATFORM_POSIX) && !defined(OPAL_PLATFORM_WEB)

Opal::u32 Opal::CaptureStackTrace(void** out_frames, u32 max_frame_count, u32 skip_frame_count)
{
    if (out_frames == nullptr || max_frame_count == 0)
    {
        return 0;
    }
    WalkState state = {out_frames, max_frame_count, skip_frame_count + 1, 0};
    _Unwind_Backtrace(&RecordFrame, &state);
    return state.frame_count;
}

Opal::u64 Opal::DescribeStackFrame(const void* frame, char8* out_text, u64 text_size)
{
    if (out_text == nullptr || text_size == 0)
    {
        return 0;
    }
    out_text[0] = 0;
    const size_t size = static_cast<size_t>(text_size);
    const uintptr_t address = reinterpret_cast<uintptr_t>(frame);

    Dl_info info = {};
    if (dladdr(frame, &info) == 0 || info.dli_fname == nullptr)
    {
        const unsigned long long printed_address = address;
        return GetWrittenSize(snprintf(out_text, size, "0x%llx", printed_address), text_size);
    }
    const unsigned long long module_offset = address - reinterpret_cast<uintptr_t>(info.dli_fbase);
    if (info.dli_sname == nullptr)
    {
        return GetWrittenSize(snprintf(out_text, size, "%s+0x%llx", info.dli_fname, module_offset), text_size);
    }

    int status = 0;
    char* readable_name = abi::__cxa_demangle(info.dli_sname, nullptr, nullptr, &status);
    const char* name = readable_name != nullptr ? readable_name : info.dli_sname;
    const unsigned long long symbol_offset = address - reinterpret_cast<uintptr_t>(info.dli_saddr);
    const int result = snprintf(out_text, size, "%s + 0x%llx (%s+0x%llx)", name, symbol_offset, info.dli_fname, module_offset);
    free(readable_name);
    return GetWrittenSize(result, text_size);
}

#else

Opal::u32 Opal::CaptureStackTrace(void** /*out_frames*/, u32 /*max_frame_count*/, u32 /*skip_frame_count*/)
{
    return 0;
}

Opal::u64 Opal::DescribeStackFrame(const void* frame, char8* out_text, u64 text_size)
{
    if (out_text == nullptr || text_size == 0)
    {
        return 0;
    }
    const unsigned long long printed_address = reinterpret_cast<uintptr_t>(frame);
    return GetWrittenSize(snprintf(out_text, static_cast<size_t>(text_size), "0x%llx", printed_address), text_size);
}

#endif
