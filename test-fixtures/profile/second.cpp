#include "opal/profile.h"
#include "opal/types.h"

#include "expect-profile-mode.h"

int RunSecondTranslationUnit([[maybe_unused]] int& evaluations)
{
    OPAL_PROFILE_FUNCTION();
    OPAL_PROFILE_SCOPE("Consumer second translation unit");
    OPAL_PROFILE_COUNTER("Consumer second counter", ++evaluations);
    return 42;
}

Opal::i32 RunSecondIdMarkers(Opal::u64 scope_id, Opal::u64 run_id, const Opal::char8* text, Opal::u64 message_id, Opal::i32& scope_calls,
                             Opal::i32& run_calls, Opal::i32& text_calls, Opal::i32& message_id_calls)
{
    OPAL_PROFILE_SCOPE_ID("Consumer second id scope", (++scope_calls, scope_id));
    OPAL_PROFILE_RUN((++run_calls, run_id));
    OPAL_PROFILE_MESSAGE_ID((++text_calls, text), (++message_id_calls, message_id));
#if defined(OPAL_TEST_WRONG_ARGUMENT)
    {
#if OPAL_TEST_WRONG_ARGUMENT == 1
        OPAL_PROFILE_SCOPE_ID(scope_id, scope_id);
#elif OPAL_TEST_WRONG_ARGUMENT == 2
        OPAL_PROFILE_SCOPE_ID("Consumer scope with a text id", text);
#elif OPAL_TEST_WRONG_ARGUMENT == 3
        OPAL_PROFILE_RUN(text);
#elif OPAL_TEST_WRONG_ARGUMENT == 4
        OPAL_PROFILE_MESSAGE_ID(message_id, message_id);
#elif OPAL_TEST_WRONG_ARGUMENT == 5
        OPAL_PROFILE_MESSAGE_ID(text, text);
#else
#error Unknown OPAL_TEST_WRONG_ARGUMENT.
#endif
    }
#endif
    return 6;
}
