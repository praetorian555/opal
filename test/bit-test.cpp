#include "test-helpers.h"

#include "opal/bit.h"

using namespace Opal;

TEST_CASE("Count leading zeros", "[bit]")
{
    const u32 count1 = Opal::CountLeadingZeros(0x00800000u);
    REQUIRE(count1 == 8);

    const u64 value2 = 0x0000008000000000;
    const u64 count2 = Opal::CountLeadingZeros(value2);
    REQUIRE(count2 == 24);
}

TEST_CASE("Count trailing zeros", "[bit]")
{
    const u32 count1 = CountTrailingZeros(0x00008000u);
    REQUIRE(count1 == 15);

    const u64 value2 = 0x0000008000000000;
    const u64 count2 = CountTrailingZeros(value2);
    REQUIRE(count2 == 39);
}

TEST_CASE("IsPowerOfTwo", "[bit]")
{
    static_assert(IsPowerOfTwo(1));
    static_assert(IsPowerOfTwo(64));
    static_assert(!IsPowerOfTwo(0));
    CHECK(IsPowerOfTwo(1ull << 63));
    CHECK_FALSE(IsPowerOfTwo(3));
    CHECK_FALSE(IsPowerOfTwo(96));
    CHECK_FALSE(IsPowerOfTwo(~0ull));
}

TEST_CASE("AlignUp", "[bit]")
{
    static_assert(AlignUp(0, 16) == 0);
    CHECK(AlignUp(1, 16) == 16);
    CHECK(AlignUp(16, 16) == 16);
    CHECK(AlignUp(17, 16) == 32);
    CHECK(AlignUp(5, 1) == 5);
    CHECK(AlignUp(4097, 4096) == 8192);
#if defined(OPAL_DEBUG)
    REQUIRE_CONTRACT_VIOLATION(AlignUp(5, 3));
#endif
}

TEST_CASE("AlignDown", "[bit]")
{
    static_assert(AlignDown(31, 16) == 16);
    CHECK(AlignDown(0, 16) == 0);
    CHECK(AlignDown(16, 16) == 16);
    CHECK(AlignDown(15, 16) == 0);
    CHECK(AlignDown(5, 1) == 5);
    CHECK(AlignDown(~0ull, 4096) == ~0ull - 4095);
#if defined(OPAL_DEBUG)
    REQUIRE_CONTRACT_VIOLATION(AlignDown(5, 6));
#endif
}

TEST_CASE("BitMask", "[bit-mask]")
{
    SECTION("32 bit")
    {
        const BitMask<u32> bit_mask(5);
        for (const u32 index : bit_mask)
        {
            REQUIRE((index == 0 || index == 2));
        }
        REQUIRE(0 == bit_mask.GetLowestSetBitIndex());
        REQUIRE(2 == bit_mask.GetHighestSetBitIndex());
    }
    SECTION("64 bit")
    {
        const BitMask<u64> bit_mask(5);
        for (const u32 index : bit_mask)
        {
            REQUIRE((index == 0 || index == 2));
        }
        REQUIRE(0 == bit_mask.GetLowestSetBitIndex());
        REQUIRE(2 == bit_mask.GetHighestSetBitIndex());
    }
    SECTION("Compare masks")
    {
        {
            BitMask<u32> mask1(5);
            BitMask<u32> mask2(5);
            BitMask<u32> mask3(8);
            REQUIRE(mask1 == mask2);
            REQUIRE(mask1 != mask3);
        }
        {
            BitMask<u64> mask1(5);
            BitMask<u64> mask2(5);
            BitMask<u64> mask3(8);
            REQUIRE(mask1 == mask2);
            REQUIRE(mask1 != mask3);
        }
    }
}

TEST_CASE("GetNextPowerOf2", "[bit-mask]")
{
    REQUIRE(GetNextPowerOf2(0) == 1);
    REQUIRE(GetNextPowerOf2(1) == 1);
    REQUIRE(GetNextPowerOf2(2) == 2);
    REQUIRE(GetNextPowerOf2(3) == 4);
}