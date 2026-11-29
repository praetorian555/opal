# JSON Reader

Header: `opal/container/json-reader.h`

Read-only JSON parser that produces an immutable tree of `JsonValue` nodes. Strings are stored as views into the original input where possible, avoiding copies. Supports all JSON types, escape sequences (including `\uXXXX` with surrogate pairs), dot-path access, range-for iteration, and pattern matching via `Visit`/`VisitPartial`.

## Quick Start

```cpp
#include "opal/container/json-reader.h"

// Parse a JSON string
auto parsed = Opal::JsonReader::Parse(R"({
    "name": "Alice",
    "score": 100,
    "items": [1, 2, 3]
})");
if (!parsed.HasValue())
{
    // parsed.GetError() says where and why
    return;
}

const Opal::JsonValue& root = parsed.GetValue().GetRoot();
Opal::StringViewUtf8 name = *root["name"]->GetString();
Opal::i32 score = *root["score"]->GetNumberAs<Opal::i32>();
```

---

## Parsing

`JsonReader::Parse` is the only way to create a reader. It comes in two overloads:

```cpp
// Borrow input — caller must keep the string alive as long as the reader exists.
auto parsed = Opal::JsonReader::Parse(my_string);

// Take ownership — the reader moves the string into itself.
auto parsed = Opal::JsonReader::Parse(std::move(my_string));
```

Both overloads accept an optional `AllocatorBase*` for all internal allocations. If `nullptr`, the default allocator is used.

```cpp
auto parsed = Opal::JsonReader::Parse(input, &my_allocator);
```

Both return `Expected<JsonReader, JsonParseError>` and are `[[nodiscard]]`. JSON usually comes from outside the
program, so malformed input is an expected outcome and is returned. The parser records the first failure on itself and
returns it.

`JsonParseError` carries `code`, `line`, `column`, `byte_offset` and a message. The message is stored inline, so it
stays readable after the parser and the input are gone.

```cpp
auto parsed = Opal::JsonReader::Parse("{ invalid }");
if (!parsed.HasValue())
{
    const Opal::JsonParseError& error = parsed.GetError();
    // error.line, error.column, error.byte_offset, error.GetMessage()
    // error.code is InvalidArgument for malformed input, OutOfMemory if the tree could not be built
}
```

Arrays and objects may nest `JsonReader::k_max_depth` (256) deep. Deeper input is refused with `InvalidArgument` at the
container that goes past the limit: parsing takes no stack for depth, but destroying the tree does.

A `JsonReader` owns the text it parsed when built from an rvalue, and the parsed tree points into it, so the reader
must outlive any view taken from it. Moving the reader is safe.

## Accessing the Root

```cpp
const Opal::JsonValue& root = parsed.GetValue().GetRoot();
```

The root can be any JSON type: null, bool, number, string, array, or object.

## JsonValue

### Type Queries

```cpp
root.GetType();          // Returns JsonType enum
root.IsNull();
root.IsBool();
root.IsNumber();         // True for both f64 and i64
root.IsIntegerNumber();  // True only for i64
root.IsString();
root.IsArray();
root.IsObject();
```

`JsonType` values: `Null`, `Bool`, `Number`, `String`, `Array`, `Object`.

### Value Extraction

Each getter returns an `Expected` holding the value, or `ErrorCode::TypeMismatch` when the value is of another type. The
`Unchecked` forms return the value itself, for code that has already checked the type; they check it in a debug build only.

```cpp
Opal::Expected<bool, Opal::ErrorCode> b = root.GetBool();
Opal::f64 n = *root.GetNumber();                       // f64 for both f64 and i64 values
Opal::i64 i = *root.GetIntegerNumber();                // i64; a number stored as f64 is TypeMismatch
Opal::StringViewUtf8 s = root.GetStringUnchecked();    // After IsString()
```

#### Number Storage

The parser stores JSON numbers in two internal representations:

- **`i64`** for integer literals (no `.` or `e`/`E`) that fit in 64-bit signed range.
- **`f64`** for numbers with fractional parts, exponents, or integers that overflow `i64`.

`GetNumber()` always returns `f64`, converting from `i64` if needed (lossy for values beyond 2^53). `GetIntegerNumber()` returns `i64` directly, and a value stored as `f64` is `ErrorCode::TypeMismatch`.

A number that an `f64` cannot hold, such as `1e400`, or one too small to tell from zero, such as `1e-400`, is a parse error. Numbers read the same under every locale.

#### GetNumberAs

`GetNumberAs<T>()` converts the number via `Opal::Narrow`, supporting any integral or floating-point type. When the value is stored as `i64`, it narrows directly from `i64` without going through `f64`, preserving full precision for large integers:

```cpp
Opal::i32 x = *root.GetNumberAs<Opal::i32>();
Opal::u64 y = *root.GetNumberAs<Opal::u64>();
Opal::i64 hash = *root.GetNumberAs<Opal::i64>();  // Exact for integers up to i64 max
```

### Element Access

Access array elements by index and object values by key:

```cpp
const Opal::JsonValue& first = *root[0];                  // Array index
const Opal::JsonValue& name = *root["name"];               // Object key
const Opal::JsonValue& known = root.GetUnchecked("name");  // Checked in a debug build only
```

`operator[]` returns an `Expected`: `ErrorCode::TypeMismatch` when the value is not the container it is indexed as,
`ErrorCode::OutOfBounds` for an index past the end and `ErrorCode::NotFound` for a key that is not there.

### Dot-Path Access

Navigate nested structures with a dot-separated path. Numeric segments are treated as array indices when the current value is an array:

```cpp
// Equivalent to indexing "players", then 0, then "name"
Opal::Expected<const Opal::JsonValue&, Opal::ErrorCode> name = root.GetPath("players.0.name");
```

### Container Size

```cpp
Opal::u64 size = root.GetSize();    // Works on arrays and objects
```

A value that is neither an array nor an object is a contract violation.

## Iteration

### Array Iteration

`JsonValue` provides `begin()`/`end()` for direct range-for on arrays:

```cpp
auto parsed = Opal::JsonReader::Parse("[10, 20, 30]");
for (const Opal::JsonValue& elem : parsed.GetValue().GetRoot())
{
    Opal::f64 n = *elem.GetNumber();
}
```

A value that is not an array is a contract violation.

### Object Iteration

Use `Items()` to iterate over key-value pairs of an object:

```cpp
for (auto [key, val] : root.Items())
{
    // key is StringViewUtf8, val is const JsonValue&
}
```

A value that is not an object is a contract violation.

## Pattern Matching

### Visit

`Visit` requires handlers for all variant types, including both `f64` and `i64`:

```cpp
root.Visit(Opal::Overloaded{
    [](const Opal::JsonNull&)         { /* null */ },
    [](bool b)                        { /* bool */ },
    [](Opal::f64 n)                   { /* floating-point number */ },
    [](Opal::i64 n)                   { /* integer number */ },
    [](const Opal::StringViewUtf8& s) { /* string */ },
    [](const Opal::JsonArray& arr)    { /* array */ },
    [](const Opal::JsonObject& obj)   { /* object */ },
});
```

### VisitPartial

`VisitPartial` handles only the types you care about; unmatched types are silently ignored:

```cpp
// Handle all numbers regardless of internal representation
root.VisitPartial(Opal::Overloaded{
    [](Opal::f64 n) { /* floating-point numbers */ },
    [](Opal::i64 n) { /* integer numbers */ },
});
```

## Clone

`JsonValue` is move-only. Use `Clone()` to deep copy a value tree:

```cpp
Opal::JsonValue copy = root.Clone();
Opal::JsonValue copy2 = root.Clone(&my_allocator);
```

## Type Aliases

| Type | Definition |
|------|-----------|
| `JsonArray` | `SharedPtr<DynamicArray<JsonValue>, ThreadingPolicy::SingleThread>` |
| `JsonObject` | `SharedPtr<HashMap<StringViewUtf8, JsonValue>, ThreadingPolicy::SingleThread>` |

Both use `SingleThread` policy since JSON values are not designed for concurrent access.

## Failures

| What happened | How it is reported |
|---------------|--------------------|
| Malformed input | Returned from `Parse` as a `JsonParseError`. |
| A number outside the range of `f64` | Returned from `Parse` as a `JsonParseError`. |
| A value read as the wrong type | `ErrorCode::TypeMismatch` from the `Get...` accessors, `operator[]` and `GetPath`; contract violation from `GetSize`, `begin` and `Items`. |
| Array index out of range | `ErrorCode::OutOfBounds` from `operator[]` and `GetPath`. |
| Object key not found | `ErrorCode::NotFound` from `operator[]` and `GetPath`. |
| Any of the above through an `Unchecked` accessor | Contract violation in a debug build; undefined in a release build. `GetPathUnchecked` is a contract violation in every build. |