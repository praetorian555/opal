#pragma once

#include <cerrno>
#include <cstdlib>
#include <limits>

#include "container/scope-ptr.h"
#include "opal/common.h"
#include "opal/container/array-view.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/hash-map.h"
#include "opal/container/string-view.h"
#include "opal/container/string.h"
#include "opal/export.h"
#include "opal/try.h"

OPAL_START_EXPORTED_TYPES

namespace Opal
{

/**
 * @brief Outcome of parsing a command line. Asking for help or the version is an ordinary thing for a user to do, so
 *        both are reported here rather than raised.
 */
enum class ProgramArgumentsResult : u8
{
    /** Every argument parsed and every required argument was present. */
    Success = 0,
    /** The user passed "help" or "--help". The help text has already been printed. */
    HelpRequested = 1,
    /** The user passed "version" or "--version". The version has already been printed. */
    VersionRequested = 2,
    /** A required argument was missing, or a value was not valid for its argument. */
    InvalidArgument = 3,
    /** Parsing ran out of memory. */
    OutOfMemory = 4,
};

namespace Impl
{

/**
 * @brief Base class for all program argument definitions. Stores the argument name, description, and whether it is
 * optional. Subclasses implement SetValue to parse and store the argument value.
 */
struct ProgramArgumentDefinition
{
    StringUtf8 m_name;
    StringUtf8 m_description;
    bool m_is_optional;
    /** Allocator of the builder that holds the definition, for what the definition copies. Null means the default allocator. */
    AllocatorBase* m_allocator = nullptr;

    ProgramArgumentDefinition(StringUtf8 in_name, StringUtf8 in_desc, bool in_is_optional)
        : m_name(std::move(in_name)), m_description(std::move(in_desc)), m_is_optional(in_is_optional)
    {
        OPAL_VERIFY(!m_name.IsEmpty(), "Name of the argument can't be empty");
        OPAL_VERIFY(!m_description.IsEmpty(), "Description of the argument can't be empty");
    }

    virtual ~ProgramArgumentDefinition() = default;

    /**
     * @brief Parse the string and store the result in the destination variable.
     * @param str String representation of the argument value.
     * @return ErrorCode::Success, ErrorCode::InvalidArgument when the value is not valid for this argument, or
     *         ErrorCode::OutOfMemory when the value could not be stored.
     */
    [[nodiscard]] virtual ErrorCode SetValue(const StringUtf8& str) = 0;

    /**
     * @brief Return the list of allowed value strings for this argument. Used by ShowHelp to display possible values.
     *        Returns possible values converted to strings, or mapping keys for enum/mapped arguments.
     * @return Array of allowed value strings, or empty array if any value is accepted. ErrorCode::OutOfMemory when the strings
     *         could not be made.
     */
    [[nodiscard]] virtual Expected<DynamicArray<StringUtf8>, ErrorCode> GetAllowedValues() const { return DynamicArray<StringUtf8>{}; }

    static bool IsValueAllowed(const StringUtf8& value, const ArrayView<StringUtf8>& values);
};

/**
 * @brief Typed base class for scalar program argument definitions. Stores the destination reference, possible values,
 *        and possible value mappings. Provides common logic for value validation and mapping lookup.
 * @tparam T Type of the argument value (e.g., i32, StringUtf8, bool, or an enum type).
 */
template <typename T>
struct TypedProgramArgumentDefinitionBase : ProgramArgumentDefinition
{
    DynamicArray<T> m_possible_values;
    HashMap<StringUtf8, T> m_possible_value_mappings;
    Ref<T> m_dest_value;

    TypedProgramArgumentDefinitionBase(StringUtf8 name, StringUtf8 desc, bool is_optional, DynamicArray<T> possible_values,
                                       HashMap<StringUtf8, T> possible_value_mappings, Ref<T> dest_value)
        : ProgramArgumentDefinition(std::move(name), std::move(desc), is_optional),
          m_possible_values(std::move(possible_values)),
          m_possible_value_mappings(std::move(possible_value_mappings)),
          m_dest_value(std::move(dest_value))
    {
    }

    /** @brief Write the parsed value to the destination variable. */
    void SetDestinationValue(T value) { *m_dest_value = std::move(value); }

    /** @brief Check if an explicit list of possible values has been provided. */
    [[nodiscard]] bool HasPossibleValues() const { return !m_possible_values.IsEmpty(); }
    /** @brief Check if a string-to-value mapping has been provided. */
    [[nodiscard]] bool HasPossibleValueMappings() const { return m_possible_value_mappings.GetSize() != 0; }

    /**
     * @brief Check if a value is in the list of possible values. Returns true if no possible values are set.
     * @param value Value to check.
     * @return True if the value is allowed.
     */
    bool IsPossibleValue(const T& value)
    {
        if (m_possible_values.IsEmpty())
        {
            return true;
        }
        for (const T& possible_value : m_possible_values)
        {
            if (value == possible_value)
            {
                return true;
            }
        }
        return false;
    }

    /**
     * @brief Look up a value by its string key in the possible value mappings.
     * @param key String key to look up.
     * @return Pointer to the mapped value, or nullptr when the key has no mapping.
     */
    const T* FindValueFromMapping(const StringUtf8& key)
    {
        const auto& it = m_possible_value_mappings.Find(key);
        if (it != m_possible_value_mappings.end())
        {
            return &it->value;
        }
        return nullptr;
    }

    [[nodiscard]] Expected<DynamicArray<StringUtf8>, ErrorCode> GetAllowedValues() const override
    {
        DynamicArray<StringUtf8> result(m_allocator);
        if (!m_possible_values.IsEmpty())
        {
            for (const T& val : m_possible_values)
            {
                if constexpr (SameAs<T, StringUtf8>)
                {
                    OPAL_TRY_LET(StringUtf8 copy, Clone(val, m_allocator));
                    OPAL_TRY(result.PushBack(Move(copy)));
                }
                else if constexpr (Integral<T>)
                {
                    OPAL_TRY_LET(StringUtf8 text, NumberToString(val, NumberSystemBase::Decimal, false, m_allocator));
                    OPAL_TRY(result.PushBack(Move(text)));
                }
            }
        }
        else if (m_possible_value_mappings.GetSize() != 0)
        {
            for (const auto& pair : m_possible_value_mappings)
            {
                OPAL_TRY_LET(StringUtf8 copy, Clone(pair.key, m_allocator));
                OPAL_TRY(result.PushBack(Move(copy)));
            }
        }
        return result;
    }
};

/**
 * @brief Primary template for typed program argument definitions. This is a fallback that reports NotImplemented on SetValue,
 *        meaning the type is not directly supported. Specializations below handle bool, integral types, enums,
 *        strings, and dynamic arrays.
 * @tparam T Type of the argument value.
 */
template <typename T>
struct TypedProgramArgumentDefinition final : TypedProgramArgumentDefinitionBase<T>
{
    TypedProgramArgumentDefinition(Ref<T> dest, StringUtf8 name, StringUtf8 desc, bool is_optional, DynamicArray<T> possible_values,
                                   HashMap<StringUtf8, T> possible_value_mappings)
        : TypedProgramArgumentDefinitionBase<T>(std::move(name), std::move(desc), is_optional, std::move(possible_values),
                                                std::move(possible_value_mappings), std::move(dest))
    {
    }

    ErrorCode SetValue(const StringUtf8&) override { return ErrorCode::NotImplemented; }
};

/** @brief Concept that checks if T is an enum type. */
template <typename T>
concept IsEnum = std::is_enum_v<T>;

/** @brief Helper trait to detect DynamicArray types. */
template <typename T>
inline constexpr bool k_is_dynamic_array_value = false;
template <typename T>
inline constexpr bool k_is_dynamic_array_value<DynamicArray<T>> = true;
/** @brief Concept that checks if T is a DynamicArray instantiation. */
template <typename T>
concept IsDynamicArray = k_is_dynamic_array_value<T>;

/** @brief Concept for types that can be elements of a DynamicArray program argument (integral, enum, or string, but not bool). */
template <typename T>
concept ValidDynamicArrayElement = (Integral<T> || IsEnum<T> || SameAs<T, StringUtf8>) && !SameAs<T, bool>;

/**
 * @brief Specialization for enum types. Requires a string-to-enum mapping to be provided.
 *        SetValue looks up the string in the mapping and stores the corresponding enum value.
 * @tparam T Enum type.
 */
template <IsEnum T>
struct TypedProgramArgumentDefinition<T> final : TypedProgramArgumentDefinitionBase<T>
{
    TypedProgramArgumentDefinition(Ref<T> dest, StringUtf8 name, StringUtf8 desc, bool is_optional, DynamicArray<T> possible_values,
                                   HashMap<StringUtf8, T> possible_value_mappings)
        : TypedProgramArgumentDefinitionBase<T>(std::move(name), std::move(desc), is_optional, std::move(possible_values),
                                                std::move(possible_value_mappings), std::move(dest))
    {
        OPAL_VERIFY(!TypedProgramArgumentDefinitionBase<T>::HasPossibleValues(),
                    "Enum program argument needs to have populated possible_values_mapping, not possible_values");
        OPAL_VERIFY(TypedProgramArgumentDefinitionBase<T>::HasPossibleValueMappings(),
                    "Enum program argument needs to have populated possible_values_mapping");
    }

    ErrorCode SetValue(const StringUtf8& str) override
    {
        const T* value = TypedProgramArgumentDefinitionBase<T>::FindValueFromMapping(str);
        if (value == nullptr)
        {
            return ErrorCode::InvalidArgument;
        }
        OPAL_TRY_LET(T copy, Opal::Clone(*value));
        TypedProgramArgumentDefinitionBase<T>::SetDestinationValue(Move(copy));
        return ErrorCode::Success;
    }
};

/**
 * @return True when all of @p str is one number that fits T, in decimal, hexadecimal with 0x or octal with 0; an
 *         unsigned type takes no sign. Anything else, "lots" or "4x", is not a value.
 */
template <Integral T>
bool ParseWholeNumber(const StringUtf8& str, T& out)
{
    const char* text = *str;
    if (str.IsEmpty() || text == nullptr || text[0] == ' ')
    {
        return false;
    }
    char* end = nullptr;
    errno = 0;
    if constexpr (SignedIntegral<T>)
    {
        const long long parsed = strtoll(text, &end, 0);
        if (errno != 0 || end != text + str.GetSize() || parsed < static_cast<long long>(std::numeric_limits<T>::min()) ||
            parsed > static_cast<long long>(std::numeric_limits<T>::max()))
        {
            return false;
        }
        out = static_cast<T>(parsed);
    }
    else
    {
        if (text[0] == '-' || text[0] == '+')
        {
            return false;
        }
        const unsigned long long parsed = strtoull(text, &end, 0);
        if (errno != 0 || end != text + str.GetSize() || parsed > static_cast<unsigned long long>(std::numeric_limits<T>::max()))
        {
            return false;
        }
        out = static_cast<T>(parsed);
    }
    return true;
}

/**
 * @brief Specialization for integral types. Parses the string as a whole number with ParseWholeNumber.
 *        Optionally validates against possible values or mappings.
 * @tparam T Integral type (i32, u64, etc.).
 */
template <Integral T>
struct TypedProgramArgumentDefinition<T> final : TypedProgramArgumentDefinitionBase<T>
{
    using Super = TypedProgramArgumentDefinitionBase<T>;

    TypedProgramArgumentDefinition(Ref<T> dest, StringUtf8 name, StringUtf8 desc, bool is_optional, DynamicArray<T> possible_values,
                                   HashMap<StringUtf8, T> possible_value_mappings)
        : Super(std::move(name), std::move(desc), is_optional, std::move(possible_values), std::move(possible_value_mappings),
                std::move(dest))
    {
        OPAL_VERIFY(!Super::HasPossibleValues() || !Super::HasPossibleValueMappings(),
                    "Integer program argument can't have both possible values and possible value mappings");
    }

    ErrorCode SetValue(const StringUtf8& str) override
    {
        if (Super::HasPossibleValueMappings())
        {
            const T* mapping = Super::FindValueFromMapping(str);
            if (mapping == nullptr)
            {
                return ErrorCode::InvalidArgument;
            }
            Super::SetDestinationValue(*mapping);
            return ErrorCode::Success;
        }
        T value{};
        if (!ParseWholeNumber(str, value) || !Super::IsPossibleValue(value))
        {
            return ErrorCode::InvalidArgument;
        }
        Super::SetDestinationValue(value);
        return ErrorCode::Success;
    }
};

/**
 * @brief Specialization for bool. Acts as a flag: presence of the argument sets the value to true. A value may be
 *        given as "true" or "false"; any other value is invalid. Ignores possible values and mappings.
 */
template <>
struct TypedProgramArgumentDefinition<bool> final : TypedProgramArgumentDefinitionBase<bool>
{
    TypedProgramArgumentDefinition(Ref<bool> dest, StringUtf8 name, StringUtf8 desc, bool is_optional, DynamicArray<bool>,
                                   HashMap<StringUtf8, bool>)
        : TypedProgramArgumentDefinitionBase(std::move(name), std::move(desc), is_optional, {}, HashMap<StringUtf8, bool>(),
                                             std::move(dest))
    {
    }

    ErrorCode SetValue(const StringUtf8& str) override
    {
        if (str.IsEmpty() || str == "true")
        {
            SetDestinationValue(true);
            return ErrorCode::Success;
        }
        if (str == "false")
        {
            SetDestinationValue(false);
            return ErrorCode::Success;
        }
        return ErrorCode::InvalidArgument;
    }
};

/**
 * @brief Specialization for StringUtf8. Strips surrounding quotes, then validates against possible values or mappings
 *        if provided.
 */
template <>
struct TypedProgramArgumentDefinition<StringUtf8> final : TypedProgramArgumentDefinitionBase<StringUtf8>
{
    TypedProgramArgumentDefinition(Ref<StringUtf8> dest, StringUtf8 name, StringUtf8 desc, bool is_optional,
                                   DynamicArray<StringUtf8> possible_values, HashMap<StringUtf8, StringUtf8> possible_value_mappings)
        : TypedProgramArgumentDefinitionBase(std::move(name), std::move(desc), is_optional, std::move(possible_values),
                                             std::move(possible_value_mappings), std::move(dest))
    {
        OPAL_VERIFY(!HasPossibleValues() || !HasPossibleValueMappings(),
                    "String program argument has both possible values and possible value mappings, please use only one of these");
    }

    ErrorCode SetValue(const StringUtf8& str) override
    {
        OPAL_TRY_LET(StringUtf8 trimmed, str.Clone(m_allocator));
        if (!str.IsEmpty() && str.GetUnchecked(0) == '\"')
        {
            OPAL_TRY_LET(trimmed, GetSubString(str, 1, str.GetSize() - 2, m_allocator));
        }
        if (HasPossibleValues())
        {
            if (!IsPossibleValue(trimmed))
            {
                return ErrorCode::InvalidArgument;
            }
            SetDestinationValue(std::move(trimmed));
            return ErrorCode::Success;
        }
        if (HasPossibleValueMappings())
        {
            const StringUtf8* mapping = FindValueFromMapping(str);
            if (mapping == nullptr)
            {
                return ErrorCode::InvalidArgument;
            }
            OPAL_TRY_LET(StringUtf8 copy, Clone(*mapping, m_allocator));
            SetDestinationValue(Move(copy));
            return ErrorCode::Success;
        }
        SetDestinationValue(std::move(trimmed));
        return ErrorCode::Success;
    }
};

/**
 * @brief Specialization for DynamicArray arguments. Accepts a comma-separated list of values.
 *        Each element is parsed according to its type (string, integer, or enum via mapping).
 *        Inherits directly from ProgramArgumentDefinition since it manages its own possible values and mappings.
 * @tparam E Element type of the array (must satisfy ValidDynamicArrayElement).
 */
template <ValidDynamicArrayElement E>
struct TypedProgramArgumentDefinition<DynamicArray<E>> final : ProgramArgumentDefinition
{
    Ref<DynamicArray<E>> m_dest_value;
    DynamicArray<E> m_possible_values;
    HashMap<StringUtf8, E> m_possible_value_mappings;

    TypedProgramArgumentDefinition(Ref<DynamicArray<E>> dest, StringUtf8 name, StringUtf8 desc, bool is_optional,
                                   DynamicArray<E> possible_values, HashMap<StringUtf8, E> possible_value_mappings)
        : ProgramArgumentDefinition(std::move(name), std::move(desc), is_optional),
          m_dest_value(std::move(dest)),
          m_possible_values(std::move(possible_values)),
          m_possible_value_mappings(std::move(possible_value_mappings))
    {
        if constexpr (IsEnum<E>)
        {
            OPAL_VERIFY(m_possible_values.IsEmpty(),
                        "Enum array program argument needs to have populated possible_values_mapping, not possible_values");
            OPAL_VERIFY(m_possible_value_mappings.GetSize() != 0,
                        "Enum array program argument needs to have populated possible_values_mapping");
        }
        else
        {
            OPAL_VERIFY(m_possible_values.IsEmpty() || m_possible_value_mappings.GetSize() == 0,
                        "Array program argument can't have both possible values and possible value mappings");
        }
    }

    [[nodiscard]] bool HasPossibleValues() const { return !m_possible_values.IsEmpty(); }
    [[nodiscard]] bool HasPossibleValueMappings() const { return m_possible_value_mappings.GetSize() != 0; }

    bool IsPossibleValue(const E& value)
    {
        if (m_possible_values.IsEmpty())
        {
            return true;
        }
        for (const E& possible_value : m_possible_values)
        {
            if (value == possible_value)
            {
                return true;
            }
        }
        return false;
    }

    const E* FindValueFromMapping(const StringUtf8& key)
    {
        const auto& it = m_possible_value_mappings.Find(key);
        if (it != m_possible_value_mappings.end())
        {
            return &it->value;
        }
        return nullptr;
    }

    [[nodiscard]] Expected<DynamicArray<StringUtf8>, ErrorCode> GetAllowedValues() const override
    {
        DynamicArray<StringUtf8> result(m_allocator);
        if (!m_possible_values.IsEmpty())
        {
            for (const E& val : m_possible_values)
            {
                if constexpr (SameAs<E, StringUtf8>)
                {
                    OPAL_TRY_LET(StringUtf8 copy, Opal::Clone(val, m_allocator));
                    OPAL_TRY(result.PushBack(Move(copy)));
                }
                else if constexpr (Integral<E>)
                {
                    OPAL_TRY_LET(StringUtf8 text, NumberToString(val, NumberSystemBase::Decimal, false, m_allocator));
                    OPAL_TRY(result.PushBack(Move(text)));
                }
            }
        }
        else if (m_possible_value_mappings.GetSize() != 0)
        {
            for (const auto& pair : m_possible_value_mappings)
            {
                OPAL_TRY_LET(StringUtf8 copy, Opal::Clone(pair.key, m_allocator));
                OPAL_TRY(result.PushBack(Move(copy)));
            }
        }
        return result;
    }

    ErrorCode SetValue(const StringUtf8& str) override
    {
        OPAL_TRY_LET(StringUtf8 trimmed, str.Clone(m_allocator));
        if (!str.IsEmpty() && str.GetUnchecked(0) == '\"')
        {
            OPAL_TRY_LET(trimmed, GetSubString(str, 1, str.GetSize() - 2, m_allocator));
        }
        OPAL_TRY_LET(DynamicArray<StringUtf8> elements, SplitToArray<StringUtf8>(trimmed, ",", m_allocator));
        for (const auto& element : elements)
        {
            if constexpr (SameAs<E, StringUtf8>)
            {
                if (HasPossibleValues())
                {
                    if (!IsPossibleValue(element))
                    {
                        return ErrorCode::InvalidArgument;
                    }
                    OPAL_TRY_LET(auto copy, Opal::Clone(element, m_allocator));
                    OPAL_TRY(m_dest_value->PushBack(Move(copy)));
                }
                else if (HasPossibleValueMappings())
                {
                    const StringUtf8* mapping = FindValueFromMapping(element);
                    if (mapping == nullptr)
                    {
                        return ErrorCode::InvalidArgument;
                    }
                    OPAL_TRY_LET(auto copy, Opal::Clone(*mapping, m_allocator));
                    OPAL_TRY(m_dest_value->PushBack(Move(copy)));
                }
                else
                {
                    OPAL_TRY_LET(auto copy, Opal::Clone(element, m_allocator));
                    OPAL_TRY(m_dest_value->PushBack(Move(copy)));
                }
            }
            else if constexpr (IsEnum<E>)
            {
                const E* value = FindValueFromMapping(element);
                if (value == nullptr)
                {
                    return ErrorCode::InvalidArgument;
                }
                OPAL_TRY_LET(auto copy, Opal::Clone(*value));
                OPAL_TRY(m_dest_value->PushBack(Move(copy)));
            }
            else if constexpr (Integral<E>)
            {
                E value{};
                if (!ParseWholeNumber(element, value) || !IsPossibleValue(value))
                {
                    return ErrorCode::InvalidArgument;
                }
                OPAL_TRY_LET(auto copy, Opal::Clone(value));
                OPAL_TRY(m_dest_value->PushBack(Move(copy)));
            }
        }
        return ErrorCode::Success;
    }
};

}  // namespace Impl

/**
 * @brief Builder for defining and parsing command-line program arguments.
 *
 * Supports scalar types (bool, integers, strings, enums) and array types (DynamicArray of integers, strings, or enums).
 * Arguments can be required or optional, and can be constrained to a set of possible values or string-to-value mappings.
 *
 * Beyond named arguments, a parser may collect positional arguments, everything after "--", and arguments recognized
 * by a prefix such as "-D". An argument that matches none of these is an error unless AllowUnknownArguments is set.
 * A program with commands, such as "tool build", parses up to the command and leaves the rest to the command's parser.
 *
 * Built-in arguments:
 *  - "help" / "--help": prints help text and returns ProgramArgumentsResult::HelpRequested.
 *  - "version" / "--version": prints version info and returns ProgramArgumentsResult::VersionRequested.
 *  With a positional argument defined, only the "--" forms are reserved. With commands, only the ones before the
 *  command are the program's.
 *
 * Defining an argument badly - an empty name, an enum without a mapping - is a programmer error and a contract violation.
 * The builder copies the names and descriptions it is given, onto the allocator it was made with. If it runs out of memory
 * doing so, Build reports OutOfMemory.
 * Anything the user can type is reported through ProgramArgumentsResult.
 *
 * Usage:
 * @code
 *     i32 threads = 1;
 *     StringUtf8 mode;
 *     ProgramArgumentsBuilder builder;
 *     const ProgramArgumentsResult result =
 *         builder.AddProgramDescription("My tool")
 *                .AddArgument("threads", "Number of threads", Ref(threads), true)
 *                .AddArgument("mode", "Operating mode", Ref(mode), false,
 *                             DynamicArray<StringUtf8>::Create({"fast", "slow"}).GetValue())
 *                .Build(argv, argc);
 *     if (result != ProgramArgumentsResult::Success)
 *     {
 *         return result == ProgramArgumentsResult::HelpRequested || result == ProgramArgumentsResult::VersionRequested ? 0 : 1;
 *     }
 * @endcode
 */
struct OPAL_API ProgramArgumentsBuilder
{
    ProgramArgumentsBuilder() noexcept : ProgramArgumentsBuilder(nullptr) {}

    /**
     * @param allocator Allocator for everything the builder keeps, for what it needs while it parses, and for the text it writes
     *        into the destinations. If nullptr, the default allocator is used. It has to outlive the builder and that text.
     */
    explicit ProgramArgumentsBuilder(AllocatorBase* allocator) noexcept;

    /**
     * @brief Set the program description displayed in help output.
     * @param description Text describing what the program does.
     * @return Reference to this builder for chaining.
     */
    ProgramArgumentsBuilder& AddProgramDescription(StringViewUtf8 description);

    /**
     * @brief Add a usage example displayed in help output.
     * @param example Example command-line invocation string.
     * @return Reference to this builder for chaining.
     */
    ProgramArgumentsBuilder& AddUsageExample(StringViewUtf8 example);

    /**
     * @brief Set the program version displayed when "--version" is passed.
     * @param major Major version number.
     * @param minor Minor version number.
     * @param patch Patch version number.
     * @return Reference to this builder for chaining.
     */
    ProgramArgumentsBuilder& SetVersion(u32 major, u32 minor, u32 patch);

    /**
     * @brief Ignore arguments that match no definition. By default such an argument makes Build return
     *        ProgramArgumentsResult::InvalidArgument, so a misspelt option is not silently dropped.
     * @return Reference to this builder for chaining.
     */
    ProgramArgumentsBuilder& AllowUnknownArguments();

    /**
     * @brief Keep Build from printing anything: no help, version or error text. The caller reads GetError and
     *        GetHelpText instead, and prints them where it wants. A silent Build does not use the logger at all.
     * @param silent True to print nothing.
     * @return Reference to this builder for chaining.
     */
    ProgramArgumentsBuilder& SetSilent(bool silent);

    /**
     * @brief Collect, in order, every argument that is not a named one, such as file or target names. An argument is
     *        positional when no definition has its name and it does not start with '-'. A parser with a positional
     *        argument reserves only "--help" and "--version", so a positional value may be "help" or "version".
     * @param name Name shown in help output, e.g. "target".
     * @param desc Human-readable description shown in help output.
     * @param destination Array the positional values are appended to.
     * @param is_optional If false, at least one positional value is required.
     * @return Reference to this builder for chaining.
     */
    ProgramArgumentsBuilder& AddPositional(StringViewUtf8 name, StringViewUtf8 desc, Ref<DynamicArray<StringUtf8>> destination,
                                           bool is_optional);

    /**
     * @brief Collect every argument after "--", as given, without parsing it, for a program run on the caller's
     *        behalf. Without one, "--" is an unknown argument.
     * @param desc Human-readable description shown in help output.
     * @param destination Array the arguments are appended to.
     * @return Reference to this builder for chaining.
     */
    ProgramArgumentsBuilder& AddPassthrough(StringViewUtf8 desc, Ref<DynamicArray<StringUtf8>> destination);

    /**
     * @brief Collect every argument that starts with @p prefix, without the prefix, such as "-D" for "-Dname=value",
     *        which appends "name=value". The rest is taken as it is, '=' included. A prefix argument may be repeated.
     * @param prefix What the argument starts with, e.g. "-D".
     * @param desc Human-readable description shown in help output.
     * @param destination Array the arguments, without the prefix, are appended to.
     * @return Reference to this builder for chaining.
     */
    ProgramArgumentsBuilder& AddPrefixArgument(StringViewUtf8 prefix, StringViewUtf8 desc, Ref<DynamicArray<StringUtf8>> destination);

    /**
     * @brief Add a command the program runs, such as "build" in "tool build --jobs=4". With commands added, the first
     *        argument that is not a named one must name one of them. Build stops there and leaves the arguments after
     *        it to the command's own parser, from GetCommandIndex on, so a "--help" after the command is the
     *        command's. A program with commands has no positional argument.
     * @param name The command's name on the command line.
     * @param desc Human-readable description shown in help output.
     * @return Reference to this builder for chaining.
     */
    ProgramArgumentsBuilder& AddCommand(StringViewUtf8 name, StringViewUtf8 desc);

    /**
     * @param name A named argument's name, a positional's name, or a prefix argument's prefix.
     * @return True when the last Build was given the argument, so a caller can tell a value given from a default.
     */
    [[nodiscard]] bool IsProvided(const StringUtf8& name) const;

    /**
     * @return Why the last Build returned ProgramArgumentsResult::InvalidArgument, e.g. "unknown argument '--jbos=4'";
     *         empty otherwise.
     */
    [[nodiscard]] const StringUtf8& GetError() const;

    /** @return The command the last Build found, or empty when no commands were added. */
    [[nodiscard]] const StringUtf8& GetCommand() const;

    /**
     * @return Where the last Build found the command in the arguments it was given; the command's own arguments
     *         follow it.
     */
    [[nodiscard]] u32 GetCommandIndex() const;

    /**
     * @param allocator Allocator for the result. If nullptr, the default allocator is used.
     * @return The help text "--help" prints: the description, usage examples, every command and every argument. Or
     *         ErrorCode::OutOfMemory, also when one of the calls that built this ran out of memory.
     */
    [[nodiscard]] Expected<StringUtf8, ErrorCode> GetHelpText(AllocatorBase* allocator = nullptr) const;

    /**
     * @brief Add a scalar argument with no value constraints.
     * @tparam T Argument type (non-enum, non-array).
     * @param name Argument name used on the command line (e.g., "threads").
     * @param desc Human-readable description shown in help output.
     * @param destination Reference to the variable where the parsed value will be stored.
     * @param is_optional If true, the argument is not required.
     * @return Reference to this builder for chaining.
     */
    template <typename T>
        requires(!Impl::IsEnum<T> && !Impl::IsDynamicArray<T>)
    ProgramArgumentsBuilder& AddArgument(StringViewUtf8 name, StringViewUtf8 desc, Ref<T> destination, bool is_optional);

    /**
     * @brief Add a scalar argument constrained to a set of possible values.
     * @tparam T Argument type (non-enum, non-array).
     * @param name Argument name used on the command line.
     * @param desc Human-readable description shown in help output.
     * @param destination Reference to the variable where the parsed value will be stored.
     * @param is_optional If true, the argument is not required.
     * @param possible_values List of allowed values. The parsed value must be one of these.
     * @return Reference to this builder for chaining.
     */
    template <typename T>
        requires((!Impl::IsEnum<T> || SameAs<T, bool>) && !Impl::IsDynamicArray<T>)
    ProgramArgumentsBuilder& AddArgument(StringViewUtf8 name, StringViewUtf8 desc, Ref<T> destination, bool is_optional,
                                         DynamicArray<T> possible_values);

    /**
     * @brief Add a scalar argument with a string-to-value mapping (for enums or strings).
     * @tparam T Argument type (enum or StringUtf8).
     * @param name Argument name used on the command line.
     * @param desc Human-readable description shown in help output.
     * @param destination Reference to the variable where the parsed value will be stored.
     * @param is_optional If true, the argument is not required.
     * @param possible_value_mappings Map from string keys to values. The user provides a key, which is resolved to
     *        the corresponding value.
     * @return Reference to this builder for chaining.
     */
    template <typename T>
        requires(Impl::IsEnum<T> || SameAs<T, StringUtf8>)
    ProgramArgumentsBuilder& AddArgument(StringViewUtf8 name, StringViewUtf8 desc, Ref<T> destination, bool is_optional,
                                         HashMap<StringUtf8, T> possible_value_mappings);

    /**
     * @brief Add an array argument with no value constraints. Values are provided as a comma-separated list.
     * @tparam E Element type of the array (integral or StringUtf8, not bool).
     * @param name Argument name used on the command line.
     * @param desc Human-readable description shown in help output.
     * @param destination Reference to the DynamicArray where parsed values will be appended.
     * @param is_optional If true, the argument is not required.
     * @return Reference to this builder for chaining.
     */
    template <typename E>
        requires((Integral<E> || SameAs<E, StringUtf8>) && !SameAs<E, bool>)
    ProgramArgumentsBuilder& AddArgument(StringViewUtf8 name, StringViewUtf8 desc, Ref<DynamicArray<E>> destination, bool is_optional);

    /**
     * @brief Add an array argument constrained to a set of possible values. Values are provided as a comma-separated
     *        list.
     * @tparam E Element type of the array (integral or StringUtf8, not bool).
     * @param name Argument name used on the command line.
     * @param desc Human-readable description shown in help output.
     * @param destination Reference to the DynamicArray where parsed values will be appended.
     * @param is_optional If true, the argument is not required.
     * @param possible_values List of allowed element values.
     * @return Reference to this builder for chaining.
     */
    template <typename E>
        requires((Integral<E> || SameAs<E, StringUtf8>) && !SameAs<E, bool>)
    ProgramArgumentsBuilder& AddArgument(StringViewUtf8 name, StringViewUtf8 desc, Ref<DynamicArray<E>> destination, bool is_optional,
                                         DynamicArray<E> possible_values);

    /**
     * @brief Add an array argument with a string-to-value mapping (for enums or strings). Values are provided as a
     *        comma-separated list of mapping keys.
     * @tparam E Element type of the array (enum or StringUtf8).
     * @param name Argument name used on the command line.
     * @param desc Human-readable description shown in help output.
     * @param destination Reference to the DynamicArray where parsed values will be appended.
     * @param is_optional If true, the argument is not required.
     * @param possible_value_mappings Map from string keys to element values.
     * @return Reference to this builder for chaining.
     */
    template <typename E>
        requires(Impl::IsEnum<E> || SameAs<E, StringUtf8>)
    ProgramArgumentsBuilder& AddArgument(StringViewUtf8 name, StringViewUtf8 desc, Ref<DynamicArray<E>> destination, bool is_optional,
                                         HashMap<StringUtf8, E> possible_value_mappings);

    /**
     * @brief Parse command-line arguments and populate all registered destination variables.
     * @param arguments Array of C-strings from main (argv).
     * @param count Number of elements in the arguments array (argc).
     * @return How the parse ended. HelpRequested and VersionRequested mean the corresponding text has already been
     *         printed, unless SetSilent was set, and nothing was parsed. InvalidArgument means a required argument was
     *         missing, a value was not valid or an argument was unknown; GetError says which, and the error and help
     *         text have been printed unless SetSilent was set.
     */
    [[nodiscard]] ProgramArgumentsResult Build(const char** arguments, u32 count);

    /**
     * @brief Parse arguments that do not come from main, such as the ones after a command, the same way as
     *        Build(const char**, u32).
     * @param program_name Name "--version" prints, e.g. "tool build".
     * @param arguments The arguments, without the program's name.
     * @return How the parse ended, as Build(const char**, u32) returns it.
     */
    [[nodiscard]] ProgramArgumentsResult Build(const char* program_name, ArrayView<const StringViewUtf8> arguments);

private:
    ErrorCode ShowHelp();
    void ShowVersion(const char* program_name);

    /** Copies text the builder keeps. A copy that cannot be made is remembered, and Build then reports OutOfMemory. */
    bool CopyText(StringViewUtf8 text, StringUtf8& out_copy);
    /** Takes over an argument definition. One that could not be made or kept is remembered the same way. */
    ProgramArgumentsBuilder& AddDefinition(ScopePtr<Impl::ProgramArgumentDefinition> definition, bool is_optional);

    AllocatorBase* m_allocator = nullptr;
    bool m_out_of_memory = false;

    u32 m_major_version = 0;
    u32 m_minor_version = 0;
    u32 m_patch_version = 0;

    /** An argument recognized by the start of its text rather than by its name. */
    struct PrefixArgument
    {
        StringUtf8 prefix;
        StringUtf8 description;
        DynamicArray<StringUtf8>* destination = nullptr;
    };

    StringUtf8 m_program_description;
    DynamicArray<StringUtf8> m_usage_examples;
    DynamicArray<ScopePtr<Impl::ProgramArgumentDefinition>> m_argument_definitions;
    bool m_has_required_argument = false;
    bool m_has_optional_argument = false;

    bool m_allow_unknown_arguments = false;
    bool m_silent = false;
    StringUtf8 m_positional_name;
    StringUtf8 m_positional_description;
    DynamicArray<StringUtf8>* m_positional_destination = nullptr;
    bool m_positional_is_optional = true;
    StringUtf8 m_passthrough_description;
    DynamicArray<StringUtf8>* m_passthrough_destination = nullptr;
    DynamicArray<PrefixArgument> m_prefix_arguments;
    /** A command the first argument that is not a named one may name. */
    struct Command
    {
        StringUtf8 name;
        StringUtf8 description;
    };
    DynamicArray<Command> m_commands;
    StringUtf8 m_command;
    u32 m_command_index = 0;
    /** Names of the arguments the last Build was given. */
    DynamicArray<StringUtf8> m_provided;
    StringUtf8 m_error;
};

template <typename T>
    requires(!Impl::IsEnum<T> && !Impl::IsDynamicArray<T>)
ProgramArgumentsBuilder& ProgramArgumentsBuilder::AddArgument(StringViewUtf8 name, StringViewUtf8 desc, Ref<T> destination,
                                                              bool is_optional)
{
    StringUtf8 name_copy;
    StringUtf8 desc_copy;
    if (!CopyText(name, name_copy) || !CopyText(desc, desc_copy))
    {
        return *this;
    }
    return AddDefinition(
        MakeScoped<Impl::TypedProgramArgumentDefinition<T>>(m_allocator, std::move(destination), std::move(name_copy),
                                                            std::move(desc_copy), is_optional, DynamicArray<T>{}, HashMap<StringUtf8, T>{}),
        is_optional);
}

template <typename T>
    requires((!Impl::IsEnum<T> || SameAs<T, bool>) && !Impl::IsDynamicArray<T>)
ProgramArgumentsBuilder& ProgramArgumentsBuilder::AddArgument(StringViewUtf8 name, StringViewUtf8 desc, Ref<T> destination,
                                                              bool is_optional, DynamicArray<T> possible_values)
{
    StringUtf8 name_copy;
    StringUtf8 desc_copy;
    if (!CopyText(name, name_copy) || !CopyText(desc, desc_copy))
    {
        return *this;
    }
    return AddDefinition(MakeScoped<Impl::TypedProgramArgumentDefinition<T>>(m_allocator, std::move(destination),
                                                                             std::move(name_copy), std::move(desc_copy), is_optional,
                                                                             std::move(possible_values), HashMap<StringUtf8, T>{}),
                         is_optional);
}

template <typename T>
    requires(Impl::IsEnum<T> || SameAs<T, StringUtf8>)
ProgramArgumentsBuilder& ProgramArgumentsBuilder::AddArgument(StringViewUtf8 name, StringViewUtf8 desc, Ref<T> destination,
                                                              bool is_optional, HashMap<StringUtf8, T> possible_value_mappings)
{
    StringUtf8 name_copy;
    StringUtf8 desc_copy;
    if (!CopyText(name, name_copy) || !CopyText(desc, desc_copy))
    {
        return *this;
    }
    return AddDefinition(MakeScoped<Impl::TypedProgramArgumentDefinition<T>>(m_allocator, std::move(destination),
                                                                             std::move(name_copy), std::move(desc_copy), is_optional,
                                                                             DynamicArray<T>{}, std::move(possible_value_mappings)),
                         is_optional);
}

template <typename E>
    requires((Integral<E> || SameAs<E, StringUtf8>) && !SameAs<E, bool>)
ProgramArgumentsBuilder& ProgramArgumentsBuilder::AddArgument(StringViewUtf8 name, StringViewUtf8 desc, Ref<DynamicArray<E>> destination,
                                                              bool is_optional)
{
    StringUtf8 name_copy;
    StringUtf8 desc_copy;
    if (!CopyText(name, name_copy) || !CopyText(desc, desc_copy))
    {
        return *this;
    }
    return AddDefinition(MakeScoped<Impl::TypedProgramArgumentDefinition<DynamicArray<E>>>(
                             m_allocator, std::move(destination), std::move(name_copy), std::move(desc_copy), is_optional,
                             DynamicArray<E>{}, HashMap<StringUtf8, E>{}),
                         is_optional);
}

template <typename E>
    requires((Integral<E> || SameAs<E, StringUtf8>) && !SameAs<E, bool>)
ProgramArgumentsBuilder& ProgramArgumentsBuilder::AddArgument(StringViewUtf8 name, StringViewUtf8 desc, Ref<DynamicArray<E>> destination,
                                                              bool is_optional, DynamicArray<E> possible_values)
{
    StringUtf8 name_copy;
    StringUtf8 desc_copy;
    if (!CopyText(name, name_copy) || !CopyText(desc, desc_copy))
    {
        return *this;
    }
    return AddDefinition(MakeScoped<Impl::TypedProgramArgumentDefinition<DynamicArray<E>>>(
                             m_allocator, std::move(destination), std::move(name_copy), std::move(desc_copy), is_optional,
                             std::move(possible_values), HashMap<StringUtf8, E>{}),
                         is_optional);
}

template <typename E>
    requires(Impl::IsEnum<E> || SameAs<E, StringUtf8>)
ProgramArgumentsBuilder& ProgramArgumentsBuilder::AddArgument(StringViewUtf8 name, StringViewUtf8 desc, Ref<DynamicArray<E>> destination,
                                                              bool is_optional, HashMap<StringUtf8, E> possible_value_mappings)
{
    StringUtf8 name_copy;
    StringUtf8 desc_copy;
    if (!CopyText(name, name_copy) || !CopyText(desc, desc_copy))
    {
        return *this;
    }
    return AddDefinition(MakeScoped<Impl::TypedProgramArgumentDefinition<DynamicArray<E>>>(
                             m_allocator, std::move(destination), std::move(name_copy), std::move(desc_copy), is_optional,
                             DynamicArray<E>{}, std::move(possible_value_mappings)),
                         is_optional);
}

}  // namespace Opal

OPAL_END_EXPORTED_TYPES
