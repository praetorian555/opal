#pragma once

#if _WIN32
#define OPAL_PLATFORM_WINDOWS
#elif __linux__
#define OPAL_PLATFORM_LINUX
#elif __APPLE__
#define OPAL_PLATFORM_MACOS
#elif __EMSCRIPTEN__
#define OPAL_PLATFORM_WEB
#endif

// Linux, macOS and the web, for what they share through POSIX. Each keeps its own define for what they do not share.
#if defined(OPAL_PLATFORM_LINUX) || defined(OPAL_PLATFORM_MACOS) || defined(OPAL_PLATFORM_WEB)
#define OPAL_PLATFORM_POSIX
#endif

#if _MSC_VER
#define OPAL_COMPILER_MSVC
#elif __clang__
#define OPAL_COMPILER_CLANG
#elif __GNUC__
#define OPAL_COMPILER_GCC
#endif

#define OPAL_STRINGIFY(x) #x
#define OPAL_TOSTRING(x) OPAL_STRINGIFY(x)

// Joins two tokens after expanding them, so OPAL_CONCAT(name_, __COUNTER__) gives a new name at every use.
#define OPAL_CONCAT_EXPANDED(a, b) a##b
#define OPAL_CONCAT(a, b) OPAL_CONCAT_EXPANDED(a, b)

#if defined(OPAL_COMPILER_MSVC)
#define OPAL_START_DISABLE_WARNINGS __pragma(warning(push))
#define OPAL_DISABLE_WARNING(warning_name)
#define OPAL_DISABLE_MSVC_WARNING(warning_name) __pragma(warning(disable: warning_name))
#define OPAL_END_DISABLE_WARNINGS __pragma(warning(pop))
#elif defined(OPAL_COMPILER_GCC)
#define OPAL_START_DISABLE_WARNINGS _Pragma("GCC diagnostic push")
#define OPAL_DISABLE_WARNING(warning_name) _Pragma(OPAL_TOSTRING(GCC diagnostic ignored warning_name))
#define OPAL_DISABLE_MSVC_WARNING(warning_name)
#define OPAL_END_DISABLE_WARNINGS _Pragma("GCC diagnostic pop")
#elif defined(OPAL_COMPILER_CLANG)
#define OPAL_START_DISABLE_WARNINGS _Pragma("clang diagnostic push")
#define OPAL_DISABLE_WARNING(warning_name)  _Pragma(OPAL_TOSTRING(clang diagnostic ignored warning_name))
#define OPAL_DISABLE_MSVC_WARNING(warning_name)
#define OPAL_END_DISABLE_WARNINGS _Pragma("clang diagnostic pop")
#endif

// Keep in step with the version passed to project() in CMakeLists.txt.
#define OPAL_VERSION_MAJOR 0
#define OPAL_VERSION_MINOR 11
#define OPAL_VERSION_PATCH 0

#define OPAL_VERSION_STRING "0.11.0"

#if defined(OPAL_COMPILER_MSVC)
#define OPAL_DISABLE_OPTIMIZATION __pragma(optimize("", off))
#define OPAL_ENABLE_OPTIMIZATION __pragma(optimize("", on))
#elif defined(OPAL_COMPILER_GCC)
#define OPAL_DISABLE_OPTIMIZATION _Pragma("GCC push_options") _Pragma("GCC optimize(\"O0\")")
#define OPAL_ENABLE_OPTIMIZATION _Pragma("GCC pop_options")
#elif defined(OPAL_COMPILER_CLANG)
#define OPAL_DISABLE_OPTIMIZATION _Pragma("clang optimize off")
#define OPAL_ENABLE_OPTIMIZATION _Pragma("clang optimize on")
#endif

// Inlines a function the compiler would otherwise leave out of line. For a small function on a hot path, a call per use is the
// whole cost.
#if defined(OPAL_COMPILER_MSVC)
#define OPAL_FORCE_INLINE __forceinline
#else
#define OPAL_FORCE_INLINE inline __attribute__((always_inline))
#endif

#if defined(NDEBUG)
#define OPAL_RELEASE
#else
#define OPAL_DEBUG
#endif

// Whether the code is compiled with exceptions. The library throws none itself; New uses this to give the storage back when the
// constructor of a caller's type throws. Off when the compiler was told there are no exceptions, so that a build with
// -fno-exceptions or /EHsc- gets the same answer without having to be told twice. Define OPAL_NO_EXCEPTIONS to turn them off while the
// compiler still allows them.
#if !defined(OPAL_NO_EXCEPTIONS)
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
#define OPAL_EXCEPTIONS
#endif
#endif

#define OPAL_CACHE_LINE_SIZE (64)

