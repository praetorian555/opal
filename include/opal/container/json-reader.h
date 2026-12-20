#pragma once

#include "opal/allocator.h"
#include "opal/casts.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/expected.h"
#include "opal/container/hash-map.h"
#include "opal/container/scope-ptr.h"
#include "opal/container/shared-ptr.h"
#include "opal/container/string-view.h"
#include "opal/container/string.h"
#include "opal/error-codes.h"
#include "opal/export.h"
#include "opal/variant.h"

OPAL_START_EXPORTED_TYPES

namespace Opal
{

// ------------------------------------------------------------------------------------------------
// Parse failure.
// ------------------------------------------------------------------------------------------------

/**
 * Where a parse stopped and why.
 *
 * The message is stored inline rather than pointed at, so the error stays readable after the parser and the input are
 * both gone. A bare ErrorCode would lose the position, which is the only part a caller can show a user.
 */
struct JsonParseError
{
    static constexpr u64 k_max_message_size = 64;

    JsonParseError() = default;

    JsonParseError(ErrorCode in_code, u64 in_line, u64 in_column, u64 in_byte_offset, const char* in_message)
        : code(in_code), line(in_line), column(in_column), byte_offset(in_byte_offset)
    {
        u64 i = 0;
        if (in_message != nullptr)
        {
            for (; in_message[i] != '\0' && i < k_max_message_size - 1; ++i)
            {
                message[i] = in_message[i];
            }
        }
        message[i] = '\0';
    }

    /** Human-readable reason the parse stopped. Never null. */
    [[nodiscard]] const char* GetMessage() const { return message; }

    /** ErrorCode::InvalidArgument for malformed input, ErrorCode::OutOfMemory when the tree could not be built. */
    ErrorCode code = ErrorCode::InvalidArgument;
    /** One-based line the parse stopped on. */
    u64 line = 0;
    /** One-based column the parse stopped on. */
    u64 column = 0;
    /** Offset into the input, in bytes. */
    u64 byte_offset = 0;

private:
    // NOLINTNEXTLINE(modernize-avoid-c-arrays)
    char message[k_max_message_size] = {};
};

// ------------------------------------------------------------------------------------------------
// Forward declarations and type aliases.
// ------------------------------------------------------------------------------------------------

struct JsonNull
{
};

enum class JsonType : u8
{
    Null,
    Bool,
    Number,
    String,
    Array,
    Object,
};

class JsonValue;

using JsonArray = SharedPtr<DynamicArray<JsonValue>, ThreadingPolicy::SingleThread>;
using JsonObject = SharedPtr<HashMap<StringViewUtf8, JsonValue>, ThreadingPolicy::SingleThread>;

// ------------------------------------------------------------------------------------------------
// JsonValue.
// ------------------------------------------------------------------------------------------------

class OPAL_API JsonValue
{
public:
    using VariantType = Variant<JsonNull, bool, f64, i64, StringViewUtf8, JsonArray, JsonObject>;

    // -- Constructors --

    JsonValue();
    explicit JsonValue(bool value);
    explicit JsonValue(f64 value);
    explicit JsonValue(i64 value);
    explicit JsonValue(StringViewUtf8 value);
    explicit JsonValue(JsonArray value);
    explicit JsonValue(JsonObject value);

    JsonValue(const JsonValue&) = delete;
    JsonValue& operator=(const JsonValue&) = delete;

    JsonValue(JsonValue&& other) noexcept = default;
    JsonValue& operator=(JsonValue&& other) noexcept = default;

    ~JsonValue() = default;

    // -- Factory methods --

    [[nodiscard]] static JsonValue MakeNull();
    [[nodiscard]] static JsonValue MakeBool(bool value);
    [[nodiscard]] static JsonValue MakeNumber(f64 value);
    [[nodiscard]] static JsonValue MakeNumber(i64 value);

    template <typename T>
        requires IntegralOrFloatingPoint<T>
    [[nodiscard]] static JsonValue MakeNumber(T value)
    {
        if constexpr (Integral<T>)
        {
            return JsonValue(static_cast<i64>(value));
        }
        else
        {
            return JsonValue(static_cast<f64>(value));
        }
    }

    [[nodiscard]] static JsonValue MakeString(StringViewUtf8 value);
    /**
     * Make an empty array value.
     * @param allocator Allocator for the array. If nullptr, the default allocator is used.
     * @return The value, or ErrorCode::OutOfMemory.
     */
    [[nodiscard]] static Expected<JsonValue, ErrorCode> MakeArray(AllocatorBase* allocator = nullptr);
    /**
     * Make an empty object value.
     * @param allocator Allocator for the object. If nullptr, the default allocator is used.
     * @return The value, or ErrorCode::OutOfMemory.
     */
    [[nodiscard]] static Expected<JsonValue, ErrorCode> MakeObject(AllocatorBase* allocator = nullptr);

    // -- Mutation --

    /**
     * Appends a value to the end of an array. A value that is not an array is a contract violation.
     * @return ErrorCode::Success, or ErrorCode::OutOfMemory.
     */
    ErrorCode PushBack(JsonValue&& value);

    /**
     * Inserts a key-value pair into an object. A value that is not an object is a contract violation.
     * @return ErrorCode::Success, or ErrorCode::OutOfMemory.
     */
    ErrorCode Insert(StringViewUtf8 key, JsonValue&& value);

    // -- Clone --

    /**
     * Copies the value. Arrays and objects are shared with this value rather than copied, and strings are views into the parsed
     * input, so it does not allocate and cannot fail.
     */
    [[nodiscard]] JsonValue Clone(AllocatorBase* allocator = nullptr) const;

    // -- Type queries --

    [[nodiscard]] JsonType GetType() const;

    [[nodiscard]] bool IsNull() const;
    [[nodiscard]] bool IsBool() const;
    [[nodiscard]] bool IsNumber() const;
    [[nodiscard]] bool IsIntegerNumber() const;
    [[nodiscard]] bool IsString() const;
    [[nodiscard]] bool IsArray() const;
    [[nodiscard]] bool IsObject() const;

    // -- Value extraction --

    /**
     * Get the value this holds.
     * @return The value, or ErrorCode::TypeMismatch when this holds a value of another type.
     */
    [[nodiscard]] Expected<bool, ErrorCode> GetBool() const;
    [[nodiscard]] Expected<f64, ErrorCode> GetNumber() const;
    [[nodiscard]] Expected<i64, ErrorCode> GetIntegerNumber() const;
    [[nodiscard]] Expected<StringViewUtf8, ErrorCode> GetString() const;

    /**
     * Get the value this holds when the caller knows its type. Checked in a debug build only.
     * @return The value.
     */
    [[nodiscard]] bool GetBoolUnchecked() const;
    [[nodiscard]] f64 GetNumberUnchecked() const;
    [[nodiscard]] i64 GetIntegerNumberUnchecked() const;
    [[nodiscard]] StringViewUtf8 GetStringUnchecked() const;

    /**
     * Get the number this holds as T. A value that does not fit in T is a contract violation.
     * @return The number, or ErrorCode::TypeMismatch when this does not hold a number.
     */
    template <typename T>
        requires IntegralOrFloatingPoint<T>
    [[nodiscard]] Expected<T, ErrorCode> GetNumberAs() const
    {
        using Result = Expected<T, ErrorCode>;
        if (!IsNumber())
        {
            return Result(ErrorCode::TypeMismatch);
        }
        return Result(GetNumberAsUnchecked<T>());
    }

    /**
     * Get the number this holds as T when the caller knows it holds one. Checked in a debug build only. A value that does not
     * fit in T is a contract violation.
     * @return The number.
     */
    template <typename T>
        requires IntegralOrFloatingPoint<T>
    [[nodiscard]] T GetNumberAsUnchecked() const
    {
        if (m_data.IsActive<i64>())
        {
            return Narrow<T>(m_data.GetUnchecked<i64>());
        }
        return Narrow<T>(GetNumberUnchecked());
    }

    // -- Element access --

    /**
     * Get the element at an index of an array.
     * @return The element, ErrorCode::TypeMismatch when this is not an array, or ErrorCode::OutOfBounds.
     */
    [[nodiscard]] Expected<const JsonValue&, ErrorCode> operator[](u64 index) const;

    /**
     * Get the value stored under a key of an object.
     * @return The value, ErrorCode::TypeMismatch when this is not an object, or ErrorCode::NotFound.
     */
    [[nodiscard]] Expected<const JsonValue&, ErrorCode> operator[](StringViewUtf8 key) const;

    /**
     * Get the element at an index, or the value under a key, that the caller knows is there. Checked in a debug build only.
     * @return The element or value.
     */
    [[nodiscard]] const JsonValue& GetUnchecked(u64 index) const;
    [[nodiscard]] const JsonValue& GetUnchecked(StringViewUtf8 key) const;

    /**
     * Get the value at a dot separated path, where a numeric segment indexes an array.
     * @return The value, or whatever the first failing step of the walk reported.
     */
    [[nodiscard]] Expected<const JsonValue&, ErrorCode> GetPath(StringViewUtf8 path) const;

    /**
     * Get the value at a dot separated path the caller knows is there. Unlike the other Unchecked accessors, a path that is not
     * there is a contract violation in every build: each step of the walk has to be looked up either way.
     * @return The value.
     */
    [[nodiscard]] const JsonValue& GetPathUnchecked(StringViewUtf8 path) const;

    // -- Container queries --

    [[nodiscard]] u64 GetSize() const;

    // -- Array iteration (range-for support) --

    class OPAL_API ArrayIterator
    {
    public:
        ArrayIterator(const JsonValue* data, u64 index);

        const JsonValue& operator*() const;
        ArrayIterator& operator++();
        bool operator==(const ArrayIterator& other) const;
        bool operator!=(const ArrayIterator& other) const;

    private:
        const JsonValue* m_data = nullptr;
        u64 m_index = 0;
    };

    /**
     * Range-for support for arrays.
     * Usage: for (const JsonValue& elem : json_array) { ... }
     * A value that is not an array is a contract violation.
     */
    [[nodiscard]] ArrayIterator begin() const;
    [[nodiscard]] ArrayIterator end() const;

    // -- Object iteration --

    struct ObjectEntry
    {
        StringViewUtf8 key;
        Ref<const JsonValue> value;
    };

    class OPAL_API ObjectIterator
    {
    public:
        using InnerIterator = HashMapConstIterator<HashMap<StringViewUtf8, JsonValue>>;

        explicit ObjectIterator(InnerIterator it);

        ObjectEntry operator*() const;
        ObjectIterator& operator++();
        bool operator==(const ObjectIterator& other) const;
        bool operator!=(const ObjectIterator& other) const;

    private:
        InnerIterator m_it;
    };

    class OPAL_API ObjectRange
    {
    public:
        ObjectRange(ObjectIterator begin_it, ObjectIterator end_it);

        [[nodiscard]] ObjectIterator begin() const;
        [[nodiscard]] ObjectIterator end() const;

    private:
        ObjectIterator m_begin;
        ObjectIterator m_end;
    };

    /**
     * Returns an iterable range over the key-value pairs of an object.
     * Usage: for (auto [key, val] : json_object.Items()) { ... }
     * A value that is not an object is a contract violation.
     */
    [[nodiscard]] ObjectRange Items() const;

    // -- Pattern matching --

    template <typename Visitor>
    auto Visit(Visitor&& visitor) const
    {
        return m_data.Visit(std::forward<Visitor>(visitor));
    }

    template <typename Visitor>
    void VisitPartial(Visitor&& visitor) const
    {
        m_data.VisitPartial(std::forward<Visitor>(visitor));
    }

private:
    VariantType m_data;
};

// ------------------------------------------------------------------------------------------------
// JsonReader.
// ------------------------------------------------------------------------------------------------

class OPAL_API JsonReader
{
public:
    /**
     * Most arrays and objects one value may sit inside. Deeper input is refused with ErrorCode::InvalidArgument, since destroying a
     * tree takes stack in proportion to its depth.
     */
    static constexpr u64 k_max_depth = 256;

    /**
     * Parse JSON from a borrowed string view. Caller must keep the input alive
     * as long as this JsonReader exists.
     * @param input JSON text. Caller retains ownership.
     * @param allocator Allocator for all internal allocations. If nullptr, the default allocator is used.
     * @return A reader over the parsed document, or where and why the parse stopped. Malformed input is the expected
     *         case for JSON that came from outside the program, so it is reported rather than raised.
     */
    [[nodiscard]] static Expected<JsonReader, JsonParseError> Parse(StringViewUtf8 input, AllocatorBase* allocator = nullptr);

    /** Parse JSON from a null-terminated string. Picks the borrowing overload for a literal, which would otherwise be ambiguous. */
    [[nodiscard]] static Expected<JsonReader, JsonParseError> Parse(const char8* input, AllocatorBase* allocator = nullptr)
    {
        return Parse(StringViewUtf8(input), allocator);
    }

    /**
     * Parse JSON and take ownership of the input string.
     * @param input JSON text. Ownership is transferred to JsonReader via move.
     * @param allocator Allocator for all internal allocations. If nullptr, the default allocator is used.
     * @return A reader over the parsed document, or where and why the parse stopped. Malformed input is the expected
     *         case for JSON that came from outside the program, so it is reported rather than raised.
     */
    [[nodiscard]] static Expected<JsonReader, JsonParseError> Parse(StringUtf8&& input, AllocatorBase* allocator = nullptr);

    JsonReader(const JsonReader&) = delete;
    JsonReader& operator=(const JsonReader&) = delete;

    JsonReader(JsonReader&& other) noexcept = default;
    JsonReader& operator=(JsonReader&& other) noexcept = default;

    ~JsonReader() = default;

    [[nodiscard]] const JsonValue& GetRoot() const;

private:
    JsonReader() = default;

    JsonValue m_root;
    // Held indirectly on purpose. The parsed tree is full of StringViewUtf8 pointing into this string, and a short
    // document lives in the string's inline storage, which moves with the object. Owning it through a pointer keeps
    // the characters at one address no matter how often the reader is moved.
    ScopePtr<StringUtf8> m_owned_input;
    // The strings that held escapes, unescaped. Each is a heap object of its own: a short string's characters live inside
    // the string object, and an array of the strings themselves would move them every time it grows.
    DynamicArray<ScopePtr<StringUtf8>> m_escaped_strings;
    AllocatorBase* m_allocator = nullptr;
};

}  // namespace Opal

OPAL_END_EXPORTED_TYPES
