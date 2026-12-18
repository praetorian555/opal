#include "opal/profile.h"
#include "opal/types.h"

#include "expect-profile-mode.h"

int RunSecondTranslationUnit(int& evaluations);
Opal::i32 RunSecondIdMarkers(Opal::u64 scope_id, Opal::u64 run_id, const Opal::char8* text, Opal::u64 message_id, Opal::i32& scope_calls,
                             Opal::i32& run_calls, Opal::i32& text_calls, Opal::i32& message_id_calls);

static Opal::i32 RunMainIdMarkers(Opal::u64 scope_id, Opal::u64 run_id, const Opal::char8* text, Opal::u64 message_id,
                                  Opal::i32& scope_calls, Opal::i32& run_calls, Opal::i32& text_calls, Opal::i32& message_id_calls)
{
    OPAL_PROFILE_SCOPE_ID("Consumer id scope", (++scope_calls, scope_id));
    OPAL_PROFILE_RUN((++run_calls, run_id));
    OPAL_PROFILE_MESSAGE_ID((++text_calls, text), (++message_id_calls, message_id));
    return 5;
}

int main()
{
    int counter_calls = 0;
    int message_calls = 0;
    int thread_calls = 0;
    int second_calls = 0;
    Opal::i32 id_calls[8] = {};
    OPAL_PROFILE_FUNCTION();
    OPAL_PROFILE_SCOPE("Consumer main");
    OPAL_PROFILE_COUNTER("Consumer counter", ++counter_calls);
    OPAL_PROFILE_MESSAGE((++message_calls, "Consumer message"));
    OPAL_PROFILE_THREAD((++thread_calls, "Consumer main thread"));
    OPAL_PROFILE_FRAME();

    const int result = RunSecondTranslationUnit(second_calls);
    const Opal::i32 main_ids = RunMainIdMarkers(11, 12, "Consumer id message", 13, id_calls[0], id_calls[1], id_calls[2], id_calls[3]);
    const Opal::i32 second_ids =
        RunSecondIdMarkers(21, 22, "Consumer second id message", 23, id_calls[4], id_calls[5], id_calls[6], id_calls[7]);
    constexpr int k_expected = OPAL_TEST_EXPECT_TRACY;
    bool ids_ok = main_ids == 5 && second_ids == 6;
    for (const Opal::i32 calls : id_calls)
    {
        ids_ok = ids_ok && calls == k_expected;
    }
    return (result == 42 && counter_calls == k_expected && message_calls == k_expected && thread_calls == k_expected &&
            second_calls == k_expected && ids_ok)
               ? 0
               : 1;
}
