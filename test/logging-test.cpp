#include "allocation-failure.h"
#include "test-helpers.h"

#include "opal/assert.h"
#include "opal/logging.h"

using namespace Opal;

/*************************************************************************************************/
/** Test sink that captures log output ***********************************************************/
/*************************************************************************************************/

struct TestSink : public LogSink
{
    struct Entry
    {
        LogLevel level;
        StringUtf8 category;
        StringUtf8 message;
    };

    DynamicArray<Entry> m_entries;
    i32 m_flush_count = 0;

    void Write(LogLevel level, StringViewUtf8 category, StringViewUtf8 formatted_message) override
    {
        Entry entry;
        entry.level = level;
        entry.category = StringUtf8::Create(category.GetData(), category.GetSize()).GetValue();
        entry.message = StringUtf8::Create(formatted_message.GetData(), formatted_message.GetSize()).GetValue();
        REQUIRE(m_entries.PushBack(Move(entry)) == ErrorCode::Success);
    }

    void Flush() override { ++m_flush_count; }
};

namespace
{
// Puts the default back even when a section fails partway through, since the handler is process wide.
struct ScopedFatalHandler
{
    explicit ScopedFatalHandler(FatalLogHandler handler) { SetFatalLogHandler(handler); }
    ~ScopedFatalHandler() { SetFatalLogHandler(nullptr); }
};

bool g_fatal_handler_called = false;
StringUtf8 g_fatal_handler_category;
StringUtf8 g_fatal_handler_message;

void RecordFatal(StringViewUtf8 category, StringViewUtf8 message)
{
    g_fatal_handler_called = true;
    g_fatal_handler_category = StringUtf8::Create(category.GetData(), category.GetSize()).GetValue();
    g_fatal_handler_message = StringUtf8::Create(message.GetData(), message.GetSize()).GetValue();
}

// Formats as a few code units and then reports that it ran out of room, as a formatter with a buffer of its own can.
struct RunsOutOfRoom
{
};
}  // namespace

template <>
struct Opal::Formatter<RunsOutOfRoom>
{
    constexpr bool Parse(const char8* begin, const char8* end) { return begin == end; }
    ErrorCode Format(FormatSink& sink, const RunsOutOfRoom&) const
    {
        OPAL_TRY(sink.Append("part"));
        return ErrorCode::InsufficientSpace;
    }
};

/*************************************************************************************************/
/** LogLevel tests *******************************************************************************/
/*************************************************************************************************/

TEST_CASE("LogLevelToString", "[Logging]")
{
    REQUIRE(strcmp(LogLevelToString(LogLevel::Verbose), "Verbose") == 0);
    REQUIRE(strcmp(LogLevelToString(LogLevel::Info), "Info") == 0);
    REQUIRE(strcmp(LogLevelToString(LogLevel::Warning), "Warning") == 0);
    REQUIRE(strcmp(LogLevelToString(LogLevel::Error), "Error") == 0);
    REQUIRE(strcmp(LogLevelToString(LogLevel::Fatal), "Fatal") == 0);
    REQUIRE(strcmp(LogLevelToString(LogLevel::Off), "Off") == 0);
}

/*************************************************************************************************/
/** Category tests *******************************************************************************/
/*************************************************************************************************/

TEST_CASE("Categories", "[Logging]")
{
    Logger logger;

    SECTION("A new logger has no categories")
    {
        REQUIRE_FALSE(logger.IsCategoryRegistered("General"));
        REQUIRE(logger.GetCategoryLevel("General").GetError() == ErrorCode::KeyNotFound);
    }

    SECTION("Making a logger takes no memory")
    {
        STATIC_REQUIRE(std::is_nothrow_default_constructible_v<Logger>);
        FailingAllocator allocator(0);
        {
            const ScopedDefaultAllocator default_allocator(&allocator);
            const Logger empty_logger;
        }
        REQUIRE(allocator.GetAllocationCount() == 0);
    }

    SECTION("Register custom category")
    {
        REQUIRE(logger.RegisterCategory("Rendering", LogLevel::Verbose) == ErrorCode::Success);
        REQUIRE(logger.IsCategoryRegistered("Rendering"));
        REQUIRE(*logger.GetCategoryLevel("Rendering") == LogLevel::Verbose);
    }

    SECTION("Register category with default level")
    {
        REQUIRE(logger.RegisterCategory("Audio") == ErrorCode::Success);
        REQUIRE(logger.IsCategoryRegistered("Audio"));
        REQUIRE(*logger.GetCategoryLevel("Audio") == LogLevel::Info);
    }

    SECTION("Unregistered category")
    {
        REQUIRE_FALSE(logger.IsCategoryRegistered("NonExistent"));
    }

    SECTION("Change category level at runtime")
    {
        REQUIRE(logger.RegisterCategory("Physics", LogLevel::Warning) == ErrorCode::Success);
        REQUIRE(*logger.GetCategoryLevel("Physics") == LogLevel::Warning);

        logger.SetCategoryLevel("Physics", LogLevel::Verbose);
        REQUIRE(*logger.GetCategoryLevel("Physics") == LogLevel::Verbose);
    }
}

/*************************************************************************************************/
/** Sink management tests ************************************************************************/
/*************************************************************************************************/

TEST_CASE("Sink management", "[Logging]")
{
    Logger logger;

    SECTION("Add sink and log to it")
    {
        auto sink = MakeShared<LogSink, TestSink>(nullptr);
        auto* test_sink = static_cast<TestSink*>(sink.Get());

        REQUIRE(logger.AddSink(sink) == ErrorCode::Success);
        logger.Info("General", "Hello {}", 42);

        REQUIRE(test_sink->m_entries.GetSize() == 1);
        REQUIRE(test_sink->m_entries[0]->level == LogLevel::Info);
    }

    SECTION("Clear sinks")
    {
        auto sink = MakeShared<LogSink, TestSink>(nullptr);
        REQUIRE(logger.AddSink(sink) == ErrorCode::Success);
        logger.ClearSinks();

        // Add a new sink after clearing to verify old sinks are gone
        auto sink2 = MakeShared<LogSink, TestSink>(nullptr);
        auto* test_sink2 = static_cast<TestSink*>(sink2.Get());
        REQUIRE(logger.AddSink(sink2) == ErrorCode::Success);

        logger.Info("General", "Should only appear in sink2");
        REQUIRE(test_sink2->m_entries.GetSize() == 1);
    }

    SECTION("Flush sinks")
    {
        auto sink = MakeShared<LogSink, TestSink>(nullptr);
        auto* test_sink = static_cast<TestSink*>(sink.Get());

        REQUIRE(logger.AddSink(sink) == ErrorCode::Success);
        logger.Flush();

        REQUIRE(test_sink->m_flush_count == 1);
    }
}

/*************************************************************************************************/
/** Logging level filtering tests ****************************************************************/
/*************************************************************************************************/

TEST_CASE("Level filtering", "[Logging]")
{
    Logger logger;
    logger.SetLogLevel(LogLevel::Verbose);
    auto sink = MakeShared<LogSink, TestSink>(nullptr);
    auto* test_sink = static_cast<TestSink*>(sink.Get());
    REQUIRE(logger.AddSink(sink) == ErrorCode::Success);

    SECTION("Messages below category level are filtered")
    {
        REQUIRE(logger.RegisterCategory("Rendering", LogLevel::Warning) == ErrorCode::Success);

        logger.Verbose("Rendering", "Verbose message");
        logger.Info("Rendering", "Info message");
        logger.Warning("Rendering", "Warning message");
        logger.Error("Rendering", "Error message");

        REQUIRE(test_sink->m_entries.GetSize() == 2);
        REQUIRE(test_sink->m_entries[0]->level == LogLevel::Warning);
        REQUIRE(test_sink->m_entries[1]->level == LogLevel::Error);
    }

    SECTION("Category level Off disables all logging")
    {
        REQUIRE(logger.RegisterCategory("Silent", LogLevel::Off) == ErrorCode::Success);

        logger.Verbose("Silent", "msg");
        logger.Info("Silent", "msg");
        logger.Warning("Silent", "msg");
        logger.Error("Silent", "msg");

        REQUIRE(test_sink->m_entries.GetSize() == 0);
    }

    SECTION("Category level Verbose allows all messages")
    {
        REQUIRE(logger.RegisterCategory("Verbose", LogLevel::Verbose) == ErrorCode::Success);

        logger.Verbose("Verbose", "msg");
        logger.Info("Verbose", "msg");
        logger.Warning("Verbose", "msg");
        logger.Error("Verbose", "msg");

        REQUIRE(test_sink->m_entries.GetSize() == 4);
    }
}

/*************************************************************************************************/
/** Message formatting tests *********************************************************************/
/*************************************************************************************************/

TEST_CASE("Message formatting", "[Logging]")
{
    Logger logger;
    auto sink = MakeShared<LogSink, TestSink>(nullptr);
    auto* test_sink = static_cast<TestSink*>(sink.Get());
    REQUIRE(logger.AddSink(sink) == ErrorCode::Success);

    SECTION("Format string with no arguments")
    {
        logger.Info("General", "Simple message");
        REQUIRE(test_sink->m_entries.GetSize() == 1);

        // Check that formatted message contains expected parts
        StringViewUtf8 msg(test_sink->m_entries[0]->message);
        // Should contain [Info] [General] Simple message
        REQUIRE(msg.GetSize() > 0);
    }

    SECTION("Format string with arguments")
    {
        logger.Info("General", "Value: {}", 42);
        REQUIRE(test_sink->m_entries.GetSize() == 1);
    }

    SECTION("A string literal as an argument")
    {
        logger.Info("General", "Hello {}, {}", "world", "again");
        REQUIRE(test_sink->m_entries.GetSize() == 1);
        REQUIRE(Contains(StringViewUtf8(test_sink->m_entries[0]->message), "Hello world, again"));
    }

    SECTION("Output format contains timestamp, level, category, and message")
    {
        logger.Info("General", "Test message");

        StringViewUtf8 msg(test_sink->m_entries[0]->message);
        std::string_view sv(msg.GetData(), msg.GetSize());

        // Should start with [
        REQUIRE(sv[0] == '[');
        // Should contain [Info]
        REQUIRE(sv.find("[Info]") != std::string_view::npos);
        // Should contain [General]
        REQUIRE(sv.find("[General]") != std::string_view::npos);
        // Should contain the message
        REQUIRE(sv.find("Test message") != std::string_view::npos);
    }
}

/*************************************************************************************************/
/** Fatal behavior tests *************************************************************************/
/*************************************************************************************************/

TEST_CASE("Fatal behavior", "[Logging]")
{
    const ScopedContractViolationsThrow violations_throw;
    Logger logger;
    auto sink = MakeShared<LogSink, TestSink>(nullptr);
    auto* test_sink = static_cast<TestSink*>(sink.Get());
    REQUIRE(logger.AddSink(sink) == ErrorCode::Success);

    SECTION("Fatal ends the program through the contract violation handler")
    {
        bool caught = false;
        try
        {
            logger.Fatal("General", "Fatal error!");
        }
        catch (const ContractViolated&)
        {
            caught = true;
        }
        REQUIRE(caught);
    }

    SECTION("Fatal flushes sinks before ending the program")
    {
        try
        {
            logger.Fatal("General", "Fatal error!");
        }
        catch (const ContractViolated&)
        {
        }
        REQUIRE(test_sink->m_flush_count >= 1);
    }

    SECTION("Fatal message is written to sinks before ending the program")
    {
        try
        {
            logger.Fatal("General", "Critical failure");
        }
        catch (const ContractViolated&)
        {
        }
        REQUIRE(test_sink->m_entries.GetSize() == 1);
        REQUIRE(test_sink->m_entries[0]->level == LogLevel::Fatal);
    }

    SECTION("An installed handler runs instead of the default")
    {
        g_fatal_handler_called = false;
        const ScopedFatalHandler scoped(&RecordFatal);

        REQUIRE_NOTHROW(logger.Fatal("General", "Critical failure"));
        REQUIRE(g_fatal_handler_called);
        CHECK(g_fatal_handler_category == "General");
        CHECK(g_fatal_handler_message == "Critical failure");
        CHECK(test_sink->m_flush_count >= 1);
    }

    SECTION("A formatted fatal message reaches the handler")
    {
        g_fatal_handler_called = false;
        const ScopedFatalHandler scoped(&RecordFatal);

        REQUIRE_NOTHROW(logger.Fatal("General", "code {}", 42));
        REQUIRE(g_fatal_handler_called);
        CHECK(g_fatal_handler_message == "code 42");
    }

    SECTION("Passing nullptr restores the default")
    {
        {
            const ScopedFatalHandler scoped(&RecordFatal);
        }
        REQUIRE_CONTRACT_VIOLATION(logger.Fatal("General", "Fatal error!"));
    }
}

/*************************************************************************************************/
/** Multiple sinks tests *************************************************************************/
/*************************************************************************************************/

TEST_CASE("Multiple sinks", "[Logging]")
{
    Logger logger;

    auto sink1 = MakeShared<LogSink, TestSink>(nullptr);
    auto sink2 = MakeShared<LogSink, TestSink>(nullptr);
    auto* test_sink1 = static_cast<TestSink*>(sink1.Get());
    auto* test_sink2 = static_cast<TestSink*>(sink2.Get());

    REQUIRE(logger.AddSink(sink1) == ErrorCode::Success);
    REQUIRE(logger.AddSink(sink2) == ErrorCode::Success);

    logger.Info("General", "Broadcast message");

    REQUIRE(test_sink1->m_entries.GetSize() == 1);
    REQUIRE(test_sink2->m_entries.GetSize() == 1);
}

/*************************************************************************************************/
/** Sink removal tests ***************************************************************************/
/*************************************************************************************************/

TEST_CASE("Remove sink", "[Logging]")
{
    Logger logger;
    auto sink1 = MakeShared<LogSink, TestSink>(nullptr);
    auto sink2 = MakeShared<LogSink, TestSink>(nullptr);
    auto* test_sink1 = static_cast<TestSink*>(sink1.Get());
    auto* test_sink2 = static_cast<TestSink*>(sink2.Get());

    REQUIRE(logger.AddSink(sink1) == ErrorCode::Success);
    REQUIRE(logger.AddSink(sink2) == ErrorCode::Success);

    logger.RemoveSink(sink1);
    logger.Info("General", "After removal");

    REQUIRE(test_sink1->m_entries.GetSize() == 0);
    REQUIRE(test_sink2->m_entries.GetSize() == 1);
}

/*************************************************************************************************/
/** Pattern tests ********************************************************************************/
/*************************************************************************************************/

TEST_CASE("Pattern", "[Logging]")
{
    Logger logger;
    auto sink = MakeShared<LogSink, TestSink>(nullptr);
    auto* test_sink = static_cast<TestSink*>(sink.Get());
    REQUIRE(logger.AddSink(sink) == ErrorCode::Success);

    SECTION("Default pattern")
    {
        StringViewUtf8 pattern = logger.GetPattern();
        std::string_view sv(pattern.GetData(), pattern.GetSize());
        REQUIRE(sv.find("<date>") != std::string_view::npos);
        REQUIRE(sv.find("<time>") != std::string_view::npos);
        REQUIRE(sv.find("<level>") != std::string_view::npos);
        REQUIRE(sv.find("<category>") != std::string_view::npos);
        REQUIRE(sv.find("<message>") != std::string_view::npos);
    }

    SECTION("SetPattern changes output format")
    {
        REQUIRE(logger.SetPattern("<level>: <message>\n") == ErrorCode::Success);
        logger.Info("General", "Hello");

        StringViewUtf8 result(test_sink->m_entries[0]->message);
        std::string_view sv(result.GetData(), result.GetSize());
        REQUIRE(sv == "Info: Hello\n");
    }

    SECTION("GetPattern returns current pattern")
    {
        REQUIRE(logger.SetPattern("<message>\n") == ErrorCode::Success);
        StringViewUtf8 pattern = logger.GetPattern();
        std::string_view sv(pattern.GetData(), pattern.GetSize());
        REQUIRE(sv == "<message>\n");
    }
}

/*************************************************************************************************/
/** Global log level tests ***********************************************************************/
/*************************************************************************************************/

TEST_CASE("Global log level filtering", "[Logging]")
{
    Logger logger;
    auto sink = MakeShared<LogSink, TestSink>(nullptr);
    auto* test_sink = static_cast<TestSink*>(sink.Get());
    REQUIRE(logger.AddSink(sink) == ErrorCode::Success);

    SECTION("Default log level is Info")
    {
        REQUIRE(logger.RegisterCategory("Test", LogLevel::Verbose) == ErrorCode::Success);

        logger.Verbose("Test", "msg");
        logger.Info("Test", "msg");

        REQUIRE(test_sink->m_entries.GetSize() == 1);
        REQUIRE(test_sink->m_entries[0]->level == LogLevel::Info);
    }

    SECTION("SetLogLevel filters below global level")
    {
        logger.SetLogLevel(LogLevel::Warning);
        REQUIRE(logger.RegisterCategory("Test", LogLevel::Verbose) == ErrorCode::Success);

        logger.Verbose("Test", "msg");
        logger.Info("Test", "msg");
        logger.Warning("Test", "msg");
        logger.Error("Test", "msg");

        REQUIRE(test_sink->m_entries.GetSize() == 2);
        REQUIRE(test_sink->m_entries[0]->level == LogLevel::Warning);
        REQUIRE(test_sink->m_entries[1]->level == LogLevel::Error);
    }

    SECTION("Global level Off disables all logging")
    {
        logger.SetLogLevel(LogLevel::Off);

        logger.Info("General", "msg");
        logger.Warning("General", "msg");
        logger.Error("General", "msg");

        REQUIRE(test_sink->m_entries.GetSize() == 0);
    }
}

/*************************************************************************************************/
/** Global logger tests **************************************************************************/
/*************************************************************************************************/

TEST_CASE("Global logger", "[Logging]")
{
    SECTION("GetLogger returns the same logger every time without calling SetLogger")
    {
        REQUIRE(&GetLogger() == &GetLogger());
    }

    SECTION("Default logger supports logging")
    {
        REQUIRE_NOTHROW(GetLogger().Info("General", "Default logger works"));
    }

    SECTION("SetLogger replaces the global logger")
    {
        Logger custom_logger;
        REQUIRE(custom_logger.RegisterCategory("Custom", LogLevel::Info) == ErrorCode::Success);

        SetLogger(&custom_logger);
        REQUIRE(GetLogger().IsCategoryRegistered("Custom"));
        SetLogger(nullptr);
    }

    SECTION("SetLogger with nullptr restores the default logger")
    {
        Logger custom_logger;
        REQUIRE(custom_logger.RegisterCategory("Temporary", LogLevel::Info) == ErrorCode::Success);

        SetLogger(&custom_logger);
        REQUIRE(GetLogger().IsCategoryRegistered("Temporary"));

        SetLogger(nullptr);
        REQUIRE(&GetLogger() != &custom_logger);
        REQUIRE_FALSE(GetLogger().IsCategoryRegistered("Temporary"));
    }
}

/*************************************************************************************************/
/** Unregistered category tests ******************************************************************/
/*************************************************************************************************/

TEST_CASE("Message larger than 2048 bytes", "[Logging]")
{
    Logger logger;
    REQUIRE(logger.SetPattern("<message>\n") == ErrorCode::Success);
    auto sink = MakeShared<LogSink, TestSink>(nullptr);
    auto* test_sink = static_cast<TestSink*>(sink.Get());
    REQUIRE(logger.AddSink(sink) == ErrorCode::Success);

    SECTION("A message that does not fit is cut off and ends with ...")
    {
        constexpr u64 k_large_size = Logger::k_max_message_size + 1000;
        char8 raw[k_large_size];
        memset(raw, 'A', k_large_size);
        const StringViewUtf8 large_msg(raw, k_large_size);

        logger.Info("General", "{}", large_msg);

        REQUIRE(test_sink->m_entries.GetSize() == 1);
        const StringViewUtf8 result(test_sink->m_entries[0]->message);
        REQUIRE(result.GetSize() == Logger::k_max_message_size);
        for (u64 i = 0; i < Logger::k_max_message_size - 3; ++i)
        {
            REQUIRE(result.GetUnchecked(i) == 'A');
        }
        REQUIRE(EndsWith(result, "..."));
    }

    SECTION("A message one code unit short of the limit is written whole")
    {
        constexpr u64 k_exact_size = Logger::k_max_message_size - 1;
        char8 raw[k_exact_size];
        memset(raw, 'B', k_exact_size);
        const StringViewUtf8 exact_msg(raw, k_exact_size);

        logger.Info("General", "{}", exact_msg);

        REQUIRE(test_sink->m_entries.GetSize() == 1);
        const StringViewUtf8 result(test_sink->m_entries[0]->message);
        REQUIRE(result.GetSize() == Logger::k_max_message_size);
        for (u64 i = 0; i < k_exact_size; ++i)
        {
            REQUIRE(result.GetUnchecked(i) == 'B');
        }
        REQUIRE(result.GetUnchecked(k_exact_size) == '\n');
    }

    SECTION("Text before a long argument is kept")
    {
        constexpr u64 k_large_size = 3000;
        char8 raw[k_large_size];
        memset(raw, 'C', k_large_size);
        const StringUtf8 large_str = StringUtf8::Create(raw, k_large_size).GetValue();

        logger.Info("General", "msg: {}", large_str);

        REQUIRE(test_sink->m_entries.GetSize() == 1);
        const StringViewUtf8 result(test_sink->m_entries[0]->message);
        REQUIRE(result.GetSize() == Logger::k_max_message_size);
        REQUIRE(StartsWith(result, "msg: "));
        for (u64 i = 5; i < Logger::k_max_message_size - 3; ++i)
        {
            REQUIRE(result.GetUnchecked(i) == 'C');
        }
        REQUIRE(EndsWith(result, "..."));
    }

    SECTION("The cut does not split a code point")
    {
        // U+00E9 is two bytes, so a cut at an odd position would land inside one.
        StringUtf8 accents;
        for (u64 i = 0; i < Logger::k_max_message_size; ++i)
        {
            REQUIRE(accents.Append("\xC3\xA9") == ErrorCode::Success);
        }

        logger.Info("General", "{}", accents);

        REQUIRE(test_sink->m_entries.GetSize() == 1);
        // The cut backs off one code unit to the start of an accent, which leaves room for the pattern's newline.
        const StringViewUtf8 result(test_sink->m_entries[0]->message);
        REQUIRE(result.GetSize() == Logger::k_max_message_size);
        REQUIRE(EndsWith(result, "...\n"));
        REQUIRE(IsWellFormed(result));
    }

    SECTION("A formatter that reports no room of its own leaves a short message as it is")
    {
        logger.Info("General", "before {} after", RunsOutOfRoom{});

        REQUIRE(test_sink->m_entries.GetSize() == 1);
        REQUIRE(test_sink->m_entries[0]->message == "before part\n");
    }
}

TEST_CASE("Unregistered category still logs", "[Logging]")
{
    Logger logger;
    logger.SetLogLevel(LogLevel::Verbose);
    auto sink = MakeShared<LogSink, TestSink>(nullptr);
    auto* test_sink = static_cast<TestSink*>(sink.Get());
    REQUIRE(logger.AddSink(sink) == ErrorCode::Success);

    SECTION("Message is written instead of dropped")
    {
        logger.Info("NonExistent", "Should still arrive");
        REQUIRE(test_sink->m_entries.GetSize() == 1);
        REQUIRE(test_sink->m_entries[0]->level == LogLevel::Info);
        REQUIRE(test_sink->m_entries[0]->category == "NonExistent");
    }

    SECTION("Every level below the logger's own level is written")
    {
        logger.Verbose("NonExistent", "msg");
        logger.Info("NonExistent", "msg");
        logger.Warning("NonExistent", "msg");
        logger.Error("NonExistent", "msg");
        REQUIRE(test_sink->m_entries.GetSize() == 4);
    }

    SECTION("The logger's own level still gates it")
    {
        logger.SetLogLevel(LogLevel::Warning);
        logger.Info("NonExistent", "Below the logger level");
        REQUIRE(test_sink->m_entries.GetSize() == 0);
    }

    SECTION("Log with registered category does not throw")
    {
        REQUIRE_NOTHROW(logger.Info("General", "Should not throw"));
    }
}

namespace
{
struct ContractViolationThrown
{
};

void ThrowContractViolation(const char*)
{
    throw ContractViolationThrown{};
}

struct ScopedThrowingContractHandler
{
    ScopedThrowingContractHandler() { SetContractViolationHandler(&ThrowContractViolation); }
    ~ScopedThrowingContractHandler() { SetContractViolationHandler(nullptr); }
};

struct ScopedLogger
{
    explicit ScopedLogger(Logger* logger) { SetLogger(logger); }
    ~ScopedLogger() { SetLogger(nullptr); }
};

u64 g_checked_size = 4;

void FailContractCheck()
{
    OPAL_VERIFY(g_checked_size < 2, "Logged violation");
}
}  // namespace

TEST_CASE("A failed contract check is written to the logger", "[Logging]")
{
    Logger logger;
    auto sink = MakeShared<LogSink, TestSink>(nullptr);
    auto* test_sink = static_cast<TestSink*>(sink.Get());
    const ScopedLogger scoped_logger(&logger);
    const ScopedThrowingContractHandler handler;

    SECTION("As errors in the Contract category, flushed")
    {
        REQUIRE(logger.AddSink(sink) == ErrorCode::Success);
        REQUIRE(logger.SetPattern("<message>") == ErrorCode::Success);
        REQUIRE_THROWS_AS(FailContractCheck(), ContractViolationThrown);
        REQUIRE(test_sink->m_entries.GetSize() >= 4);
        REQUIRE(test_sink->m_entries[0]->message == "Opal contract violation: Logged violation");
        REQUIRE(test_sink->m_entries[1]->message == "  condition: g_checked_size < 2");
        for (const TestSink::Entry& entry : test_sink->m_entries)
        {
            REQUIRE(entry.level == LogLevel::Error);
            REQUIRE(entry.category == "Contract");
        }
        REQUIRE(test_sink->m_flush_count >= 4);
    }
    SECTION("Whatever level the logger is set to")
    {
        REQUIRE(logger.AddSink(sink) == ErrorCode::Success);
        logger.SetLogLevel(LogLevel::Off);
        REQUIRE_THROWS_AS(FailContractCheck(), ContractViolationThrown);
        REQUIRE(test_sink->m_entries.GetSize() >= 4);
    }
    SECTION("Whatever level the category is set to")
    {
        REQUIRE(logger.AddSink(sink) == ErrorCode::Success);
        REQUIRE(logger.RegisterCategory("Contract", LogLevel::Off) == ErrorCode::Success);
        REQUIRE_THROWS_AS(FailContractCheck(), ContractViolationThrown);
        REQUIRE(test_sink->m_entries.GetSize() >= 4);
    }
    SECTION("A logger with no sink still lets the check end the program")
    {
        REQUIRE_THROWS_AS(FailContractCheck(), ContractViolationThrown);
        REQUIRE(test_sink->m_entries.IsEmpty());
    }
}
