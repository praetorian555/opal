#include "opal/profile.h"

#include "expect-profile-mode.h"

int RunSecondTranslationUnit(int& evaluations);

int main()
{
    int counter_calls = 0;
    int message_calls = 0;
    int thread_calls = 0;
    int second_calls = 0;
    OPAL_PROFILE_FUNCTION();
    OPAL_PROFILE_SCOPE("Consumer main");
    OPAL_PROFILE_COUNTER("Consumer counter", ++counter_calls);
    OPAL_PROFILE_MESSAGE((++message_calls, "Consumer message"));
    OPAL_PROFILE_THREAD((++thread_calls, "Consumer main thread"));
    OPAL_PROFILE_FRAME();

    const int result = RunSecondTranslationUnit(second_calls);
    constexpr int k_expected = OPAL_TEST_EXPECT_TRACY;
    return (result == 42 && counter_calls == k_expected && message_calls == k_expected && thread_calls == k_expected &&
            second_calls == k_expected)
               ? 0
               : 1;
}
