/*
 * This file is part of the Cataclysm Playerbots port. See AUTHORS.md.
 * Released under GNU GPL v2 or any later version.
 */
#include "../src/Bot/Random/RandomPlayerbotNearbyPolicy.h"
#include <catch2/catch.hpp>

using namespace RandomPlayerbotNearbyPolicy;

TEST_CASE("Bots for a human's zone take the human's level within the zone's range", "[playerbots][random][nearby]")
{
    CHECK(TargetLevel({ 14 }, 10, 20) == 14);
    CHECK(TargetLevel({ 12, 17 }, 10, 20) == 17);
    // A high human in a low zone gets bots that fit the zone.
    CHECK(TargetLevel({ 85 }, 10, 20) == 20);
    CHECK(TargetLevel({ 3 }, 10, 20) == 10);
    CHECK(TargetLevel({}, 30, 35) == 30);
}

TEST_CASE("Bots trickle in until the zone has enough", "[playerbots][random][nearby]")
{
    CHECK(ToSend(6, 0, 0) == SendPerPass);
    CHECK(ToSend(6, 4, 1) == 1);
    CHECK(ToSend(6, 5, 1) == 0);
    CHECK(ToSend(6, 9, 0) == 0);
    CHECK(ToSend(0, 0, 0) == 0);
}

TEST_CASE("Close bots go as they are, lower ones are lifted, higher ones never", "[playerbots][random][nearby]")
{
    CHECK(GoesAsIs(14, 14));
    CHECK(GoesAsIs(12, 14));
    CHECK(GoesAsIs(16, 14));
    CHECK_FALSE(GoesAsIs(17, 14));
    CHECK(Liftable(8, 14, 1));
    CHECK_FALSE(Liftable(20, 14, 1));
    // A death knight never goes below 58.
    CHECK_FALSE(Liftable(10, 30, 58));
    CHECK(CandidateCost(14, 14) < CandidateCost(16, 14));
    CHECK(CandidateCost(16, 14) < CandidateCost(11, 14));
    CHECK(CandidateCost(11, 14) < CandidateCost(5, 14));
}

TEST_CASE("Bots arrive out of sight but near the humans", "[playerbots][random][nearby]")
{
    CHECK_FALSE(SpotFits(30.0f));
    CHECK(SpotFits(250.0f));
    CHECK_FALSE(SpotFits(2000.0f));
    CHECK(SpotAcceptable(2000.0f));
    CHECK(SpotAcceptable(-1.0f));
    CHECK_FALSE(SpotAcceptable(50.0f));
    CHECK(StillTied(60 * 1000));
    CHECK_FALSE(StillTied(KeepAfterHumanLeftMs));
}
