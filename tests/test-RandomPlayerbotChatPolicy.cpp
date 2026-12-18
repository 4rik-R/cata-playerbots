/*
 * This file is part of the Cataclysm Playerbots port. See AUTHORS.md.
 * Released under GNU GPL v2 or any later version.
 */
#include "../src/Bot/Random/RandomPlayerbotChatPolicy.h"
#include "../src/Bot/Random/RandomPlayerbotChatTexts.h"
#include <catch2/catch.hpp>

using namespace RandomPlayerbotChatPolicy;

TEST_CASE("German messages are lowered and split into words", "[playerbots][random][chat]")
{
    CHECK(Lower("ÄÖÜ Moin") == "äöü moin");
    CHECK(Words("na, wie gehts?") == " na wie gehts ");
    CHECK(WordCount(Words("hi du da")) == 3);
}

TEST_CASE("Chat intents are recognised from German keywords", "[playerbots][random][chat]")
{
    CHECK(Classify("moin").Kind == Intent::Greeting);
    CHECK(Classify("Servus!").Kind == Intent::Greeting);
    CHECK(Classify("hi, was machst du grad?").Kind == Intent::WhereWhat);
    CHECK(Classify("hi, was machst du grad?").Greeted);
    CHECK(Classify("wo bist du?").Kind == Intent::WhereWhat);
    CHECK(Classify("welches lvl bist du").Kind == Intent::LevelClass);
    CHECK(Classify("inv?").Kind == Intent::Invite);
    CHECK(Classify("Kommst du mit questen?").Kind == Intent::Invite);
    CHECK(Classify("lfg todesminen").Kind == Intent::LookingForGroup);
    CHECK(Classify("bist du ein bot?").Kind == Intent::BotQuestion);
    CHECK(Classify("danke dir").Kind == Intent::Thanks);
    CHECK(Classify("thx").Kind == Intent::Thanks);
    CHECK(Classify("bis später").Kind == Intent::Farewell);
    CHECK(Classify("du noob").Kind == Intent::Insult);
    CHECK(Classify("gut gemacht").Kind == Intent::Praise);
    CHECK(Classify("gz").Kind == Intent::Praise);
    CHECK(Classify("hahaha").Kind == Intent::Laugh);
    CHECK(Classify("ja klar").Kind == Intent::Yes);
    CHECK(Classify("nö").Kind == Intent::No);
    CHECK(Classify("Weißt du wo der Schmied ist").Kind == Intent::Question);
    CHECK(Classify("wetter ist schön heute").Kind == Intent::None);
    // "tag" inside a sentence is no greeting, only at the start.
    CHECK(Classify("jeden tag das gleiche hier").Kind == Intent::None);
    CHECK(Classify("Tag zusammen").Kind == Intent::Greeting);
}

TEST_CASE("A bot hears its name as a whole word", "[playerbots][random][chat]")
{
    CHECK(Mentions("hey Lorros, kommst du?", "Lorros"));
    CHECK(Mentions("LORROS!", "Lorros"));
    CHECK_FALSE(Mentions("Lorrosine ist da", "Lorros"));
    CHECK_FALSE(Mentions("hi", ""));
}

TEST_CASE("Templates are filled or rejected", "[playerbots][random][chat]")
{
    Values values { { "zone_name", "Dämmerwald" }, { "s", "Arik" }, { "my_level", "32" } };
    CHECK(*Fill("bin in %zone_name, lvl %my_level", values) == "bin in Dämmerwald, lvl 32");
    CHECK(*Fill("Was war das, %s?", values) == "Was war das, Arik?");
    CHECK(*Fill("100% sicher", values) == "100% sicher");
    CHECK_FALSE(Fill("Hilfe bei %quest_link?", values));
}

TEST_CASE("Every chat line can be filled with the values the server provides", "[playerbots][random][chat]")
{
    Values values { { "zone_name", "Z" }, { "my_role", "R" }, { "my_race", "V" }, { "my_class", "K" }, { "my_level", "1" },
        { "instance_name", "I" }, { "quest_link", "Q" }, { "category", "C" }, { "item_formatted_link", "L" },
        { "cost_gold", "G" }, { "item_link", "L" }, { "victim_name", "N" }, { "s", "S" }, { "other_name", "O" },
        { "activity", "A" }, { "faction", "F" }, { "rep_level", "E" }, { "rnd", "3" }, { "quest_links", "Q" } };
    for (uint8_t i = 0; i < uint8_t(RandomPlayerbotChatTexts::Lines::Count); ++i)
    {
        auto set = RandomPlayerbotChatTexts::Get(RandomPlayerbotChatTexts::Lines(i));
        REQUIRE(set.Size > 0);
        for (uint32_t k = 0; k < set.Size; ++k)
        {
            INFO(set.Items[k]);
            CHECK(Fill(set.Items[k], values));
            CHECK(std::string(set.Items[k]).size() < 200);
        }
    }
}

TEST_CASE("Reply chances and delays", "[playerbots][random][chat]")
{
    CHECK(ReplyChance(Source::Whisper, false, Intent::None, false) == 100);
    CHECK(ReplyChance(Source::Party, true, Intent::None, false) == 100);
    CHECK(ReplyChance(Source::Party, false, Intent::None, true) < 100);
    CHECK(ReplyChance(Source::Channel, false, Intent::None, false) <= 5);
    for (uint32_t seed = 1; seed < 40; ++seed)
    {
        uint32_t ms = ReplyDelayMs(seed, 2, 30, false);
        CHECK(ms >= ReplyMinMs);
        CHECK(ms <= ReplyMaxMs);
        CHECK(ReplyDelayMs(seed, 2, 30, true) == ms + ReplyCombatExtraMs);
    }
    CHECK(CutUtf8("ääää", 3) == "ä");
}
