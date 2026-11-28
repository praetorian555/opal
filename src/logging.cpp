#include "opal/logging.h"

#ifdef OPAL_PLATFORM_WINDOWS
#include <Windows.h>
#endif

#include <stdio.h>
#include <string.h>

#include "opal/threading/thread.h"
#include "opal/time.h"

namespace
{

Opal::Logger* g_logger = nullptr;
Opal::Logger* g_default_logger = nullptr;

[[noreturn]] void EndProgramAfterFatalLog(Opal::StringViewUtf8, Opal::StringViewUtf8)
{
    Opal::HandleContractViolation("A fatal message was logged");
}

Opal::FatalLogHandler g_fatal_handler = &EndProgramAfterFatalLog;

struct TimeParts
{
    char date[16];
    Opal::u64 date_len;
    char time[16];
    Opal::u64 time_len;
};

TimeParts GetTimeParts()
{
    TimeParts parts = {};

    const Opal::DateTime now = Opal::GetCurrentDateTime();
    const Opal::CalendarDate date = Opal::ToLocal(now).GetValueOr(Opal::ToUtc(now));

    parts.date_len = static_cast<Opal::u64>(snprintf(parts.date, sizeof(parts.date), "%04d-%02d-%02d", date.year, date.month, date.day));
    parts.time_len = static_cast<Opal::u64>(
        snprintf(parts.time, sizeof(parts.time), "%02d:%02d:%02d.%03d", date.hour, date.minute, date.second, date.millisecond));
    return parts;
}

}  // namespace

const char* Opal::LogLevelToString(LogLevel level)
{
    switch (level)
    {
        case LogLevel::Verbose:
            return "Verbose";
        case LogLevel::Info:
            return "Info";
        case LogLevel::Warning:
            return "Warning";
        case LogLevel::Error:
            return "Error";
        case LogLevel::Fatal:
            return "Fatal";
        case LogLevel::Off:
            return "Off";
    }
    return "Unknown";
}

/*************************************************************************************************/
/** ConsoleSink **********************************************************************************/
/*************************************************************************************************/

Opal::ConsoleSink::ConsoleSink() : m_stdout(stdout) {}

void Opal::ConsoleSink::Write(LogLevel level, StringViewUtf8 /*category*/, StringViewUtf8 formatted_message)
{
    auto guard = m_stdout.Lock();
    fwrite(formatted_message.GetData(), 1, formatted_message.GetSize(), *guard.Deref());
    if (level <= LogLevel::Warning)
    {
        fflush(*guard.Deref());
    }
}

void Opal::ConsoleSink::Flush()
{
    auto guard = m_stdout.Lock();
    fflush(*guard.Deref());
}

/*************************************************************************************************/
/** Logger ***************************************************************************************/
/*************************************************************************************************/

Opal::Logger::Logger() : m_log_level(LogLevel::Info), m_pattern("[<date> <time>][<thread>][<level>][<category>] <message>\n")
{
    RegisterCategory("General", LogLevel::Info);
}

Opal::Logger::~Logger() = default;

void Opal::Logger::SetPattern(StringViewUtf8 pattern)
{
    m_pattern = StringUtf8(pattern.GetData(), pattern.GetSize());
}

Opal::StringViewUtf8 Opal::Logger::GetPattern() const
{
    return StringViewUtf8(m_pattern.GetData(), m_pattern.GetSize());
}

void Opal::Logger::RegisterCategory(StringViewUtf8 category, LogLevel level)
{
    StringUtf8 key(category.GetData(), category.GetSize());
    m_categories.Insert(std::move(key), level);
}

bool Opal::Logger::IsCategoryRegistered(StringViewUtf8 category) const
{
    StringUtf8 key(category.GetData(), category.GetSize());
    return m_categories.Contains(key);
}

void Opal::Logger::SetCategoryLevel(StringViewUtf8 category, LogLevel level)
{
    StringUtf8 key(category.GetData(), category.GetSize());
    OPAL_ASSERT(m_categories.Contains(key), "Category not registered");
    m_categories.GetValue(key) = level;
}

Opal::LogLevel Opal::Logger::GetCategoryLevel(StringViewUtf8 category) const
{
    StringUtf8 key(category.GetData(), category.GetSize());
    return m_categories.GetValue(key);
}

void Opal::Logger::AddSink(const SharedPtr<LogSink>& sink)
{
    m_sinks.PushBack(sink.Clone());
}

void Opal::Logger::RemoveSink(const SharedPtr<LogSink>& sink)
{
    for (auto it = m_sinks.begin(); it != m_sinks.end(); ++it)
    {
        if (*it == sink)
        {
            m_sinks.Erase(it);
            return;
        }
    }
}

void Opal::Logger::ClearSinks()
{
    m_sinks.Clear();
}

void Opal::Logger::Flush()
{
    for (u64 i = 0; i < m_sinks.GetSize(); ++i)
    {
        m_sinks[i]->Flush();
    }
}

void Opal::Logger::Emit(LogLevel level, StringViewUtf8 category, StringViewUtf8 message)
{
    constexpr u64 k_buffer_size = k_max_message_size;
    char8 buffer[k_buffer_size];
    char8* out = buffer;
    char8* out_end = buffer + k_buffer_size;

    const TimeParts time_parts = GetTimeParts();
    const char* level_str = LogLevelToString(level);
    const u64 thread_id = GetCurrentThreadHandle().id;
    constexpr size_t k_thread_id_size = 16;
    char thread_id_str[k_thread_id_size] = "";
    snprintf(thread_id_str, k_thread_id_size, "%llu", thread_id);
    const size_t thread_id_len = strlen(thread_id_str);

    struct Specifier
    {
        const char* tag;
        u64 tag_len;
        const char* value;
        u64 value_len;
    };

    const u64 level_str_len = static_cast<u64>(strlen(level_str));
    const Specifier specifiers[] = {
        {"<date>", 6, time_parts.date, time_parts.date_len},
        {"<time>", 6, time_parts.time, time_parts.time_len},
        {"<thread>", 8, thread_id_str, thread_id_len},
        {"<level>", 7, level_str, level_str_len},
        {"<category>", 10, category.GetData(), category.GetSize()},
        {"<message>", 9, message.GetData(), message.GetSize()},
    };
    constexpr u64 k_specifier_count = 6;

    const char* pat = m_pattern.GetData();
    const char* pat_end = pat + m_pattern.GetSize();

    while (pat < pat_end && out < out_end)
    {
        if (*pat == '<')
        {
            bool matched = false;
            for (u64 s = 0; s < k_specifier_count; ++s)
            {
                const u64 remaining = static_cast<u64>(pat_end - pat);
                if (remaining >= specifiers[s].tag_len && memcmp(pat, specifiers[s].tag, specifiers[s].tag_len) == 0)
                {
                    const u64 copy_len = (specifiers[s].value_len < static_cast<u64>(out_end - out)) ? specifiers[s].value_len
                                                                                                     : static_cast<u64>(out_end - out);
                    memcpy(out, specifiers[s].value, copy_len);
                    out += copy_len;
                    pat += specifiers[s].tag_len;
                    matched = true;
                    break;
                }
            }
            if (!matched)
            {
                *out++ = *pat++;
            }
        }
        else
        {
            *out++ = *pat++;
        }
    }

    const u64 length = static_cast<u64>(out - buffer);
    const StringViewUtf8 formatted_view(buffer, length);

    for (u64 i = 0; i < m_sinks.GetSize(); ++i)
    {
        m_sinks[i]->Write(level, category, formatted_view);
    }
}

void Opal::Logger::HandleFatal(StringViewUtf8 category, StringViewUtf8 message)
{
    Flush();
    GetFatalLogHandler()(category, message);
}

void Opal::SetFatalLogHandler(FatalLogHandler handler)
{
    g_fatal_handler = (handler != nullptr) ? handler : &EndProgramAfterFatalLog;
}

Opal::FatalLogHandler Opal::GetFatalLogHandler()
{
    return g_fatal_handler;
}

/*************************************************************************************************/
/** Global access ********************************************************************************/
/*************************************************************************************************/

void Opal::Logger::WriteContractReportLine(const char* line)
{
    Logger& logger = GetLogger();
    if (logger.m_sinks.IsEmpty())
    {
        fprintf(stderr, "%s\n", line);
        return;
    }
    logger.Emit(LogLevel::Error, "Contract", line);
    logger.Flush();
}

Opal::Logger& Opal::GetLogger()
{
    if (g_logger != nullptr) [[likely]]
    {
        return *g_logger;
    }
    // Here we intentionally leak, letting the OS reclaim the memory since it needs to live until the program dies.
    g_default_logger = new Logger();
    g_default_logger->RegisterCategory("General");
    auto console_sink = MakeShared<LogSink, ConsoleSink>(nullptr);
    g_default_logger->AddSink(console_sink);
    g_logger = g_default_logger;
    Impl::SetDefaultContractReportWriter(&Logger::WriteContractReportLine);
    return *g_logger;
}

void Opal::SetLogger(Logger* logger)
{
    if (logger == nullptr)
    {
        g_logger = g_default_logger;
        return;
    }
    g_logger = logger;
    Impl::SetDefaultContractReportWriter(&Logger::WriteContractReportLine);
}
