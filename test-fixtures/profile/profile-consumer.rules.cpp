#include "builder/rules.hpp"

BUILDER_MODULE(ProfileConsumer, m, t)
{
    m.cxx_standard = 20;
    if (!t.GetBool("expect-tracy"))
    {
        m.warnings = Warnings::Strict;
        m.warnings_as_errors = true;
    }
    m.private_defines = {t.GetBool("expect-tracy") ? "OPAL_TEST_EXPECT_TRACY=1" : "OPAL_TEST_EXPECT_TRACY=0"};
    if (t.GetBool("foreign-tracy"))
    {
        m.private_includes = {"@opal_root@/include"};
        m.private_defines.push_back("OPAL_TEST_FOREIGN_TRACY");
        m.private_defines.push_back("TRACY_ENABLE");
    }
    else
    {
        m.private_deps = {"opal::Opal"};
    }
    const std::vector<std::string> wrong_arguments = {"scope-name", "scope-id", "run-id", "message-text", "message-id"};
    for (size_t i = 0; i < wrong_arguments.size(); ++i)
    {
        if (t.GetChoice("wrong-argument") == wrong_arguments[i])
        {
            m.private_defines.push_back("OPAL_TEST_WRONG_ARGUMENT=" + std::to_string(i + 1));
        }
    }
    m.sources.Add("main.cpp");
    m.sources.Add("second.cpp");
}

BUILDER_TARGET(profile_consumer, t, c)
{
    t.modules = {"ProfileConsumer"};
}
