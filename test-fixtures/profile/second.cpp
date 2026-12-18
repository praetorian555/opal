#include "opal/profile.h"

#include "expect-profile-mode.h"

int RunSecondTranslationUnit([[maybe_unused]] int& evaluations)
{
    OPAL_PROFILE_FUNCTION();
    OPAL_PROFILE_SCOPE("Consumer second translation unit");
    OPAL_PROFILE_COUNTER("Consumer second counter", ++evaluations);
    return 42;
}
