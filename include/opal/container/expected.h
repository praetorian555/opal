#pragma once

#include <new>
#include <type_traits>
#include <utility>

#include "opal/assert.h"
#include "opal/source-location.h"
#include "opal/type-traits.h"

namespace Opal
{

namespace Impl
{

/** True when neither type converts to the other, so a plain value of either says which side of an Expected it belongs to. */
template <typename T, typename E>
inline constexpr bool k_is_expected_unambiguous_value = !std::is_convertible_v<T, E> && !std::is_convertible_v<E, T>;

}  // namespace Impl

/**
 * Marks a value as the error of an Expected. Every Expected whose error can be built from it converts from one, whatever its
 * value type is.
 */
template <typename E>
class Unexpected
{
public:
    explicit Unexpected(E error);

    E& GetError() &;
    const E& GetError() const &;
    E&& GetError() &&;

private:
    E m_error;
};

/**
 * Holds either a value or an error, decided at construction. There is no empty state and no default constructor: an Expected that
 * holds neither would report success with a value nobody produced.
 *
 * A value or an error converts to an Expected by itself when T and E do not convert to each other, so a function returning one
 * returns either directly. When they do convert, both constructors are explicit and the argument picks the one it matches best:
 * give the error as an Unexpected to say which is meant. When T and E are the same type a plain argument is the value.
 */
template <typename T, typename E>
class [[nodiscard]] Expected
{
public:
    Expected() = delete;
    explicit(!Impl::k_is_expected_unambiguous_value<T, E>) Expected(T value);
    explicit(!Impl::k_is_expected_unambiguous_value<T, E>) Expected(E error)
        requires(!SameAs<T, E>);
    template <typename G>
        requires std::is_constructible_v<E, G>
    Expected(Unexpected<G> error);
    /** Construct the value in place from `args`, without building it elsewhere first and moving it in. */
    template <typename... Args>
    explicit Expected(InPlaceTag, Args&&... args);
    Expected(Expected&& other) noexcept;

    ~Expected();

    Expected& operator=(Expected&& other) noexcept;

    [[nodiscard]] bool HasValue() const;
    explicit operator bool() const;

    /**
     * @note Taking the value when there is none is a broken contract: it ends the program through the contract violation handler,
     *       in every build. Check HasValue first, or use GetValueOr.
     * @param location Where the report of that says the value was taken. Leave it out: it is then the place of the call.
     */
    T& GetValue(SourceLocation location = CurrentSourceLocation()) &;
    const T& GetValue(SourceLocation location = CurrentSourceLocation()) const &;
    T&& GetValue(SourceLocation location = CurrentSourceLocation()) &&;
    T GetValueOr(const T& default_value) const;

    /** @note End the program when there is no value, as GetValue does. */
    T& operator*() &;
    const T& operator*() const &;
    T&& operator*() &&;
    T* operator->();
    const T* operator->() const;

    /**
     * @note Taking the error when there is none is a broken contract: it ends the program through the contract violation handler,
     *       in every build. Check HasValue first, or use GetErrorOr.
     * @param location Where the report of that says the error was taken. Leave it out: it is then the place of the call.
     */
    E& GetError(SourceLocation location = CurrentSourceLocation());
    const E& GetError(SourceLocation location = CurrentSourceLocation()) const;
    E GetErrorOr(const E& default_error) const;

    /**
     * Call @p func with the value and return what it returns, or pass the error through untouched.
     * @param func Takes the value by rvalue and returns an Expected with the same error type.
     */
    template <typename Func>
    auto AndThen(Func&& func) &&;

    /**
     * Call @p func with the value and wrap the result in an Expected, or pass the error through untouched.
     * @param func Takes the value by rvalue and returns a plain value.
     */
    template <typename Func>
    auto Map(Func&& func) &&;

private:
    union
    {
        T m_value;
        E m_error;
    };
    bool m_has_value;
};

template <typename T, typename E>
class [[nodiscard]] Expected<T&, E>
{
public:
    Expected() = delete;
    explicit(!Impl::k_is_expected_unambiguous_value<T&, E>) Expected(T& value);
    explicit(!Impl::k_is_expected_unambiguous_value<T&, E>) Expected(E error)
        requires(!SameAs<std::remove_const_t<T>, E>);
    template <typename G>
        requires std::is_constructible_v<E, G>
    Expected(Unexpected<G> error);
    Expected(Expected&& other) noexcept;

    ~Expected();

    Expected& operator=(Expected&& other) noexcept;

    [[nodiscard]] bool HasValue() const;
    explicit operator bool() const;

    /**
     * @note Taking the value when there is none is a broken contract: it ends the program through the contract violation handler,
     *       in every build. Check HasValue first, or use GetValueOr.
     * @param location Where the report of that says the value was taken. Leave it out: it is then the place of the call.
     */
    T& GetValue(SourceLocation location = CurrentSourceLocation());
    const T& GetValue(SourceLocation location = CurrentSourceLocation()) const;
    T GetValueOr(const T& default_value) const;

    /** @note End the program when there is no value, as GetValue does. */
    T& operator*();
    const T& operator*() const;
    T* operator->();
    const T* operator->() const;

    /**
     * @note Taking the error when there is none is a broken contract: it ends the program through the contract violation handler,
     *       in every build. Check HasValue first, or use GetErrorOr.
     * @param location Where the report of that says the error was taken. Leave it out: it is then the place of the call.
     */
    E& GetError(SourceLocation location = CurrentSourceLocation());
    const E& GetError(SourceLocation location = CurrentSourceLocation()) const;
    E GetErrorOr(const E& default_error) const;

private:
    union
    {
        T* m_value;
        E m_error;
    };
    bool m_has_value;
};

}  // namespace Opal

/** Implementation *******************************************************************************/

template <typename E>
Opal::Unexpected<E>::Unexpected(E error) : m_error(Move(error))
{
}

template <typename E>
E& Opal::Unexpected<E>::GetError() &
{
    return m_error;
}

template <typename E>
const E& Opal::Unexpected<E>::GetError() const &
{
    return m_error;
}

template <typename E>
E&& Opal::Unexpected<E>::GetError() &&
{
    return Move(m_error);
}

template <typename T, typename E>
Opal::Expected<T, E>::Expected(T value) : m_value(std::move(value)), m_has_value(true)
{
}

template <typename T, typename E>
template <typename... Args>
Opal::Expected<T, E>::Expected(InPlaceTag, Args&&... args) : m_value(std::forward<Args>(args)...), m_has_value(true)
{
}

template <typename T, typename E>
Opal::Expected<T, E>::Expected(E error)
    requires(!SameAs<T, E>)
    : m_error(std::move(error)), m_has_value(false)
{
}

template <typename T, typename E>
template <typename G>
    requires std::is_constructible_v<E, G>
Opal::Expected<T, E>::Expected(Unexpected<G> error) : m_error(Move(error).GetError()), m_has_value(false)
{
}

template <typename T, typename E>
Opal::Expected<T&, E>::Expected(T& value) : m_value(&value), m_has_value(true)
{
}

template <typename T, typename E>
Opal::Expected<T&, E>::Expected(E error)
    requires(!SameAs<std::remove_const_t<T>, E>)
    : m_error(std::move(error)), m_has_value(false)
{
}

template <typename T, typename E>
template <typename G>
    requires std::is_constructible_v<E, G>
Opal::Expected<T&, E>::Expected(Unexpected<G> error) : m_error(Move(error).GetError()), m_has_value(false)
{
}

template <typename T, typename E>
Opal::Expected<T, E>::Expected(Expected&& other) noexcept : m_has_value(other.m_has_value)
{
    // Placement new, not assignment: neither union member has been constructed yet, and assigning over one runs T's or E's
    // assignment operator on storage it never owned.
    if (other.m_has_value)
    {
        new (&m_value) T(Move(other.m_value));
    }
    else
    {
        new (&m_error) E(Move(other.m_error));
    }
}

template <typename T, typename E>
Opal::Expected<T&, E>::Expected(Expected&& other) noexcept : m_has_value(other.m_has_value)
{
    if (other.m_has_value)
    {
        m_value = other.m_value;
        other.m_value = nullptr;
    }
    else
    {
        new (&m_error) E(Move(other.m_error));
    }
}

template <typename T, typename E>
Opal::Expected<T, E>::Expected::~Expected()
{
    if (m_has_value)
    {
        m_value.~T();
    }
    else
    {
        m_error.~E();
    }
}

template <typename T, typename E>
Opal::Expected<T&, E>::Expected::~Expected()
{
    if (!m_has_value)
    {
        m_error.~E();
    }
}

template <typename T, typename E>
Opal::Expected<T, E>& Opal::Expected<T, E>::operator=(Expected&& other) noexcept
{
    if (other.m_has_value)
    {
        if (m_has_value)
        {
            m_value = Move(other.m_value);
        }
        else
        {
            m_error.~E();
            new (&m_value) T(Move(other.m_value));
        }
    }
    else
    {
        if (!m_has_value)
        {
            m_error = Move(other.m_error);
        }
        else
        {
            m_value.~T();
            new (&m_error) E(Move(other.m_error));
        }
    }
    m_has_value = other.m_has_value;
    return *this;
}

template <typename T, typename E>
Opal::Expected<T&, E>& Opal::Expected<T&, E>::operator=(Expected&& other) noexcept
{
    if (other.m_has_value)
    {
        if (m_has_value)
        {
            m_value = other.m_value;
        }
        else
        {
            m_error.~E();
            m_value = other.m_value;
        }
    }
    else
    {
        if (!m_has_value)
        {
            m_error = Move(other.m_error);
        }
        else
        {
            new (&m_error) E(Move(other.m_error));
        }
    }
    m_has_value = other.m_has_value;
    return *this;
}

template <typename T, typename E>
bool Opal::Expected<T, E>::HasValue() const
{
    return m_has_value;
}

template <typename T, typename E>
bool Opal::Expected<T&, E>::HasValue() const
{
    return m_has_value;
}

template <typename T, typename E>
Opal::Expected<T, E>::operator bool() const
{
    return m_has_value;
}

template <typename T, typename E>
Opal::Expected<T&, E>::operator bool() const
{
    return m_has_value;
}

template <typename T, typename E>
T& Opal::Expected<T, E>::GetValue(SourceLocation location) &
{
    if (!m_has_value) [[unlikely]]
    {
        HandleContractViolation("Expected does not have a value", "HasValue()", location.file, static_cast<i32>(location.line));
    }
    return m_value;
}

template <typename T, typename E>
T& Opal::Expected<T&, E>::GetValue(SourceLocation location)
{
    if (!m_has_value) [[unlikely]]
    {
        HandleContractViolation("Expected does not have a value", "HasValue()", location.file, static_cast<i32>(location.line));
    }
    return *m_value;
}

template <typename T, typename E>
const T& Opal::Expected<T, E>::GetValue(SourceLocation location) const &
{
    if (!m_has_value) [[unlikely]]
    {
        HandleContractViolation("Expected does not have a value", "HasValue()", location.file, static_cast<i32>(location.line));
    }
    return m_value;
}

template <typename T, typename E>
const T& Opal::Expected<T&, E>::GetValue(SourceLocation location) const
{
    if (!m_has_value) [[unlikely]]
    {
        HandleContractViolation("Expected does not have a value", "HasValue()", location.file, static_cast<i32>(location.line));
    }
    return *m_value;
}

template <typename T, typename E>
T&& Opal::Expected<T, E>::GetValue(SourceLocation location) &&
{
    if (!m_has_value) [[unlikely]]
    {
        HandleContractViolation("Expected does not have a value", "HasValue()", location.file, static_cast<i32>(location.line));
    }
    return std::move(m_value);
}

template <typename T, typename E>
T Opal::Expected<T, E>::GetValueOr(const T& default_value) const
{
    if (m_has_value)
    {
        return GetValue();
    }
    return default_value;
}

template <typename T, typename E>
T Opal::Expected<T&, E>::GetValueOr(const T& default_value) const
{
    if (m_has_value)
    {
        return GetValue();
    }
    return default_value;
}

template <typename T, typename E>
T& Opal::Expected<T, E>::operator*() &
{
    return GetValue();
}

template <typename T, typename E>
const T& Opal::Expected<T, E>::operator*() const &
{
    return GetValue();
}

template <typename T, typename E>
T&& Opal::Expected<T, E>::operator*() &&
{
    return Move(*this).GetValue();
}

template <typename T, typename E>
T* Opal::Expected<T, E>::operator->()
{
    return &GetValue();
}

template <typename T, typename E>
const T* Opal::Expected<T, E>::operator->() const
{
    return &GetValue();
}

template <typename T, typename E>
T& Opal::Expected<T&, E>::operator*()
{
    return GetValue();
}

template <typename T, typename E>
const T& Opal::Expected<T&, E>::operator*() const
{
    return GetValue();
}

template <typename T, typename E>
T* Opal::Expected<T&, E>::operator->()
{
    return &GetValue();
}

template <typename T, typename E>
const T* Opal::Expected<T&, E>::operator->() const
{
    return &GetValue();
}

template <typename T, typename E>
const E& Opal::Expected<T, E>::GetError(SourceLocation location) const
{
    if (m_has_value) [[unlikely]]
    {
        HandleContractViolation("Expected does not have an error", "!HasValue()", location.file, static_cast<i32>(location.line));
    }
    return m_error;
}

template <typename T, typename E>
const E& Opal::Expected<T&, E>::GetError(SourceLocation location) const
{
    if (m_has_value) [[unlikely]]
    {
        HandleContractViolation("Expected does not have an error", "!HasValue()", location.file, static_cast<i32>(location.line));
    }
    return m_error;
}

template <typename T, typename E>
E& Opal::Expected<T, E>::GetError(SourceLocation location)
{
    if (m_has_value) [[unlikely]]
    {
        HandleContractViolation("Expected does not have an error", "!HasValue()", location.file, static_cast<i32>(location.line));
    }
    return m_error;
}

template <typename T, typename E>
E& Opal::Expected<T&, E>::GetError(SourceLocation location)
{
    if (m_has_value) [[unlikely]]
    {
        HandleContractViolation("Expected does not have an error", "!HasValue()", location.file, static_cast<i32>(location.line));
    }
    return m_error;
}

template <typename T, typename E>
E Opal::Expected<T, E>::GetErrorOr(const E& default_error) const
{
    if (m_has_value)
    {
        return default_error;
    }
    return m_error;
}

template <typename T, typename E>
E Opal::Expected<T&, E>::GetErrorOr(const E& default_error) const
{
    if (m_has_value)
    {
        return default_error;
    }
    return m_error;
}

template <typename T, typename E>
template <typename Func>
auto Opal::Expected<T, E>::AndThen(Func&& func) &&
{
    using ResultType = decltype(func(Move(m_value)));
    if (!m_has_value)
    {
        return ResultType(Unexpected<E>(Move(m_error)));
    }
    return func(Move(m_value));
}

template <typename T, typename E>
template <typename Func>
auto Opal::Expected<T, E>::Map(Func&& func) &&
{
    using ResultType = Expected<decltype(func(Move(m_value))), E>;
    if (!m_has_value)
    {
        return ResultType(Unexpected<E>(Move(m_error)));
    }
    return ResultType(func(Move(m_value)));
}
