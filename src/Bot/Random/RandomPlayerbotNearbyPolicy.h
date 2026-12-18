/*
 * Keeps a few random-population bots in the zones where human players are.
 * Pure logic, no core types, so it is unit tested.
 * Released under GNU GPL v2 or any later version.
 */
#ifndef CATA_RANDOM_PLAYERBOT_NEARBY_POLICY_H
#define CATA_RANDOM_PLAYERBOT_NEARBY_POLICY_H

#include <algorithm>
#include <cstdint>
#include <vector>

namespace RandomPlayerbotNearbyPolicy
{
// The human zones are looked at this often.
constexpr uint32_t PaceMs = 10 * 1000;
// At most this many bots are sent to one zone per pass, so they trickle in like players.
constexpr uint32_t SendPerPass = 2;
// Bots on their way count for the zone until they arrive or this long has passed.
constexpr uint32_t ArriveMs = 3 * 60 * 1000;
// A bot stays tied to a zone this long after the last human left it.
constexpr uint32_t KeepAfterHumanLeftMs = 5 * 60 * 1000;
// Bots arrive out of sight, but in the humans' part of the zone.
constexpr float MinHumanDistance = 100.0f;
constexpr float MaxHumanDistance = 700.0f;
// A bot this many levels from the target is sent as it is; lower ones are lifted to the target.
constexpr uint32_t LevelSpread = 2;
// Bots closer than this on the same map ride or fly there; others appear by teleport.
constexpr float JourneyRange = 1500.0f;

// The level bots are brought to: the humans' level, kept inside the zone's range.
inline uint32_t TargetLevel(std::vector<uint32_t> const& humanLevels, uint32_t zoneMin, uint32_t zoneMax)
{
    if (zoneMax < zoneMin)
        std::swap(zoneMin, zoneMax);
    uint32_t level = 0;
    for (uint32_t humanLevel : humanLevels)
        level = std::max(level, humanLevel);
    return std::clamp(level ? level : zoneMin, zoneMin, zoneMax);
}

// How many bots to send now: the gap to the wanted number, at most SendPerPass.
inline uint32_t ToSend(uint32_t wanted, uint32_t present, uint32_t onTheWay)
{
    uint32_t have = present + onTheWay;
    return have >= wanted ? 0 : std::min(wanted - have, SendPerPass);
}

// Bots this close to the target level go as they are.
inline bool GoesAsIs(uint32_t botLevel, uint32_t target)
{
    return botLevel + LevelSpread >= target && botLevel <= target + LevelSpread;
}

// Lower bots can be lifted to the target; higher ones never go down.
inline bool Liftable(uint32_t botLevel, uint32_t target, uint32_t minimumLevel)
{
    return botLevel < target && minimumLevel <= target;
}

// Lower is better: a bot as it is, by its level gap; then a lifted one, highest level first.
inline uint32_t CandidateCost(uint32_t botLevel, uint32_t target)
{
    if (GoesAsIs(botLevel, target))
        return botLevel > target ? botLevel - target : target - botLevel;
    return 100 + (target > botLevel ? target - botLevel : 1000);
}

// A spot is good when the nearest human is out of sight but not far; nearestHuman < 0 means no human on that map.
inline bool SpotFits(float nearestHuman)
{
    return nearestHuman >= MinHumanDistance && nearestHuman <= MaxHumanDistance;
}

// A spot anywhere in the zone, as long as it is not right next to a human.
inline bool SpotAcceptable(float nearestHuman)
{
    return nearestHuman < 0.0f || nearestHuman >= MinHumanDistance;
}

inline bool StillTied(uint32_t sinceHumanLeftMs) { return sinceHumanLeftMs < KeepAfterHumanLeftMs; }
}

#endif
