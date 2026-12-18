/*
 * Keeps a few random-population bots in every levelling zone a human player is in.
 * Released under GNU GPL v2 or any later version.
 */
#include "RandomPlayerbotNearby.h"
#include "RandomPlayerbotLevels.h"
#include "RandomPlayerbotNearbyPolicy.h"
#include "RandomPlayerbotProgression.h"
#include "LFGMgr.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Timer.h"
#include "World.h"
#include "WorldSession.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <mutex>
#include <unordered_map>

using namespace RandomPlayerbotNearbyPolicy;

namespace
{
struct HumanZone
{
    uint32 Map = 0;
    uint32 Zone = 0;
    uint8 Teams = 0;              // factions of the humans in it
    std::vector<uint32> Levels;
    std::vector<Position> Humans;
    uint32 LastSeenMs = 0;
    bool Present = false;         // a human is in it this pass
};

struct Tie
{
    uint64 ZoneKey = 0;
    uint32 SentMs = 0;
    bool Pending = true;          // the bot has not taken the move yet
};

std::mutex Lock;
uint32 PerZone = 0;
std::map<uint64, HumanZone> Zones;
std::unordered_map<ObjectGuid, Tie> Ties;
std::unordered_map<ObjectGuid, uint32> DeclinedUntil;
std::atomic<uint32> SentCount { 0 }, LiftCount { 0 }, DeclineCount { 0 };
uint32 LastPresent = 0;

uint64 KeyOf(uint32 map, uint32 zone) { return (uint64(map) << 32) | zone; }

uint8 TeamOf(Player const& player)
{
    return player.GetTeamId() == TEAM_ALLIANCE ? RandomPlayerbotLevels::Alliance : RandomPlayerbotLevels::Horde;
}

// Out in the open world, standing in a levelling zone.
bool InLevellingZone(Player const& player)
{
    return player.IsInWorld() && !player.IsBeingTeleported() && !player.IsInFlight() && !player.GetTransport() &&
        !player.GetMap()->Instanceable() && RandomPlayerbotLevels::FindZone(player.GetZoneId());
}

// A bot that may be sent away from what it does now.
bool Free(Player& bot)
{
    return bot.IsInWorld() && !bot.IsBeingTeleported() && bot.IsAlive() && !bot.IsInCombat() && !bot.GetGroup() &&
        !bot.GetGroupInvite() && !bot.IsInFlight() && !bot.GetTransport() && !bot.GetMap()->Instanceable() &&
        !bot.InBattleground() && !bot.InBattlegroundQueue() && !RandomPlayerbotProgression::InPhasedStart(bot) &&
        sLFGMgr->GetState(bot.GetGUID()) == lfg::LFG_STATE_NONE;
}

void CollectHumans(uint32 now)
{
    for (auto& [key, zone] : Zones)
    {
        zone.Present = false;
        zone.Teams = 0;
        zone.Levels.clear();
        zone.Humans.clear();
    }
    for (auto const& [account, session] : sWorld->GetAllSessions())
    {
        Player* player = session ? session->GetPlayer() : nullptr;
        if (!player || session->IsServerOrigin() || !InLevellingZone(*player))
            continue;
        HumanZone& zone = Zones[KeyOf(player->GetMapId(), player->GetZoneId())];
        zone.Map = player->GetMapId();
        zone.Zone = player->GetZoneId();
        zone.Teams |= TeamOf(*player);
        zone.Levels.push_back(player->getLevel());
        zone.Humans.push_back(player->GetPosition());
        zone.LastSeenMs = now ? now : 1;
        zone.Present = true;
    }
    // Zones the humans left a while ago let their bots go.
    for (auto it = Zones.begin(); it != Zones.end();)
    {
        if (!it->second.Present && !StillTied(getMSTimeDiff(it->second.LastSeenMs, now)))
            it = Zones.erase(it);
        else
            ++it;
    }
}

uint32 TargetLevelOf(HumanZone const& zone)
{
    RandomPlayerbotLevels::Zone const* info = RandomPlayerbotLevels::FindZone(zone.Zone);
    return RandomPlayerbotNearbyPolicy::TargetLevel(zone.Levels, info ? info->MinLevel : 1,
        info ? info->MaxLevel : RandomPlayerbotLevels::MaxLevel);
}

void FillTarget(HumanZone const& zone, RandomPlayerbotNearby::Target& target)
{
    target.Map = zone.Map;
    target.Zone = zone.Zone;
    target.Level = zone.Levels.empty() ? 0 : TargetLevelOf(zone);
    target.Humans = zone.Humans;
}
}

void RandomPlayerbotNearby::Configure(uint32_t perZone)
{
    std::lock_guard guard(Lock);
    PerZone = std::min<uint32>(perZone, 40);
    if (!PerZone)
    {
        Zones.clear();
        Ties.clear();
    }
}

bool RandomPlayerbotNearby::Enabled()
{
    std::lock_guard guard(Lock);
    return PerZone != 0;
}

void RandomPlayerbotNearby::Update(std::vector<Player*> const& bots)
{
    std::lock_guard guard(Lock);
    if (!PerZone)
        return;
    uint32 now = getMSTime();
    CollectHumans(now);

    std::unordered_map<ObjectGuid, Player*> online;
    for (Player* bot : bots)
        online[bot->GetGUID()] = bot;

    // Ties end when the bot logged out, joined a group or dungeon, outgrew the zone or never moved.
    for (auto it = Ties.begin(); it != Ties.end();)
    {
        auto found = online.find(it->first);
        auto zone = Zones.find(it->second.ZoneKey);
        Player* bot = found == online.end() ? nullptr : found->second;
        bool keep = bot && zone != Zones.end() && !bot->GetGroup() &&
            !(bot->IsInWorld() && bot->GetMap()->Instanceable());
        if (keep && it->second.Pending && getMSTimeDiff(it->second.SentMs, now) >= ArriveMs)
            keep = false;
        if (keep && !it->second.Pending && bot->GetZoneId() == zone->second.Zone &&
            !RandomPlayerbotLevels::ZoneFits(zone->second.Zone, bot->getLevel(), TeamOf(*bot)))
            keep = false;
        it = keep ? std::next(it) : Ties.erase(it);
    }
    for (auto it = DeclinedUntil.begin(); it != DeclinedUntil.end();)
        it = int32(it->second - now) <= 0 ? DeclinedUntil.erase(it) : std::next(it);

    // Bots already in a human zone, whether sent or there on their own.
    std::map<uint64, uint32> present, onTheWay;
    for (Player* bot : bots)
        if (bot->IsInWorld() && !bot->GetMap()->Instanceable())
            if (auto zone = Zones.find(KeyOf(bot->GetMapId(), bot->GetZoneId())); zone != Zones.end() &&
                (!zone->second.Present || (zone->second.Teams & TeamOf(*bot))))
                ++present[zone->first]; // the humans' own faction: the bots they meet and group with
    for (auto const& [guid, tie] : Ties)
    {
        Player* bot = online[guid];
        HumanZone const& zone = Zones[tie.ZoneKey];
        if (bot && (bot->GetMapId() != zone.Map || bot->GetZoneId() != zone.Zone) &&
            getMSTimeDiff(tie.SentMs, now) < ArriveMs)
            ++onTheWay[tie.ZoneKey];
    }
    LastPresent = 0;
    for (auto const& [key, count] : present)
        LastPresent += count;

    for (auto& [key, zone] : Zones)
    {
        if (!zone.Present)
            continue;
        uint32 send = ToSend(PerZone, present[key], onTheWay[key]);
        if (!send)
            continue;
        RandomPlayerbotLevels::Zone const* info = RandomPlayerbotLevels::FindZone(zone.Zone);
        if (!info)
            continue;
        uint32 target = TargetLevelOf(zone);
        std::vector<std::pair<uint32, Player*>> candidates;
        for (Player* bot : bots)
        {
            uint8 team = TeamOf(*bot);
            if (!(info->Teams & team) || Ties.count(bot->GetGUID()) || DeclinedUntil.count(bot->GetGUID()) ||
                !Free(*bot) || Zones.count(KeyOf(bot->GetMapId(), bot->GetZoneId())))
                continue;
            uint32 level = bot->getLevel();
            if (!GoesAsIs(level, target) &&
                !Liftable(level, target, RandomPlayerbotLevels::MinimumLevel(bot->getRace(), bot->getClass())))
                continue;
            // Only the humans' own faction: those are the ones they can group with.
            if (!(zone.Teams & team))
                continue;
            uint32 cost = CandidateCost(level, target);
            candidates.emplace_back(cost, bot);
        }
        std::sort(candidates.begin(), candidates.end(),
            [](auto const& a, auto const& b) { return a.first < b.first; });
        for (uint32 i = 0; i < send && i < candidates.size(); ++i)
        {
            Player* bot = candidates[i].second;
            Ties[bot->GetGUID()] = { key, now ? now : 1, true };
            ++SentCount;
            TC_LOG_DEBUG("module.playerbots", "PB-NEARBY: %s (level %u) sent to zone %u where a human is (target level %u)",
                bot->GetName().c_str(), bot->getLevel(), zone.Zone, target);
        }
    }
}

bool RandomPlayerbotNearby::TakeMove(ObjectGuid guid, Target& target)
{
    std::lock_guard guard(Lock);
    auto it = Ties.find(guid);
    if (it == Ties.end() || !it->second.Pending)
        return false;
    auto zone = Zones.find(it->second.ZoneKey);
    if (zone == Zones.end())
    {
        Ties.erase(it);
        return false;
    }
    it->second.Pending = false;
    it->second.SentMs = getMSTime();
    FillTarget(zone->second, target);
    if (!target.Level)
        target.Level = TargetLevelOf(zone->second);
    return true;
}

void RandomPlayerbotNearby::Decline(ObjectGuid guid)
{
    std::lock_guard guard(Lock);
    Ties.erase(guid);
    DeclinedUntil[guid] = getMSTime() + 2 * 60 * 1000;
    ++DeclineCount;
}

bool RandomPlayerbotNearby::TiedTarget(ObjectGuid guid, Target& target)
{
    std::lock_guard guard(Lock);
    auto it = Ties.find(guid);
    if (it == Ties.end() || it->second.Pending)
        return false;
    auto zone = Zones.find(it->second.ZoneKey);
    if (zone == Zones.end())
        return false;
    FillTarget(zone->second, target);
    return true;
}

float RandomPlayerbotNearby::NearestHuman(Target const& target, uint32_t map, float x, float y)
{
    if (map != target.Map || target.Humans.empty())
        return -1.0f;
    float best = -1.0f;
    for (Position const& human : target.Humans)
    {
        float dx = human.GetPositionX() - x, dy = human.GetPositionY() - y;
        float distance = std::sqrt(dx * dx + dy * dy);
        if (best < 0.0f || distance < best)
            best = distance;
    }
    return best;
}

void RandomPlayerbotNearby::NoteLift()
{
    ++LiftCount;
}

std::string RandomPlayerbotNearby::Describe()
{
    std::lock_guard guard(Lock);
    if (!PerZone)
        return "near humans off";
    uint32 humanZones = 0;
    for (auto const& [key, zone] : Zones)
        humanZones += zone.Present ? 1 : 0;
    return "near humans: zones " + std::to_string(humanZones) + ", bots there " + std::to_string(LastPresent) +
        " (want " + std::to_string(PerZone) + " each), tied " + std::to_string(Ties.size()) + ", sent " +
        std::to_string(SentCount.load()) + ", lifted " + std::to_string(LiftCount.load()) + ", declined " +
        std::to_string(DeclineCount.load());
}
