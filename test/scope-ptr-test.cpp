#include "test-helpers.h"

#include <type_traits>

#include "opal/container/ref.h"
#include "opal/container/scope-ptr.h"
#include "opal/try.h"

using namespace Opal;

TEST_CASE("ScopePtr creation", "[ScopePtr]")
{
    SECTION("Default construction")
    {
        ScopePtr<int> ptr;
        REQUIRE(ptr.Get() == nullptr);
    }
    SECTION("Construct with object")
    {
        int* int_ptr = New<int>(GetDefaultAllocator(), 5);
        ScopePtr<int> ptr(GetDefaultAllocator(), int_ptr);
        REQUIRE(ptr.Get() != nullptr);
        REQUIRE(*ptr.Get() == 5);
    }
    SECTION("Move construction")
    {
        ScopePtr<int> ptr = MakeScoped<int>(GetDefaultAllocator(), 42);
        ScopePtr<int> move(Move(ptr));
        REQUIRE(move.Get() != nullptr);
        REQUIRE(*move.Get() == 42);
        REQUIRE(ptr.Get() == nullptr);
    }
    SECTION("Move construction with derived type")
    {
        struct A
        {
        };
        struct B : public A
        {
        };

        ScopePtr<B> ptr = MakeScoped<B>(nullptr);
        ScopePtr<A> move(Move(ptr));
        REQUIRE(move.Get() != nullptr);
        REQUIRE(ptr.Get() == nullptr);
    }
}

TEST_CASE("MakeScoped", "[ScopePtr]")
{
    SECTION("Basic construction")
    {
        ScopePtr<int> ptr = MakeScoped<int>(GetDefaultAllocator(), 42);
        REQUIRE(ptr.IsValid());
        REQUIRE(*ptr == 42);
    }
    SECTION("Default allocator when nullptr")
    {
        ScopePtr<int> ptr = MakeScoped<int>(nullptr, 10);
        REQUIRE(ptr.IsValid());
        REQUIRE(*ptr == 10);
    }
    SECTION("Invalid when the allocator cannot supply storage")
    {
        NullAllocator allocator;
        ScopePtr<int> ptr = MakeScoped<int>(&allocator, 10);
        REQUIRE_FALSE(ptr.IsValid());
    }
    SECTION("Derived to base conversion")
    {
        struct Base
        {
            virtual ~Base() = default;
            virtual int GetValue() const { return 0; }
        };
        struct Derived : public Base
        {
            int m_value;
            explicit Derived(int value) : m_value(value) {}
            int GetValue() const override { return m_value; }
        };

        ScopePtr<Base> ptr = MakeScoped<Base, Derived>(GetDefaultAllocator(), 99);
        REQUIRE(ptr.IsValid());
        REQUIRE(ptr->GetValue() == 99);
    }
}

namespace
{
struct FirstBase
{
    i64 first = 1;
};

// Not first among the bases, and with no virtual destructor, so deleting through it as itself would free the wrong address and skip
// the derived destructor.
struct SecondBase
{
    i64 second = 2;
};

struct BothBases : FirstBase, SecondBase
{
    explicit BothBases(i32* destroyed) : m_destroyed(destroyed) {}
    ~BothBases() { ++*m_destroyed; }

    BothBases(const BothBases&) = delete;
    BothBases& operator=(const BothBases&) = delete;

    i32* m_destroyed;
};

// A pointer converts to one of a base class by itself, and never the other way.
static_assert(std::is_constructible_v<ScopePtr<FirstBase>, ScopePtr<BothBases>&&>);
static_assert(std::is_constructible_v<ScopePtr<SecondBase>, ScopePtr<BothBases>&&>);
static_assert(!std::is_constructible_v<ScopePtr<BothBases>, ScopePtr<FirstBase>&&>);
static_assert(!std::is_constructible_v<ScopePtr<BothBases>, AllocatorBase*, FirstBase*>);
}  // namespace

TEST_CASE("ScopePtr destroys an object as the type it was made as", "[ScopePtr]")
{
    AddressCheckingAllocator allocator;
    i32 destroyed = 0;

    SECTION("MakeScoped through a base that is not the first")
    {
        ScopePtr<SecondBase> ptr = MakeScoped<SecondBase, BothBases>(&allocator, &destroyed);
        REQUIRE(ptr.IsValid());
        REQUIRE(ptr->second == 2);
        ptr.Reset();
    }
    SECTION("Converting move from the derived type")
    {
        ScopePtr<BothBases> derived = MakeScoped<BothBases>(&allocator, &destroyed);
        ScopePtr<SecondBase> base(Move(derived));
        REQUIRE_FALSE(derived.IsValid());
        REQUIRE(base->second == 2);
        base.Reset();
    }
    SECTION("Adopting a raw pointer to the derived type")
    {
        BothBases* raw = New<BothBases>(&allocator, &destroyed);
        {
            const ScopePtr<SecondBase> ptr(&allocator, raw);
            REQUIRE(ptr.Get() == static_cast<SecondBase*>(raw));
        }
    }
    SECTION("Move assignment destroys what was held")
    {
        ScopePtr<SecondBase> ptr = MakeScoped<SecondBase, BothBases>(&allocator, &destroyed);
        ptr = ScopePtr<SecondBase>();
        REQUIRE_FALSE(ptr.IsValid());
    }
    REQUIRE(destroyed == 1);
    REQUIRE(allocator.m_foreign_frees == 0);
    REQUIRE(allocator.m_live_count == 0);
}

TEST_CASE("ScopePtr ToRef", "[ScopePtr]")
{
    SECTION("Non-const ToRef")
    {
        ScopePtr<int> ptr = MakeScoped<int>(GetDefaultAllocator(), 42);
        Ref<int> ref = ptr.ToRef();
        REQUIRE(ref.IsValid());
        REQUIRE(ref.Get() == 42);
        REQUIRE(ref.GetPtr() == ptr.Get());
    }
    SECTION("Const ToRef")
    {
        ScopePtr<int> ptr = MakeScoped<int>(GetDefaultAllocator(), 42);
        const ScopePtr<int>& cref = ptr;
        Ref<const int> ref = cref.ToRef();
        REQUIRE(ref.IsValid());
        REQUIRE(ref.Get() == 42);
        REQUIRE(ref.GetPtr() == ptr.Get());
    }
    SECTION("ToRef on invalid ScopePtr")
    {
        ScopePtr<int> ptr;
        Ref<int> ref = ptr.ToRef();
        REQUIRE_FALSE(ref.IsValid());
    }
    SECTION("Const ToRef on invalid ScopePtr")
    {
        const ScopePtr<int> ptr;
        Ref<const int> ref = ptr.ToRef();
        REQUIRE_FALSE(ref.IsValid());
    }
}

namespace
{
struct CreatedBase
{
    virtual ~CreatedBase() = default;
    [[nodiscard]] virtual i32 GetNumber() const { return 1; }
};

struct CreatedDerived : CreatedBase
{
    CreatedDerived(i32 in_number, i32* in_destroyed) : number(in_number), destroyed(in_destroyed) {}
    ~CreatedDerived() override { ++*destroyed; }
    [[nodiscard]] i32 GetNumber() const override { return number; }
    i32 number;
    i32* destroyed;
};

Expected<i32, ErrorCode> PassOnCreatedNumber(AllocatorBase* allocator)
{
    OPAL_TRY_LET(ScopePtr<i32> number, ScopePtr<i32>::Create(allocator, 42));
    return *number;
}
}  // namespace

TEST_CASE("ScopePtr::Create", "[ScopePtr]")
{
    SECTION("Same type, on the default allocator")
    {
        Expected<ScopePtr<i32>, ErrorCode> made = ScopePtr<i32>::Create(nullptr, 42);
        REQUIRE(made.HasValue());
        ScopePtr<i32> ptr = Move(made).GetValue();
        REQUIRE(ptr.IsValid());
        REQUIRE(*ptr == 42);
        REQUIRE(ptr.GetAllocator() == GetDefaultAllocator());
    }
    SECTION("Derived type, destroyed as it was made")
    {
        i32 destroyed = 0;
        {
            ScopePtr<CreatedBase> ptr = ScopePtr<CreatedBase>::Create<CreatedDerived>(nullptr, 7, &destroyed).GetValue();
            REQUIRE(ptr.IsValid());
            REQUIRE(ptr->GetNumber() == 7);
            REQUIRE(destroyed == 0);
        }
        REQUIRE(destroyed == 1);
    }
    SECTION("On the allocator given")
    {
        MallocAllocator allocator;
        ScopePtr<i32> ptr = ScopePtr<i32>::Create(&allocator, 1).GetValue();
        REQUIRE(ptr.GetAllocator() == &allocator);
    }
    SECTION("An allocator with no room gives OutOfMemory")
    {
        NullAllocator allocator;
        Expected<ScopePtr<i32>, ErrorCode> made = ScopePtr<i32>::Create(&allocator, 42);
        REQUIRE_FALSE(made.HasValue());
        REQUIRE(made.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("The failure is passed on by OPAL_TRY_LET")
    {
        NullAllocator allocator;
        Expected<i32, ErrorCode> failed = PassOnCreatedNumber(&allocator);
        REQUIRE_FALSE(failed.HasValue());
        REQUIRE(failed.GetError() == ErrorCode::OutOfMemory);
        Expected<i32, ErrorCode> passed = PassOnCreatedNumber(nullptr);
        REQUIRE(passed.HasValue());
        REQUIRE(passed.GetValue() == 42);
    }
}
