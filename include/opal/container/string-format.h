#pragma once

#include <format>
#include <stddef.h>

#include "opal/container/expected.h"
#include "opal/container/string-view.h"
#include "opal/container/string.h"
#include "opal/error-codes.h"
#include "opal/scope-guard.h"
#include "opal/try.h"

namespace Opal
{

namespace Impl
{

/**
 * Output iterator adapter that appends characters to a StringUtf8. Used internally by Format and AppendFormat to bridge
 * std::vformat_to with Opal's string type.
 *
 * An output iterator has no return value, so the first failed append is recorded in the referenced code and every
 * later write is dropped. The caller reads the code once formatting is done.
 */
struct StringFormatIterator
{
    using iterator_category = std::output_iterator_tag;
    using value_type = void;
    using difference_type = ptrdiff_t;
    using pointer = void;
    using reference = void;

    StringUtf8* m_output;
    ErrorCode* m_error;

    StringFormatIterator(StringUtf8& output, ErrorCode& error) : m_output(&output), m_error(&error) {}

    StringFormatIterator& operator=(char c)
    {
        if (*m_error != ErrorCode::Success) [[unlikely]]
        {
            return *this;
        }
        const ErrorCode error = m_output->Append(static_cast<char8>(c));
        if (error != ErrorCode::Success) [[unlikely]]
        {
            *m_error = error;
        }
        return *this;
    }

    StringFormatIterator& operator*() { return *this; }
    StringFormatIterator& operator++() { return *this; }
    StringFormatIterator operator++(int) { return *this; }
};

}  // namespace Impl

/**
 * Append formatted text to an existing string using std::format syntax.
 *
 * When called with no variadic arguments, the format string is appended directly without parsing. Otherwise, arguments
 * are formatted via std::vformat_to.
 *
 * @param output  String to append to.
 * @param fmt     Format string using std::format syntax (e.g., "{}", "{:.2f}", "{:#x}").
 * @param args    Values to format into the string.
 * @return ErrorCode::Success, or ErrorCode::OutOfMemory when the output string could not be grown, in which case the output is
 *         as it was.
 */
template <typename... Args>
[[nodiscard]] ErrorCode AppendFormat(StringUtf8& output, StringViewUtf8 fmt, Args&&... args)
{
    if constexpr (sizeof...(Args) == 0)
    {
        return output.Append(fmt.GetData(), fmt.GetSize());
    }
    else
    {
        const StringUtf8::size_type old_size = output.GetSize();
        auto restore = MakeScopeGuard([&output, old_size]
                                      { OPAL_VERIFY(output.Resize(old_size) == ErrorCode::Success, "Shrinking takes no memory"); });
        ErrorCode error = ErrorCode::Success;
        Impl::StringFormatIterator out(output, error);
        std::vformat_to(std::move(out), std::string_view(fmt.GetData(), fmt.GetSize()), std::make_format_args(args...));
        if (error == ErrorCode::Success)
        {
            restore.Dismiss();
        }
        return error;
    }
}

/**
 * Create a new formatted string using std::format syntax, on a given allocator.
 *
 * @param allocator Allocator the string is built on. If nullptr, the default allocator will be used. Pass a typed pointer: a
 *                  bare nullptr literal cannot be told from an empty format string.
 * @param fmt       Format string using std::format syntax (e.g., "{}", "{:.2f}", "{:#x}").
 * @param args      Values to format into the string.
 * @return A new StringUtf8 containing the formatted result, or ErrorCode::OutOfMemory when it could not be grown.
 */
template <typename... Args>
Expected<StringUtf8, ErrorCode> Format(AllocatorBase* allocator, StringViewUtf8 fmt, Args&&... args)
{
    StringUtf8 result(allocator);
    OPAL_TRY(AppendFormat(result, fmt, std::forward<Args>(args)...));
    return result;
}

/**
 * Create a new formatted string using std::format syntax, on the default allocator.
 *
 * @param fmt     Format string using std::format syntax (e.g., "{}", "{:.2f}", "{:#x}").
 * @param args    Values to format into the string.
 * @return A new StringUtf8 containing the formatted result, or ErrorCode::OutOfMemory when it could not be grown.
 */
template <typename... Args>
Expected<StringUtf8, ErrorCode> Format(StringViewUtf8 fmt, Args&&... args)
{
    AllocatorBase* default_allocator = nullptr;
    return Format(default_allocator, fmt, std::forward<Args>(args)...);
}

}  // namespace Opal
