# Logging

Header: `opal/logging.h`

A lightweight logging system with pluggable sinks and per-category level filtering. One global logger per application, accessed via `Opal::GetLogger()`.

## Quick Start

```cpp
#include "opal/logging.h"

// GetLogger() returns a default logger with a ConsoleSink, ready to use.
Opal::GetLogger().Info("General", "Application started");
Opal::GetLogger().Info("General", "Player {} joined at position ({}, {})", player_name, x, y);
```

To use a custom logger instead:

```cpp
Opal::Logger logger;
auto console_sink = Opal::MakeShared<Opal::LogSink, Opal::ConsoleSink>(nullptr);
OPAL_TRY(logger.AddSink(console_sink));
Opal::SetLogger(&logger);

Opal::GetLogger().Info("General", "Using custom logger");
```

## Log Levels

Levels are ordered by severity. A category's minimum level filters out anything below it.

| Level     | Purpose                                      |
|-----------|----------------------------------------------|
| `Verbose` | Detailed tracing, high-frequency events      |
| `Info`    | General operational messages                 |
| `Warning` | Unexpected situations that are recoverable   |
| `Error`   | Failures that affect functionality            |
| `Fatal`   | Unrecoverable errors, ends the program after |
| `Off`     | Disables all logging for a category          |

The logger also has a global log level (`SetLogLevel`) that acts as an additional filter on top of per-category levels. Only messages at or above both the global level and the category level are emitted. The default global level is `Info`.

## Categories

Each log message belongs to a category. A registered category has its own minimum log level. A new logger has no categories registered,
and making one takes no memory.

```cpp
auto& logger = Opal::GetLogger();

// Register categories with specific levels
OPAL_TRY(logger.RegisterCategory("Rendering", Opal::LogLevel::Verbose));
OPAL_TRY(logger.RegisterCategory("Physics", Opal::LogLevel::Warning));
OPAL_TRY(logger.RegisterCategory("Audio"));  // Defaults to LogLevel::Info

// Log to a category
logger.Verbose("Rendering", "Draw calls: {}", draw_call_count);    // Passes (Verbose >= Verbose)
logger.Verbose("Physics", "Tick");                                  // Filtered (Verbose < Warning)
logger.Warning("Physics", "Body {} exceeded velocity", body_id);    // Passes (Warning >= Warning)

// Change level at runtime
logger.SetCategoryLevel("Rendering", Opal::LogLevel::Warning);

// Query
bool registered = logger.IsCategoryRegistered("Rendering");       // true
Opal::LogLevel level = *logger.GetCategoryLevel("Rendering");     // Warning
```

Registering a category only gives it a level of its own. Logging to a category that was never registered is allowed, and the message is
gated by the logger's level alone.

```cpp
logger.SetLogLevel(Opal::LogLevel::Info);

logger.Info("NonExistent", "Written, no category level to check against");
logger.Verbose("NonExistent", "Dropped, below the logger's own level");
```

## Message Formatting

Uses Opal's formatter (see `Format` in [containers.md](containers.md#string-formatting)): the format string is checked at compile
time against the arguments, also when there are none, so a brace meant literally is written `{{` or `}}`. Arguments are only
formatted if the message passes the level check. A message is formatted into a buffer of `Logger::k_max_message_size` code units
without allocating; one that does not fit is cut off where a code point starts and ends with `...`.

```cpp
logger.Info("General", "Simple message with no arguments");
logger.Info("General", "Player {} has {} health", player_name, health);
logger.Warning("General", "Frame time: {:.2f}ms", frame_time_ms);
logger.Error("General", "Error code: {:#x}", error_code);
```

Messages are formatted into a 2048-byte stack buffer. No heap allocations occur in the log path.

## Output Format

The logger formats each log line according to a configurable pattern before passing it to sinks. The pattern uses `<specifier>` tags that are replaced with actual values at log time.

### Available Specifiers

| Specifier    | Description                              | Example value          |
|--------------|------------------------------------------|------------------------|
| `<date>`     | Date in `YYYY-MM-DD` format              | `2026-02-17`           |
| `<time>`     | Time in `HH:MM:SS.mmm` format           | `14:30:05.123`         |
| `<thread>`   | Thread ID                                | `1234`                 |
| `<level>`    | Log level string                         | `Info`                 |
| `<category>` | Category name                            | `Rendering`            |
| `<message>`  | The formatted log message                | `Draw calls: 42`       |

### Default Pattern

```
[<date> <time>][<thread>][<level>][<category>] <message>\n
```

### Customizing the Pattern

```cpp
auto& logger = Opal::GetLogger();

// Compact format with only time and message
OPAL_TRY(logger.SetPattern("[<time>][<level>] <message>\n"));

// Custom separators
OPAL_TRY(logger.SetPattern("<time> | <level> | <category> | <message>\n"));

// Query the current pattern
Opal::StringViewUtf8 pattern = logger.GetPattern();
```

### Example Output (default pattern)

```
[2026-02-17 14:30:05.123][1234][Info][Rendering] Draw calls: 42
[2026-02-17 14:30:05.456][1234][Error][Physics] Collision solver failed for body 7
[2026-02-17 14:30:05.789][5678][Fatal][General] Out of memory!
```

## Sinks

Sinks are where log messages go. The logger can have multiple sinks. Each sink receives the fully formatted message string and is responsible for its own thread safety.

### Built-in: ConsoleSink

Writes all output to `stdout`. Thread-safe via an internal `Mutex<FILE*>`.

Warning, Error and Fatal messages are flushed as they are written. Info and Verbose are left to the C runtime's buffering, which
holds them back when `stdout` is a pipe rather than a terminal - an IDE's run or debug console, for one. Call `Logger::Flush()`
to push them out.

```cpp
auto console_sink = Opal::MakeShared<Opal::LogSink, Opal::ConsoleSink>(nullptr);
OPAL_TRY(logger.AddSink(console_sink));
```

### Custom Sinks

Implement the `LogSink` interface:

```cpp
struct FileSink : public Opal::LogSink
{
    Opal::Mutex<FILE*> m_file;

    FileSink(const char* path) : m_file(fopen(path, "w")) {}

    ~FileSink() override
    {
        auto guard = m_file.Lock();
        if (*guard.Deref())
        {
            fclose(*guard.Deref());
        }
    }

    void Write(Opal::LogLevel level, Opal::StringViewUtf8 category,
               Opal::StringViewUtf8 formatted_message) override
    {
        auto guard = m_file.Lock();
        fwrite(formatted_message.GetData(), 1, formatted_message.GetSize(), *guard.Deref());
    }

    void Flush() override
    {
        auto guard = m_file.Lock();
        fflush(*guard.Deref());
    }
};

// Usage
auto file_sink = Opal::MakeShared<Opal::LogSink, FileSink>(nullptr, "game.log");
OPAL_TRY(Opal::GetLogger().AddSink(file_sink));
```

### Managing Sinks

```cpp
auto sink = Opal::MakeShared<Opal::LogSink, Opal::ConsoleSink>(nullptr);

OPAL_TRY(logger.AddSink(sink));  // Clones the SharedPtr internally
logger.RemoveSink(sink);         // Removes by pointer equality
logger.ClearSinks();             // Removes all sinks
logger.Flush();                  // Flushes all sinks
```

`AddSink` clones the `SharedPtr`, so the caller retains ownership of the original. It returns `ErrorCode::OutOfMemory` when
there is no room for the sink, which is then not added.

## Fatal Behavior

When `Fatal` is called:

1. The message is formatted and written to all sinks.
2. All sinks are flushed.
3. The fatal handler runs. The default one ends the program through the contract violation handler, which writes a report with
   the call stack first.

Install your own handler to write a crash report first, or to end the process another way. It is not expected to return.

```cpp
Opal::SetFatalLogHandler(
    [](Opal::StringViewUtf8 category, Opal::StringViewUtf8 message)
    {
        WriteCrashReport(category, message);
        std::abort();
    });

Opal::SetFatalLogHandler(nullptr);  // Back to the default
```

The handler is process-wide, not per logger. It is not thread-safe to change, so install it before starting the threads that log.

## Global Logger

A single application-wide logger is accessible via free functions. On the first call to `GetLogger()`, a default logger is lazily created with a `ConsoleSink`. This means logging works out of the box without any setup.

To use a custom logger, call `SetLogger` with a pointer to your own `Logger` instance. The library does not own the logger; the caller is responsible for its lifetime. Passing `nullptr` to `SetLogger` restores the default logger.

```cpp
// Works immediately, no setup needed.
Opal::GetLogger().Info("General", "Using the default logger");

// Replace with a custom logger.
Opal::Logger logger;
OPAL_TRY(logger.RegisterCategory("MyApp", Opal::LogLevel::Verbose));
auto sink = Opal::MakeShared<Opal::LogSink, Opal::ConsoleSink>(nullptr);
OPAL_TRY(logger.AddSink(sink));
Opal::SetLogger(&logger);

Opal::GetLogger().Info("MyApp", "Using a custom logger");

// Restore the default logger.
Opal::SetLogger(nullptr);
Opal::GetLogger().Info("General", "Back to default");
```

## Thread Safety

The `Logger` itself is not synchronized. Thread safety is delegated to individual sink implementations. `ConsoleSink` is thread-safe via an internal mutex. If you call logger methods from multiple threads, ensure your sinks handle concurrent `Write`/`Flush` calls.

## API Reference

### LogLevel

```cpp
enum class LogLevel : u8 { Off, Fatal, Error, Warning, Info, Verbose };
```

### LogSink

```cpp
struct LogSink
{
    virtual ~LogSink() = default;
    virtual void Write(LogLevel level, StringViewUtf8 category, StringViewUtf8 formatted_message) = 0;
    virtual void Flush() = 0;
};
```

### Logger

| Method | Description |
|--------|-------------|
| `RegisterCategory(category, level)` | Register a category with a minimum log level (default: `Info`). Returns `ErrorCode` |
| `IsCategoryRegistered(category)` | Check if a category is registered |
| `SetCategoryLevel(category, level)` | Change a category's minimum level at runtime |
| `GetCategoryLevel(category)` | Get a category's current minimum level. Returns `Expected`, `ErrorCode::KeyNotFound` when it is not registered |
| `SetLogLevel(level)` | Set the global minimum log level (default: `Info`) |
| `SetPattern(pattern)` | Set the output format pattern (see [Output Format](#output-format)). Returns `ErrorCode` |
| `GetPattern()` | Get the current output format pattern |
| `AddSink(sink)` | Add a sink (clones the SharedPtr). Returns `ErrorCode` |
| `RemoveSink(sink)` | Remove a sink by pointer equality |
| `ClearSinks()` | Remove all sinks |
| `Flush()` | Flush all sinks |
| `Log(level, category, fmt, args...)` | Log with explicit level |
| `Verbose(category, fmt, args...)` | Log at Verbose level |
| `Info(category, fmt, args...)` | Log at Info level |
| `Warning(category, fmt, args...)` | Log at Warning level |
| `Error(category, fmt, args...)` | Log at Error level |
| `Fatal(category, fmt, args...)` | Log at Fatal level, then run the fatal handler |

### Free Functions

| Function | Description |
|----------|-------------|
| `GetLogger()` | Get the global logger. Creates a default logger with a ConsoleSink on first call |
| `SetLogger(logger)` | Set the global logger (non-owning). Pass `nullptr` to restore the default logger |
| `SetFatalLogHandler(handler)` | Set what runs after a fatal message. Pass `nullptr` to restore the default |
| `GetFatalLogHandler()` | Get the installed fatal handler |
| `LogLevelToString(level)` | Convert a LogLevel to its string representation |
