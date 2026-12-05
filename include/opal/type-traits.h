#pragma once

#include <stddef.h>
#include <type_traits>
#include <utility>

#include "types.h"

namespace Opal
{
// ------------------------------------------------------------------------------------------------
// Reference and const removal utilities.
// ------------------------------------------------------------------------------------------------

/** Strips lvalue and rvalue reference qualifiers from T. */
template <typename T>
struct RemoveReference
{
    using Type = T;
};

template <typename T>
struct RemoveReference<T&>
{
    using Type = T;
};

template <typename T>
struct RemoveReference<T&&>
{
    using Type = T;
};

/** Strips top-level const and volatile qualifiers from T. */
template <typename T>
struct RemoveConstVolatile
{
    using Type = T;
};

template <typename T>
struct RemoveConstVolatile<const T>
{
    using Type = T;
};

template <typename T>
struct RemoveConstVolatile<volatile T>
{
    using Type = T;
};

template <typename T>
struct RemoveConstVolatile<const volatile T>
{
    using Type = T;
};

/** Alias for RemoveReference<T>::Type. */
template <typename T>
using RemoveReferenceType = typename RemoveReference<T>::Type;

/**
 * Casts value to an rvalue reference, enabling move semantics.
 * Equivalent to std::move.
 */
template <typename T>
RemoveReferenceType<T>&& Move(T&& value)
{
    return static_cast<RemoveReferenceType<T>&&>(value);
}

// ------------------------------------------------------------------------------------------------
// Raw array utilities.
// ------------------------------------------------------------------------------------------------

/** True if T is a raw C array (bounded T[N] or unbounded T[]). */
template <typename T>
static constexpr bool k_is_raw_array = false;

template <typename T>
static constexpr bool k_is_raw_array<T[]> = true;

template <typename T, size_t N>
static constexpr bool k_is_raw_array<T[N]> = true;

/** Concept: T is a raw C array (bounded or unbounded). */
template <typename T>
concept RawArray = k_is_raw_array<T>;

/** Returns the number of elements in a bounded raw array. */
template <typename T, size_t N>
size_t GetRawArraySize(const T (&)[N]) { return N; }

/** Strips one array dimension from a raw array type. For T[N] or T[], yields T. */
template <typename T>
struct RemoveExtent
{
    using Type = T;
};

template <typename T>
struct RemoveExtent<T[]>
{
    using Type = T;
};

template <typename T, size_t N>
struct RemoveExtent<T[N]>
{
    using Type = T;
};

/**
 * Performs type decay, the way passing an argument by value does: strips the reference, then turns an array into a pointer to
 * its element and a function into a pointer to it, and strips const and volatile from anything else. Equivalent to std::decay.
 */
template <typename T>
struct Decay
{
    using Type = std::decay_t<T>;
};

// ------------------------------------------------------------------------------------------------
// Compile-time type property checks.
// ------------------------------------------------------------------------------------------------

/** True if T is void. */
template <typename T>
inline constexpr bool k_is_void_value = false;

template <>
inline constexpr bool k_is_void_value<void> = true;

/** True if T is a pointer type. */
template <typename T>
inline constexpr bool k_is_pointer_value = false;

template <typename T>
inline constexpr bool k_is_pointer_value<T*> = true;

/** True if T is an lvalue or rvalue reference. */
template <typename T>
inline constexpr bool k_is_reference_value = false;

template <typename T>
inline constexpr bool k_is_reference_value<T&> = true;

template <typename T>
inline constexpr bool k_is_reference_value<T&&> = true;

/** True if T is an lvalue reference. */
template <typename T>
inline constexpr bool k_is_lvalue_reference_value = false;

template <typename T>
inline constexpr bool k_is_lvalue_reference_value<T&> = true;

/**
 * Casts value back to the reference category it was passed with, preserving it across a call.
 * Equivalent to std::forward.
 */
template <typename T>
T&& Forward(RemoveReferenceType<T>& value)
{
    return static_cast<T&&>(value);
}

template <typename T>
T&& Forward(RemoveReferenceType<T>&& value)
{
    static_assert(!k_is_lvalue_reference_value<T>, "Cannot forward an rvalue as an lvalue");
    return static_cast<T&&>(value);
}

/** True if T is const-qualified. */
template <typename T>
inline constexpr bool k_is_const_value = false;

template <typename T>
inline constexpr bool k_is_const_value<const T> = true;

/** True if T is a C-style array (e.g. int[5]). */
template <typename T>
inline constexpr bool k_is_array_literal_value = false;

template <typename T, u64 N>
inline constexpr bool k_is_array_literal_value<T[N]> = true;

/**
 * True if a From converts to a To by itself, the way an argument converts to a parameter. A conversion that has to be asked
 * for does not count: an explicit constructor, a pointer to a base class to a pointer to a class derived from it, void* to
 * another pointer, a number to an enum. Equivalent to std::is_convertible.
 */
template <typename From, typename To>
inline constexpr bool k_is_convertible_value = std::is_convertible_v<From, To>;

/**
 * True if a To can be built from a From, as in `To object(from)`. An explicit constructor counts. A cast between unrelated
 * types, such as a pointer to an integer, does not. Equivalent to std::is_constructible with the arguments swapped.
 */
template <typename From, typename To>
inline constexpr bool k_is_constructible_value = std::is_constructible_v<To, From>;

/** Concept: a From converts to a To by itself. See k_is_convertible_value. */
template <typename From, typename To>
concept Convertible = k_is_convertible_value<From, To>;

/** Concept: a To can be built from a From. See k_is_constructible_value. */
template <typename From, typename To>
concept Constructible = k_is_constructible_value<From, To>;

// ------------------------------------------------------------------------------------------------
// Conditional type selection.
// ------------------------------------------------------------------------------------------------

/** Selects T1 if k_test is true, T2 otherwise. Equivalent to std::conditional. */
template <bool k_test, typename T1, typename T2>
struct Conditional
{
    using Type = T1;
};

template <typename T1, typename T2>
struct Conditional<false, T1, T2>
{
    using Type = T2;
};

/** Alias for Conditional<k_test, T1, T2>::Type. */
template <bool k_test, typename T1, typename T2>
using ConditionalType = typename Conditional<k_test, T1, T2>::Type;

// ------------------------------------------------------------------------------------------------
// Type identity check.
// ------------------------------------------------------------------------------------------------

/** True if the two types are exactly the same. */
template <typename, typename>
inline constexpr bool k_is_same_value = false;

template <typename T>
inline constexpr bool k_is_same_value<T, T> = true;

/** Always false, but dependent on T, so a static_assert reading it only fires once the template using it is instantiated. */
template <typename>
inline constexpr bool k_always_false_value = false;

// ------------------------------------------------------------------------------------------------
// Basic type concepts.
// ------------------------------------------------------------------------------------------------

/** Concept: T is a pointer type. */
template <typename T>
concept Pointer = k_is_pointer_value<T>;

/** Concept: T is a reference type (lvalue or rvalue). */
template <typename T>
concept Reference = k_is_reference_value<T>;

/** Concept: T is a C-style array literal. */
template <typename T>
concept ArrayLiteral = k_is_array_literal_value<T>;

/** Concept: T and U are exactly the same type. */
template <typename T, typename U>
concept SameAs = k_is_same_value<T, U>;

/** Concept: T supports == and != returning bool. */
template <typename T>
concept EqualityComparable = requires(T a, T b) {
    { a == b } -> SameAs<bool>;
    { a != b } -> SameAs<bool>;
};

// ------------------------------------------------------------------------------------------------
// Construction, assignment, and lifetime concepts.
// ------------------------------------------------------------------------------------------------

/** Concept: T can be value-initialized with T{}. */
template <typename T>
concept DefaultConstructable = requires { T{}; };

/** Concept: T can be copy-constructed from a const lvalue. */
template <typename T>
concept CopyConstructable = requires(T a) { T{a}; };

/** Concept: T can be move-constructed from an rvalue. */
template <typename T>
concept MoveConstructable = requires(T a) { T{Move(a)}; };

/** Concept: T can be copy-assigned. */
template <typename T>
concept CopyAssignable = requires(T a, T b) { a = b; };

/** Concept: T can be move-assigned. */
template <typename T>
concept MoveAssignable = requires(T a, T b) { a = Move(b); };

/** Concept: T can be explicitly destroyed. */
template <typename T>
concept Destructible = requires(T a) {
    {
        a.~T()
    };
};

// ------------------------------------------------------------------------------------------------
// Sub-type getters for iterator support.
// ------------------------------------------------------------------------------------------------

/** Concept: T has a nested difference_type alias. */
template <typename T>
concept HasDifferenceSubType = requires { typename T::difference_type; };

/** Extracts the difference_type from T. Defaults to void if not present. Specializes to i64 for pointers. */
template <typename T>
struct DifferenceTypeGetter
{
    using Type = void;
};

template <typename T>
    requires HasDifferenceSubType<T>
struct DifferenceTypeGetter<T>
{
    using Type = typename T::difference_type;
};

template <typename T>
struct DifferenceTypeGetter<T*>
{
    using Type = i64;
};

/** Concept: T has a nested reference alias. */
template <typename T>
concept HasReferenceSubType = requires { typename T::reference; };

/** Extracts the reference type from T. Defaults to void if not present. Specializes to T& for pointers. */
template <typename T>
struct ReferenceTypeGetter
{
    using Type = void;
};

template <typename T>
    requires HasReferenceSubType<T>
struct ReferenceTypeGetter<T>
{
    using Type = typename T::reference;
};

template <typename T>
struct ReferenceTypeGetter<T*>
{
    using Type = T&;
};

/** Concept: T has a nested value_type alias. */
template <typename T>
concept HasValueSubType = requires { typename T::value_type; };

/** Extracts the value_type from T. Defaults to void if not present. */
template <typename T>
struct ValueTypeGetter
{
    using Type = void;
};

template <typename T>
    requires HasValueSubType<T>
struct ValueTypeGetter<T>
{
    using Type = typename T::value_type;
};

// ------------------------------------------------------------------------------------------------
// Iterator concepts.
// ------------------------------------------------------------------------------------------------

/** Concept: I satisfies the basic iterator requirements (dereference, increment, copy, assign, destroy). */
template <typename I>
concept Iterator = requires(I i) {
    { *i } -> SameAs<typename ReferenceTypeGetter<I>::Type>;
    { ++i } -> SameAs<I&>;
    { *i++ } -> SameAs<typename ReferenceTypeGetter<I>::Type>;
} && CopyConstructable<I> && CopyAssignable<I> && Destructible<I>;

/** Concept: I is an Iterator that also supports equality comparison and post-increment. */
template <typename I>
concept InputIterator = Iterator<I> && EqualityComparable<I> && requires(I i) {
    { i++ };
};

/** Concept: I is an InputIterator that is also default-constructible and post-increment returns I. */
template <typename I>
concept ForwardIterator = InputIterator<I> && DefaultConstructable<I> && requires(I i) {
    { i++ } -> SameAs<I>;
};

/** Concept: I is a ForwardIterator that also supports decrement. */
template <typename I>
concept BidirectionalIterator = ForwardIterator<I> && requires(I i) {
    {
        --i
    } -> SameAs<I&>;
    {
        i--
    } -> SameAs<I>;
    {
        *i--
    } -> SameAs<typename ReferenceTypeGetter<I>::Type>;
};

/** Concept: I is a BidirectionalIterator that also supports arithmetic, subscript, and comparison. */
template <typename I>
concept RandomAccessIterator = BidirectionalIterator<I> && requires(I i, I j, typename DifferenceTypeGetter<I>::Type n) {
    {
        i += n
    } -> SameAs<I&>;
    {
        i + n
    } -> SameAs<I>;
    {
        n + i
    } -> SameAs<I>;
    {
        i -= n
    } -> SameAs<I&>;
    {
        i - n
    } -> SameAs<I>;
    {
        i - j
    } -> Convertible<typename DifferenceTypeGetter<I>::Type>;
    {
        i[n]
    } -> SameAs<typename ReferenceTypeGetter<I>::Type>;
    {
        i < j
    } -> SameAs<bool>;
    {
        i > j
    } -> SameAs<bool>;
    {
        i <= j
    } -> SameAs<bool>;
    {
        i >= j
    } -> SameAs<bool>;
};

/**
 * Concept: I is a RandomAccessIterator over elements that sit one after another in memory, so the address of one element is
 * enough to reach those that follow it. A pointer is one. An iterator class says so itself, with
 * `static constexpr bool k_is_contiguous = true;`. A reverse iterator is not one, and neither is the iterator of a standard
 * container unless it is a pointer: code that needs the memory of such a container takes the container as a ContiguousRange.
 */
template <typename I>
concept ContiguousIterator = RandomAccessIterator<I> && (Pointer<I> || requires { requires I::k_is_contiguous; });

// ------------------------------------------------------------------------------------------------
// Range concepts.
// ------------------------------------------------------------------------------------------------

/**
 * Concept: T has the members begin() and end(), returning RandomAccessIterators, and empty(). Its elements can be reached
 * by index, but may be anywhere in memory: see ContiguousRange.
 */
template <typename T>
concept Range = requires(T& t) {
    {
        t.begin()
    } -> RandomAccessIterator;
    {
        t.end()
    } -> RandomAccessIterator;
    {
        t.empty()
    } -> SameAs<bool>;
};

/**
 * Concept: T is a Range whose elements sit one after another in memory, so they can be read as one block starting at the
 * first. It holds when the iterators are ContiguousIterators, or when T hands out a pointer to its first element through
 * GetData() or data(), which is how a standard container says it.
 */
template <typename T>
concept ContiguousRange = Range<T> && (requires(T& t) {
    {
        t.begin()
    } -> ContiguousIterator;
} || requires(T& t) {
    {
        t.GetData()
    } -> SameAs<decltype(&*t.begin())>;
} || requires(T& t) {
    {
        t.data()
    } -> SameAs<decltype(&*t.begin())>;
});

/**
 * Concept: T is a Range that is not a reference type.
 *
 * For telling an rvalue overload apart from a `const&` one when the parameter is written as `T&&`,
 * which is a forwarding reference and would otherwise swallow non-const lvalues. Being a concept
 * rather than a bare `!k_is_reference_value<T>` matters: an atomic constraint has to be spelled the
 * same way in a declaration and its out-of-line definition, and the two live in different scopes,
 * so one of them has to qualify the name. Concept-ids are compared by which concept they name, so
 * the qualification stops mattering.
 */
template <typename T>
concept NonReferenceRange = Range<T> && !k_is_reference_value<T>;

// ------------------------------------------------------------------------------------------------
// Type matching utilities.
// ------------------------------------------------------------------------------------------------

/**
 * @brief Compile-time check if a type matches any of the provided candidate types.
 * @tparam Ref The reference type to check.
 * @tparam Candidates Pack of candidate types to compare against.
 * @return constexpr bool True if Ref matches any of the Candidates, false otherwise.
 */
template <typename Ref, typename ...Candidates>
inline constexpr bool k_is_any_value = (k_is_same_value<Ref, Candidates> || ...);

/**
 * @brief Concept that checks if a type is one of several candidate types.
 * @tparam Ref The reference type to check.
 * @tparam Candidates Pack of candidate types to compare against.
 * @example
 *   template <typename T>
 *   requires AnyOf<T, int, float, double>
 *   void processNumericType(T value) {
 *       // Implementation
 *   }
 *
 *   template <typename T>
 *   void processNumericType(T value) requires AnyOf<T, int, float, double> {
 *       // Implementation
 *   }
 *
 *   void processNumericType(AnyOf<int, float, double> auto value) {
 *       // Implementation
 *   }
 */
template <typename Ref, typename ...Candidates>
concept AnyOf = k_is_any_value<Ref, Candidates...>;

// ------------------------------------------------------------------------------------------------
// Numeric type concepts.
// ------------------------------------------------------------------------------------------------

/**
 * @brief Concept that checks if a type is a floating point type.
 * @tparam T The type to be evaluated.
 * @example
 *      static_assert(FloatingPoint<float>);
 *      static_assert(FloatingPoint<f64>);
 *      static_assert(!FloatingPoint<int>);
 */
template <typename T>
concept FloatingPoint = AnyOf<T, f32, f64>;

/**
 * @brief Concept that checks if a type is an integral type.
 * @tparam T The type to be evaluated.
 * @example
 *      static_assert(Integral<int>);
 *      static_assert(Integral<u32>);
 *      static_assert(!Integral<double>);
 */
template <typename T>
concept Integral = AnyOf<T, u8, u16, u32, u64, i8, i16, i32, i64, long, long unsigned, char8, char16, uchar32>;

/**
 * Concept: T is an Integral type that can hold a negative value. For a character type the answer is the platform's: char16
 * and uchar32 never are, and char8 is where the compiler makes plain char signed.
 */
template <typename T>
concept SignedIntegral = Integral<T> && (static_cast<T>(-1) < static_cast<T>(1));

/** Concept: T is an Integral type that cannot hold a negative value. */
template <typename T>
concept UnsignedIntegral = Integral<T> && (static_cast<T>(-1) > static_cast<T>(1));

/**
 * @brief Concept that checks if a type is either an integral or a floating point type.
 * @tparam T The type to be evaluated.
 * @example
 *      template <IntegralOrFloatingPoint T>
 *      T add(T a, T b) {
 *          return a + b;
 *      }
 *
 *      static_assert(IntegralOrFloatingPoint<int>);
 *      static_assert(IntegralOrFloatingPoint<double>);
 *      static_assert(!IntegralOrFloatingPoint<bool>);
 */
template <typename T>
concept IntegralOrFloatingPoint = Integral<T> || FloatingPoint<T>;

// ------------------------------------------------------------------------------------------------
// Triviality and layout concepts.
// ------------------------------------------------------------------------------------------------

/** Concept: T is trivially copyable (can be safely memcpy'd). */
template <typename T>
concept IsTriviallyCopyable = __is_trivially_copyable(T);

/** Concept: T has standard layout (compatible with C struct layout). */
template <typename T>
concept IsStandardLayout = __is_standard_layout(T);

/** Concept: T is a POD (Plain Old Data) type, i.e. both trivially copyable and standard layout. */
template <typename T>
concept IsPOD = IsTriviallyCopyable<T> && IsStandardLayout<T>;

/**
 * Concept: T's value is fully determined by its bytes, so comparing two objects with memcmp gives
 * the same answer as comparing them with ==. False for types with padding bits, and for
 * floating-point types, where -0.0 and 0.0 compare equal with differing bytes.
 */
template <typename T>
concept HasUniqueObjectRepresentations = __has_unique_object_representations(T);

/**
 * Asks a holder of one value - Optional, Expected - to construct it in place from the arguments that follow, rather than
 * to take a value that was built elsewhere: Optional<T>(k_in_place, args...).
 */
struct InPlaceTag
{
    explicit InPlaceTag() = default;
};
inline constexpr InPlaceTag k_in_place{};

}  // namespace Opal
