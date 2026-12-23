#include "builder/rules.hpp"

static std::vector<std::string> GetOpalLibraries(const Builder::Rules::ConfigurationInfo& c)
{
    if (c.GetBool("library"))
    {
        return {"shared_opal"};
    }
    if (c.GetBool("opal-library"))
    {
        return {"opal::Opal"};
    }
    return {};
}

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
    if (t.GetBool("plugin"))
    {
        m.private_defines.push_back("OPAL_TEST_PLUGIN");
        m.private_deps.push_back("SharedPlugin");
    }
    m.sources.Add("main.cpp");
}

BUILDER_MODULE(SharedPlugin, m, t)
{
    m.cxx_standard = 20;
    m.private_deps = {"opal::Opal"};
    m.export_macro = "OPAL_TEST_PLUGIN_API";
    m.public_includes = {"."};
    m.sources.Add("plugin.cpp");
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
    t.shared_libraries = GetOpalLibraries(c);
    if (c.GetBool("plugin"))
    {
        t.shared_libraries.push_back("shared_plugin");
    }
}

BUILDER_TARGET(shared_plugin, t, c)
{
    t.kind = TargetKind::SharedLibrary;
    t.modules = {"SharedPlugin"};
    t.shared_libraries = GetOpalLibraries(c);
    t.enabled = c.GetBool("plugin");
}
