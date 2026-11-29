#include "opal/program-arguments.h"

#include "opal/container/hash-map.h"
#include "opal/container/string-format.h"
#include "opal/logging.h"
#include "opal/try.h"

Opal::ProgramArgumentsBuilder::ProgramArgumentsBuilder(AllocatorBase* allocator) noexcept
    : m_allocator(allocator == nullptr ? GetDefaultAllocator() : allocator),
      m_program_description(m_allocator),
      m_usage_examples(m_allocator),
      m_argument_definitions(m_allocator),
      m_positional_name(m_allocator),
      m_positional_description(m_allocator),
      m_passthrough_description(m_allocator),
      m_prefix_arguments(m_allocator),
      m_commands(m_allocator),
      m_command(m_allocator),
      m_provided(m_allocator),
      m_error(m_allocator)
{
}

bool Opal::ProgramArgumentsBuilder::CopyText(StringViewUtf8 text, StringUtf8& out_copy)
{
    Expected<StringUtf8, ErrorCode> copy = text.ToString(m_allocator);
    if (!copy.HasValue()) [[unlikely]]
    {
        m_out_of_memory = true;
        return false;
    }
    out_copy = Move(copy).GetValue();
    return true;
}

Opal::ProgramArgumentsBuilder& Opal::ProgramArgumentsBuilder::AddDefinition(ScopePtr<Impl::ProgramArgumentDefinition> definition,
                                                                            bool is_optional)
{
    if (definition.IsValid())
    {
        definition->m_allocator = m_allocator;
    }
    if (!definition.IsValid() || m_argument_definitions.PushBack(Move(definition)) != ErrorCode::Success) [[unlikely]]
    {
        m_out_of_memory = true;
        return *this;
    }
    m_has_optional_argument = m_has_optional_argument || is_optional;
    m_has_required_argument = m_has_required_argument || !is_optional;
    return *this;
}

Opal::ProgramArgumentsBuilder& Opal::ProgramArgumentsBuilder::AddProgramDescription(StringViewUtf8 description)
{
    (void)CopyText(description, m_program_description);
    return *this;
}

Opal::ProgramArgumentsBuilder& Opal::ProgramArgumentsBuilder::AddUsageExample(StringViewUtf8 example)
{
    StringUtf8 copy;
    if (CopyText(example, copy) && m_usage_examples.PushBack(Move(copy)) != ErrorCode::Success) [[unlikely]]
    {
        m_out_of_memory = true;
    }
    return *this;
}

Opal::ProgramArgumentsBuilder& Opal::ProgramArgumentsBuilder::SetVersion(u32 major, u32 minor, u32 patch)
{
    m_major_version = major;
    m_minor_version = minor;
    m_patch_version = patch;
    return *this;
}

Opal::ProgramArgumentsBuilder& Opal::ProgramArgumentsBuilder::AllowUnknownArguments()
{
    m_allow_unknown_arguments = true;
    return *this;
}

Opal::ProgramArgumentsBuilder& Opal::ProgramArgumentsBuilder::SetSilent(bool silent)
{
    m_silent = silent;
    return *this;
}

Opal::ProgramArgumentsBuilder& Opal::ProgramArgumentsBuilder::AddPositional(StringViewUtf8 name, StringViewUtf8 desc,
                                                                            Ref<DynamicArray<StringUtf8>> destination, bool is_optional)
{
    OPAL_VERIFY(!name.IsEmpty() && !desc.IsEmpty(), "A positional argument needs a name and a description");
    OPAL_VERIFY(m_commands.IsEmpty(), "A program with commands can't have a positional argument");
    if (!CopyText(name, m_positional_name) || !CopyText(desc, m_positional_description))
    {
        return *this;
    }
    m_positional_destination = destination.GetPtr();
    m_positional_is_optional = is_optional;
    m_has_required_argument = m_has_required_argument || !is_optional;
    m_has_optional_argument = m_has_optional_argument || is_optional;
    return *this;
}

Opal::ProgramArgumentsBuilder& Opal::ProgramArgumentsBuilder::AddPassthrough(StringViewUtf8 desc, Ref<DynamicArray<StringUtf8>> destination)
{
    OPAL_VERIFY(!desc.IsEmpty(), "Description of the argument can't be empty");
    if (!CopyText(desc, m_passthrough_description))
    {
        return *this;
    }
    m_passthrough_destination = destination.GetPtr();
    m_has_optional_argument = true;
    return *this;
}

Opal::ProgramArgumentsBuilder& Opal::ProgramArgumentsBuilder::AddPrefixArgument(StringViewUtf8 prefix, StringViewUtf8 desc,
                                                                                Ref<DynamicArray<StringUtf8>> destination)
{
    OPAL_VERIFY(!prefix.IsEmpty() && !desc.IsEmpty(), "A prefix argument needs a prefix and a description");
    PrefixArgument argument;
    argument.destination = destination.GetPtr();
    if (!CopyText(prefix, argument.prefix) || !CopyText(desc, argument.description))
    {
        return *this;
    }
    if (m_prefix_arguments.PushBack(Move(argument)) != ErrorCode::Success) [[unlikely]]
    {
        m_out_of_memory = true;
        return *this;
    }
    m_has_optional_argument = true;
    return *this;
}

Opal::ProgramArgumentsBuilder& Opal::ProgramArgumentsBuilder::AddCommand(StringViewUtf8 name, StringViewUtf8 desc)
{
    OPAL_VERIFY(!name.IsEmpty() && !desc.IsEmpty(), "A command needs a name and a description");
    OPAL_VERIFY(m_positional_destination == nullptr, "A program with commands can't have a positional argument");
    Command command;
    if (!CopyText(name, command.name) || !CopyText(desc, command.description))
    {
        return *this;
    }
    if (m_commands.PushBack(Move(command)) != ErrorCode::Success) [[unlikely]]
    {
        m_out_of_memory = true;
    }
    return *this;
}

bool Opal::ProgramArgumentsBuilder::IsProvided(const StringUtf8& name) const
{
    for (const StringUtf8& provided : m_provided)
    {
        if (provided == name)
        {
            return true;
        }
    }
    return false;
}

const Opal::StringUtf8& Opal::ProgramArgumentsBuilder::GetError() const
{
    return m_error;
}

const Opal::StringUtf8& Opal::ProgramArgumentsBuilder::GetCommand() const
{
    return m_command;
}

Opal::u32 Opal::ProgramArgumentsBuilder::GetCommandIndex() const
{
    return m_command_index;
}

Opal::ProgramArgumentsResult Opal::ProgramArgumentsBuilder::Build(const char** arguments, u32 count)
{
    DynamicArray<StringViewUtf8> views(m_allocator);
    for (u32 i = 1; i < count; ++i)
    {
        if (views.PushBack(StringViewUtf8(arguments[i])) != ErrorCode::Success) [[unlikely]]
        {
            return ProgramArgumentsResult::OutOfMemory;
        }
    }
    const ProgramArgumentsResult result =
        Build(count > 0 ? arguments[0] : "", ArrayView<const StringViewUtf8>(views.GetData(), views.GetSize()));
    // The program's name comes first in main's arguments.
    if (!m_command.IsEmpty())
    {
        ++m_command_index;
    }
    return result;
}

Opal::ProgramArgumentsResult Opal::ProgramArgumentsBuilder::Build(const char* program_name, ArrayView<const StringViewUtf8> arguments)
{
    if (m_out_of_memory) [[unlikely]]
    {
        return ProgramArgumentsResult::OutOfMemory;
    }
    m_error.Clear();
    m_provided.Clear();
    m_command.Clear();
    m_command_index = 0;
    if (!m_silent && GetLogger().RegisterCategory("ProgramArguments", LogLevel::Info) != ErrorCode::Success) [[unlikely]]
    {
        return ProgramArgumentsResult::OutOfMemory;
    }

    const auto is_command = [this](const StringUtf8& argument)
    {
        for (const Command& command : m_commands)
        {
            if (command.name == argument)
            {
                return true;
            }
        }
        return false;
    };

    // With a positional argument, a bare "help" or "version" may be a value, so only the dashed forms are reserved.
    for (const StringViewUtf8& view : arguments)
    {
        const Expected<StringUtf8, ErrorCode> argument_copy = view.ToString(m_allocator);
        if (!argument_copy.HasValue()) [[unlikely]]
        {
            return ProgramArgumentsResult::OutOfMemory;
        }
        const StringUtf8& argument = argument_copy.GetValue();
        if ((m_passthrough_destination != nullptr && argument == "--") || is_command(argument))
        {
            break;
        }
        const bool bare_reserved = m_positional_destination == nullptr;
        if (argument == "--help" || (bare_reserved && argument == "help"))
        {
            if (!m_silent && ShowHelp() != ErrorCode::Success) [[unlikely]]
            {
                return ProgramArgumentsResult::OutOfMemory;
            }
            return ProgramArgumentsResult::HelpRequested;
        }
        if (argument == "--version" || (bare_reserved && argument == "version"))
        {
            if (!m_silent)
            {
                ShowVersion(program_name);
            }
            return ProgramArgumentsResult::VersionRequested;
        }
    }

    const auto report = [this]
    {
        if (!m_silent)
        {
            GetLogger().Error("ProgramArguments", "{}, here is the information on how to use the program:\n\n", m_error);
            if (ShowHelp() != ErrorCode::Success) [[unlikely]]
            {
                return ProgramArgumentsResult::OutOfMemory;
            }
        }
        return ProgramArgumentsResult::InvalidArgument;
    };
    const auto out_of_memory = [this]
    {
        m_error.Clear();
        return ProgramArgumentsResult::OutOfMemory;
    };
    const auto fail = [&]<typename... Args>(FormatString<Args...> format, const Args&... args)
    {
        m_error.Clear();
        if (AppendFormat(m_error, format, args...) != ErrorCode::Success) [[unlikely]]
        {
            return out_of_memory();
        }
        return report();
    };
    const auto provide = [this](const StringUtf8& name) -> ErrorCode
    {
        if (IsProvided(name))
        {
            return ErrorCode::Success;
        }
        OPAL_TRY_LET(StringUtf8 copy, name.Clone(m_allocator));
        return m_provided.PushBack(Move(copy));
    };

    for (u64 i = 0; i < arguments.GetSize(); ++i)
    {
        const Expected<StringUtf8, ErrorCode> argument_copy = arguments.GetUnchecked(i).ToString(m_allocator);
        if (!argument_copy.HasValue()) [[unlikely]]
        {
            return ProgramArgumentsResult::OutOfMemory;
        }
        const StringUtf8& argument = argument_copy.GetValue();
        if (m_passthrough_destination != nullptr && argument == "--")
        {
            for (u64 j = i + 1; j < arguments.GetSize(); ++j)
            {
                Expected<StringUtf8, ErrorCode> passed = arguments.GetUnchecked(j).ToString(m_allocator);
                if (!passed.HasValue() || m_passthrough_destination->PushBack(Move(passed).GetValue()) != ErrorCode::Success) [[unlikely]]
                {
                    return ProgramArgumentsResult::OutOfMemory;
                }
            }
            break;
        }

        bool handled = false;
        for (const PrefixArgument& prefix : m_prefix_arguments)
        {
            if (argument.GetSize() > prefix.prefix.GetSize() && StartsWith(argument, prefix.prefix))
            {
                Expected<StringUtf8, ErrorCode> rest =
                    GetSubString(argument, prefix.prefix.GetSize(), argument.GetSize() - prefix.prefix.GetSize(), m_allocator);
                if (!rest.HasValue() || prefix.destination->PushBack(std::move(rest.GetValue())) != ErrorCode::Success ||
                    provide(prefix.prefix) != ErrorCode::Success) [[unlikely]]
                {
                    return ProgramArgumentsResult::OutOfMemory;
                }
                handled = true;
                break;
            }
        }
        if (handled)
        {
            continue;
        }

        StringUtf8 name;
        StringUtf8 value;
        Expected<Optional<SplitParts<StringUtf8>>, ErrorCode> split = Split<StringUtf8>(argument, "=", m_allocator);
        if (!split.HasValue()) [[unlikely]]
        {
            return ProgramArgumentsResult::OutOfMemory;
        }
        if (split->HasValue())
        {
            name = Move((*split)->before);
            value = Move((*split)->after);
        }
        else
        {
            Expected<StringUtf8, ErrorCode> whole = argument.Clone(m_allocator);
            if (!whole.HasValue()) [[unlikely]]
            {
                return ProgramArgumentsResult::OutOfMemory;
            }
            name = Move(whole.GetValue());
        }
        for (u32 j = 0; j < m_argument_definitions.GetSize(); ++j)
        {
            Impl::ProgramArgumentDefinition* arg_def = m_argument_definitions.GetUnchecked(j).Get();
            if (arg_def->m_name != name)
            {
                continue;
            }
            const ErrorCode error = arg_def->SetValue(value);
            if (error == ErrorCode::OutOfMemory) [[unlikely]]
            {
                return ProgramArgumentsResult::OutOfMemory;
            }
            if (error != ErrorCode::Success)
            {
                const Expected<DynamicArray<StringUtf8>, ErrorCode> allowed_values = arg_def->GetAllowedValues();
                if (!allowed_values.HasValue()) [[unlikely]]
                {
                    return out_of_memory();
                }
                const DynamicArray<StringUtf8>& allowed = allowed_values.GetValue();
                m_error.Clear();
                if (AppendFormat(m_error, "value '{}' is not valid for argument '{}'", value, name) !=
                    ErrorCode::Success) [[unlikely]]
                {
                    return out_of_memory();
                }
                for (u64 k = 0; k < allowed.GetSize(); ++k)
                {
                    if (AppendFormat(m_error, "{}{}", k == 0 ? "; allowed values: " : ", ", allowed.GetUnchecked(k)) !=
                        ErrorCode::Success) [[unlikely]]
                    {
                        return out_of_memory();
                    }
                }
                return report();
            }
            if (provide(arg_def->m_name) != ErrorCode::Success) [[unlikely]]
            {
                return ProgramArgumentsResult::OutOfMemory;
            }
            handled = true;
            break;
        }
        if (handled)
        {
            continue;
        }

        if (!m_commands.IsEmpty() && !StartsWith(argument, '-'))
        {
            if (!is_command(argument))
            {
                return fail("unknown command '{}'", argument);
            }
            Expected<StringUtf8, ErrorCode> command = argument.Clone(m_allocator);
            if (!command.HasValue()) [[unlikely]]
            {
                return ProgramArgumentsResult::OutOfMemory;
            }
            m_command = Move(command).GetValue();
            m_command_index = static_cast<u32>(i);
            break;
        }
        if (m_positional_destination != nullptr && !StartsWith(argument, '-'))
        {
            Expected<StringUtf8, ErrorCode> positional = argument.Clone(m_allocator);
            if (!positional.HasValue() || m_positional_destination->PushBack(Move(positional).GetValue()) != ErrorCode::Success ||
                provide(m_positional_name) != ErrorCode::Success) [[unlikely]]
            {
                return ProgramArgumentsResult::OutOfMemory;
            }
            continue;
        }
        if (!m_allow_unknown_arguments)
        {
            return fail("unknown argument '{}'", argument);
        }
    }

    for (const auto& def : m_argument_definitions)
    {
        if (!def->m_is_optional && !IsProvided(def->m_name))
        {
            return fail("required argument '{}' not provided", def->m_name);
        }
    }
    if (m_positional_destination != nullptr && !m_positional_is_optional && !IsProvided(m_positional_name))
    {
        return fail("required argument '{}' not provided", m_positional_name);
    }
    if (!m_commands.IsEmpty() && m_command.IsEmpty())
    {
        return fail("no command given");
    }
    return ProgramArgumentsResult::Success;
}

Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::ProgramArgumentsBuilder::GetHelpText(AllocatorBase* allocator) const
{
    if (m_out_of_memory) [[unlikely]]
    {
        return ErrorCode::OutOfMemory;
    }
    StringUtf8 text(allocator);
    OPAL_TRY(AppendFormat(text, "{}\n", m_program_description));
    if (!m_usage_examples.IsEmpty())
    {
        OPAL_TRY(AppendFormat(text, "Usage examples:\n"));
        for (const StringUtf8& example : m_usage_examples)
        {
            OPAL_TRY(AppendFormat(text, "\t{}\n", example));
        }
    }
    const auto line = [&text](const StringUtf8& name, const StringUtf8& description, const DynamicArray<StringUtf8>& allowed) -> ErrorCode
    {
        OPAL_TRY(AppendFormat(text, "\t{:<30}{}", name, description));
        for (u64 i = 0; i < allowed.GetSize(); ++i)
        {
            OPAL_TRY(AppendFormat(text, "{}{}", i == 0 ? " (allowed values: " : ", ", allowed.GetUnchecked(i)));
        }
        return AppendFormat(text, "{}\n", allowed.IsEmpty() ? "" : ")");
    };
    const DynamicArray<StringUtf8> none;
    if (!m_commands.IsEmpty())
    {
        OPAL_TRY(AppendFormat(text, "Commands:\n"));
        for (const Command& command : m_commands)
        {
            OPAL_TRY(line(command.name, command.description, none));
        }
        OPAL_TRY(AppendFormat(text, "\n"));
    }
    StringUtf8 positional_label(allocator);
    if (m_positional_destination != nullptr)
    {
        OPAL_TRY(AppendFormat(positional_label, "<{}>...", m_positional_name));
    }
    for (const bool optional : {false, true})
    {
        if (!(optional ? m_has_optional_argument : m_has_required_argument))
        {
            continue;
        }
        OPAL_TRY(AppendFormat(text, "{}", optional ? "Optional arguments:\n" : "Required arguments:\n"));
        for (const auto& def : m_argument_definitions)
        {
            if (def->m_is_optional == optional)
            {
                OPAL_TRY_LET(const DynamicArray<StringUtf8> allowed, def->GetAllowedValues());
                OPAL_TRY(line(def->m_name, def->m_description, allowed));
            }
        }
        if (m_positional_destination != nullptr && m_positional_is_optional == optional)
        {
            OPAL_TRY(line(positional_label, m_positional_description, none));
        }
        if (optional)
        {
            for (const PrefixArgument& prefix : m_prefix_arguments)
            {
                StringUtf8 label(allocator);
                OPAL_TRY(AppendFormat(label, "{}...", prefix.prefix));
                OPAL_TRY(line(label, prefix.description, none));
            }
            if (m_passthrough_destination != nullptr)
            {
                OPAL_TRY(line(StringUtf8("-- <argument>..."), m_passthrough_description, none));
            }
        }
        if (!optional)
        {
            OPAL_TRY(AppendFormat(text, "\n"));
        }
    }
    return text;
}

Opal::ErrorCode Opal::ProgramArgumentsBuilder::ShowHelp()
{
    OPAL_TRY_LET(const StringUtf8 text, GetHelpText(m_allocator));
    StringUtf8 line(m_allocator);
    for (u64 i = 0; i < text.GetSize(); ++i)
    {
        if (text.GetUnchecked(i) == '\n')
        {
            GetLogger().Info("ProgramArguments", "{}", line);
            line.Clear();
        }
        else
        {
            OPAL_TRY(line.Append(text.GetUnchecked(i)));
        }
    }
    return ErrorCode::Success;
}

void Opal::ProgramArgumentsBuilder::ShowVersion(const char* program_name)
{
    Opal::GetLogger().Info("ProgramArguments", "{} v{}.{}.{}", program_name, m_major_version, m_minor_version, m_patch_version);
}
