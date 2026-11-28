#include "opal/assert.h"

#include <stdio.h>
#include <stdlib.h>

#include "opal/container/in-place-string.h"
#include "opal/stack-trace.h"

namespace
{

using namespace Opal;

[[noreturn]] void AbortOnContractViolation(const char* /*message*/)
{
    fflush(stderr);
    abort();
}

void WriteReportLineToStderr(const char* line)
{
    fprintf(stderr, "%s\n", line);
}

ContractViolationHandler g_contract_handler = &AbortOnContractViolation;
ContractReportWriter g_default_report_writer = &WriteReportLineToStderr;
ContractReportWriter g_report_writer = nullptr;

// Set while this thread writes a report, so that a check failing inside the writer does not start another one.
thread_local bool g_is_writing_report = false;

struct ReportScope
{
    ReportScope() { g_is_writing_report = true; }
    ~ReportScope() { g_is_writing_report = false; }
};

OPAL_NOINLINE void WriteReport(const char* message, const char* condition, const char* file, i32 line)
{
    if (g_is_writing_report)
    {
        return;
    }
    const ReportScope scope;

    constexpr u64 k_line_size = 1024;
    constexpr u32 k_max_frame_count = 48;
    constexpr u32 k_frames_of_the_report_itself = 2;

    const ContractReportWriter write = GetContractReportWriter();
    InPlaceStringUtf8<k_line_size> text;
    (void)AppendFormat(text, "Opal contract violation: {}", message != nullptr ? message : "(no message)");
    write(*text);
    if (condition != nullptr)
    {
        text.Clear();
        (void)AppendFormat(text, "  condition: {}", condition);
        write(*text);
    }
    if (file != nullptr)
    {
        text.Clear();
        (void)AppendFormat(text, "  at {}:{}", file, line);
        write(*text);
    }

    void* frames[k_max_frame_count];
    const u32 frame_count = CaptureStackTrace(frames, k_max_frame_count, k_frames_of_the_report_itself);
    if (frame_count == 0)
    {
        write("  call stack: not available");
    }
    else
    {
        write("  call stack:");
        for (u32 i = 0; i < frame_count; ++i)
        {
            char8 frame_text[k_line_size - 16];
            DescribeStackFrame(frames[i], frame_text, sizeof(frame_text));
            text.Clear();
            (void)AppendFormat(text, "    #{} {}", i, static_cast<const char8*>(frame_text));
            write(*text);
        }
    }
}

}  // namespace

void Opal::SetContractViolationHandler(ContractViolationHandler handler)
{
    g_contract_handler = (handler != nullptr) ? handler : &AbortOnContractViolation;
}

Opal::ContractViolationHandler Opal::GetContractViolationHandler()
{
    return g_contract_handler;
}

void Opal::SetContractReportWriter(ContractReportWriter writer)
{
    g_report_writer = writer;
}

Opal::ContractReportWriter Opal::GetContractReportWriter()
{
    return g_report_writer != nullptr ? g_report_writer : g_default_report_writer;
}

void Opal::Impl::SetDefaultContractReportWriter(ContractReportWriter writer)
{
    g_default_report_writer = (writer != nullptr) ? writer : &WriteReportLineToStderr;
}

OPAL_NOINLINE void Opal::HandleContractViolation(const char* message, const char* condition, const char* file, i32 line)
{
    WriteReport(message, condition, file, line);
    g_contract_handler(message);
    // A handler that returns would leave the caller running past a check it already failed, so this does not.
    AbortOnContractViolation(message);
}

void Opal::HandleContractViolation(const char* message)
{
    HandleContractViolation(message, nullptr, nullptr, 0);
}
