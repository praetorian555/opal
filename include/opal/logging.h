#pragma once

#include <format>
#include <stdio.h>

#include "container/in-place-array.h"
#include "opal/assert.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/hash-map.h"
#include "opal/container/shared-ptr.h"
#include "opal/container/string-view.h"
#include "opal/container/string.h"
#include "opal/threading/mutex.h"
#include "opal/types.h"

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
class ConsoleSink : public LogSink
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
void SetFatalLogHandler(FatalLogHandler handler);

/** @return The handler currently installed. Never nullptr. */
FatalLogHandler GetFatalLogHandler();

const char* LogLevelToString(LogLevel level);

class Logger
{
public:
    static constexpr size_t k_max_message_size = 2048;

    /**
     * Makes a logger with the default pattern and the category "General" at LogLevel::Info. If there is no memory to register
     * that category, the logger starts with none registered.
     */
    Logger();
    ~Logger();

    /**
     * Give a category its own level, or change the level of one registered before.
     * @return ErrorCode::Success, or ErrorCode::OutOfMemory, in which case the category is as it was.
     */
    ErrorCode RegisterCategory(StringViewUtf8 category, LogLevel level = LogLevel::Info);
    bool IsCategoryRegistered(StringViewUtf8 category) const;
    /** Change the level of a registered category. A category that is not registered is a contract violation. */
    void SetCategoryLevel(StringViewUtf8 category, LogLevel level);
    /** @return The level of a category, or ErrorCode::KeyNotFound when it is not registered. */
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
     * Format and write a message to every sink.
     * @note Registering a category only sets a level for it. A message logged to an unregistered category is written, gated by the
     *       logger's own level alone.
     */
    template <typename... Args>
    void Log(LogLevel level, StringViewUtf8 category, StringViewUtf8 fmt, Args&&... args);

    template <typename... Args>
    void Verbose(StringViewUtf8 category, StringViewUtf8 fmt, Args&&... args);

    template <typename... Args>
    void Info(StringViewUtf8 category, StringViewUtf8 fmt, Args&&... args);

    template <typename... Args>
    void Warning(StringViewUtf8 category, StringViewUtf8 fmt, Args&&... args);

    template <typename... Args>
    void Error(StringViewUtf8 category, StringViewUtf8 fmt, Args&&... args);

    template <typename... Args>
    void Fatal(StringViewUtf8 category, StringViewUtf8 fmt, Args&&... args);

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

Logger& GetLogger();
void SetLogger(Logger* logger);

/*************************************************************************************************/
/** Template implementations *********************************************************************/
/*************************************************************************************************/

struct BoundedFormatIterator
{
    using iterator_category = std::output_iterator_tag;
    using value_type = void;
    using difference_type = ptrdiff_t;
    using pointer = void;
    using reference = void;

    BoundedFormatIterator(InPlaceArray<char8, Logger::k_max_message_size>& out_buffer, size_t& out_size) : m_buffer(out_buffer), m_size(&out_size) {}

    BoundedFormatIterator& operator=(char c)
    {
        if (*m_size < m_buffer->GetSize())
        {
            m_buffer->GetUnchecked(*m_size) = static_cast<char8>(c);
            *m_size += 1;
        }
        return *this;
    }

    BoundedFormatIterator& operator*() { return *this; }
    BoundedFormatIterator& operator++() { return *this; }
    BoundedFormatIterator operator++(int) { return {m_buffer.Get(), *m_size}; }

private:
    Ref<InPlaceArray<char8, Logger::k_max_message_size>> m_buffer;
    size_t* m_size;
};

template <typename... Args>
void Logger::Log(LogLevel level, StringViewUtf8 category, StringViewUtf8 fmt, Args&&... args)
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
    if constexpr (sizeof...(Args) == 0)
    {
        Emit(level, category, fmt);
        if (level == LogLevel::Fatal)
        {
            HandleFatal(category, fmt);
        }
    }
    else
    {
        InPlaceArray<char8, k_max_message_size> buffer;
        size_t written = 0;
        BoundedFormatIterator out(buffer, written);
        std::vformat_to(std::move(out), std::string_view(fmt.GetData(), fmt.GetSize()), std::make_format_args(args...));
        const StringViewUtf8 message(buffer.GetData(), written);
        Emit(level, category, message);
        if (level == LogLevel::Fatal)
        {
            HandleFatal(category, message);
        }
    }
}

template <typename... Args>
void Logger::Verbose(StringViewUtf8 category, StringViewUtf8 fmt, Args&&... args)
{
    Log(LogLevel::Verbose, category, fmt, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Info(StringViewUtf8 category, StringViewUtf8 fmt, Args&&... args)
{
    Log(LogLevel::Info, category, fmt, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Warning(StringViewUtf8 category, StringViewUtf8 fmt, Args&&... args)
{
    Log(LogLevel::Warning, category, fmt, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Error(StringViewUtf8 category, StringViewUtf8 fmt, Args&&... args)
{
    Log(LogLevel::Error, category, fmt, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Fatal(StringViewUtf8 category, StringViewUtf8 fmt, Args&&... args)
{
    Log(LogLevel::Fatal, category, fmt, std::forward<Args>(args)...);
}

}  // namespace Opal
