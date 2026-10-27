/*
 * Pure rules for random-bot chat: German keyword intents, sentence templates,
 * reply chances and typing delays. The placeholder names follow
 * mod-playerbots' chat texts. Released under GNU GPL v2 or any later version.
 */
#ifndef CATA_RANDOM_PLAYERBOT_CHAT_POLICY_H
#define CATA_RANDOM_PLAYERBOT_CHAT_POLICY_H

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace RandomPlayerbotChatPolicy
{
// Typing delay of a reply.
constexpr uint32_t ReplyMinMs = 3000;
constexpr uint32_t ReplyMaxMs = 10000;
constexpr uint32_t ReplyCombatExtraMs = 5000;
// Bot-to-bot exchanges after one bot line.
constexpr uint32_t MaxBotExchanges = 2;
// Remembered lines per conversation.
constexpr std::size_t HistoryLines = 5;
enum class Source : uint8_t { Whisper, Party, Say, Channel };

enum class Intent : uint8_t
{
    None, Greeting, Farewell, Thanks, WhereWhat, LevelClass, Invite, LookingForGroup, Help, BotQuestion,
    Insult, Praise, Laugh, Yes, No, Question
};

inline char const* IntentName(Intent intent)
{
    switch (intent)
    {
        case Intent::Greeting: return "greeting";
        case Intent::Farewell: return "farewell";
        case Intent::Thanks: return "thanks";
        case Intent::WhereWhat: return "where";
        case Intent::LevelClass: return "level";
        case Intent::Invite: return "invite";
        case Intent::LookingForGroup: return "lfg";
        case Intent::Help: return "help";
        case Intent::BotQuestion: return "bot";
        case Intent::Insult: return "insult";
        case Intent::Praise: return "praise";
        case Intent::Laugh: return "laugh";
        case Intent::Yes: return "yes";
        case Intent::No: return "no";
        case Intent::Question: return "question";
        default: return "none";
    }
}

// Lower case for ASCII and the German umlauts in UTF-8.
inline std::string Lower(std::string text)
{
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(text[i]);
        if (c >= 'A' && c <= 'Z')
            text[i] = char(c - 'A' + 'a');
        else if (c == 0xC3 && i + 1 < text.size())
        {
            unsigned char n = static_cast<unsigned char>(text[i + 1]);
            if (n == 0x84 || n == 0x96 || n == 0x9C) // Ä Ö Ü
                text[i + 1] = char(n + 0x20);
            ++i;
        }
    }
    return text;
}

// Words of a lowered message, joined as " w1 w2 ... " so phrases match on word borders.
inline std::string Words(std::string const& lowered)
{
    std::string out = " ";
    bool inWord = false;
    for (char ch : lowered)
    {
        unsigned char c = static_cast<unsigned char>(ch);
        bool letter = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c >= 0x80;
        if (letter)
        {
            out += ch;
            inWord = true;
        }
        else if (inWord)
        {
            out += ' ';
            inWord = false;
        }
    }
    if (inWord)
        out += ' ';
    return out;
}

inline uint32_t WordCount(std::string const& words)
{
    uint32_t count = 0;
    for (std::size_t i = 1; i < words.size(); ++i)
        if (words[i] == ' ')
            ++count;
    return count;
}

inline bool HasAny(std::string const& words, std::initializer_list<char const*> phrases)
{
    for (char const* phrase : phrases)
        if (words.find(std::string(" ") + phrase + " ") != std::string::npos)
            return true;
    return false;
}

// True if the first word (or the first two) is one of the phrases.
inline bool StartsWithAny(std::string const& words, std::initializer_list<char const*> phrases, uint32_t first = 1)
{
    std::size_t end = 0;
    for (uint32_t i = 0; i < first && end != std::string::npos; ++i)
        end = words.find(' ', end + 1);
    std::string head = end == std::string::npos ? words : words.substr(0, end + 1);
    return HasAny(head, phrases);
}

inline bool IsGreeting(std::string const& words)
{
    return StartsWithAny(words, { "hi", "hallo", "hey", "moin", "moinsen", "servus", "huhu", "nabend", "abend", "tach",
        "hallöchen", "hello", "yo", "na", "grüß", "grüss", "gruß", "gude", "morgen", "mahlzeit", "hiho", "huhu", "salut",
        "tag", "grüezi", "hoi", "guten" });
}

struct Understanding
{
    Intent Kind = Intent::None;
    bool Greeted = false;
};

inline Understanding Classify(std::string const& message)
{
    std::string lowered = Lower(message);
    std::string words = Words(lowered);
    uint32_t count = WordCount(words);
    bool asks = lowered.find('?') != std::string::npos;
    Understanding result;
    result.Greeted = IsGreeting(words);
    auto is = [&](Intent kind) { result.Kind = kind; return result; };

    if (HasAny(words, { "inv", "invite", "einladen", "einladung", "lad mich", "lade mich", "komm mit", "kommst du mit",
        "willst du mit", "mitkommen", "gruppe mit", "zusammen questen", "zusammen spielen", "zusammen leveln", "inviten",
        "grp", "party mit" }))
        return is(Intent::Invite);
    if (HasAny(words, { "bot", "bots", "ki", "npc", "computer", "mensch", "echter spieler", "programm" }))
        return is(Intent::BotQuestion);
    if (HasAny(words, { "lfg", "lfm", "suche gruppe", "sucht gruppe", "dungeon", "dungeonbrowser", "ini", "instanz",
        "inis", "heiler gesucht", "tank gesucht", "brauchen tank", "brauchen heiler", "brauche tank", "brauche heiler" }))
        return is(Intent::LookingForGroup);
    if (HasAny(words, { "wo bist", "wo steckst", "wo treibst", "was machst", "was treibst", "was tust", "was geht",
        "wo bist du", "was machste", "wat machst", "beschäftigt", "wohin", "wo gehts", "was gibts", "was so los",
        "wie gehts", "wie geht", "wie läufts", "alles klar", "alles gut", "na wie" }))
        return is(Intent::WhereWhat);
    if (HasAny(words, { "level", "lvl", "stufe", "welche klasse", "was spielst", "was bist du", "klasse", "skillung",
        "spec", "geskillt", "gear", "ausrüstung" }))
        return is(Intent::LevelClass);
    if (HasAny(words, { "hilfe", "help", "helfen", "hilf", "hilfst", "unterstützung", "kannst du mir", "zeig mir" }))
        return is(Intent::Help);
    if (HasAny(words, { "danke", "thx", "ty", "dank", "dankeschön", "merci", "thanks", "vielen dank", "dankö", "thanx" }))
        return is(Intent::Thanks);
    if (HasAny(words, { "bye", "tschüss", "tschüs", "tschau", "ciao", "cya", "bis dann", "bis später", "bis morgen",
        "gn8", "gute nacht", "machs gut", "byebye", "baba", "ade", "afk" }))
        return is(Intent::Farewell);
    if (HasAny(words, { "noob", "nub", "idiot", "depp", "trottel", "opfer", "lappen", "versager", "nervst", "nervig",
        "halt die klappe", "halts maul", "klappe", "dumm", "blöd", "doof", "lauch", "scheiß", "kacke", "mies" }))
        return is(Intent::Insult);
    if (HasAny(words, { "gut gemacht", "nice", "gg", "super", "toll", "stark", "geil", "wp", "well played", "respekt",
        "top", "klasse gemacht", "cool", "krass", "nett", "gz", "grats", "glückwunsch", "gratuliere", "perfekt" }))
        return is(Intent::Praise);
    if (result.Greeted && count <= 3 && !asks)
        return is(Intent::Greeting);
    if (HasAny(words, { "lol", "haha", "hahaha", "xd", "rofl", "lmao", "hehe", "hihi", "lul", "kek" }))
        return is(Intent::Laugh);
    if (count <= 4 && HasAny(words, { "ja", "jo", "jup", "jap", "yes", "klar", "ok", "okay", "jep", "gerne", "gern",
        "sicher", "safe", "logo", "yep", "jawohl", "passt" }))
        return is(Intent::Yes);
    if (count <= 4 && HasAny(words, { "nein", "nö", "nee", "no", "nope", "später", "keine lust", "kein bock", "lieber nicht" }))
        return is(Intent::No);
    if (result.Greeted)
        return is(Intent::Greeting);
    if (asks || StartsWithAny(words, { "wer", "wie", "was", "wann", "warum", "wieso", "weshalb", "welche", "welcher",
        "kannst", "hast", "bist", "weißt", "kennst", "gibts", "gibt" }))
        return is(Intent::Question);
    return result;
}

// True if the message names the bot (whole word, case-insensitive).
inline bool Mentions(std::string const& message, std::string const& name)
{
    if (name.empty())
        return false;
    return Words(Lower(message)).find(" " + Lower(name) + " ") != std::string::npos;
}

using Values = std::map<std::string, std::string>;

// Replaces %placeholders (letters and underscores) and a bare %s by their values.
// Returns nothing if a placeholder has no value, so the caller picks another line.
inline std::optional<std::string> Fill(std::string const& line, Values const& values)
{
    std::string out;
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        if (line[i] != '%')
        {
            out += line[i];
            continue;
        }
        std::size_t end = i + 1;
        while (end < line.size() && ((line[end] >= 'a' && line[end] <= 'z') || line[end] == '_'))
            ++end;
        std::string key = line.substr(i + 1, end - i - 1);
        if (key.empty())
        {
            out += '%';
            continue;
        }
        auto it = values.find(key);
        if (it == values.end() || it->second.empty())
            return std::nullopt;
        out += it->second;
        i = end - 1;
    }
    return out;
}

inline uint32_t Hash(uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h;
}

inline uint32_t Spread(uint32_t seed, uint32_t event, uint32_t lo, uint32_t hi)
{
    return hi <= lo ? lo : lo + Hash(seed, event) % (hi - lo + 1);
}

// Typing delay: a short reaction plus about 60 ms per letter, later during a fight.
inline uint32_t ReplyDelayMs(uint32_t seed, uint32_t event, std::size_t replyBytes, bool fighting)
{
    uint32_t ms = Spread(seed, event, 2000, 4500) + uint32_t(std::min<std::size_t>(replyBytes, 120) * 50);
    ms = std::clamp(ms, ReplyMinMs, ReplyMaxMs);
    return fighting ? ms + ReplyCombatExtraMs : ms;
}

// Percent chance that a bot answers a human line.
inline uint32_t ReplyChance(Source source, bool mentioned, Intent intent, bool onlyBotsAround)
{
    switch (source)
    {
        case Source::Whisper:
            return 100;
        case Source::Party:
            if (mentioned)
                return 100;
            if (intent == Intent::Greeting || intent == Intent::Farewell || intent == Intent::Thanks)
                return onlyBotsAround ? 70 : 40;
            return onlyBotsAround ? 45 : 20;
        case Source::Say:
            if (mentioned)
                return 100;
            return intent == Intent::Greeting || intent == Intent::Question ? 40 : 20;
        case Source::Channel:
            if (mentioned)
                return 80;
            return intent == Intent::Question || intent == Intent::LookingForGroup || intent == Intent::Help ? 10 : 3;
    }
    return 0;
}

// ---- UTF-8 ----

// Cuts at most `limit` bytes without splitting a UTF-8 character.
inline std::string CutUtf8(std::string const& text, std::size_t limit)
{
    if (text.size() <= limit)
        return text;
    std::size_t end = limit;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
        --end;
    return text.substr(0, end);
}

}

#endif
