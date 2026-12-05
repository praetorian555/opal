#pragma once

#include <stddef.h>

#include "common.h"
#include "container/expected.h"
#include "error-codes.h"
#include "opal/assert.h"
#include "type-traits.h"

namespace Opal
{

namespace Impl
{

/** Recursive union that provides raw, uninitialized storage for each alternative type. */
template <typename... T>
union VariantStorage
{
};

template <typename T, typename... Rest>
union VariantStorage<T, Rest...>
{
    T head;
    VariantStorage<Rest...> tail;

    VariantStorage() {}
    ~VariantStorage() {}
};

/**
 * Compile-time accessor that retrieves a reference to the value stored at a given
 * index within a VariantStorage.
 */
template <size_t Index, typename... Ts>
struct VariantAccessor;

/** Base case: Index == 0, return head. */
template <typename T, typename... Rest>
struct VariantAccessor<0, T, Rest...>
{
    static T& Get(VariantStorage<T, Rest...>& storage)
    {
        return storage.head;
    }
    static const T& Get(const VariantStorage<T, Rest...>& storage)
    {
        return storage.head;
    }
};

/** Recursive case: skip head, decrement index, recurse into tail. */
template <size_t Index, typename T, typename... Rest>
struct VariantAccessor<Index, T, Rest...>
{
    static auto& Get(VariantStorage<T, Rest...>& storage)
    {
        return VariantAccessor<Index - 1, Rest...>::Get(storage.tail);
    }
    static const auto& Get(const VariantStorage<T, Rest...>& storage)
    {
        return VariantAccessor<Index - 1, Rest...>::Get(storage.tail);
    }
};

/** Maps a type T to its zero-based index in a type list. Fails to compile if T is not found. */
template <typename T, typename... Rest>
struct TypeIndex
{
    static constexpr size_t k_index = 0;
};

template <typename T, typename First, typename... Rest>
struct TypeIndex<T, First, Rest...>
{
    static constexpr size_t k_index = Opal::SameAs<T, First> ? 0 : 1 + TypeIndex<T, Rest...>::k_index;
};

}  // namespace Impl

/**
 * Helper for creating a visitor from multiple lambdas via aggregate initialization.
 * Usage: v.Visit(Overloaded{[](i32 x) { ... }, [](f32 x) { ... }});
 */
template <typename... Visitors>
struct Overloaded : Visitors...
{
    using Visitors::operator()...;
};

template <typename... Visitors>
Overloaded(Visitors...) -> Overloaded<Visitors...>;

/**
 * A type-safe tagged union that holds exactly one value from the alternative types Ts.
 *
 * The default constructor initializes the first alternative. Copy is deleted, use Clone for that;
 * only move semantics are supported. Access of an alternative that is not the active one is a
 * contract violation.
 *
 * @tparam Ts The alternative types this variant can hold.
 */
template <typename... Ts>
class Variant
{
public:
    /** Default-constructs the first alternative type. */
    Variant()
    {
        auto& slot = Impl::VariantAccessor<0, Ts...>::Get(m_storage);
        using Type = Decay<decltype(slot)>::Type;
        new (&slot) Type();
        m_index = 0;
    }

    /**
     * Constructs the variant holding a value of type T.
     * T (after stripping references and cv-qualifiers) must be one of the alternative types in Ts.
     */
    template <typename T>
    Variant(T&& value)
    {
        using DecayT = Decay<T>::Type;
        constexpr size_t k_idx = Impl::TypeIndex<DecayT, Ts...>::k_index;
        auto& slot = Impl::VariantAccessor<k_idx, Ts...>::Get(m_storage);
        new (&slot) DecayT(std::forward<T>(value));
        m_index = k_idx;
    }

    Variant(const Variant& other) = delete;
    Variant& operator=(const Variant& other) = delete;

    /** Move-constructs from another variant, leaving the source in a moved-from state. */
    Variant(Variant&& other) noexcept
    {
        MoveFrom(other);
    }

    /** Move-assigns from another variant, destroying the current value first. */
    Variant& operator=(Variant&& other) noexcept
    {
        if (this == &other)
        {
            return *this;
        }
        Destroy();
        MoveFrom(other);
        return *this;
    }

    ~Variant()
    {
        Destroy();
    }

    /** Returns true if the variant currently holds a value of type T. */
    template <typename T>
    [[nodiscard]] bool IsActive() const
    {
        return m_index == Impl::TypeIndex<T, Ts...>::k_index;
    }

    /**
     * Get the stored value of type T.
     * @return A reference to the stored value, or ErrorCode::TypeMismatch when T is not the active alternative.
     */
    template <typename T>
    [[nodiscard]] auto Get() -> Expected<typename Decay<T>::Type&, ErrorCode>
    {
        using DecayT = Decay<T>::Type;
        using Result = Expected<DecayT&, ErrorCode>;
        constexpr size_t k_idx = Impl::TypeIndex<DecayT, Ts...>::k_index;
        if (k_idx != m_index)
        {
            return Result(Unexpected(ErrorCode::TypeMismatch));
        }
        return Result(Impl::VariantAccessor<k_idx, Ts...>::Get(m_storage));
    }

    template <typename T>
    [[nodiscard]] auto Get() const -> Expected<const typename Decay<T>::Type&, ErrorCode>
    {
        using DecayT = Decay<T>::Type;
        using Result = Expected<const DecayT&, ErrorCode>;
        constexpr size_t k_idx = Impl::TypeIndex<DecayT, Ts...>::k_index;
        if (k_idx != m_index)
        {
            return Result(Unexpected(ErrorCode::TypeMismatch));
        }
        return Result(Impl::VariantAccessor<k_idx, Ts...>::Get(m_storage));
    }

    /**
     * Get the stored value at the compile-time Index.
     * @return A reference to the stored value, or ErrorCode::TypeMismatch when Index is not the active alternative.
     */
    template <size_t Index>
    [[nodiscard]] auto Get()
    {
        using Result = Expected<decltype(Impl::VariantAccessor<Index, Ts...>::Get(m_storage)), ErrorCode>;
        if (Index != m_index)
        {
            return Result(Unexpected(ErrorCode::TypeMismatch));
        }
        return Result(Impl::VariantAccessor<Index, Ts...>::Get(m_storage));
    }

    template <size_t Index>
    [[nodiscard]] auto Get() const
    {
        using Result = Expected<decltype(Impl::VariantAccessor<Index, Ts...>::Get(m_storage)), ErrorCode>;
        if (Index != m_index)
        {
            return Result(Unexpected(ErrorCode::TypeMismatch));
        }
        return Result(Impl::VariantAccessor<Index, Ts...>::Get(m_storage));
    }

    /**
     * Get the stored value of type T when the caller knows T is the active alternative. Checked in a debug build only.
     * @return A reference to the stored value.
     */
    template <typename T>
    auto& GetUnchecked()
    {
        using DecayT = Decay<T>::Type;
        constexpr size_t k_idx = Impl::TypeIndex<DecayT, Ts...>::k_index;
        OPAL_ASSERT(k_idx == m_index, "Requested alternative is not the active one");
        return Impl::VariantAccessor<k_idx, Ts...>::Get(m_storage);
    }

    template <typename T>
    const auto& GetUnchecked() const
    {
        using DecayT = Decay<T>::Type;
        constexpr size_t k_idx = Impl::TypeIndex<DecayT, Ts...>::k_index;
        OPAL_ASSERT(k_idx == m_index, "Requested alternative is not the active one");
        return Impl::VariantAccessor<k_idx, Ts...>::Get(m_storage);
    }

    /**
     * Get the stored value at the compile-time Index when the caller knows it is the active alternative. Checked in a debug
     * build only.
     * @return A reference to the stored value.
     */
    template <size_t Index>
    auto& GetUnchecked()
    {
        OPAL_ASSERT(Index == m_index, "Requested alternative is not the active one");
        return Impl::VariantAccessor<Index, Ts...>::Get(m_storage);
    }

    template <size_t Index>
    const auto& GetUnchecked() const
    {
        OPAL_ASSERT(Index == m_index, "Requested alternative is not the active one");
        return Impl::VariantAccessor<Index, Ts...>::Get(m_storage);
    }

    /** Returns the zero-based index of the currently active alternative. */
    [[nodiscard]] size_t GetIndex() const
    {
        return m_index;
    }

    /**
     * Creates a deep clone of this variant. The active alternative is copied with Opal::Clone.
     * @param allocator Optional allocator to pass to the Clone call of an alternative that is not plain data.
     * @return The clone, or the error copying the active alternative reported.
     * @note Ends the program through the contract violation handler when the variant is in a moved-from state.
     */
    [[nodiscard]] Expected<Variant, ErrorCode> Clone(AllocatorBase* allocator = nullptr) const
        requires(Clonable<Ts> && ...)
    {
        VerifyNotEmpty();
        Variant result;
        result.Destroy();
        OPAL_TRY(Tables::k_clone[m_index](result.m_storage, m_storage, allocator));
        result.m_index = m_index;
        return Expected<Variant, ErrorCode>(Move(result));
    }

    /**
     * Calls the visitor with the active alternative's value.
     * The visitor must be callable with every alternative type, and all
     * overloads must return the same type.
     * @param visitor A callable (or Overloaded set of callables) to invoke.
     * @return The value returned by the visitor.
     */
    /**
     * @note Ends the program through the contract violation handler when the variant is in a moved-from state.
     */
    template <typename Visitor>
    auto Visit(Visitor&& visitor)
    {
        VerifyNotEmpty();
        return VisitDispatch(std::forward<Visitor>(visitor), std::make_index_sequence<sizeof...(Ts)>{});
    }

    /**
     * @note Ends the program through the contract violation handler when the variant is in a moved-from state.
     */
    template <typename Visitor>
    auto Visit(Visitor&& visitor) const
    {
        VerifyNotEmpty();
        return VisitDispatch(std::forward<Visitor>(visitor), std::make_index_sequence<sizeof...(Ts)>{});
    }

    /**
     * Calls the visitor with the active alternative's value.
     * Unlike Visit(), the visitor does not need to handle every alternative type.
     * Unhandled types are silently ignored. The return type is always void.
     * @param visitor A callable (or Overloaded set of callables) to invoke.
     */
    /**
     * @note Ends the program through the contract violation handler when the variant is in a moved-from state.
     */
    template <typename Visitor>
    void VisitPartial(Visitor&& visitor)
    {
        VerifyNotEmpty();
        auto combined = Overloaded{std::forward<Visitor>(visitor), [](const auto&) {}};
        VisitDispatch(combined, std::make_index_sequence<sizeof...(Ts)>{});
    }

    /**
     * @note Ends the program through the contract violation handler when the variant is in a moved-from state.
     */
    template <typename Visitor>
    void VisitPartial(Visitor&& visitor) const
    {
        VerifyNotEmpty();
        auto combined = Overloaded{std::forward<Visitor>(visitor), [](const auto&) {}};
        VisitDispatch(combined, std::make_index_sequence<sizeof...(Ts)>{});
    }

private:
    using Storage = Impl::VariantStorage<Ts...>;

    // Per-alternative operation implementations, instantiated once per index.

    template <size_t I>
    static void DestroyAt(Storage& storage)
    {
        auto& slot = Impl::VariantAccessor<I, Ts...>::Get(storage);
        using Type = Decay<decltype(slot)>::Type;
        slot.~Type();
    }

    template <size_t I>
    static void MoveAt(Storage& dst, Storage& src)
    {
        auto& src_slot = Impl::VariantAccessor<I, Ts...>::Get(src);
        auto& dst_slot = Impl::VariantAccessor<I, Ts...>::Get(dst);
        using Type = Decay<decltype(dst_slot)>::Type;
        new (&dst_slot) Type(Move(src_slot));
        src_slot.~Type();
    }

    template <size_t I>
    static ErrorCode CloneAlternative(Storage& dst, const Storage& src, AllocatorBase* allocator)
    {
        const auto& src_slot = Impl::VariantAccessor<I, Ts...>::Get(src);
        auto& dst_slot = Impl::VariantAccessor<I, Ts...>::Get(dst);
        return Opal::CloneAt(&dst_slot, src_slot, allocator);
    }

    // Function pointer tables, built at compile time via index_sequence pack expansion.

    using DestroyFn = void (*)(Storage&);
    using MoveFn = void (*)(Storage&, Storage&);
    using CloneFn = ErrorCode (*)(Storage&, const Storage&, AllocatorBase*);

    template <typename>
    struct FnTables;

    template <size_t... Is>
    struct FnTables<std::index_sequence<Is...>>
    {
        static constexpr DestroyFn k_destroy[] = {&DestroyAt<Is>...};
        static constexpr MoveFn k_move[] = {&MoveAt<Is>...};
        static constexpr CloneFn k_clone[] = {&CloneAlternative<Is>...};
    };

    using Tables = FnTables<std::make_index_sequence<sizeof...(Ts)>>;

    void Destroy()
    {
        if (m_index < sizeof...(Ts))
        {
            Tables::k_destroy[m_index](m_storage);
            m_index = static_cast<size_t>(-1);
        }
    }

    void MoveFrom(Variant& other)
    {
        if (other.m_index < sizeof...(Ts))
        {
            Tables::k_move[other.m_index](m_storage, other.m_storage);
            m_index = other.m_index;
            other.m_index = static_cast<size_t>(-1);
        }
    }

    // Per-alternative visit implementations.

    template <size_t Index, typename ReturnType, typename Visitor>
    static ReturnType VisitAt(Visitor&& visitor, Storage& storage)
    {
        return std::forward<Visitor>(visitor)(Impl::VariantAccessor<Index, Ts...>::Get(storage));
    }

    template <size_t Index, typename ReturnType, typename Visitor>
    static ReturnType ConstVisitAt(Visitor&& visitor, const Storage& storage)
    {
        return std::forward<Visitor>(visitor)(Impl::VariantAccessor<Index, Ts...>::Get(storage));
    }

    template <typename Visitor, size_t... Indices>
    auto VisitDispatch(Visitor&& visitor, std::index_sequence<Indices...>)
    {
        using ReturnType = decltype(std::forward<Visitor>(visitor)(Impl::VariantAccessor<0, Ts...>::Get(m_storage)));
        using VisitFn = ReturnType (*)(Visitor&&, Storage&);
        const VisitFn table[] = {&VisitAt<Indices, ReturnType, Visitor>...};
        return table[m_index](std::forward<Visitor>(visitor), m_storage);
    }

    template <typename Visitor, size_t... Indices>
    auto VisitDispatch(Visitor&& visitor, std::index_sequence<Indices...>) const
    {
        using ReturnType = decltype(std::forward<Visitor>(visitor)(Impl::VariantAccessor<0, Ts...>::Get(m_storage)));
        using VisitConstFn = ReturnType (*)(Visitor&&, const Storage&);
        const VisitConstFn table[] = {&ConstVisitAt<Indices, ReturnType, Visitor>...};
        return table[m_index](std::forward<Visitor>(visitor), m_storage);
    }

    void VerifyNotEmpty() const
    {
        OPAL_VERIFY(m_index < sizeof...(Ts), "Variant is in a moved-from state");
    }

    Storage m_storage;
    size_t m_index = static_cast<size_t>(-1);
};

}  // namespace Opal
