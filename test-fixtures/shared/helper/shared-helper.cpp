#include "shared-helper.h"

#include "opal/os-error.h"
#include "opal/try.h"

Opal::AllocatorBase* OpalTestHelper::GetDefaultAllocator()
{
    return Opal::GetDefaultAllocator();
}

Opal::AllocatorBase* OpalTestHelper::SetDefaultAllocator(Opal::AllocatorBase* allocator)
{
    return Opal::SetDefaultAllocator(allocator);
}

Opal::Logger* OpalTestHelper::GetLogger()
{
    return &Opal::GetLogger();
}

void OpalTestHelper::SetLogger(Opal::Logger* logger)
{
    Opal::SetLogger(logger);
}

Opal::ContractViolationHandler OpalTestHelper::GetContractViolationHandler()
{
    return Opal::GetContractViolationHandler();
}

void OpalTestHelper::SetContractViolationHandler(Opal::ContractViolationHandler handler)
{
    Opal::SetContractViolationHandler(handler);
}

Opal::i32 OpalTestHelper::GetLastOSError()
{
    return Opal::GetLastOSError();
}

void OpalTestHelper::RecordOSFailure(Opal::i32 code)
{
    (void)Opal::RecordOSFailure(code);
}

Opal::Expected<Opal::DynamicArray<Opal::i32>, Opal::ErrorCode> OpalTestHelper::MakeNumbers(Opal::u64 count)
{
    OPAL_TRY_LET(Opal::DynamicArray<Opal::i32> numbers, Opal::DynamicArray<Opal::i32>::Create(count));
    for (Opal::u64 i = 0; i < count; ++i)
    {
        numbers.GetUnchecked(i) = static_cast<Opal::i32>(i);
    }
    return numbers;
}

Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> OpalTestHelper::MakeLongText()
{
    return Opal::StringUtf8::Create(100, 'h');
}

Opal::ErrorCode OpalTestHelper::AppendAndDestroy(Opal::StringUtf8&& text)
{
    Opal::StringUtf8 owned = Opal::Move(text);
    return owned.Append(200, 'a');
}

Opal::Expected<Opal::SharedPtr<Opal::i64>, Opal::ErrorCode> OpalTestHelper::MakeShared(Opal::i64 value)
{
    return Opal::SharedPtr<Opal::i64>::Create(nullptr, value);
}

void OpalTestHelper::ViolateContract()
{
    OPAL_VERIFY(false, "The test helper library broke a contract on purpose");
}
