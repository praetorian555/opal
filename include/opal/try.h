#pragma once

#include "opal/container/expected.h"
#include "opal/defines.h"
#include "opal/error-codes.h"
#include "opal/type-traits.h"

namespace Opal::Impl
{

/**
 * What OPAL_TRY and OPAL_TRY_LET return when they pass a failure up. It converts to the error itself and to an Expected of any
 * value type holding that error, so the macros work in a function returning either.
 */
template <typename E>
class TryFailure
{
public:
    explicit TryFailure(E error) : m_error(Move(error)) {}

    operator E() && { return Move(m_error); }

    template <typename T>
    operator Expected<T, E>() &&
    {
        return Unexpected<E>(Move(m_error));
    }

private:
    E m_error;
};

inline bool IsTryFailure(ErrorCode error)
{
    return error != ErrorCode::Success;
}

template <typename T, typename E>
bool IsTryFailure(const Expected<T, E>& result)
{
    return !result.HasValue();
}

inline ErrorCode TakeTryError(ErrorCode error)
{
    return error;
}

template <typename T, typename E>
E TakeTryError(Expected<T, E>& result)
{
    return Move(result.GetError());
}

template <typename T, typename E>
E TakeTryError(const Expected<T, E>& result)
{
    return result.GetError();
}

}  // namespace Opal::Impl

/**
 * Evaluate an expression that gives an ErrorCode or an Expected, once, and return from the enclosing function with its error if
 * it failed. A value the Expected holds is dropped; use OPAL_TRY_LET to keep it.
 *
 * The enclosing function has to return the error type, which is ErrorCode for an ErrorCode expression, or an Expected with that
 * error type. Inside a lambda it returns from the lambda. Nothing is undone on the way out except what destructors undo.
 *
 *     OPAL_TRY(names.PushBack(Move(name)));
 */
#define OPAL_TRY(expression) OPAL_TRY_IMPL(expression, opal_try_result)

#define OPAL_TRY_IMPL(expression, result)                                        \
    do                                                                           \
    {                                                                            \
        auto&& result = (expression);                                            \
        if (::Opal::Impl::IsTryFailure(result)) [[unlikely]]                     \
        {                                                                        \
            return ::Opal::Impl::TryFailure(::Opal::Impl::TakeTryError(result)); \
        }                                                                        \
    } while (false)

/**
 * Evaluate an expression that gives an Expected, once. If it holds an error, return from the enclosing function with that
 * error; otherwise move its value into what the first argument declares or names.
 *
 *     OPAL_TRY_LET(StringUtf8 text, ReadFileAsString(path));   // declares text
 *     OPAL_TRY_LET(T& element, values[index]);                // binds a reference
 *     OPAL_TRY_LET(config.name, ParseName(view));              // assigns to something that exists
 *
 * The expression has to be a temporary: to take the value out of an Expected that has a name, pass Move(name). This expands
 * to more than one statement, so it cannot be the whole body of an if or a loop written without braces, and it names a variable
 * after the line it is on, so a line holds one at most.
 */
#define OPAL_TRY_LET(declaration, expression) OPAL_TRY_LET_IMPL(declaration, expression, OPAL_CONCAT(opal_try_result_, __LINE__))

#define OPAL_TRY_LET_IMPL(declaration, expression, result)                   \
    auto result = (expression);                                              \
    if (!result.HasValue()) [[unlikely]]                                     \
    {                                                                        \
        return ::Opal::Impl::TryFailure(::Opal::Impl::TakeTryError(result)); \
    }                                                                        \
    declaration = ::Opal::Move(result).GetValue()
