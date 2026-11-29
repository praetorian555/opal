// libFuzzer target for JsonReader. Any input must either parse or be refused with the place it went wrong, never crash, and what
// parses must survive being written and read again: write, read, write gives the same text twice. A broken check aborts, which
// libFuzzer records as a crash and keeps the input for.

#include <stddef.h>
#include <stdint.h>

#include "opal/assert.h"
#include "opal/container/json-reader.h"
#include "opal/container/json-writer.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size);

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    using namespace Opal;

    const StringViewUtf8 input(reinterpret_cast<const char8*>(data), size);
    Expected<JsonReader, JsonParseError> first = JsonReader::Parse(input);
    if (!first.HasValue())
    {
        const JsonParseError& error = first.GetError();
        OPAL_VERIFY(error.code == ErrorCode::InvalidArgument, "Malformed input was reported as something other than InvalidArgument");
        OPAL_VERIFY(error.byte_offset <= size, "A parse error points past the end of the input");
        return 0;
    }

    Expected<StringUtf8, ErrorCode> once = JsonWriter::Serialize(first.GetValue().GetRoot());
    OPAL_VERIFY(once.HasValue(), "What was read could not be written");
    Expected<JsonReader, JsonParseError> second = JsonReader::Parse(StringViewUtf8(once.GetValue()));
    OPAL_VERIFY(second.HasValue(), "What was written could not be read back");
    Expected<StringUtf8, ErrorCode> twice = JsonWriter::Serialize(second.GetValue().GetRoot());
    OPAL_VERIFY(twice.HasValue(), "What was read back could not be written");
    OPAL_VERIFY(twice.GetValue() == once.GetValue(), "Writing, reading and writing again gave different text");
    return 0;
}
