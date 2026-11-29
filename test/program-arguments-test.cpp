#include "test-helpers.h"

#include "opal/logging.h"
#include "opal/program-arguments.h"

using namespace Opal;

TEST_CASE("Request help and version", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    SECTION("Help requested")
    {
        const char* arguments[] = {"program-name", "help"};
        ProgramArgumentsBuilder builder;
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::HelpRequested);
    }
    SECTION("Help requested with -- prefix")
    {
        const char* arguments[] = {"program-name", "--help"};
        ProgramArgumentsBuilder builder;
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::HelpRequested);
    }
    SECTION("Version requested")
    {
        const char* arguments[] = {"program-name", "version"};
        ProgramArgumentsBuilder builder;
        builder.SetVersion(1, 2, 3);
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::VersionRequested);
    }
    SECTION("Version requested with -- prefix")
    {
        const char* arguments[] = {"program-name", "--version"};
        ProgramArgumentsBuilder builder;
        builder.SetVersion(1, 2, 3);
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::VersionRequested);
    }
}

TEST_CASE("Program arguments", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    SECTION("Loading of valid arguments")
    {
        i32 test_i32 = 0;
        u32 test_u32 = 0;
        StringUtf8 test_str;
        bool test_bool = false;

        ProgramArgumentsBuilder builder;
        builder.AddArgument("test_i32", "Test argument", Ref{test_i32}, false);
        builder.AddArgument("test_u32", "Test argument", Ref{test_u32}, false);
        builder.AddArgument("test_str", "Test argument", Ref{test_str}, false);
        builder.AddArgument("test_bool", "Test argument", Ref{test_bool}, false);

        // clang-format off
        const char* arguments[] = {
            "program-name",
            "test_i32=-5",
            "test_u32=6",
            "test_str=\"Hello there\"",
            "test_bool",
        };
        // clang-format on

        REQUIRE(builder.Build(arguments, 5) == ProgramArgumentsResult::Success);
        REQUIRE(test_i32 == -5);
        REQUIRE(test_u32 == 6);
        REQUIRE(test_str == "Hello there");
        REQUIRE(test_bool == true);
    }
    SECTION("Loading of enum argument")
    {
        enum class CppStandard
        {
            Cpp11,
            Cpp14,
            Cpp17
        };

        CppStandard standard = CppStandard::Cpp11;
        ProgramArgumentsBuilder builder;
        builder.AddArgument("standard", "Standard argument", Ref{standard}, false,
                            HashMap<StringUtf8, CppStandard>::Create(
                                {{"c++11", CppStandard::Cpp11}, {"c++14", CppStandard::Cpp14}, {"c++17", CppStandard::Cpp17}})
                                .GetValue());
        const char* arguments[] = {"program-name", "standard=c++14"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(standard == CppStandard::Cpp14);
    }
    SECTION("Optional argument missing")
    {
        bool test_bool = false;
        ProgramArgumentsBuilder builder;
        builder.AddArgument("test_bool", "Test argument", Ref{test_bool}, true);

        const char* arguments[] = {
            "program-name",
        };

        REQUIRE(builder.Build(arguments, 1) == ProgramArgumentsResult::Success);
        REQUIRE(test_bool == false);
    }
    SECTION("Required argument missing")
    {
        bool test_bool = false;
        ProgramArgumentsBuilder builder;
        builder.AddArgument("test_bool", "Test argument", Ref{test_bool}, false);

        const char* arguments[] = {
            "program-name",
        };

        REQUIRE(builder.Build(arguments, 1) == ProgramArgumentsResult::InvalidArgument);
        REQUIRE(test_bool == false);
    }

    SetLogger(nullptr);
}

TEST_CASE("AddArgument validation", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    SECTION("Empty name is a contract violation")
    {
        bool value = false;
        ProgramArgumentsBuilder builder;
        REQUIRE_CONTRACT_VIOLATION(builder.AddArgument("", "Valid description", Ref{value}, false));
    }
    SECTION("Empty description is a contract violation")
    {
        bool value = false;
        ProgramArgumentsBuilder builder;
        REQUIRE_CONTRACT_VIOLATION(builder.AddArgument("name", "", Ref{value}, false));
    }

    SetLogger(nullptr);
}

TEST_CASE("String argument with possible values", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    SECTION("Valid value accepted")
    {
        StringUtf8 mode;
        ProgramArgumentsBuilder builder;
        DynamicArray<StringUtf8> possible_values;
        REQUIRE(possible_values.PushBack("debug") == ErrorCode::Success);
        REQUIRE(possible_values.PushBack("release") == ErrorCode::Success);
        builder.AddArgument("mode", "Build mode", Ref{mode}, false, std::move(possible_values));

        const char* arguments[] = {"program-name", "mode=release"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(mode == "release");
    }
    SECTION("Invalid value is reported")
    {
        StringUtf8 mode;
        ProgramArgumentsBuilder builder;
        DynamicArray<StringUtf8> possible_values;
        REQUIRE(possible_values.PushBack("debug") == ErrorCode::Success);
        REQUIRE(possible_values.PushBack("release") == ErrorCode::Success);
        builder.AddArgument("mode", "Build mode", Ref{mode}, false, std::move(possible_values));

        const char* arguments[] = {"program-name", "mode=profile"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::InvalidArgument);
    }

    SetLogger(nullptr);
}

TEST_CASE("String argument with possible value mappings", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    SECTION("Valid mapping accepted")
    {
        StringUtf8 output_path;
        ProgramArgumentsBuilder builder;
        HashMap<StringUtf8, StringUtf8> mappings =
            HashMap<StringUtf8, StringUtf8>::Create({{"home", "/home/user"}, {"tmp", "/tmp"}}).GetValue();
        builder.AddArgument("output", "Output path", Ref{output_path}, false, std::move(mappings));

        const char* arguments[] = {"program-name", "output=home"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(output_path == "/home/user");
    }
    SECTION("Invalid mapping key is reported")
    {
        StringUtf8 output_path;
        ProgramArgumentsBuilder builder;
        HashMap<StringUtf8, StringUtf8> mappings =
            HashMap<StringUtf8, StringUtf8>::Create({{"home", "/home/user"}, {"tmp", "/tmp"}}).GetValue();
        builder.AddArgument("output", "Output path", Ref{output_path}, false, std::move(mappings));

        const char* arguments[] = {"program-name", "output=invalid"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::InvalidArgument);
    }

    SetLogger(nullptr);
}

TEST_CASE("String argument with both possible values and mappings is a contract violation", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    StringUtf8 value;
    ProgramArgumentsBuilder builder;
    DynamicArray<StringUtf8> possible_values;
    REQUIRE(possible_values.PushBack("a") == ErrorCode::Success);
    HashMap<StringUtf8, StringUtf8> mappings = HashMap<StringUtf8, StringUtf8>::Create({{"b", "c"}}).GetValue();
    REQUIRE_CONTRACT_VIOLATION(
        (MakeScoped<Impl::TypedProgramArgumentDefinition<StringUtf8>>(GetDefaultAllocator(), Ref{value}, StringUtf8("name"),
                                                                      StringUtf8("desc"), false, std::move(possible_values),
                                                                      std::move(mappings))));

    SetLogger(nullptr);
}

TEST_CASE("Integer argument types", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    SECTION("i64 argument")
    {
        i64 value = 0;
        ProgramArgumentsBuilder builder;
        builder.AddArgument("val", "A 64-bit integer", Ref{value}, false);

        const char* arguments[] = {"program-name", "val=9999999999"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(value == 9999999999LL);
    }
    SECTION("u64 argument")
    {
        u64 value = 0;
        ProgramArgumentsBuilder builder;
        builder.AddArgument("val", "A 64-bit unsigned integer", Ref{value}, false);

        const char* arguments[] = {"program-name", "val=18446744073709551615"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(value == 18446744073709551615ULL);
    }
    SECTION("Integer with possible values")
    {
        i32 value = 0;
        ProgramArgumentsBuilder builder;
        DynamicArray<i32> possible_values;
        REQUIRE(possible_values.PushBack(1) == ErrorCode::Success);
        REQUIRE(possible_values.PushBack(2) == ErrorCode::Success);
        REQUIRE(possible_values.PushBack(3) == ErrorCode::Success);
        builder.AddArgument("val", "An integer with constraints", Ref{value}, false, std::move(possible_values));

        const char* arguments[] = {"program-name", "val=2"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(value == 2);
    }
    SECTION("Integer outside the possible values is rejected")
    {
        i32 value = 0;
        ProgramArgumentsBuilder builder;
        DynamicArray<i32> possible_values;
        REQUIRE(possible_values.PushBack(1) == ErrorCode::Success);
        REQUIRE(possible_values.PushBack(2) == ErrorCode::Success);
        REQUIRE(possible_values.PushBack(3) == ErrorCode::Success);
        builder.AddArgument("val", "An integer with constraints", Ref{value}, false, std::move(possible_values));

        const char* arguments[] = {"program-name", "val=7"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::InvalidArgument);
    }
    SECTION("Integer read through a mapping")
    {
        // The builder's mapping overload is constrained to enums and strings, so an integral definition carrying a mapping can
        // only be built directly. Its constructor already rejects having both a mapping and a list, so it clearly expects one.
        i32 value = 0;
        HashMap<StringUtf8, i32> mappings = HashMap<StringUtf8, i32>::Create({{"low", 1}, {"high", 9}}).GetValue();
        auto definition = MakeScoped<Impl::TypedProgramArgumentDefinition<i32>>(GetDefaultAllocator(), Ref{value}, StringUtf8("val"),
                                                                                StringUtf8("desc"), false, DynamicArray<i32>(),
                                                                                std::move(mappings));
        REQUIRE(definition->SetValue(StringUtf8("high")) == ErrorCode::Success);
        REQUIRE(value == 9);
        REQUIRE(definition->SetValue(StringUtf8("middle")) == ErrorCode::InvalidArgument);
    }

    SetLogger(nullptr);
}

TEST_CASE("Integer argument with both possible values and mappings is a contract violation", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    i32 value = 0;
    DynamicArray<i32> possible_values;
    REQUIRE(possible_values.PushBack(1) == ErrorCode::Success);
    HashMap<StringUtf8, i32> mappings = HashMap<StringUtf8, i32>::Create({{"one", 1}}).GetValue();
    REQUIRE_CONTRACT_VIOLATION(
        (MakeScoped<Impl::TypedProgramArgumentDefinition<i32>>(GetDefaultAllocator(), Ref{value}, StringUtf8("val"), StringUtf8("desc"),
                                                               false, std::move(possible_values), std::move(mappings))));

    SetLogger(nullptr);
}

TEST_CASE("Enum argument validation", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    enum class Color
    {
        Red,
        Green,
        Blue
    };

    SECTION("Enum with invalid mapping key is reported")
    {
        Color color = Color::Red;
        ProgramArgumentsBuilder builder;
        builder.AddArgument(
            "color", "A color", Ref{color}, false,
            HashMap<StringUtf8, Color>::Create({{"red", Color::Red}, {"green", Color::Green}, {"blue", Color::Blue}}).GetValue());

        const char* arguments[] = {"program-name", "color=yellow"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::InvalidArgument);
    }
    SECTION("Enum without mappings is a contract violation")
    {
        Color color = Color::Red;
        REQUIRE_CONTRACT_VIOLATION(
            (MakeScoped<Impl::TypedProgramArgumentDefinition<Color>>(GetDefaultAllocator(), Ref{color}, StringUtf8("color"),
                                                                     StringUtf8("A color"), false, DynamicArray<Color>{},
                                                                     HashMap<StringUtf8, Color>({}))));
    }

    SetLogger(nullptr);
}

TEST_CASE("String argument without quotes", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    StringUtf8 value;
    ProgramArgumentsBuilder builder;
    builder.AddArgument("name", "A name", Ref{value}, false);

    const char* arguments[] = {"program-name", "name=hello"};
    REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
    REQUIRE(value == "hello");

    SetLogger(nullptr);
}

TEST_CASE("Multiple optional arguments partially provided", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    bool flag_a = false;
    bool flag_b = false;
    StringUtf8 opt_str;
    i32 opt_int = 0;

    ProgramArgumentsBuilder builder;
    builder.AddArgument("flag_a", "Flag A", Ref{flag_a}, true);
    builder.AddArgument("flag_b", "Flag B", Ref{flag_b}, true);
    builder.AddArgument("opt_str", "Optional string", Ref{opt_str}, true);
    builder.AddArgument("opt_int", "Optional integer", Ref{opt_int}, true);

    const char* arguments[] = {"program-name", "flag_a", "opt_int=42"};
    REQUIRE(builder.Build(arguments, 3) == ProgramArgumentsResult::Success);
    REQUIRE(flag_a == true);
    REQUIRE(flag_b == false);
    REQUIRE(opt_str.IsEmpty());
    REQUIRE(opt_int == 42);

    SetLogger(nullptr);
}

TEST_CASE("DynamicArray<i32> argument", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    SECTION("Basic comma-separated values")
    {
        DynamicArray<i32> values;
        ProgramArgumentsBuilder builder;
        builder.AddArgument("vals", "Integer values", Ref{values}, false);

        const char* arguments[] = {"program-name", "vals=1,2,3"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(values.GetSize() == 3);
        REQUIRE(*values[0] == 1);
        REQUIRE(*values[1] == 2);
        REQUIRE(*values[2] == 3);
    }
    SECTION("With possible values - valid")
    {
        DynamicArray<i32> values;
        ProgramArgumentsBuilder builder;
        DynamicArray<i32> possible_values;
        REQUIRE(possible_values.PushBack(1) == ErrorCode::Success);
        REQUIRE(possible_values.PushBack(2) == ErrorCode::Success);
        REQUIRE(possible_values.PushBack(3) == ErrorCode::Success);
        builder.AddArgument("vals", "Integer values", Ref{values}, false, std::move(possible_values));

        const char* arguments[] = {"program-name", "vals=1,3"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(values.GetSize() == 2);
        REQUIRE(*values[0] == 1);
        REQUIRE(*values[1] == 3);
    }
    SECTION("With possible values - invalid")
    {
        DynamicArray<i32> values;
        ProgramArgumentsBuilder builder;
        DynamicArray<i32> possible_values;
        REQUIRE(possible_values.PushBack(1) == ErrorCode::Success);
        REQUIRE(possible_values.PushBack(2) == ErrorCode::Success);
        builder.AddArgument("vals", "Integer values", Ref{values}, false, std::move(possible_values));

        const char* arguments[] = {"program-name", "vals=1,5"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::InvalidArgument);
    }

    SetLogger(nullptr);
}

TEST_CASE("DynamicArray<u64> argument", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    DynamicArray<u64> values;
    ProgramArgumentsBuilder builder;
    builder.AddArgument("vals", "Unsigned 64-bit values", Ref{values}, false);

    const char* arguments[] = {"program-name", "vals=100,200,300"};
    REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
    REQUIRE(values.GetSize() == 3);
    REQUIRE(*values[0] == 100);
    REQUIRE(*values[1] == 200);
    REQUIRE(*values[2] == 300);

    SetLogger(nullptr);
}

TEST_CASE("DynamicArray<StringUtf8> argument", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    SECTION("Basic comma-separated values")
    {
        DynamicArray<StringUtf8> values;
        ProgramArgumentsBuilder builder;
        builder.AddArgument("names", "Name values", Ref{values}, false);

        const char* arguments[] = {"program-name", "names=hello,world"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(values.GetSize() == 2);
        REQUIRE(*values[0] == "hello");
        REQUIRE(*values[1] == "world");
    }
    SECTION("With quotes")
    {
        DynamicArray<StringUtf8> values;
        ProgramArgumentsBuilder builder;
        builder.AddArgument("names", "Name values", Ref{values}, false);

        const char* arguments[] = {"program-name", "names=\"hello,world\""};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(values.GetSize() == 2);
        REQUIRE(*values[0] == "hello");
        REQUIRE(*values[1] == "world");
    }
    SECTION("With possible values - valid")
    {
        DynamicArray<StringUtf8> values;
        ProgramArgumentsBuilder builder;
        DynamicArray<StringUtf8> possible_values;
        REQUIRE(possible_values.PushBack("foo") == ErrorCode::Success);
        REQUIRE(possible_values.PushBack("bar") == ErrorCode::Success);
        builder.AddArgument("names", "Name values", Ref{values}, false, std::move(possible_values));

        const char* arguments[] = {"program-name", "names=foo,bar"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(values.GetSize() == 2);
        REQUIRE(*values[0] == "foo");
        REQUIRE(*values[1] == "bar");
    }
    SECTION("With possible values - invalid")
    {
        DynamicArray<StringUtf8> values;
        ProgramArgumentsBuilder builder;
        DynamicArray<StringUtf8> possible_values;
        REQUIRE(possible_values.PushBack("foo") == ErrorCode::Success);
        REQUIRE(possible_values.PushBack("bar") == ErrorCode::Success);
        builder.AddArgument("names", "Name values", Ref{values}, false, std::move(possible_values));

        const char* arguments[] = {"program-name", "names=foo,baz"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::InvalidArgument);
    }
    SECTION("With mappings - valid")
    {
        DynamicArray<StringUtf8> values;
        ProgramArgumentsBuilder builder;
        HashMap<StringUtf8, StringUtf8> mappings =
            HashMap<StringUtf8, StringUtf8>::Create({{"home", "/home/user"}, {"tmp", "/tmp"}}).GetValue();
        builder.AddArgument("paths", "Path values", Ref{values}, false, std::move(mappings));

        const char* arguments[] = {"program-name", "paths=home,tmp"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(values.GetSize() == 2);
        REQUIRE(*values[0] == "/home/user");
        REQUIRE(*values[1] == "/tmp");
    }
    SECTION("With mappings - invalid")
    {
        DynamicArray<StringUtf8> values;
        ProgramArgumentsBuilder builder;
        HashMap<StringUtf8, StringUtf8> mappings =
            HashMap<StringUtf8, StringUtf8>::Create({{"home", "/home/user"}, {"tmp", "/tmp"}}).GetValue();
        builder.AddArgument("paths", "Path values", Ref{values}, false, std::move(mappings));

        const char* arguments[] = {"program-name", "paths=home,invalid"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::InvalidArgument);
    }

    SetLogger(nullptr);
}

TEST_CASE("DynamicArray<Enum> argument", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    enum class Color
    {
        Red,
        Green,
        Blue
    };

    SECTION("With mappings - valid")
    {
        DynamicArray<Color> values;
        ProgramArgumentsBuilder builder;
        HashMap<StringUtf8, Color> mappings =
            HashMap<StringUtf8, Color>::Create({{"red", Color::Red}, {"green", Color::Green}, {"blue", Color::Blue}}).GetValue();
        builder.AddArgument("colors", "Color values", Ref{values}, false, std::move(mappings));

        const char* arguments[] = {"program-name", "colors=red,blue"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::Success);
        REQUIRE(values.GetSize() == 2);
        REQUIRE(*values[0] == Color::Red);
        REQUIRE(*values[1] == Color::Blue);
    }
    SECTION("With mappings - invalid")
    {
        DynamicArray<Color> values;
        ProgramArgumentsBuilder builder;
        HashMap<StringUtf8, Color> mappings =
            HashMap<StringUtf8, Color>::Create({{"red", Color::Red}, {"green", Color::Green}, {"blue", Color::Blue}}).GetValue();
        builder.AddArgument("colors", "Color values", Ref{values}, false, std::move(mappings));

        const char* arguments[] = {"program-name", "colors=red,yellow"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::InvalidArgument);
    }

    SetLogger(nullptr);
}

TEST_CASE("DynamicArray argument with both possible values and mappings is a contract violation", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    DynamicArray<StringUtf8> values;
    DynamicArray<StringUtf8> possible_values;
    REQUIRE(possible_values.PushBack("a") == ErrorCode::Success);
    HashMap<StringUtf8, StringUtf8> mappings = HashMap<StringUtf8, StringUtf8>::Create({{"b", "c"}}).GetValue();
    REQUIRE_CONTRACT_VIOLATION(
        (MakeScoped<Impl::TypedProgramArgumentDefinition<DynamicArray<StringUtf8>>>(
            GetDefaultAllocator(), Ref{values}, StringUtf8("name"), StringUtf8("desc"), false, std::move(possible_values),
            std::move(mappings))));

    SetLogger(nullptr);
}

TEST_CASE("Optional DynamicArray argument not provided", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    DynamicArray<i32> values;
    ProgramArgumentsBuilder builder;
    builder.AddArgument("vals", "Integer values", Ref{values}, true);

    const char* arguments[] = {"program-name"};
    REQUIRE(builder.Build(arguments, 1) == ProgramArgumentsResult::Success);
    REQUIRE(values.IsEmpty());

    SetLogger(nullptr);
}

TEST_CASE("Required DynamicArray argument not provided", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    DynamicArray<i32> values;
    ProgramArgumentsBuilder builder;
    builder.AddArgument("vals", "Integer values", Ref{values}, false);

    const char* arguments[] = {"program-name"};
    REQUIRE(builder.Build(arguments, 1) == ProgramArgumentsResult::InvalidArgument);

    SetLogger(nullptr);
}

TEST_CASE("Unknown arguments are rejected unless allowed", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    bool clean = false;
    const char* arguments[] = {"program-name", "--clean", "--claen"};
    {
        ProgramArgumentsBuilder builder;
        builder.SetSilent(true).AddArgument("--clean", "Clean first", Ref{clean}, true);
        REQUIRE(builder.Build(arguments, 3) == ProgramArgumentsResult::InvalidArgument);
        REQUIRE(builder.GetError() == "unknown argument '--claen'");
    }
    {
        ProgramArgumentsBuilder builder;
        builder.SetSilent(true).AllowUnknownArguments().AddArgument("--clean", "Clean first", Ref{clean}, true);
        REQUIRE(builder.Build(arguments, 3) == ProgramArgumentsResult::Success);
        REQUIRE(builder.GetError().IsEmpty());
        REQUIRE(clean);
    }

    SetLogger(nullptr);
}

TEST_CASE("Positional arguments are collected in order", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    StringUtf8 root;
    DynamicArray<StringUtf8> targets;
    ProgramArgumentsBuilder builder;
    builder.SetSilent(true)
        .AddArgument("--root", "Project root", Ref{root}, true)
        .AddPositional("target", "Targets to build", Ref{targets}, false);

    SECTION("Values between named arguments, a bare help and one with an '=' included")
    {
        const char* arguments[] = {"program-name", "Game", "--root=/work", "help", "https://example.com/a?b=c"};
        REQUIRE(builder.Build(arguments, 5) == ProgramArgumentsResult::Success);
        REQUIRE(targets.GetSize() == 3);
        REQUIRE(*targets[0] == "Game");
        REQUIRE(*targets[1] == "help");
        REQUIRE(*targets[2] == "https://example.com/a?b=c");
        REQUIRE(root == "/work");
        REQUIRE(builder.IsProvided("target"));
    }
    SECTION("The dashed help is still reserved")
    {
        const char* arguments[] = {"program-name", "Game", "--help"};
        REQUIRE(builder.Build(arguments, 3) == ProgramArgumentsResult::HelpRequested);
    }
    SECTION("A dashed word is never a positional")
    {
        const char* arguments[] = {"program-name", "-x"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::InvalidArgument);
        REQUIRE(builder.GetError() == "unknown argument '-x'");
    }
    SECTION("A required positional must be given")
    {
        const char* arguments[] = {"program-name", "--root=/work"};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::InvalidArgument);
        REQUIRE(builder.GetError() == "required argument 'target' not provided");
    }

    SetLogger(nullptr);
}

TEST_CASE("Arguments after -- pass through untouched", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    bool verbose = false;
    DynamicArray<StringUtf8> rest;
    const char* arguments[] = {"program-name", "--verbose", "--", "--help", "--verbose", "x=y"};
    {
        ProgramArgumentsBuilder builder;
        builder.SetSilent(true).AddArgument("--verbose", "Talk more", Ref{verbose}, true).AddPassthrough("Program arguments", Ref{rest});
        REQUIRE(builder.Build(arguments, 6) == ProgramArgumentsResult::Success);
        REQUIRE(verbose);
        REQUIRE(rest.GetSize() == 3);
        REQUIRE(*rest[0] == "--help");
        REQUIRE(*rest[1] == "--verbose");
        REQUIRE(*rest[2] == "x=y");
    }
    {
        // Without a passthrough, "--" is an argument like any other.
        ProgramArgumentsBuilder builder;
        builder.SetSilent(true).AddArgument("--verbose", "Talk more", Ref{verbose}, true);
        const char* plain[] = {"program-name", "--"};
        REQUIRE(builder.Build(plain, 2) == ProgramArgumentsResult::InvalidArgument);
        REQUIRE(builder.GetError() == "unknown argument '--'");
    }

    SetLogger(nullptr);
}

TEST_CASE("Prefix arguments collect what follows the prefix", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    DynamicArray<StringUtf8> settings;
    ProgramArgumentsBuilder builder;
    builder.SetSilent(true).AddPrefixArgument("-D", "Option values", Ref{settings});

    const char* arguments[] = {"program-name", "-Dforge=true", "-Drndr::profile=fast"};
    REQUIRE(builder.Build(arguments, 3) == ProgramArgumentsResult::Success);
    REQUIRE(settings.GetSize() == 2);
    REQUIRE(*settings[0] == "forge=true");
    REQUIRE(*settings[1] == "rndr::profile=fast");
    REQUIRE(builder.IsProvided("-D"));

    const char* bare[] = {"program-name", "-D"};
    REQUIRE(builder.Build(bare, 2) == ProgramArgumentsResult::InvalidArgument);
    REQUIRE(builder.GetError() == "unknown argument '-D'");

    SetLogger(nullptr);
}

TEST_CASE("A command stops the parse and leaves its arguments to its own parser", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    bool verbose = false;
    ProgramArgumentsBuilder builder;
    builder.SetSilent(true)
        .AddArgument("--verbose", "Talk more", Ref{verbose}, true)
        .AddCommand("build", "Build things")
        .AddCommand("clean", "Remove what was built");

    SECTION("The program's arguments come before the command, the command's after it")
    {
        const char* arguments[] = {"tool", "--verbose", "build", "--jobs=4", "--help"};
        REQUIRE(builder.Build(arguments, 5) == ProgramArgumentsResult::Success);
        REQUIRE(verbose);
        REQUIRE(builder.GetCommand() == "build");
        REQUIRE(builder.GetCommandIndex() == 2);

        u32 jobs = 0;
        ProgramArgumentsBuilder command;
        command.SetSilent(true).AddArgument("--jobs", "Jobs at once", Ref{jobs}, true);
        const u32 index = builder.GetCommandIndex();
        REQUIRE(command.Build(arguments + index, 5 - index) == ProgramArgumentsResult::HelpRequested);
        REQUIRE(command.Build(arguments + index, 4 - index) == ProgramArgumentsResult::Success);
        REQUIRE(jobs == 4);
    }
    SECTION("Help before the command is the program's")
    {
        const char* dashed[] = {"tool", "--help", "build"};
        REQUIRE(builder.Build(dashed, 3) == ProgramArgumentsResult::HelpRequested);
        const char* bare[] = {"tool", "help"};
        REQUIRE(builder.Build(bare, 2) == ProgramArgumentsResult::HelpRequested);
    }
    SECTION("A command must be given, and be one of those added")
    {
        const char* misspelt[] = {"tool", "biuld"};
        REQUIRE(builder.Build(misspelt, 2) == ProgramArgumentsResult::InvalidArgument);
        REQUIRE(builder.GetError() == "unknown command 'biuld'");
        const char* missing[] = {"tool", "--verbose"};
        REQUIRE(builder.Build(missing, 2) == ProgramArgumentsResult::InvalidArgument);
        REQUIRE(builder.GetError() == "no command given");
        REQUIRE(builder.GetCommand().IsEmpty());
    }
    SECTION("The help text lists the commands")
    {
        const StringUtf8 help = builder.GetHelpText().GetValue();
        REQUIRE(Find(help, "Commands:").HasValue());
        REQUIRE(Find(help, "Remove what was built").HasValue());
    }

    SetLogger(nullptr);
}

TEST_CASE("The help text lists required and optional arguments in whatever order they were added", "[ProgramArguments]")
{
    StringUtf8 name;
    i32 jobs = 0;
    for (const bool is_required_first : {true, false})
    {
        ProgramArgumentsBuilder builder;
        if (is_required_first)
        {
            builder.AddArgument("name", "The name", Ref{name}, false).AddArgument("jobs", "How many jobs", Ref{jobs}, true);
        }
        else
        {
            builder.AddArgument("jobs", "How many jobs", Ref{jobs}, true).AddArgument("name", "The name", Ref{name}, false);
        }
        const StringUtf8 help = builder.GetHelpText().GetValue();
        REQUIRE(Find(help, "Required arguments:").HasValue());
        REQUIRE(Find(help, "Optional arguments:").HasValue());
    }
}

TEST_CASE("Arguments that do not come from main parse the same way", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    bool clean = false;
    DynamicArray<StringUtf8> targets;
    ProgramArgumentsBuilder builder;
    builder.SetSilent(true).AddArgument("--clean", "Clean first", Ref{clean}, true).AddPositional("target", "Targets", Ref{targets}, true);
    const StringViewUtf8 arguments[] = {"--clean", "Game"};
    REQUIRE(builder.Build("tool build", ArrayView<const StringViewUtf8>(arguments)) == ProgramArgumentsResult::Success);
    REQUIRE(clean);
    REQUIRE(targets.GetSize() == 1);
    REQUIRE(*targets[0] == "Game");

    ProgramArgumentsBuilder commands;
    commands.SetSilent(true).AddCommand("build", "Build things");
    const StringViewUtf8 command[] = {"build", "--clean"};
    REQUIRE(commands.Build("tool", ArrayView<const StringViewUtf8>(command)) == ProgramArgumentsResult::Success);
    REQUIRE(commands.GetCommandIndex() == 0);

    SetLogger(nullptr);
}

TEST_CASE("Flags take true or false, and a value error names the allowed values", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    bool clean = true;
    StringUtf8 config;
    ProgramArgumentsBuilder builder;
    builder.SetSilent(true)
        .AddArgument("--clean", "Clean first", Ref{clean}, true)
        .AddArgument("--config", "Build type", Ref{config}, true, DynamicArray<StringUtf8>::Create({"Debug", "Release"}).GetValue());

    const char* off[] = {"program-name", "--clean=false"};
    REQUIRE(builder.Build(off, 2) == ProgramArgumentsResult::Success);
    REQUIRE_FALSE(clean);
    REQUIRE(builder.IsProvided("--clean"));
    REQUIRE_FALSE(builder.IsProvided("--config"));

    const char* garbled[] = {"program-name", "--clean=no"};
    REQUIRE(builder.Build(garbled, 2) == ProgramArgumentsResult::InvalidArgument);
    REQUIRE(builder.GetError() == "value 'no' is not valid for argument '--clean'");

    const char* unknown_config[] = {"program-name", "--config=Profile"};
    REQUIRE(builder.Build(unknown_config, 2) == ProgramArgumentsResult::InvalidArgument);
    REQUIRE(builder.GetError() == "value 'Profile' is not valid for argument '--config'; allowed values: Debug, Release");

    SetLogger(nullptr);
}

TEST_CASE("The help text lists every kind of argument", "[ProgramArguments]")
{
    bool clean = false;
    DynamicArray<StringUtf8> targets;
    DynamicArray<StringUtf8> settings;
    DynamicArray<StringUtf8> rest;
    ProgramArgumentsBuilder builder;
    builder.AddProgramDescription("Builds things")
        .AddArgument("--clean", "Clean first", Ref{clean}, true)
        .AddPositional("target", "Targets to build", Ref{targets}, true)
        .AddPrefixArgument("-D", "Option values", Ref{settings})
        .AddPassthrough("Program arguments", Ref{rest});
    const StringUtf8 help = builder.GetHelpText().GetValue();
    REQUIRE(Find(help, "Builds things").HasValue());
    REQUIRE(Find(help, "--clean").HasValue());
    REQUIRE(Find(help, "<target>...").HasValue());
    REQUIRE(Find(help, "-D...").HasValue());
    REQUIRE(Find(help, "-- <argument>...").HasValue());
}

TEST_CASE("Integer arguments take whole numbers only", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    u32 jobs = 0;
    i32 offset = 0;
    DynamicArray<u32> ids;
    ProgramArgumentsBuilder builder;
    builder.SetSilent(true)
        .AddArgument("jobs", "Jobs", Ref{jobs}, true)
        .AddArgument("offset", "Offset", Ref{offset}, true)
        .AddArgument("ids", "Ids", Ref{ids}, true);

    const char* good[] = {"program-name", "jobs=0x10", "offset=-3", "ids=1,2"};
    REQUIRE(builder.Build(good, 4) == ProgramArgumentsResult::Success);
    REQUIRE(jobs == 16);
    REQUIRE(offset == -3);
    REQUIRE(ids.GetSize() == 2);

    for (const char* bad : {"jobs=lots", "jobs=4x", "jobs=", "jobs=-1", "jobs=99999999999", "offset=1.5", "ids=1,two"})
    {
        CAPTURE(bad);
        const char* arguments[] = {"program-name", bad};
        REQUIRE(builder.Build(arguments, 2) == ProgramArgumentsResult::InvalidArgument);
    }

    SetLogger(nullptr);
}

TEST_CASE("Program arguments on an allocator of their own", "[ProgramArguments]")
{
    Logger logger;
    SetLogger(&logger);

    // Declared first, so that it outlives the text the builder writes into the destinations below.
    MallocAllocator own;
    i32 threads = 0;
    StringUtf8 mode;
    DynamicArray<i32> ids;
    DynamicArray<StringUtf8> names;
    DynamicArray<StringUtf8> definitions;
    DynamicArray<StringUtf8> files;
    DynamicArray<StringUtf8> passed_on;

    // clang-format off
    const char* arguments[] = {
        "tool",
        "threads=8",
        "mode=a-mode-with-a-name-long-enough-to-need-memory",
        "ids=1,2,3",
        "names=a-first-name-long-enough-to-need-memory,second",
        "-DA_DEFINITION_LONG_ENOUGH_TO_NEED_MEMORY=1",
        "a-file-name-long-enough-to-need-memory.txt",
        "--",
        "an-argument-for-another-program-long-enough-to-need-memory",
    };
    // clang-format on

    // The logger keeps its categories on the default allocator, so the one the builder logs to is registered before that
    // allocator starts to refuse.
    {
        ProgramArgumentsBuilder warm_up;
        REQUIRE(warm_up.SetSilent(true).Build(arguments, 1) == ProgramArgumentsResult::Success);
    }

    NullAllocator refusing;
    ScopedDefaultAllocator pd(&refusing);

    SECTION("Defining, parsing and help take nothing from the default allocator")
    {
        ProgramArgumentsBuilder builder(&own);
        builder.SetSilent(true)
            .AddProgramDescription("A description of the tool that is long enough to need memory")
            .AddUsageExample("tool threads=8 mode=fast a-file.txt -- and the rest of an example")
            .AddArgument("threads", "How many threads the tool runs on", Ref{threads}, false)
            .AddArgument("mode", "The mode the tool runs in", Ref{mode}, false)
            .AddArgument("ids", "The ids to work on, separated by commas", Ref{ids}, true)
            .AddArgument("names", "The names to work on, separated by commas", Ref{names}, true)
            .AddPrefixArgument("-D", "A definition handed to the compiler", Ref{definitions})
            .AddPositional("file", "The files to work on", Ref{files}, true)
            .AddPassthrough("Arguments for the program the tool starts", Ref{passed_on});

        REQUIRE(builder.Build(arguments, 9) == ProgramArgumentsResult::Success);
        REQUIRE(threads == 8);
        REQUIRE(mode == "a-mode-with-a-name-long-enough-to-need-memory");
        REQUIRE(ids.GetSize() == 3);
        REQUIRE(names.GetSize() == 2);
        REQUIRE(*names[0] == "a-first-name-long-enough-to-need-memory");
        REQUIRE(definitions.GetSize() == 1);
        REQUIRE(*definitions[0] == "A_DEFINITION_LONG_ENOUGH_TO_NEED_MEMORY=1");
        REQUIRE(files.GetSize() == 1);
        REQUIRE(*files[0] == "a-file-name-long-enough-to-need-memory.txt");
        REQUIRE(passed_on.GetSize() == 1);

        const Expected<StringUtf8, ErrorCode> help = builder.GetHelpText(&own);
        REQUIRE(help.HasValue());
        REQUIRE(Find(help.GetValue(), "A description of the tool").HasValue());
    }
    SECTION("So does reporting an argument that is not valid")
    {
        ProgramArgumentsBuilder builder(&own);
        builder.SetSilent(true).AddArgument("threads", "How many threads the tool runs on", Ref{threads}, false);
        const char* bad_arguments[] = {"tool", "threads=a-value-that-is-not-a-number-and-is-long"};
        REQUIRE(builder.Build(bad_arguments, 2) == ProgramArgumentsResult::InvalidArgument);
        REQUIRE_FALSE(builder.GetError().IsEmpty());
    }
    SECTION("A builder given no allocator reports that it ran out of memory")
    {
        ProgramArgumentsBuilder builder;
        builder.SetSilent(true).AddProgramDescription("A description of the tool that is long enough to need memory");
        REQUIRE(builder.Build(arguments, 1) == ProgramArgumentsResult::OutOfMemory);
    }

    SetLogger(nullptr);
}
