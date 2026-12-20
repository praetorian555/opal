#pragma once

#include <stdio.h>
#include <string.h>

#include "container/in-place-array.h"
#include "opal/assert.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/hash-map.h"
#include "opal/container/shared-ptr.h"
#include "opal/container/string-format.h"
#include "opal/container/string-view.h"
#include "opal/container/string.h"
#include "opal/export.h"
#include "opal/threading/mutex.h"
#include "opal/types.h"

OPAL_START_EXPORTED_TYPES

namespace Opal
{

enum class LogLevel : u8
{
    Off = 0,
    Fatal,
    Error,
    Warning,
    Info,
    Verbose,
};

struct LogSink
{
    virtual ~LogSink() = default;
    virtual void Write(LogLevel level, StringViewUtf8 category, StringViewUtf8 formatted_message) = 0;
    virtual void Flush() = 0;
};

/**
 * Writes to stdout. Warnings and more severe messages are flushed as they are written, so they appear even when stdout is
 * buffered, as it is when piped to an IDE's console.
 */
class OPAL_API ConsoleSink : public LogSink
{
public:
    ConsoleSink();
    void Write(LogLevel level, StringViewUtf8 category, StringViewUtf8 formatted_message) override;
    void Flush() override;

private:
    Mutex<FILE*> m_stdout;
};

/**
 * Called once the sinks have been flushed for a message logged at LogLevel::Fatal. It is not expected to return; the default one
 * ends the program through the contract violation handler.
 */
using FatalLogHandler = void (*)(StringViewUtf8 category, StringViewUtf8 message);

/**
 * Install the handler run after a fatal log message. Pass nullptr to restore the default.
 * @note Not thread-safe. Set it before the threads that log are started.
 */
OPAL_API void SetFatalLogHandler(FatalLogHandler handler);

/** @return The handler currently installed. Never nullptr. */
OPAL_API FatalLogHandler GetFatalLogHandler();

OPAL_API const char* LogLevelToString(LogLevel level);

class OPAL_API Logger
{
public:
    static constexpr size_t k_max_message_size = 2048;

    /** Makes a logger at LogLevel::Info with the default pattern, no sinks and no categories registered. */
    Logger() noexcept;
    ~Logger();

    /**
     * Give a category its own level, or change the level of one registered before.
     * @return ErrorCode::Success, or ErrorCode::OutOfMemory, in which case the category is as it was.
     */
    ErrorCode RegisterCategory(StringViewUtf8 category, LogLevel level = LogLevel::Info);
    bool IsCategoryRegistered(StringViewUtf8 category) const;
    /** Change the level of a registered category. A category that is not registered is a contract violation. */
    void SetCategoryLevel(StringViewUtf8 category, LogLevel level);
    /** @return The level of a category, or ErrorCode::NotFound when it is not registered. */
    [[nodiscard]] Expected<LogLevel, ErrorCode> GetCategoryLevel(StringViewUtf8 category) const;
    /** @return The level of a category the caller knows is registered. Checked in a debug build only. */
    LogLevel GetCategoryLevelUnchecked(StringViewUtf8 category) const;

    /**
     * Set what a written message looks like.
     * @return ErrorCode::Success, or ErrorCode::OutOfMemory, in which case the pattern is as it was.
     */
    ErrorCode SetPattern(StringViewUtf8 pattern);
    StringViewUtf8 GetPattern() const;

    void SetLogLevel(LogLevel level) { m_log_level = level; }

    /**
     * Add a sink that every message is written to. The logger keeps its own reference to it.
     * @return ErrorCode::Success, or ErrorCode::OutOfMemory, in which case the sink was not added.
     */
    ErrorCode AddSink(const SharedPtr<LogSink>& sink);
    void RemoveSink(const SharedPtr<LogSink>& sink);
    void ClearSinks();

    void Flush();

    /**
     * Format and write a message to every sink. The format string is checked at compile time against the arguments, also when there
     * are none, so a brace meant literally is written "{{" or "}}". A message longer than k_max_message_size is cut off and ends
     * with "...".
     * @note Registering a category only sets a level for it. A message logged to an unregistered category is written, gated by the
     *       logger's own level alone.
     */
    template <typename... Args>
    void Log(LogLevel level, StringViewUtf8 category, FormatString<Args...> fmt, Args&&... args);

    template <typename... Args>
    void Verbose(StringViewUtf8 category, FormatString<Args...> fmt, Args&&... args);

    template <typename... Args>
    void Info(StringViewUtf8 category, FormatString<Args...> fmt, Args&&... args);

    template <typename... Args>
    void Warning(StringViewUtf8 category, FormatString<Args...> fmt, Args&&... args);

    template <typename... Args>
    void Error(StringViewUtf8 category, FormatString<Args...> fmt, Args&&... args);

    template <typename... Args>
    void Fatal(StringViewUtf8 category, FormatString<Args...> fmt, Args&&... args);

    /**
     * Write one line of the report of a failed contract check to the current logger, as an error in the category "Contract",
     * whatever level the logger and the category are set to. It goes to stderr when the logger has no sink to write it to.
     * Installed as the default contract report writer when a logger is first used.
     */
    static void WriteContractReportLine(const char* line);

private:
    void Emit(LogLevel level, StringViewUtf8 category, StringViewUtf8 message);
    void HandleFatal(StringViewUtf8 category, StringViewUtf8 message);

    struct Category
    {
        StringUtf8 name;
        LogLevel level = LogLevel::Info;
    };

    Category* FindCategory(StringViewUtf8 category);
    const Category* FindCategory(StringViewUtf8 category) const;

    LogLevel m_log_level;
    DynamicArray<Category> m_categories;
    DynamicArray<SharedPtr<LogSink>> m_sinks;
    StringUtf8 m_pattern;
    bool m_has_pattern = false;
};

OPAL_API Logger& GetLogger();
OPAL_API void SetLogger(Logger* logger);

/*************************************************************************************************/
/** Template implementations *********************************************************************/
/*************************************************************************************************/

template <typename... Args>
void Logger::Log(LogLevel level, StringViewUtf8 category, FormatString<Args...> fmt, Args&&... args)
{
    if (level > m_log_level)
    {
        return;
    }
    if (const Expected<LogLevel, ErrorCode> category_level = GetCategoryLevel(category);
        category_level.HasValue() && level > category_level.GetValue())
    {
        return;
    }
    InPlaceArray<char8, k_max_message_size> buffer;
    const FormatToResult result = FormatTo(buffer.GetData(), k_max_message_size, fmt, args...);
    u64 size = result.size;
    if (result.error == ErrorCode::InsufficientSpace && size == k_max_message_size)
    {
        // Cut where a code point starts, so the "..." does not follow half of one.
        const StringViewUtf8 written(buffer.GetData(), size);
        size = k_max_message_size - 3;
        while (size > 0 && !IsCodePointBoundary(written, size))
        {
            --size;
        }
        memcpy(buffer.GetData() + size, "...", 3);
        size += 3;
    }
    const StringViewUtf8 message(buffer.GetData(), size);
    Emit(level, category, message);
    if (level == LogLevel::Fatal)
    {
        HandleFatal(category, message);
    }
}

template <typename... Args>
void Logger::Verbose(StringViewUtf8 category, FormatString<Args...> fmt, Args&&... args)
{
    Log(LogLevel::Verbose, category, fmt, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Info(StringViewUtf8 category, FormatString<Args...> fmt, Args&&... args)
{
    Log(LogLevel::Info, category, fmt, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Warning(StringViewUtf8 category, FormatString<Args...> fmt, Args&&... args)
{
    Log(LogLevel::Warning, category, fmt, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Error(StringViewUtf8 category, FormatString<Args...> fmt, Args&&... args)
{
    Log(LogLevel::Error, category, fmt, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Fatal(StringViewUtf8 category, FormatString<Args...> fmt, Args&&... args)
{
    Log(LogLevel::Fatal, category, fmt, std::forward<Args>(args)...);
}

}  // namespace Opal

OPAL_END_EXPORTED_TYPES
