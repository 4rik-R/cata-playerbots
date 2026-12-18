/*
 * Keeps a few random-population bots in every levelling zone a human player is in,
 * so the humans' part of the world never feels empty.
 * Released under GNU GPL v2 or any later version.
 */
#ifndef CATA_RANDOM_PLAYERBOT_NEARBY_H
#define CATA_RANDOM_PLAYERBOT_NEARBY_H

#include "ObjectGuid.h"
#include "Position.h"
#include <cstdint>
#include <string>
#include <vector>

class Player;

namespace RandomPlayerbotNearby
{
// A zone a bot is tied to while humans are in it.
struct Target
{
    uint32_t Map = 0;
    uint32_t Zone = 0;
    uint32_t Level = 0;            // the level bots are brought to
    std::vector<Position> Humans;  // where the humans are, on Map
};

// Bots wanted in each zone with a human; 0 turns it off.
void Configure(uint32_t perZone);
bool Enabled();

// World thread, every RandomPlayerbotNearbyPolicy::PaceMs: the random bots online.
void Update(std::vector<Player*> const& bots);

// World thread, from the bot's own progression. A move the manager asked for, taken once.
bool TakeMove(ObjectGuid guid, Target& target);
// The move could not be done now (journey, capital visit, nothing to go to): another bot is sent.
void Decline(ObjectGuid guid);
// The zone the bot is tied to, with the humans' current positions.
bool TiedTarget(ObjectGuid guid, Target& target);

// Nearest human on the map, 2D, or -1 when none is on it.
float NearestHuman(Target const& target, uint32_t map, float x, float y);

// Counts a bot lifted to the zone's level for the status line.
void NoteLift();

std::string Describe();
}

#endif
