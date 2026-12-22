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
    if (t.GetBool("drop-unused"))
    {
        if (t.toolchain.Is(Compiler::Msvc))
        {
            m.link_flags = {"/OPT:REF"};
        }
        else if (t.platform.Is(Platform::MacOS))
        {
            m.link_flags = {"-Wl,-dead_strip"};
        }
        else
        {
            m.link_flags = {"-Wl,--gc-sections"};
        }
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
