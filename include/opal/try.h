#pragma once

#include "opal/container/expected.h"
#include "opal/defines.h"
#include "opal/error-codes.h"
#include "opal/type-traits.h"

namespace Opal
{

/**
 * How an error of type From becomes an error of type To when OPAL_TRY or OPAL_TRY_LET passes a failure up through a function
 * whose error type is To. Where From converts to To by itself, through a constructor of To that is not explicit, that is the
 * conversion. For a pair with no such constructor, two enums for one, specialize this with a static `To Convert(From error)`.
 * A pair with neither does not convert, and the macro does not compile there.
 *
 *     template <>
 *     struct Opal::ErrorConversion<Opal::ErrorCode, EngineError>
 *     {
 *         static EngineError Convert(Opal::ErrorCode error);
 *     };
 */
template <typename From, typename To>
struct ErrorConversion
{
    static To Convert(From error)
        requires std::is_convertible_v<From, To>
    {
        return Move(error);
    }
};

}  // namespace Opal

namespace Opal::Impl
{

template <typename From, typename To>
concept ConvertibleError = !SameAs<From, To> && requires(From error) {
    { ErrorConversion<From, To>::Convert(Move(error)) } -> SameAs<To>;
};

template <typename T>
inline constexpr bool k_is_expected_value = false;

template <typename T, typename E>
inline constexpr bool k_is_expected_value<Expected<T, E>> = true;

/**
 * What OPAL_TRY and OPAL_TRY_LET return when they pass a failure up. It converts to the error itself and to an Expected of any
 * value type holding that error, so the macros work in a function returning either, and to both forms of another error type
 * that ErrorConversion reaches.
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

    template <typename To>
        requires(ConvertibleError<E, To> && !k_is_expected_value<To>)
    operator To() &&
    {
        return ErrorConversion<E, To>::Convert(Move(m_error));
    }

    template <typename T, typename To>
        requires ConvertibleError<E, To>
    operator Expected<T, To>() &&
    {
        return Unexpected<To>(ErrorConversion<E, To>::Convert(Move(m_error)));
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
 * error type, or either form of another error type that ErrorConversion converts it to. Inside a lambda it returns from the
 * lambda. Nothing is undone on the way out except what destructors undo.
 *
 *     OPAL_TRY(names.PushBack(Move(name)));
 *
 * The expression may hold a comma outside parentheses, as a list of template arguments does.
 */
#define OPAL_TRY(...) OPAL_TRY_IMPL(opal_try_result, __VA_ARGS__)

#define OPAL_TRY_IMPL(result, ...)                                               \
    do                                                                           \
    {                                                                            \
        auto&& result = (__VA_ARGS__);                                           \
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
 * after the line it is on, so a line holds one at most. The expression may hold a comma outside parentheses, as a list of
 * template arguments does; the declaration may not, so a type with such a list is declared with auto.
 */
#define OPAL_TRY_LET(declaration, ...) OPAL_TRY_LET_IMPL(declaration, OPAL_CONCAT(opal_try_result_, __LINE__), __VA_ARGS__)

#define OPAL_TRY_LET_IMPL(declaration, result, ...)                          \
    auto result = (__VA_ARGS__);                                             \
    if (!result.HasValue()) [[unlikely]]                                     \
    {                                                                        \
        return ::Opal::Impl::TryFailure(::Opal::Impl::TakeTryError(result)); \
    }                                                                        \
    declaration = ::Opal::Move(result).GetValue()

/**
 * Evaluate an expression that gives an ErrorCode or an Expected, once, and end the program through the contract violation
 * handler, in every build, if it failed. For a call site with no way to pass the failure on. The report names the expression
 * and where it stands. A value the Expected holds is dropped; to keep it, take it with GetValue, which ends the program the
 * same way.
 *
 *     OPAL_VERIFY_SUCCESS(names.PushBack(Move(name)));
 *
 * The expression may hold a comma outside parentheses, as a list of template arguments does.
 */
#define OPAL_VERIFY_SUCCESS(...)                                                                                      \
    do                                                                                                                \
    {                                                                                                                 \
        auto&& opal_verify_result = (__VA_ARGS__);                                                                    \
        if (::Opal::Impl::IsTryFailure(opal_verify_result)) [[unlikely]]                                              \
        {                                                                                                             \
            ::Opal::HandleContractViolation("A call that cannot fail here failed", #__VA_ARGS__, __FILE__, __LINE__); \
        }                                                                                                             \
    } while (false)
