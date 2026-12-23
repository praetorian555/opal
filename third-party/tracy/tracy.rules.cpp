#include "builder/rules.hpp"

BUILDER_MODULE(TracyClient, m, t)
{
    m.public_system_includes = {"public"};
    m.sources.Add("public/TracyClient.cpp");
    m.public_defines = {"TRACY_ENABLE", "TRACY_ON_DEMAND", "__TRACYAPI_H__"};
    m.export_macro = "TRACY_API";
    m.warnings = Warnings::Off;
    if (t.platform.Is(Platform::Windows))
    {
        if (!t.toolchain.Is(Compiler::Msvc))
        {
            m.libs = {"ws2_32", "dbghelp"};
        }
    }
    else
    {
        m.libs = {"pthread", "dl"};
    }
}
