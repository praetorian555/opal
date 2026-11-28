# JSON Writer

Header: `opal/container/json-writer.h`

Serializes `JsonValue` trees to JSON text. Supports both compact and pretty-printed output with configurable indentation. Symmetric counterpart to `JsonReader`.

## Quick Start

```cpp
#include "opal/container/json-reader.h"
#include "opal/container/json-writer.h"

// Parse JSON, modify, serialize back
Opal::JsonReader reader = Opal::JsonReader::Parse(R"({"name":"Alice","score":100})");
auto json = Opal::JsonWriter::Serialize(reader.GetRoot());
// json == {"name":"Alice","score":100}
```

## Building JSON Programmatically

Use `JsonValue` factory methods to construct a JSON tree in code, then serialize it:

```cpp
#include "opal/container/json-reader.h"
#include "opal/container/json-writer.h"

Opal::StringUtf8 name("Alice");

Opal::JsonValue scores = Opal::JsonValue::MakeArray().GetValue();
scores.PushBack(Opal::JsonValue::MakeNumber(90));
scores.PushBack(Opal::JsonValue::MakeNumber(85));

Opal::JsonValue root = Opal::JsonValue::MakeObject().GetValue();
root.Insert("name", Opal::JsonValue::MakeString(name));
root.Insert("score", Opal::JsonValue::MakeNumber(100));
root.Insert("active", Opal::JsonValue::MakeBool(true));
root.Insert("scores", std::move(scores));

auto json = Opal::JsonWriter::Serialize(root);
// {"name":"Alice","score":100,"active":true,"scores":[90,85]}
```

### Factory Methods

| Method | Description |
|--------|-------------|
| `JsonValue::MakeNull()` | Null value |
| `JsonValue::MakeBool(bool)` | Boolean value |
| `JsonValue::MakeNumber(f64)` | Number from double (stored as `f64`) |
| `JsonValue::MakeNumber(i64)` | Number from 64-bit integer (stored as `i64`) |
| `JsonValue::MakeNumber(T)` | Number from any numeric type (integrals route to `i64`, floats to `f64`) |
| `JsonValue::MakeString(StringViewUtf8)` | String value (caller must keep the string data alive) |
| `JsonValue::MakeArray(allocator)` | Empty array, as `Expected<JsonValue, ErrorCode>` |
| `JsonValue::MakeObject(allocator)` | Empty object, as `Expected<JsonValue, ErrorCode>` |

### Mutation Methods

| Method | Description |
|--------|-------------|
| `PushBack(JsonValue&&)` | Append an element to an array. Returns `ErrorCode`. A value that is not an array is a contract violation. |
| `Insert(StringViewUtf8, JsonValue&&)` | Add a key-value pair to an object. Returns `ErrorCode`. A value that is not an object is a contract violation. |

`MakeArray` and `MakeObject` accept an optional `AllocatorBase*` (defaults to the default allocator) and return
`ErrorCode::OutOfMemory` when it has no room for the container. A key is a view and is not copied, so what it views has to
outlive the value.

## Compact Output

`Serialize` with no options produces compact JSON with no whitespace:

```cpp
auto json = Opal::JsonWriter::Serialize(value);
// [1,2,3]
// {"key":"value"}
```

Both overloads accept an optional `AllocatorBase*` for the output string. If `nullptr`, the default allocator is used.

```cpp
auto json = Opal::JsonWriter::Serialize(value, &my_allocator);
```

## Pretty Print

Pass `JsonWriteOptions` to control formatting:

```cpp
Opal::JsonWriteOptions options;
options.pretty = true;
options.indent_width = 4;  // Default

auto json = Opal::JsonWriter::Serialize(value, options);
```

Output:

```json
{
    "items": [
        1,
        2,
        3
    ],
    "name": "Alice"
}
```

### Options

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `pretty` | `bool` | `false` | Enable pretty printing with newlines and indentation |
| `indent_width` | `u32` | `4` | Number of spaces per indent level (ignored when `use_tabs` is true) |
| `use_tabs` | `bool` | `false` | Use tabs instead of spaces for indentation |
| `sort_keys` | `bool` | `true` | Write each object's keys in byte order |

Empty arrays and objects stay compact even in pretty mode:

```cpp
// [] not [\n]
// {} not {\n}
```

### Tabs

```cpp
Opal::JsonWriteOptions options;
options.pretty = true;
options.use_tabs = true;

auto json = Opal::JsonWriter::Serialize(value, options);
```

## Key Order

An object's keys are written in byte order of their UTF-8 text by default, so the same value always
serializes to the same text, whatever order its keys were inserted in. That makes the output safe to
compare or to write only when it changed. Set `sort_keys = false` to write keys in the object's own
iteration order instead, which skips the sort but can differ from one run of the program to the next:

```cpp
Opal::JsonWriteOptions options;
options.sort_keys = false;

auto json = Opal::JsonWriter::Serialize(value, options);
```

## String Escaping

All required JSON escape sequences are produced:

| Character | Output |
|-----------|--------|
| `"` | `\"` |
| `\` | `\\` |
| Backspace | `\b` |
| Form feed | `\f` |
| Newline | `\n` |
| Carriage return | `\r` |
| Tab | `\t` |
| Control chars (0x00-0x1F) | `\u00XX` |

Forward slash `/` is not escaped (optional per spec).

## Number Formatting

Numbers stored as `i64` (integers) are formatted as exact decimal integers with no decimal point or exponent. Numbers stored as `f64` (floating-point) are formatted with 17 significant digits (`{:.17g}`) for exact round-trip fidelity.

This means large integers beyond 2^53 that were parsed or constructed as `i64` will round-trip without precision loss:

```cpp
Opal::JsonReader reader = Opal::JsonReader::Parse("9007199254740993");
auto json = Opal::JsonWriter::Serialize(reader.GetRoot());
// json == "9007199254740993" (exact, not rounded to 9007199254740992)
```

NaN and Infinity have no JSON spelling. A `JsonValue` can hold either, because an `f64` can, so serializing one is
reported as `ErrorCode::InvalidArgument` rather than raised.

```cpp
Opal::JsonValue nan_value(static_cast<Opal::f64>(NAN));
auto result = Opal::JsonWriter::Serialize(nan_value);
// result.HasValue() == false
// result.GetError() == Opal::ErrorCode::InvalidArgument
```

## Round-Trip

`JsonWriter` is designed to round-trip with `JsonReader`:

```cpp
Opal::StringViewUtf8 input(R"({"name":"Alice","score":100})");
Opal::JsonReader reader = Opal::JsonReader::Parse(input);
auto output = Opal::JsonWriter::Serialize(reader.GetRoot());
Opal::JsonReader reader2 = Opal::JsonReader::Parse(output);

// *reader2.GetRoot()["name"]->GetString() == "Alice"
// *reader2.GetRoot()["score"]->GetNumberAs<Opal::i32>() == 100
```

Note that object key order may differ between input and output since `HashMap` does not preserve insertion order.

## Error Handling

`Serialize` returns `Expected<StringUtf8, ErrorCode>`. On failure the output string is discarded,
so a short or half-written document is never handed back.

| Code | When |
|------|------|
| `ErrorCode::InvalidArgument` | Value contains NaN or Infinity |
| `ErrorCode::OutOfMemory` | The output string could not be grown |

## API Reference

### JsonWriteOptions

```cpp
struct JsonWriteOptions
{
    bool pretty = false;
    u32 indent_width = 4;
    bool use_tabs = false;
};
```

### JsonWriter

| Method | Description |
|--------|-------------|
| `Serialize(value, allocator)` | Serialize to compact JSON |
| `Serialize(value, options, allocator)` | Serialize with formatting options |

Both return `Expected<StringUtf8, ErrorCode>` and are `[[nodiscard]]`. The `allocator` parameter defaults to `nullptr`
(uses the default allocator).
