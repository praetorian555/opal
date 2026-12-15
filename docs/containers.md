# Containers

Headers: `opal/container/dynamic-array.h`, `opal/container/deque.h`, `opal/container/array-view.h`, `opal/container/in-place-array.h`, `opal/container/in-place-string.h`, `opal/container/string.h`, `opal/container/string-view.h`, `opal/container/hash-map.h`, `opal/container/hash-set.h`, `opal/container/scope-ptr.h`, `opal/container/shared-ptr.h`, `opal/container/ref.h`, `opal/container/expected.h`, `opal/container/iterator.h`

Opal provides a complete set of containers designed for game engine and real-time systems. All containers follow these conventions:

- **Pluggable allocators.** Every owning container accepts an optional `AllocatorBase*`. When omitted, `GetDefaultAllocator()` is used. See [memory.md](memory.md) for the allocator system.
- **Move-only semantics.** Copy constructors are deleted on owning containers. Use `std::move` to transfer ownership or `.Clone()` to deep copy. See the [Clone API](../README.md#clone-api) section in the README.
- **Iterators.** All sequence and associative containers provide `begin()`/`end()`/`cbegin()`/`cend()` for range-based for loops.

## Quick Start

```cpp
#include "opal/container/dynamic-array.h"
#include "opal/container/hash-map.h"
#include "opal/container/scope-ptr.h"

// Dynamic array with default allocator
Opal::DynamicArray<int> numbers = Opal::DynamicArray<int>::Create({1, 2, 3}).GetValue();
OPAL_TRY(numbers.PushBack(4));

// Hash map
Opal::HashMap<Opal::StringUtf8, int> scores;
OPAL_TRY(scores.Insert("Alice", 100));
OPAL_TRY(scores.Insert("Bob", 85));

// Unique ownership pointer
Opal::ScopePtr<Widget> widget = Opal::MakeScoped<Widget>(nullptr, "button", 32);
```

---

## DynamicArray

Header: `opal/container/dynamic-array.h`

Variable-size array backed by a contiguous allocation, similar to `std::vector`. Grows automatically on insertion.

```cpp
Opal::DynamicArray<int> arr;                        // Empty, default allocator
Opal::DynamicArray<int> arr(&alloc);                // Empty, explicit allocator

// What needs memory comes from Create, which returns Expected<DynamicArray<int>, ErrorCode>
auto arr = Opal::DynamicArray<int>::Create(10);                 // 10 default-initialized elements
auto arr = Opal::DynamicArray<int>::Create(10, 42);             // 10 elements, all 42
auto arr = Opal::DynamicArray<int>::Create({1, 2, 3});          // The listed elements
auto arr = Opal::DynamicArray<int>::Create(data_ptr, count);    // From raw pointer + count
auto arr = Opal::DynamicArray<int>::Create(10, &alloc);         // Any of them with an allocator last
```

A constructor has nowhere to return a failed allocation, so none allocates. Take the array with `.GetValue()` where running out
of memory is not something the code can go on from, or branch on `HasValue()` where it is.

### Element Access

```cpp
arr[0];              // Returns Expected<T&, ErrorCode>: ErrorCode::OutOfBounds past the end
*arr[0];             // The element; an index past the end is a contract violation
arr.GetUnchecked(0); // The element, for an index known to be in range; checked in a debug build only
arr.Front();         // Returns Expected<T&, ErrorCode>
arr.Back();          // Returns Expected<T&, ErrorCode>
arr.GetData();       // Raw pointer to underlying storage
```

Every container indexes the same way: `operator[]` reports an index out of range, and `GetUnchecked` is for loops and other
code that has already checked it.

### Modification

```cpp
arr.PushBack(42);                  // Append, returns ErrorCode
arr.EmplaceBack(arg1, arg2);       // Construct in place, returns Expected<T&, ErrorCode>
arr.PopBack();                     // Remove last, returns ErrorCode (OutOfBounds when empty)
arr.Insert(pos, value);            // Returns Expected<iterator, ErrorCode>
arr.Insert(pos, count, value);     // Returns Expected<iterator, ErrorCode>
arr.Emplace(pos, arg1, arg2);      // Returns Expected<iterator, ErrorCode>
arr.Erase(pos);                    // Remove at position, returns Expected<iterator, ErrorCode>
arr.EraseWithSwap(pos);            // O(1) erase by swapping with last element, returns Expected<iterator, ErrorCode>
OPAL_TRY(arr.Remove(value));          // Remove first matching value, NotFound if there is none
OPAL_TRY(arr.RemoveWithSwap(value));  // O(1) remove first matching value, NotFound if there is none
arr.Append(other_container);       // Returns ErrorCode
arr.Assign(count, value);          // Returns ErrorCode
arr.Clear();                       // Remove all elements
```

### Size and Capacity

```cpp
arr.GetSize();                     // Current element count
arr.GetCapacity();                 // Allocated capacity
arr.IsEmpty();                     // True if size == 0
arr.Reserve(100);                  // Pre-allocate capacity, returns ErrorCode
arr.Resize(50);                    // Change size, returns ErrorCode
arr.Resize(50, 0);                 // Change size, returns ErrorCode
arr.ShrinkToFit();                 // Give up spare capacity, returns ErrorCode
```

### Allocator

```cpp
arr.GetAllocator();                // The allocator in use, as a reference: a container always has one
arr.SetAllocator(&new_alloc);      // Change allocator (moves data), returns ErrorCode
```

Everything that can allocate returns `ErrorCode`, or `Expected<..., ErrorCode>` when it also has a
value to hand back, `Create` and `Clone` among them. Out-of-range access is a contract violation, since
that is a caller bug rather than a recoverable condition.

---

## Deque

Header: `opal/container/deque.h`

Double-ended queue backed by a circular buffer. Capacity is always a power of 2 for efficient index wrapping.

```cpp
Opal::Deque<int> dq;                                // Empty, default allocator
Opal::Deque<int> dq(&alloc);                        // Empty, explicit allocator
auto dq = Opal::Deque<int>::Create(16);             // 16 default-initialized elements, Expected<Deque<int>, ErrorCode>
auto dq = Opal::Deque<int>::Create(16, 0);          // 16 elements, all 0
```

### Element Access

```cpp
dq[0];                // Returns Expected<T&, ErrorCode>
dq.GetUnchecked(0);   // Checked in a debug build only
dq.Front();           // Returns Expected<T&, ErrorCode>
dq.Back();            // Returns Expected<T&, ErrorCode>
```

### Modification

```cpp
dq.PushBack(42);            // Returns ErrorCode
dq.PushFront(42);           // Returns ErrorCode
dq.PopBack();               // Returns ErrorCode
dq.PopFront();              // Returns ErrorCode
dq.Insert(pos, value);      // Returns Expected<iterator, ErrorCode>
dq.Erase(pos);              // Returns Expected<iterator, ErrorCode>
dq.Clear();
```

### Size and Capacity

```cpp
dq.GetSize();
dq.GetCapacity();
dq.IsEmpty();
dq.Reserve(256);             // Returns ErrorCode
dq.Resize(100);              // Returns ErrorCode
```

---

## ArrayView

Header: `opal/container/array-view.h`

Non-owning, read/write view over contiguous memory. Copyable. Similar to `std::span`.

```cpp
Opal::DynamicArray<int> arr = {1, 2, 3};
Opal::ArrayView<int> view(arr);                     // From container
Opal::ArrayView<int> view(arr.GetData(), 3);        // From pointer + count
Opal::ArrayView<int> view(arr.begin(), arr.end());  // From iterator pair

int raw[4] = {10, 20, 30, 40};
Opal::ArrayView<int> view(raw);                     // From C array
```

A view reads on from the address of its first element, so it is built only from elements that sit in one block. A container
has to be an `Opal::ContiguousRange`: any Opal array or string, and a standard container that has `data()`. An iterator has
to be an `Opal::ContiguousIterator`: a pointer or the forward iterator of an Opal array or string. A reverse iterator and a
`std::deque` do not compile here.

### Usage

```cpp
view.GetData();                    // Raw pointer
view.GetSize();                    // Element count
view.IsEmpty();
view[0];                           // Returns Expected<T&, ErrorCode>
view.GetUnchecked(0);              // Checked in a debug build only
view.Front();                      // Returns Expected<T&, ErrorCode>
view.Back();                       // Returns Expected<T&, ErrorCode>
view.SubSpan(offset, count);       // Returns Expected<ArrayView<T>, ErrorCode>
```

### Byte Views

Free functions to reinterpret objects or containers as byte arrays:

```cpp
Opal::ArrayView<const Opal::u8> bytes = Opal::AsBytes(my_struct);
Opal::ArrayView<Opal::u8> writable = Opal::AsWritableBytes(my_struct);
Opal::ArrayView<const Opal::u8> bytes = Opal::AsBytes(my_array);
```

A container gives the bytes of its elements, and has to be an `Opal::ContiguousRange` for it. Anything that is not a range gives
the bytes of the object itself.

---

## InPlaceArray

Header: `opal/container/in-place-array.h`

Fixed-capacity array with stack storage. Size is always `N`. Similar to `std::array`.

```cpp
Opal::InPlaceArray<int, 4> arr;                    // Uninitialized
Opal::InPlaceArray<int, 4> arr = {1, 2, 3, 4};    // Initializer list, plain data only

// Elements that are not plain data are copied, which can fail, so they go through Create.
auto names = Opal::InPlaceArray<Opal::StringUtf8, 2>::Create({"first", "second"}, &allocator);  // Expected<InPlaceArray, ErrorCode>
```

A list longer than `N` is a contract violation, for the constructor and for `Create`.

### Usage

```cpp
arr.GetSize();           // Always N
arr[0];                  // Returns Expected<T&, ErrorCode>
arr.GetUnchecked(0);     // Checked in a debug build only
arr.Front();             // Returns Expected<T&, ErrorCode>; never an error, since N is at least 1
arr.Back();              // Returns Expected<T&, ErrorCode>; never an error
arr.GetData();           // Raw pointer
arr.Fill(0);             // Set all elements to a value, returns ErrorCode
```

---

## InPlaceString

Header: `opal/container/in-place-string.h`

Text of at most `N` code units, held inside the object with a null terminator after them. It has no allocator and takes no
memory, so it copies like plain data: a struct of them keeps its copy constructor, can be copied with `memcpy`, and nothing done to it
runs out of memory. Use it for short names stored in data (bones, components, input actions, asset keys) and for text built where
allocating is not wanted, such as per-frame labels or a path handed to a wide Win32 call.

Like `String`, it takes the code unit type and the encoding, which is a label, and is used through an alias:

| Alias | Holds |
|-------|-------|
| `InPlaceStringUtf8<N>` | `N` UTF-8 code units (`char8`) |
| `InPlaceStringWide<N>` | `N` UTF-16 code units (`char16`) |
| `InPlaceStringUtf32<N>` | `N` UTF-32 code units (`uchar32`) |

```cpp
Opal::InPlaceStringUtf8<15> name = "player";          // A literal longer than 15 code units does not compile
auto key = Opal::InPlaceStringUtf8<32>::Create(view);  // Expected<InPlaceString, ErrorCode>, InsufficientSpace when it is too long
```

A write that does not fit fails with `ErrorCode::InsufficientSpace` and changes nothing. Formatting is the exception: it keeps
what fits, cut after the last whole code point, and reports `InsufficientSpace`. Like the formatter, it is UTF-8 only.

```cpp
OPAL_TRY(name.Assign(other_view));
OPAL_TRY(name.Append("_01"));
OPAL_TRY(name.Append('x'));
name.Clear();

Opal::InPlaceStringUtf8<32> label;
(void)Opal::AppendFormat(label, "FPS: {}", fps);   // A cut label is still worth drawing
```

A C function can write straight into it. Give it `GetData()` and `GetCapacity() + 1` code units of room, then say how much it
wrote with `SetSize(count)`, or `TruncateAtNull()` when it wrote a null-terminated string:

```cpp
Opal::InPlaceStringUtf8<PATH_MAX - 1> path;
const ssize_t written = readlink("/proc/self/exe", path.GetData(), path.GetCapacity() + 1);
path.SetSize(static_cast<Opal::u64>(written));   // A count above the capacity is a contract violation
```

It converts to the `StringView` of its encoding, so it can be passed to anything that reads text, and the UTF-8 one is an argument
to formatting. It is a `HashMap` or `HashSet` key, searchable with a view. `operator[]`, `Front` and `Back` return `Expected` like
every container's. `StringViewUtf8(name)` is ambiguous, since the string is also a range of code units: write `name.GetView()`.

---

## Optional

Header: `opal/container/optional.h`

Holds either a single value of type `T` or nothing. When empty, no `T` is constructed and no heap
allocation occurs; storage for `T` lives inline. Following the project's "Clone instead of Copy"
pattern, copy is deleted — use `Clone()` or `Move()`.

```cpp
Opal::Optional<int> empty;                       // No value
Opal::Optional<int> a = Opal::k_null_opt;        // No value (explicit)
Opal::Optional<int> b(42);                        // Holds 42
Opal::Optional<std::string> c(Opal::k_in_place, 3, 'a');  // Constructs "aaa" in place
```

### Access

```cpp
b.HasValue();            // true
static_cast<bool>(b);    // true
b.GetValue();            // 42; on an empty Optional, a contract violation in every build, as are * and ->
*b;                      // 42
c->size();               // operator-> forwards to the value
b.GetValueOr(0);         // 42 if present, otherwise 0
b == Opal::k_null_opt;   // false
```

### Modification

```cpp
b.Emplace(7);            // Destroys current value, constructs new one in place, returns T&
b.Reset();               // Destroys value, becomes empty
b = Opal::k_null_opt;    // Same as Reset()
auto clone = b.Clone();  // Deep copy, returns Expected (plain data copies, anything else calls .Clone())
```

### Reference Specialization

`Optional<T&>` holds a non-owning pointer to a `T` (or nothing). Move transfers the reference and
empties the source; `Clone()` shares the same referenced object.

```cpp
int value = 10;
Opal::Optional<int&> ref(value);
ref.GetValue() = 20;     // value is now 20
ref.Reset();             // Empty, value untouched
```

### Hashing

`Optional<T>` is hashable via `Opal::Hasher` when `T` is hashable, so it can be used as a
`HashMap`/`HashSet` key. Empty optionals hash to a fixed sentinel value.

---

## String

Headers: `opal/container/string.h`, `opal/container/string-view.h`, `opal/container/string-encoding.h`, `opal/container/string-hash.h`

Full-featured string with encoding support. The primary specialization is `StringUtf8`.

### Specializations

| Type | Code Unit | Encoding |
|------|-----------|----------|
| `StringUtf8` | `char8` | UTF-8 |
| `StringUtf32` | `uchar32` | UTF-32 LE |
| `StringWide` | `char16` | UTF-16 LE |

```cpp
Opal::StringUtf8 str;                            // Empty
Opal::StringUtf8 str(&alloc);                    // Empty, explicit allocator
Opal::StringUtf8 str("Hello");                   // A literal that fits inside the string: no allocation, cannot fail

// Anything else comes from Create, which returns Expected<StringUtf8, ErrorCode>
auto str = Opal::StringUtf8::Create("assets/textures/terrain/stone.png");   // From null-terminated string
auto str = Opal::StringUtf8::Create(5, 'x');                                // "xxxxx"
auto str = Opal::StringUtf8::Create(other, 2);                              // Substring from position 2
auto str = Opal::StringUtf8::Create(ptr, count);                            // From pointer + count
auto str = view.ToString();                                                 // From a view
```

A string keeps up to `k_sso_capacity` code units, terminator included, inside itself: 24 for `StringUtf8`. A literal that fits
is taken by the constructor. A longer one does not compile there, and neither does a `const char*`, whose length the compiler
cannot see: both go through `Create`.

### Modification

```cpp
str.Append(" World");              // Returns ErrorCode
str.Append(other_str);             // Returns ErrorCode
str.Append(5, '!');                // Returns ErrorCode
str.Assign(other_str);             // Overwrite, returns ErrorCode
str.Insert(pos, "text");           // Returns Expected<iterator, ErrorCode>
str.Erase(start_pos, count);       // Returns Expected<iterator, ErrorCode>
str.Replace(pos, count, other);    // Returns Expected<iterator, ErrorCode>
str.ReplaceAll(needle, other);     // Returns Expected<size_type, ErrorCode>
str.ReplaceFirst(needle, other);   // Returns Expected<bool, ErrorCode>
str.Resize(new_size);              // Returns ErrorCode
str.Reserve(capacity);             // Returns ErrorCode
str.ShrinkToFit();                 // Give up spare capacity, returns ErrorCode
str.TruncateAtNull();              // Cut the string at its first null, after a C function wrote into it
str.StripAsciiWhitespace();        // Remove space, tab, CR and LF from both ends
str.StripAsciiWhitespaceStart();   // ... from the start only
str.StripAsciiWhitespaceEnd();     // ... from the end only
str.ReverseCodeUnits();            // Reverses code units, so breaks a sequence longer than one
str.Clear();
```

Everything that can allocate returns `ErrorCode`, or `Expected<..., ErrorCode>` when it also has a
value to hand back, `Create` and `Clone` among them. There is no `operator+` or `operator+=`: they
would have nowhere to put a code, and `Append` does the same work. Out-of-range access is a contract
violation, since that is a caller bug rather than a recoverable condition.

### Access

```cpp
str.GetData();                     // Null-terminated code unit pointer
str.GetSize();                     // Size in code units
str.GetCapacity();
str.IsEmpty();
str[0];                            // Code unit at an index, returns Expected<char8&, ErrorCode>
str.GetUnchecked(0);               // Checked in a debug build only
str.Front();                       // Returns Expected
str.Back();                        // Returns Expected
```

### StringView

Non-owning, read-only view. Copyable. Implicitly constructible from `String`.

```cpp
Opal::StringViewUtf8 view("Hello");               // From null-terminated string
Opal::StringViewUtf8 view(str);                   // From String

view.GetData();
view.GetSize();
view[0];                           // Returns Expected<const char8&, ErrorCode>
view.GetUnchecked(0);              // Checked in a debug build only
view.SubView(offset, count);       // Returns Expected<StringView, ErrorCode>
view.RemovePrefix(n);              // Shrink from front
view.RemoveSuffix(n);              // Shrink from back
```

### Encodings and Transcoding

An encoding turns code units into code points and back, one at a time: `DecodeOne` and `EncodeOne` on the encoding types
in `opal/container/string-encoding.h`. Each string and view carries one as its second template argument.

| Encoding | Code unit | What it reads and writes |
|----------|-----------|--------------------------|
| `EncodingUtf8<T>` | 8-bit | Well-formed UTF-8 only: the shortest form of a code point up to U+10FFFF that is not a surrogate. |
| `EncodingUtf16LE<T>` | 16-bit | UTF-16 code units; a surrogate pair is one code point, a surrogate on its own does not decode. Byte order is the reader's concern. |
| `EncodingUtf32LE<T>` | 32-bit | One code unit a code point. |
| `EncodingWindows1250` | `char8` | Windows-1250: Central and Eastern European languages in the Latin script. |
| `EncodingWindows1251` | `char8` | Windows-1251: languages in the Cyrillic script. |
| `EncodingWindows1252` | `char8` | Windows-1252: Western European languages. |

Every encoding reads the same on every platform. None depends on the C library's locale: text from a source that uses one is
transcoded into UTF-8 where it enters the program, with the encoding that source is known to use.

A decoder that meets input it cannot read reports `ErrorCode::InvalidArgument`, or `ErrorCode::IncompleteSequence` when the
input ends inside a sequence that is well formed so far, and leaves the input where it was. A Windows code page refuses the
few bytes it leaves unassigned, and does not encode a code point it has no byte for.

`Transcode(input, output)` converts a string or a view in one encoding into a string in another, growing the output as it
goes. It stops at the first sequence that does not decode, or code point that does not encode. With
`InvalidSequencePolicy::Replace` it writes U+FFFD in their place instead - or `?` where the output encoding has no U+FFFD -
one for each code unit that starts no valid sequence, and one for a sequence cut short at the end. The input cannot be stored
in the output string: that is `ErrorCode::SelfNotAllowed`, with the output left as it was.

```cpp
// Bytes of a file in Windows-1251, as UTF-8.
Opal::StringUtf8 text;
const Opal::ErrorCode error = Opal::Transcode(Opal::StringView<char8, Opal::EncodingWindows1251>(bytes, size), text,
                                              Opal::InvalidSequencePolicy::Replace);
```

### Code Units and Code Points

A string's encoding is a label: a `StringUtf8` holds whatever code units it was given, and nothing checks them on the way in.
Sizes, positions, `operator[]`, `Insert`, `Erase` and `ReverseCodeUnits` all count code units - bytes in UTF-8 - so they can
cut a character that takes more than one in two. Code that needs well-formed text checks it where the text arrives:

```cpp
if (!Opal::IsWellFormed(input))
{
    Opal::Optional<Opal::u64> bad = Opal::FindInvalidSequence(input);   // where the first bad sequence starts
}

for (const auto [position, code_point] : Opal::CodePoints(text))        // U+FFFD for a code unit that does not decode
{
}

Opal::IsCodePointBoundary(text, pos);    // UTF-8, UTF-16 and UTF-32 only: does a code point start at pos?
```

`CodePoints` points into the string, so the string has to outlive the loop. A code point is still not always one character as a
reader sees it: an accent can be a code point of its own, and many emoji are several joined together.

### String Comparison

```cpp
Opal::Compare(str1, str2);        // Returns i32; the overloads taking a position return Expected<i32, ErrorCode>
// Negative: str1 < str2, Zero: equal, Positive: str1 > str2
```

### Searching and Splitting

`Find`, `ReverseFind`, `StartsWith`, `EndsWith`, `Contains`, `Compare`, `Split` and `SplitToArray` are free functions that work on
a string or a view. What they look for can be a string, a view or a null-terminated string, whichever the first argument is, as
long as the encoding is the same:

```cpp
Opal::StringUtf8 path = Opal::StringUtf8::Create("assets/textures/stone.png").GetValue();
Opal::StringViewUtf8 extension(".png");

Opal::Find(path, extension);                 // 21
Opal::Find(path, "textures");                // 7
Opal::ReverseFind(path, "/");                // 15
Opal::Find(path, "models");                  // empty Optional
Opal::StartsWith(path, "assets/");           // true
Opal::EndsWith(path, extension);             // true
Opal::Contains(Opal::StringViewUtf8(path), path);   // true

auto parts = Opal::Split(Opal::StringViewUtf8(path), "/textures/");   // views "assets" and "stone.png", nothing allocated
if (parts.HasValue() && parts->HasValue())
{
    Opal::StringViewUtf8 directory = (*parts)->before;
}
```

`SplitToRange` gives the same parts as `SplitToArray` one at a time, as views into the string, so it takes no memory:

```cpp
for (Opal::StringViewUtf8 field : Opal::SplitToRange(line, ","))
{
    Opal::StringViewUtf8 value = Opal::StripAsciiWhitespace(field);   // A view; the free function leaves the text as it is
}
```

`StripAsciiWhitespace`, `StripAsciiWhitespaceStart` and `StripAsciiWhitespaceEnd` as free functions return a view without the
whitespace and take no memory; the `String` members of the same name change the string itself. `ToAsciiLower` and `ToAsciiUpper`
change the ASCII letters of a `String` or an `InPlaceString` in place and leave every other code unit alone.
`EqualsIgnoringAsciiCase` compares that way.

`Join` builds a new string from parts with a separator between them, and `AppendJoined` adds them to an existing one, a `String`
or an `InPlaceString`, leaving it as it was when they do not fit:

```cpp
auto line = Opal::Join({"x", "y", "z"}, ", ");                           // Expected<StringUtf8, ErrorCode>: "x, y, z"
auto path = Opal::Join(parts, "/", &allocator);                         // Any range of strings, views or InPlaceStrings
OPAL_TRY(Opal::AppendJoined(label, {name, kind}, ": "));
```

`Find` and `ReverseFind` return an `Optional` position, empty when there is no match. `Split` returns an `Expected` holding an
`Optional<SplitParts>`: empty when the delimiter is not in the string, and `ErrorCode::OutOfMemory` when a part could not be
built. `SplitToArray` returns `Expected<DynamicArray<...>, ErrorCode>`, with the whole string as the only part when the delimiter
is not in it.

### Number Conversion

`NumberToString` and `StringToNumber` convert between numbers and UTF-8 text. Neither depends on the locale: the decimal point is
always `.`.

```cpp
Opal::NumberToString(42);                                           // "42"
Opal::NumberToString(255, Opal::NumberSystemBase::Hexadecimal);     // "FF"
Opal::NumberToString(Opal::u8{5}, Opal::NumberSystemBase::Binary, true); // "00000101"
Opal::NumberToString(2.33);                                         // "2.330000", six decimals unless told otherwise
Opal::NumberToString(2.33, 1);                                      // "2.3"
```

`NumberToString` returns `Expected<StringUtf8, ErrorCode>`: `ErrorCode::OutOfMemory` when the text needs memory the allocator does
not have. Text of up to 23 characters is stored in the string itself and takes none, which covers every integer in decimal, so
there the value can be taken without a check:

```cpp
Opal::StringUtf8 count = Opal::NumberToString(items.GetSize()).GetValue();

auto bits = Opal::NumberToString(mask, Opal::NumberSystemBase::Binary, true, &frame_allocator);
if (!bits)
{
    return bits.GetError();
}
```

`StringToNumber` returns `Expected<T, ErrorCode>`. The whole text has to be the number: spaces around it or anything after it is
`ErrorCode::InvalidArgument`, and a number that does not fit the type is `ErrorCode::OutOfBounds`.

```cpp
Opal::StringToNumber<Opal::i32>("-5");        // -5
Opal::StringToNumber<Opal::u32>("0343");      // 343, decimal unless a base is given
Opal::StringToNumber<Opal::u32>("FF", 16);    // 255
Opal::StringToNumber<Opal::u32>("0xFF", 0);   // 255, base 0 takes the base from the prefix
Opal::StringToNumber<Opal::u32>("0343", 0);   // 227, and a leading 0 is then octal
Opal::StringToNumber<Opal::f64>("2.5e3");     // 2500.0
Opal::StringToNumber<Opal::u8>("300");        // ErrorCode::OutOfBounds
Opal::StringToNumber<Opal::i32>("12abc");     // ErrorCode::InvalidArgument

auto port = Opal::StringToNumber<Opal::u16>(text);
if (!port)
{
    return port.GetError();
}
```

It takes a `StringUtf8`, a `StringViewUtf8` or a null-terminated string, and the view does not need a terminator.

### Choosing the Allocator of a Result

Every free function that returns or fills in a new string takes the allocator to build it on, last and defaulting to `nullptr`,
which means the default allocator as it does for a string constructor. What the function is given does not decide it: a part
`Split` hands back is not on the allocator of the string it was cut from.

```cpp
auto text = Opal::NumberToString(42, Opal::NumberSystemBase::Decimal, false, &frame_allocator);
auto ratio = Opal::NumberToString(0.25, 2, &frame_allocator);
auto tail = Opal::GetSubString(path, 5, Opal::StringUtf8::k_npos, &frame_allocator);

auto key_value = Opal::Split(line, Opal::StringUtf8("="), &frame_allocator);   // both parts are on frame_allocator
auto parts = Opal::SplitToArray(line, Opal::StringUtf8(","), &frame_allocator);  // the array and each part are
```

`Format` takes its arguments last, so there the allocator comes first.

```cpp
auto message = Opal::Format(&frame_allocator, "{} of {}", done, total);
Opal::StringUtf8 full = "prefix/" + name;      // on the allocator of name
```

### String Hashing

`StringHash<MyString>` provides a hash functor for use with `HashMap`/`HashSet`.

### String Formatting

Header: `opal/container/string-format.h`

Opal's own formatter, with the replacement-field syntax of `std::format`. It throws nothing, takes memory only from the
allocator it is given, reads no locale, and behaves the same with exceptions off.

- `Format(fmt, args...)` returns `Expected<StringUtf8, ErrorCode>` with the result.
- `Format(allocator, fmt, args...)` does the same with the result built on `allocator`.
- `AppendFormat(output, fmt, args...)` appends to a `StringUtf8` and returns `ErrorCode`. When it fails, `output` is as it was.
- `FormatTo(buffer, size, fmt, args...)` writes into a buffer and takes no memory. It returns how much it wrote, and
  `ErrorCode::InsufficientSpace` when the text was cut off at the end of the buffer. It writes no terminator.
- `AppendFormat(sink, fmt, args...)` writes to any `FormatSink`, for a destination of your own.

**The format string is checked at compile time** against the types of the arguments: braces that match, one field for each
argument, and a spec each argument takes. A string that fails does not compile, so formatting never fails on a bad format string.
It has to be a string literal. A brace meant literally is written `{{` or `}}`, also when there are no arguments.

A field is `{}` or `{:spec}`, filled in order. The spec is `[[fill]align][sign][#][0][width][.precision][type]`:

| Part | Meaning |
|------|---------|
| fill, align | `<` left, `>` right, `^` centred, padded with the fill code unit, a space unless given. Text aligns left and numbers right unless told. |
| sign | `+` for a sign on every number, a space for a space before one that is not negative, `-` for the default. |
| `#` | The `0x`, `0X`, `0b`, `0B` or `0` prefix of an integer in another base. |
| `0` | Pad a number with zeros after its sign and prefix. Ignored when an alignment is given. |
| width | The least the field takes, in code points for text and code units for numbers. |
| precision | Digits after the point for `f` and `e`, significant digits for `g`, at most 512; the most code points of text to write. |

| Argument | Types |
|----------|-------|
| integers of every width | `d` (default), `x`, `X`, `b`, `B`, `o`, and `c` for the code point as UTF-8 (U+FFFD for one that is not valid) |
| `f32`, `f64` | the shortest text that reads back as the same value (default), `f`, `e`, `g`, and `F`, `E`, `G` in capitals |
| `bool` | `true`/`false` (default, or `s`), or an integer type for 1 and 0 |
| `char8` | the code unit itself (default, or `c`), or an integer type for its value |
| `const char8*`, `StringUtf8`, `StringViewUtf8` | `s` or nothing; a null pointer writes nothing |
| `void*`, `const void*`, `nullptr` | the address in hexadecimal after `0x` (default, or `p`) |
| `ErrorCode` | its name, such as `OutOfMemory` |

Not supported: field numbers (`{0}`), a width or precision taken from an argument (`{:{}}`), `L` and the locale, and the
`std::format` chrono and range formatting.

A type of your own is formatted by specializing `Opal::Formatter`. `Parse` gets the text between `:` and `}` at compile time and
returns false to reject it; `Format` writes the value:

```cpp
template <>
struct Opal::Formatter<Point>
{
    constexpr bool Parse(const char8* begin, const char8* end) { return begin == end; }
    ErrorCode Format(FormatSink& sink, const Point& point) const { return AppendFormat(sink, "({}, {})", point.x, point.y); }
};
```

```cpp
#include "opal/container/string-format.h"

// Create a formatted string
Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> msg = Opal::Format("hello {}", "world");
if (msg.HasValue())
{
    // msg.GetValue() == "hello world"
}

// Numeric formatting
auto num = Opal::Format("{} + {} = {}", 1, 2, 3);    // "1 + 2 = 3"
auto flt = Opal::Format("{:.2f}", 3.14);              // "3.14"
auto hex = Opal::Format("{:#x}", 255);                // "0xff"
auto pad = Opal::Format("{:04d}", 42);                // "0042"

// Append to an existing string
Opal::StringUtf8 str("prefix: ");
if (Opal::AppendFormat(str, "value={}", 99) == Opal::ErrorCode::Success)
{
    // str == "prefix: value=99"
}

// No arguments, and literal braces
auto lit = Opal::Format("{{literal}}");               // "{literal}"

// Into a buffer, taking no memory
char8 buffer[64];
Opal::FormatToResult written = Opal::FormatTo(buffer, sizeof(buffer), "{:>8.3f}", 3.14159);   // "   3.142", written.size == 8
```

---

## HashMap

Header: `opal/container/hash-map.h`

Open-addressing hash map using the Swiss tables algorithm with SSE SIMD-optimized control byte probing. Stores `Pair<KeyType, ValueType>` entries.

```cpp
Opal::HashMap<Opal::StringUtf8, int> map;                     // Empty, allocates on first insert
Opal::HashMap<int, int> map(&alloc);                           // Empty, explicit allocator

// What needs memory comes from Create, which returns Expected<HashMap<int, int>, ErrorCode>
auto map = Opal::HashMap<int, int>::Create(1024);                            // Pre-sized
auto map = Opal::HashMap<int, int>::Create(1024, &alloc);                    // Pre-sized, explicit allocator
auto map = Opal::HashMap<int, int>::Create({{1, 10}, {2, 20}});              // The listed pairs
auto map = Opal::HashMap<int, int>::Create(ArrayView<Pair<int, int>>(pairs)); // From array view
```

### Lookup

```cpp
map.Find(key);                     // Returns iterator (end() if not found)
map.Contains(key);                 // Returns bool
map.GetValue(key);                 // Returns Expected<V&, ErrorCode>: ErrorCode::NotFound if not found
map.GetValueUnchecked(key);        // For a key known to be there; checked in a debug build only
```

A map keyed by strings can be searched with a `StringViewUtf8` or a literal without building a `StringUtf8` for the lookup. `Find`,
`Contains`, `GetValue` and `Erase` all accept one:

```cpp
Opal::HashMap<Opal::StringUtf8, int> scores;
scores.Contains("alice");                       // No allocation
scores.GetValue(Opal::StringViewUtf8(name, 5)); // Part of a longer buffer
```

This works for any key type that specializes `Opal::HashLookupKey` with the lookup type to accept. The lookup type has to hash to the
same value as the key it stands for and compare equal to it.

### Modification

```cpp
map.Insert(key, value);            // Insert or update, returns ErrorCode
map.GetOrInsert(key);              // Expected<V&, ErrorCode>: the value, value-initialized first when the key is new
map.GetOrInsert(key, args...);     // The same, building a new value from args
map.Erase(key);                    // Remove by key, returns ErrorCode
map.Erase(it);                     // Remove by iterator, returns ErrorCode
map.Erase(first, last);            // Remove range, returns ErrorCode
map.Clear();
map.Reserve(capacity);             // Returns ErrorCode
```

`GetOrInsert` makes nothing from the key unless it stores it: an rvalue key is moved in, a const reference is copied onto the
map's allocator, and a view of a string key is made into a string. Counting words given as views builds a string only for a word
not seen before:

```cpp
Opal::HashMap<Opal::StringUtf8, int> counts;
for (Opal::StringViewUtf8 word : Opal::SplitToRange(text, " "))
{
    OPAL_TRY_LET(int& count, counts.GetOrInsert(word));
    ++count;
}
```

A key type gets this from its `HashLookupKey` specialization, which names the lookup type and, with a static `MakeKey(lookup,
allocator)` returning `Expected<Key, ErrorCode>`, says how to make a key from it. `String` and `InPlaceString` have both; an
`InPlaceString` key returns `ErrorCode::InsufficientSpace` for a view too long for it. `HashSet::Insert` takes the same three
kinds of key.

`GetOrInsertWith(key, make)` is the general form: `make` builds the whole pair, only when the key is missing, and returns
`Expected<Pair<K, V>, ErrorCode>`, so it can fail and the value can be built from the key. The key it makes has to equal the one
looked up, and `make` must not add to the map or remove from it: a value that needs other values of the same map gets them before
the call. Both are checked, as contract violations.

```cpp
auto load = [&]() -> Opal::Expected<Opal::Pair<Opal::StringUtf8, Mesh>, Opal::ErrorCode>
{
    OPAL_TRY_LET(Opal::StringUtf8 key, path.ToString());
    OPAL_TRY_LET(Mesh loaded, LoadMesh(path));
    return Opal::Pair<Opal::StringUtf8, Mesh>{Opal::Move(key), Opal::Move(loaded)};
};
OPAL_TRY_LET(Mesh& mesh, meshes.GetOrInsertWith(path, load));   // Loads a mesh only the first time its path is asked for
```

### Size and Capacity

```cpp
map.GetSize();
map.GetCapacity();
map.GetGrowthLeft();               // Insertions left before the map has to grow
map.IsEmpty();
```

### Copying

```cpp
auto clone = map.Clone();          // Deep copy on the default allocator; Expected<HashMap, ErrorCode>
auto clone = map.Clone(&alloc);    // Deep copy onto another allocator
```

### Conversion

```cpp
map.ToArray();                     // Expected<DynamicArray<Pair<K, V>>, ErrorCode>
map.ToArrayOfKeys();               // Expected<DynamicArray<K>, ErrorCode>
map.ToArrayOfValues();             // Expected<DynamicArray<V>, ErrorCode>
```

### Iteration

```cpp
for (auto& pair : map)
{
    pair.key;       // Do not assign to this, see below
    pair.value;     // Writable
}

// Or via iterator
auto it = map.Find(key);
it.GetKey();        // const reference
it.GetValue();      // Writable reference
```

A key decides where its pair is found, so a key that is changed in place can no longer be looked up.
`GetKey` hands out a `const` reference to enforce that. The pair from `operator*` is handed out whole
so that values stay writable, which leaves `pair.key` assignable; do not assign to it.

---

## HashSet

Header: `opal/container/hash-set.h`

Open-addressing hash set using the Swiss tables algorithm. Same SIMD-optimized internals as `HashMap`.

```cpp
Opal::HashSet<int> set;                   // Empty, allocates on first insert
Opal::HashSet<int> set(&alloc);                        // Empty, explicit allocator
auto set = Opal::HashSet<int>::Create(256);            // Pre-sized, Expected<HashSet<int>, ErrorCode>
auto set = Opal::HashSet<int>::Create(256, &alloc);    // Pre-sized, explicit allocator
```

### Lookup

```cpp
set.Find(key);                     // Returns iterator (end() if not found)
set.Contains(key);                 // Returns bool
```

Like `HashMap`, a set of strings can be searched and erased from with a `StringViewUtf8` or a literal.

### Modification

```cpp
set.Insert(value);                 // Returns ErrorCode
set.Erase(value);                  // Remove by value, returns ErrorCode
set.Erase(it);                     // Remove by iterator, returns ErrorCode
set.Erase(first, last);           // Remove range, returns ErrorCode
set.Clear();
set.Reserve(capacity);             // Returns ErrorCode
```

### Size and Capacity

```cpp
set.GetSize();
set.GetCapacity();
set.GetGrowthLeft();               // Insertions left before the set has to grow
set.IsEmpty();
```

### Copying

```cpp
auto clone = set.Clone();          // Deep copy on the default allocator; Expected<HashSet, ErrorCode>
auto clone = set.Clone(&alloc);    // Deep copy onto another allocator
```

### Conversion

```cpp
set.ToArray();                     // Expected<DynamicArray<KeyType>, ErrorCode>
```

### Iteration

```cpp
for (const auto& key : set)        // Keys are always handed out const
{
    // ...
}
```

A key decides where it is found, so a key that is changed in place could no longer be looked up. Both
`HashSet` iterators dereference to a `const` key for that reason.

### Custom Hashing

To use custom types as keys, specialize `Opal::Hasher<T>`:

```cpp
struct MyKey
{
    int id;
    bool operator==(const MyKey& other) const { return id == other.id; }
};

template <>
struct Opal::Hasher<MyKey>
{
    Opal::u64 operator()(const MyKey& key) { return static_cast<Opal::u64>(key.id); }
};

Opal::HashSet<MyKey> set;
Opal::HashMap<MyKey, int> map;
```

A hasher comes for free only for types whose bytes determine their value, plus floating point types and
ranges. Anything else, which includes any type with padding, fails to build with a message asking for a
specialization rather than being given one that would let two equal keys hash differently.

---

## ScopePtr

Header: `opal/container/scope-ptr.h`

Unique ownership smart pointer. The managed object is destroyed when the `ScopePtr` goes out of scope. Similar to `std::unique_ptr`.

`MakeScoped` returns an invalid pointer when the allocator cannot supply storage; check `IsValid()` on a budgeted allocator.
`ScopePtr<T>::Create` does the same work and returns `Expected<ScopePtr<T>, ErrorCode>`, `OutOfMemory` in that case, for a caller
that passes the failure on with `OPAL_TRY_LET` or ends on it with `.GetValue()`.

The object is destroyed as the type it was made as, so a `ScopePtr<Base>` holding a `Derived` needs neither a virtual destructor on
`Base` nor `Base` to be the first base of `Derived`.

```cpp
// Preferred: use MakeScoped factory
Opal::ScopePtr<Widget> ptr = Opal::MakeScoped<Widget>(nullptr, arg1, arg2);

// Polymorphic: construct Derived, store as Base
Opal::ScopePtr<Base> ptr = Opal::MakeScoped<Base, Derived>(nullptr, arg1);

// A failed allocation as an error, not an invalid pointer
OPAL_TRY_LET(Opal::ScopePtr<Widget> ptr, Opal::ScopePtr<Widget>::Create(allocator, arg1, arg2));
Opal::ScopePtr<Base> ptr = Opal::ScopePtr<Base>::Create<Derived>(nullptr, arg1).GetValue();

// From raw pointer (rarely needed)
Widget* raw = Opal::New<Widget>(allocator, arg1);
Opal::ScopePtr<Widget> ptr(allocator, raw);
```

### Usage

```cpp
ptr->Method();                     // Arrow operator
*ptr;                              // Dereference
ptr.Get();                         // Raw pointer
ptr.GetAllocator();                // Allocator used for destruction
ptr.IsValid();                     // True if non-null
ptr.ToRef();                       // Non-owning Ref<T>
ptr.Reset();                       // Destroy managed object
```

### Ownership Transfer

```cpp
Opal::ScopePtr<Widget> other = std::move(ptr);  // ptr is now invalid
```

---

## SharedPtr

Header: `opal/container/shared-ptr.h`

Reference-counted smart pointer. The managed object is destroyed when the last `SharedPtr` sharing ownership is destroyed or reset. Copy is deleted; use `.Clone()` to share ownership.

When the object or its reference count cannot be allocated, the constructors and `MakeShared` return an invalid pointer rather than throwing; check `IsValid()` on a budgeted allocator. A `ThreadSafe` pointer given an allocator that is not thread-safe is a contract violation.
As with `ScopePtr`, the last owner destroys the object as the type it was made as.
`SharedPtr<T, Policy>::Create` returns `Expected<SharedPtr<T, Policy>, ErrorCode>` instead, `OutOfMemory` when either allocation fails.

### Threading Policies

| Policy | Reference Count | Allocator Requirement |
|--------|----------------|----------------------|
| `ThreadingPolicy::ThreadSafe` (default) | `std::atomic<size_t>` | Must be thread-safe |
| `ThreadingPolicy::SingleThread` | `size_t` | No requirement |

```cpp
// Thread-safe (default)
Opal::SharedPtr<Widget> ptr(nullptr, arg1, arg2);

// Single-threaded (avoids atomic overhead)
Opal::SharedPtr<Widget, Opal::ThreadingPolicy::SingleThread> ptr(nullptr, arg1);

// Preferred: use MakeShared factory
auto ptr = Opal::MakeShared<Widget>(nullptr, arg1, arg2);

// Polymorphic
auto ptr = Opal::MakeShared<Base, Derived>(nullptr, arg1);

// A failed allocation as an error, not an invalid pointer
OPAL_TRY_LET(Opal::SharedPtr<Widget> ptr, Opal::SharedPtr<Widget>::Create(allocator, arg1, arg2));
```

### Sharing Ownership

```cpp
Opal::SharedPtr<int> a(nullptr, 42);
Opal::SharedPtr<int> b = a.Clone();    // b shares ownership, refcount incremented
// a and b point to the same object
a.Reset();                              // Object still alive (b holds it)
b.Reset();                              // Object destroyed (last owner)
```

### Usage

```cpp
ptr->Method();                     // Arrow operator (non-const and const)
ptr.Get();                         // Raw pointer (non-const and const)
ptr.GetRef();                      // Non-owning Ref<T>
ptr.ToRef();                       // Non-owning Ref<T>
ptr.IsValid();                     // True if non-null
ptr.Reset();                       // Release ownership
```

---

## Ref

Header: `opal/container/ref.h`

Non-owning reference wrapper around a raw pointer. Does no memory management. Move-only. Implicitly convertible to `T&`.

```cpp
int value = 42;
Opal::Ref<int> ref(value);          // From reference
Opal::Ref<int> ref(&value);         // From pointer

ref.Get();                           // Returns T&
ref.GetPtr();                        // Returns T*
ref.IsValid();                       // True if non-null
*ref;                                // Dereference
ref->Member();                       // Arrow access
```

`Ref` is commonly used to pass references to thread functions since arguments are forwarded by value:

```cpp
int result = 0;
auto t = Opal::CreateThread(
    [](int& out) { out = 42; },
    Opal::Ref(result));
Opal::JoinThread(t.GetValue());
```

---

## Expected

Header: `opal/container/expected.h`

Result type that holds either a value of type `T` or an error of type `E`. Move-only. Similar to `std::expected`.

```cpp
Opal::Expected<int, Opal::ErrorCode> result(42);                        // Value
Opal::Expected<int, Opal::ErrorCode> result(Opal::ErrorCode::OutOfBounds); // Error
```

A value or an error converts to an `Expected` by itself when the two types do not convert to each other, which holds for every
`Expected<T, ErrorCode>` whose `T` is unrelated to `ErrorCode`. A function returning one returns either directly:

```cpp
Opal::Expected<int, Opal::ErrorCode> Parse(Opal::StringViewUtf8 text)
{
    if (text.IsEmpty())
    {
        return Opal::ErrorCode::InvalidArgument;
    }
    return 42;
}
```

When `T` and `E` do convert to each other, as `int` and `long long` do, both constructors are explicit and the argument picks the
one it matches best. `Unexpected` names the error whatever the types are, and is the only way to give one when they are the same:

```cpp
Opal::Expected<int, int> ok(42);                    // Value
Opal::Expected<int, int> failed = Opal::Unexpected(7); // Error
```

An `Expected` is `[[nodiscard]]`: dropping one returned from a function is a warning.

### Usage

```cpp
if (result.HasValue())
{
    int val = result.GetValue();
}
else
{
    Opal::ErrorCode err = result.GetError();
}

// Or with a default
int val = result.GetValueOr(0);
```

`explicit operator bool` is `HasValue`, and `*` and `->` are `GetValue`:

```cpp
if (auto text = Opal::Format("hello {}", "world"))
{
    Opal::u64 size = text->GetSize();
    Opal::StringUtf8 owned = *Opal::Move(text);
}
```

For an `Expected<bool, E>` the conversion still says whether there is a value, not what the value is.

A reference specialization `Expected<T&, E>` stores a pointer internally and provides access as a reference:

```cpp
Opal::Expected<int&, Opal::ErrorCode> ref_result = arr[0];
if (ref_result.HasValue())
{
    ref_result.GetValue() = 99;    // Modifies the original element
}
```

---

## Iterator Utilities

Header: `opal/container/iterator.h`

Free-function overloads of `begin()`/`end()` for both Opal containers and C-style arrays, enabling generic algorithm use:

```cpp
int raw[3] = {1, 2, 3};
for (auto it = Opal::begin(raw); it != Opal::end(raw); ++it)
{
    // ...
}
```

---

## Error Handling Styles

Containers answer two different questions in two different ways:

| Style | Used for | Example |
|-------|----------|---------|
| **Returned** | What the caller can act on: an allocator running out, an index that may be out of range | `ErrorCode::OutOfMemory`, `ErrorCode::OutOfBounds`, `ErrorCode::InvalidArgument` |
| **Contract violation** | What means the calling code is wrong | `Expected::GetValue` on an error, `GetUnchecked` past the end in a debug build |

`ErrorCode` is returned when there is no value to hand back, and `Expected<T, ErrorCode>` when there is, such as `Create`,
`Clone`, `operator[]`, `HashMap::GetValue` or `ArrayView::SubSpan()`. A contract violation writes a report with the call stack and ends the program.
Nothing throws. See the error handling section of `CLAUDE.md`.

---

## Pattern Analysis

### What works well

**1. Allocator everywhere.** The uniform `AllocatorBase*` parameter across all owning containers makes it straightforward to route allocations to per-system arenas. Combined with the allocator stack from [memory.md](memory.md), this eliminates the need to plumb allocators through deep call chains.

**2. Move-only with explicit Clone.** Deleting copy constructors and requiring `.Clone()` for deep copies prevents accidental expensive copies. The call site always communicates intent.

**3. Swiss tables for hash containers.** SSE SIMD-optimized probing in `HashMap` and `HashSet` gives excellent cache behavior and lookup performance. The shared control-byte layout between both containers keeps the implementation consistent.

**4. Dual-policy SharedPtr.** The `ThreadingPolicy` template parameter allows choosing between atomic and plain reference counting at compile time, avoiding atomic overhead in single-threaded contexts.

**5. Expected as a result type.** `Expected<T, ErrorCode>` provides a clean way to return errors without exceptions, and the reference specialization `Expected<T&, E>` avoids unnecessary copies for container element access.

**6. EraseWithSwap / RemoveWithSwap.** `DynamicArray` provides O(1) erase for cases where element order doesn't matter, which is common in game engines (entity lists, particle systems).

**7. Ref as a threading bridge.** `Ref<T>` solves the problem of passing references to thread functions cleanly, since `CreateThread` forwards arguments by value.

### Areas for improvement

**1. Error handling across containers.**

Element access used to differ between containers and no longer does: `operator[]`, `Front`, `Back` and `HashMap::GetValue`
return `Expected`, and `GetUnchecked` and `GetValueUnchecked` are the forms that skip the check.

Allocation failure is where they used to disagree, and no longer do. `Deque`, `DynamicArray`, `String`, `HashSet` and `HashMap` all return `ErrorCode::OutOfMemory`, from `Create` and `Clone` as much as from the mutators. No constructor allocates and nothing throws.

**2. Inconsistent naming conventions.**

`Deque` uses `PascalCase` for type aliases (`ValueType`, `SizeType`, `IteratorType`), while all other containers use `snake_case` (`value_type`, `size_type`, `iterator`). `Deque` also uses `Begin()`/`End()` alongside `begin()`/`end()`, while other containers only provide the lowercase versions.

**3. No initializer list constructor for HashSet.**

`HashMap` supports construction from an `initializer_list<pair_type>` and from `ArrayView`, but `HashSet` only supports default construction with a capacity. An `initializer_list<KeyType>` constructor and/or an `ArrayView<KeyType>` constructor would make `HashSet` more convenient to initialize.

**4. No shrink-to-fit on hash containers.**

`HashMap` and `HashSet` grow automatically but never shrink. After bulk `Erase` operations, the underlying table remains at its high-water-mark capacity. A `ShrinkToFit()` or `Compact()` method would allow reclaiming memory.

**5. Missing ToArray on Deque and InPlaceArray.**

`HashMap` provides `ToArray`/`ToArrayOfKeys`/`ToArrayOfValues`, and `HashSet` provides `ToArray`, but `Deque` and `InPlaceArray` have no conversion to `DynamicArray`. This would be useful for interop between container types.

**6. No emplace on hash containers.**

`DynamicArray` has `EmplaceBack` for in-place construction, but `HashMap` and `HashSet` have no equivalent. An `Emplace` method would avoid constructing temporaries when inserting non-POD types.

**7. No reverse iterators.**

None of the containers provide reverse iterators. While `ReverseCodeUnits()` exists on `String` as a mutation, there's no way to iterate any container backwards without manual index management.

**8. HashMap and HashSet lack a Merge operation.**

There is no way to merge two hash containers without iterating and inserting element-by-element. A `Merge(HashSet&&)` or `Merge(HashMap&&)` that moves elements from the source would be useful for combining intermediate results.

**9. No find-or-insert on HashMap.**

`HashMap::Insert` always takes both key and value. A `FindOrInsert(key, default_value)` or `operator[]` that returns a reference (inserting a default on first access) would simplify the common "get or create" pattern.
