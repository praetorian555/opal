#include "builder/rules.hpp"

BUILDER_MODULE(SharedConsumer, m, t)
{
    m.cxx_standard = 20;
    m.private_deps = {"opal::Opal"};
    if (t.GetChoice("mismatch") == "release")
    {
        m.private_defines = {"NDEBUG"};
    }
    if (t.GetChoice("mismatch") == "unprofiled")
    {
        m.private_defines = {"OPAL_TEST_UNPROFILED"};
    }
    m.sources.Add("main.cpp");
}

BUILDER_TARGET(shared_opal, t, c)
{
    t.kind = TargetKind::SharedLibrary;
    t.modules = {"opal::Opal"};
    t.enabled = c.GetBool("library");
}

BUILDER_TARGET(shared_consumer, t, c)
{
    t.modules = {"SharedConsumer"};
    if (c.GetBool("library"))
    {
        t.shared_libraries = {"shared_opal"};
    }
}
