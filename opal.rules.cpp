#include "builder/rules.hpp"

// The fuzz targets need LLVM's libFuzzer runtime, which clang ships on Linux; Apple's clang and the other compilers have none.
static bool BuildsFuzzers(const Builder::Rules::ConfigurationInfo& c)
{
    using namespace Builder::Rules;
    return c.GetBool("fuzzers") && c.platform.Is(Platform::Linux) && c.toolchain.Is(Compiler::Clang);
}

static void AddTestSources(Builder::Rules::FileSet& test_sources, const Builder::Rules::ConfigurationInfo& c)
{
    using namespace Builder::Rules;
    // The web runs on one thread with no processes or sockets, which is all these files test.
    if (c.platform.Is(Platform::Web))
    {
        test_sources.AddDir("test").Exclude({"test/process-test-helper.cpp", "test/process-test.cpp", "test/socket-test.cpp",
                                             "test/thread-test.cpp", "test/executor-test.cpp", "test/future-test.cpp"});
    }
    else
    {
        test_sources.AddDir("test").Exclude("test/process-test-helper.cpp");
    }
}

// Every module starts from strict warnings as errors, on every compiler; vendored code opts out.
BUILDER_MODULE_DEFAULTS(m, t)
{
    m.warnings = Warnings::Strict;
    m.warnings_as_errors = true;
    if (t.toolchain.Is(Compiler::Msvc))
    {
        m.private_defines = {"UNICODE", "_UNICODE"};
    }
}

BUILDER_MODULE(Opal, m, t)
{
    m.cxx_standard = 20;
    m.public_includes = {"include", "third-party/rapidhash/include"};
    m.export_macro = "OPAL_API";
    m.exceptions = t.name == "OpalTests" || t.name == "opal_test_shared";
    if (t.kind == TargetKind::SharedLibrary && t.platform.Is(Platform::Web))
    {
        m.Error("The web has no shared libraries, and the target " + t.name + " is one with Opal in it. In Opal itself, use -Dshared=false.");
    }
    if (!t.toolchain.Is(Compiler::Msvc))
    {
        m.private_compile_flags = {"-fvisibility=hidden", "-fvisibility-inlines-hidden"};
    }
    if (t.GetChoice("profiler") == "tracy")
    {
        if (t.platform.Is(Platform::Web) || t.platform.Is(Platform::Android))
        {
            m.Error("profiler=tracy requires Windows, Linux or macOS. Use -Dprofiler=none, or -Dopal::profiler=none from a package that depends on Opal, on web and Android.");
        }
        else if (t.kind == TargetKind::SharedLibrary)
        {
            m.Error("Opal in a shared library, here the target " + t.name +
                    ", does not support profiler=tracy yet. Use -Dprofiler=none, or -Dopal::profiler=none from a package that depends on "
                    "Opal, or link Opal statically, which in Opal itself is -Dshared=false.");
        }
        m.public_defines = {"OPAL_PROFILING", "OPAL_PROFILER_TRACY"};
        m.public_deps = {"tracy::TracyClient"};
    }
    // A browser has no process to start and no socket to open.
    if (t.platform.Is(Platform::Web))
    {
        m.sources.AddDir("src").Exclude("src/process.cpp").Exclude("src/socket.cpp");
    }
    else
    {
        m.sources.AddDir("src");
    }
    m.headers.AddDir("include", Recurse::Yes);
    if (t.platform.Is(Platform::Windows))
    {
        m.libs = {"synchronization.lib", "ws2_32.lib", "dbghelp.lib"};
    }
    // What describes a stack frame, dladdr, is in a library of its own there.
    if (t.platform.Is(Platform::Android))
    {
        m.libs = {"dl"};
    }
    // Coverage for the fuzzer to steer by, without a second main: the fuzz target links libFuzzer's.
    if (BuildsFuzzers(t))
    {
        m.private_compile_flags.push_back("-fsanitize=fuzzer-no-link");
    }

    if (!t.GetBool("shared"))
    {
        AddTestSources(m.test_sources, t);
    }
    m.test_precompiled_header = "test/test-helpers.h";
    m.test_deps = {"Catch2"};
}

BUILDER_MODULE(OpalSharedHelper, m, t)
{
    m.cxx_standard = 20;
    m.private_deps = {"Opal"};
    m.public_includes = {"test-fixtures/shared/helper"};
    m.sources.Add("test-fixtures/shared/helper/shared-helper.cpp");
    m.export_macro = "OPAL_TEST_HELPER_API";
    m.exceptions = true;
}

BUILDER_MODULE(OpalSharedSuite, m, t)
{
    m.cxx_standard = 20;
    m.private_deps = {"Opal", "OpalSharedHelper"};
    m.private_defines = {"OPAL_TEST_SHARED"};
    m.exceptions = true;
    AddTestSources(m.test_sources, t);
    m.test_precompiled_header = "test/test-helpers.h";
    m.test_deps = {"Catch2"};
}

// Opal's copy of the amalgamation includes opal/defines.h. Opal's tests depend on Catch2 and Catch2 on
// Opal, which is no cycle: test dependencies are not edges of the tested module.
BUILDER_MODULE(Catch2, m, t)
{
    m.private_deps = {"Opal"};
    m.public_system_includes = {"third-party/catch2/include", "third-party/catch2/include/catch2"};
    m.public_defines = {"CATCH_AMALGAMATED_CUSTOM_MAIN"};
    m.sources.Add("third-party/catch2/src/catch_amalgamated.cpp");
    m.exceptions = true;
    m.warnings = Warnings::Off;
    if (t.platform.Is(Platform::Web))
    {
        m.link_flags = {"-fwasm-exceptions"};
    }
    // On Android Catch2 also writes what it reports to the system log.
    if (t.platform.Is(Platform::Android))
    {
        m.libs = {"log"};
    }
}

// A small program the process tests start. They look for it next to their own executable, so the
// target is named after the file they look for.
BUILDER_MODULE(OpalTestHelper, m, t)
{
    m.private_deps = {"Opal"};
    m.sources.Add("test/process-test-helper.cpp");
    if (t.platform.Is(Platform::Windows))
    {
        m.libs = {"shell32.lib"};
    }
}

// One program per fuzz target, since libFuzzer takes one entry point per program. Built with -Dfuzzers=true; see
// docs/fuzzing.md for running them.
BUILDER_MODULE(OpalFuzzJsonReader, m, t)
{
    m.private_deps = {"Opal"};
    m.sources.Add("fuzz/json-reader-fuzz.cpp");
    m.private_compile_flags = {"-fsanitize=fuzzer"};
    m.link_flags = {"-fsanitize=fuzzer"};
}

// Google Benchmark is fetched only with -Dbenchmarks=true.
BUILDER_MODULE(OpalBenchmark, m, t)
{
    m.private_deps = {"Opal", "benchmark::Benchmark"};
    m.sources.AddDir("benchmark");
}

BUILDER_TARGET(Opal, t, c)
{
    t.kind = c.GetBool("shared") ? TargetKind::SharedLibrary : TargetKind::StaticLibrary;
    t.modules = {"Opal"};
}

// Catch2 is built around exceptions, and the suite checks a contract by having the violation handler
// throw through Opal, so the tests and the Opal they link have them in every build.
BUILDER_TARGET(OpalTests, t, c)
{
    t.kind = TargetKind::Test;
    t.modules = {"Opal"};
    t.test_framework = TestFramework::Catch2;
    t.enabled = !c.GetBool("shared");
}

BUILDER_TARGET(opal_test_shared, t, c)
{
    t.kind = TargetKind::SharedLibrary;
    t.modules = {"Opal"};
    t.enabled = c.GetBool("shared");
}

BUILDER_TARGET(opal_test_shared_helper, t, c)
{
    t.kind = TargetKind::SharedLibrary;
    t.modules = {"OpalSharedHelper"};
    t.shared_libraries = {"opal_test_shared"};
    t.enabled = c.GetBool("shared");
}

BUILDER_TARGET(OpalSharedTests, t, c)
{
    t.kind = TargetKind::Test;
    t.modules = {"OpalSharedSuite"};
    t.shared_libraries = {"opal_test_shared_helper"};
    t.test_framework = TestFramework::Catch2;
    t.enabled = c.GetBool("shared");
}

BUILDER_TARGET(opal_test_process_helper, t, c)
{
    t.modules = {"OpalTestHelper"};
    t.enabled = !c.platform.Is(Platform::Web);
}

BUILDER_TARGET(opal_benchmark, t, c)
{
    t.modules = {"OpalBenchmark"};
    t.enabled = c.GetBool("benchmarks");
}

BUILDER_TARGET(opal_fuzz_json_reader, t, c)
{
    t.modules = {"OpalFuzzJsonReader"};
    t.enabled = BuildsFuzzers(c);
}
