// This file is part of WrathClassicAPI.
//
// WrathClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// WrathClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// WrathClassicAPI. If not, see <https://www.gnu.org/licenses/>.

// C_TTSSettings, as 3.80.2 has it (registered by FUN_140de92d0; the settings
// object FUN_140de7800):
//   - two copies of the settings, the account's and the character's; the
//     cvar TTSUseCharacterSettings (character scope, default 0) picks the
//     one every function reads and writes (FUN_1419e6c80);
//   - a copy holds the five Enum.TtsBoolSetting switches (defaults on, on,
//     on, on, off), the chat types narrated (by name; 21 of 33 on by
//     default), a voice per Enum.TtsVoiceType (ID and name; defaults the
//     first and second installed voice), the rate (0) and volume (100), and
//     the channels narrated (none by default) (FUN_1419e6b20);
//   - a channel is keyed "1:<zoneChannelID>" for a zone channel and
//     "<channelType>:<name>" for another (FUN_140de74e0);
//   - a rate outside -10..10 or a volume outside 0..100 changes nothing, as
//     does a voice ID or name no installed voice has (FUN_1419e6a10);
//   - GetCharacterSettingsSaved is one flag for the character, set by
//     MarkCharacterSettingsSaved;
//   - ShouldOverrideMessage(language, text): whether the player cannot read
//     the language, so the text shown is not the text sent (FUN_140de90d0).
//
// 3.80.2 saves the copies as account data types 8 and 9, which 3.3.5 has
// not. Here each copy lives in three hidden cvars of the account's or the
// character's scope, which the client saves and syncs as account data too:
// one for the switches, chat types, rate, volume and voice IDs, one for the
// voice names and one for the channel keys (a cvar line holds 260
// characters, so the three keep each one short). An unsaved copy is the
// defaults.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "unit/Player.h"
#include "voicechat/Tts.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace VoiceChat::TtsSettings {

namespace {

// 3.80.2's chat type names (DAT_143fd0620), and which it narrates by default
// (DAT_143bb1250).
struct ChatType {
    const char *name;
    bool byDefault;
};

constexpr ChatType kChatTypes[] = {
    {"SYSTEM", true},
    {"SAY", true},
    {"PARTY", true},
    {"RAID", true},
    {"GUILD", true},
    {"OFFICER", true},
    {"YELL", true},
    {"WHISPER", true},
    {"EMOTE", true},
    {"MONSTER_SAY", false},
    {"MONSTER_YELL", false},
    {"MONSTER_EMOTE", false},
    {"MONSTER_WHISPER", false},
    {"RAID_BOSS_EMOTE", false},
    {"RAID_BOSS_WHISPER", false},
    {"CHANNEL", false},
    {"AFK", false},
    {"DND", false},
    {"RAID_WARNING", true},
    {"BN", false},
    {"BN_WHISPER", true},
    {"BN_WHISPER_INFORM", false},
    {"INSTANCE_CHAT", true},
    {"VOICE_TEXT", false},
    {"ACHIEVEMENT", true},
    {"GUILD_ACHIEVEMENT", true},
    {"PARTY_LEADER", true},
    {"INSTANCE_CHAT_LEADER", true},
    {"RAID_LEADER", true},
    {"LOOT", true},
    {"CURRENCY", true},
    {"MONEY", true},
    {"ENCOUNTER_EVENT", true},
};
constexpr int kChatTypeCount = static_cast<int>(sizeof(kChatTypes) / sizeof(kChatTypes[0]));

constexpr int kBoolSettings = 5;
constexpr bool kBoolDefaults[kBoolSettings] = {true, true, true, true, false};
constexpr int kVoiceTypes = 2;
constexpr int kRateMin = -10, kRateMax = 10, kRateDefault = 0;
constexpr int kVolumeMin = 0, kVolumeMax = 100, kVolumeDefault = 100;
constexpr size_t kCVarValueMax = 240; // a cvar's config line is 260 characters

struct Voice {
    int id = 0;
    std::string name;
};

struct Settings {
    bool bools[kBoolSettings] = {};
    uint64_t chatTypes = 0; // bit i: kChatTypes[i]
    Voice voices[kVoiceTypes];
    int rate = kRateDefault;
    int volume = kVolumeDefault;
    std::set<std::string> channels;
};

// A copy and the hidden cvars it is saved in.
struct Copy {
    const char *mainName;
    const char *voicesName;
    const char *channelsName;
    uint32_t scope;
    CVar::Handle main = nullptr;
    CVar::Handle voices = nullptr;
    CVar::Handle channels = nullptr;
    Settings settings;
};

Copy g_account{"TTSAccountSettings", "TTSAccountVoices", "TTSAccountChannels", Offsets::CVAR_FLAG_ACCOUNT};
Copy g_character{"TTSCharacterSettings", "TTSCharacterVoices", "TTSCharacterChannels", Offsets::CVAR_FLAG_CHARACTER};
CVar::Handle g_useCharacter = nullptr;
CVar::Handle g_characterSaved = nullptr;

Copy &Current() { return g_useCharacter != nullptr && CVar::Int(g_useCharacter) != 0 ? g_character : g_account; }

void Reset(Settings &s) {
    s = Settings{};
    for (int i = 0; i < kBoolSettings; ++i)
        s.bools[i] = kBoolDefaults[i];
    for (int i = 0; i < kChatTypeCount; ++i)
        if (kChatTypes[i].byDefault)
            s.chatTypes |= uint64_t{1} << i;
    const std::vector<Tts::Voice> installed = Tts::InstalledVoices();
    for (int type = 0; type < kVoiceTypes && type < static_cast<int>(installed.size()); ++type)
        s.voices[type] = {installed[type].voiceID, installed[type].name};
}

// ---- Saving -----------------------------------------------------------------

// Cvar values are written between quotes, and '|' separates fields here.
std::string Clean(const std::string &text) {
    std::string out;
    for (char c : text)
        if (c != '"' && c != '|')
            out += c;
    return out;
}

void Save(Copy &copy) {
    const Settings &s = copy.settings;
    char main[96];
    std::snprintf(main, sizeof(main), "1|%d%d%d%d%d|%llx|%d|%d|%d|%d", s.bools[0], s.bools[1], s.bools[2], s.bools[3],
                  s.bools[4], static_cast<unsigned long long>(s.chatTypes), s.rate, s.volume, s.voices[0].id,
                  s.voices[1].id);
    std::string voices = Clean(s.voices[0].name) + "|" + Clean(s.voices[1].name);
    if (voices.size() > kCVarValueMax)
        voices.resize(kCVarValueMax);
    std::string channels;
    for (const std::string &key : s.channels) {
        const std::string clean = Clean(key);
        if (channels.size() + clean.size() + 1 > kCVarValueMax)
            break;
        if (!channels.empty())
            channels += '|';
        channels += clean;
    }
    CVar::Set(copy.main, main, true);
    CVar::Set(copy.voices, voices.c_str(), true);
    CVar::Set(copy.channels, channels.c_str(), true);
}

std::vector<std::string> Split(const char *value) {
    std::vector<std::string> parts(1);
    for (const char *p = value; *p != '\0'; ++p) {
        if (*p == '|')
            parts.emplace_back();
        else
            parts.back() += *p;
    }
    return parts;
}

void Load(Copy &copy) {
    Settings &s = copy.settings;
    const std::vector<std::string> main = Split(CVar::Value(copy.main));
    if (main.size() != 7 || main[0] != "1" || main[1].size() != kBoolSettings) {
        Reset(s);
        return;
    }
    for (int i = 0; i < kBoolSettings; ++i)
        s.bools[i] = main[1][i] == '1';
    s.chatTypes = std::strtoull(main[2].c_str(), nullptr, 16);
    s.rate = std::atoi(main[3].c_str());
    s.volume = std::atoi(main[4].c_str());
    const std::vector<std::string> names = Split(CVar::Value(copy.voices));
    for (int type = 0; type < kVoiceTypes; ++type) {
        s.voices[type].id = std::atoi(main[5 + type].c_str());
        s.voices[type].name = type < static_cast<int>(names.size()) ? names[type] : std::string();
    }
    s.channels.clear();
    const char *channels = CVar::Value(copy.channels);
    if (*channels != '\0')
        for (std::string &key : Split(channels))
            s.channels.insert(std::move(key));
}

// ---- Arguments --------------------------------------------------------------

bool IsNumberArg(void *L, int arg) { return Game::Lua::Type(L, arg) == Game::Lua::TYPE_NUMBER; }

bool IsStringArg(void *L, int arg) {
    const int type = Game::Lua::Type(L, arg);
    return type == Game::Lua::TYPE_STRING || type == Game::Lua::TYPE_NUMBER;
}

int NumberArg(void *L, int arg) { return static_cast<int>(Game::Lua::ToNumber(L, arg)); }

int ChatTypeIndex(const char *name) {
    for (int i = 0; i < kChatTypeCount; ++i)
        if (_stricmp(kChatTypes[i].name, name) == 0)
            return i;
    return -1;
}

// The key of the ChatChannelInfo table at `arg`.
std::string ChannelKey(void *L, int arg) {
    Game::Lua::GetField(L, arg, "channelType");
    const int type = static_cast<int>(Game::Lua::ToNumber(L, -1));
    Game::Lua::GetField(L, arg, "zoneChannelID");
    const int zoneChannelID = static_cast<int>(Game::Lua::ToNumber(L, -1));
    Game::Lua::GetField(L, arg, "name");
    const char *name = Game::Lua::Type(L, -1) == Game::Lua::TYPE_STRING ? Game::Lua::ToString(L, -1) : "";
    char key[160];
    if (type == 1)
        std::snprintf(key, sizeof(key), "1:%d", zoneChannelID);
    else
        std::snprintf(key, sizeof(key), "%d:%s", type, name);
    Game::Lua::SetTop(L, -4);
    return key;
}

void SetChannel(const std::string &key, bool enabled) {
    Copy &copy = Current();
    if (enabled)
        copy.settings.channels.insert(key);
    else
        copy.settings.channels.erase(key);
    Save(copy);
}

// ---- C_TTSSettings ----------------------------------------------------------

int __cdecl Script_GetChannelEnabled(void *L) {
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_TABLE)
        return Game::Lua::ArgError(L, 1, "Usage: local enabled = C_TTSSettings.GetChannelEnabled(channelInfo)");
    Game::Lua::PushBool(L, Current().settings.channels.count(ChannelKey(L, 1)) != 0);
    return 1;
}

int __cdecl Script_GetCharacterSettingsSaved(void *L) {
    Game::Lua::PushBool(L, g_characterSaved != nullptr && CVar::Int(g_characterSaved) != 0);
    return 1;
}

int __cdecl Script_GetChatTypeEnabled(void *L) {
    if (!IsStringArg(L, 1))
        return Game::Lua::ArgError(L, 1, "Usage: local enabled = C_TTSSettings.GetChatTypeEnabled(chatName)");
    const int index = ChatTypeIndex(Game::Lua::ToString(L, 1));
    Game::Lua::PushBool(L, index >= 0 && (Current().settings.chatTypes >> index & 1) != 0);
    return 1;
}

int __cdecl Script_GetSetting(void *L) {
    if (!IsNumberArg(L, 1))
        return Game::Lua::ArgError(L, 1, "Usage: local enabled = C_TTSSettings.GetSetting(setting)");
    const int setting = NumberArg(L, 1);
    Game::Lua::PushBool(L, setting >= 0 && setting < kBoolSettings && Current().settings.bools[setting]);
    return 1;
}

int __cdecl Script_GetSpeechRate(void *L) {
    Game::Lua::PushNumber(L, Current().settings.rate);
    return 1;
}

int __cdecl Script_GetSpeechVolume(void *L) {
    Game::Lua::PushNumber(L, Current().settings.volume);
    return 1;
}

int __cdecl Script_GetVoiceOptionID(void *L) {
    if (!IsNumberArg(L, 1))
        return Game::Lua::ArgError(L, 1, "Usage: local voiceID = C_TTSSettings.GetVoiceOptionID(voiceType)");
    const int type = NumberArg(L, 1);
    Game::Lua::PushNumber(L, type >= 0 && type < kVoiceTypes ? Current().settings.voices[type].id : 0);
    return 1;
}

int __cdecl Script_GetVoiceOptionName(void *L) {
    if (!IsNumberArg(L, 1))
        return Game::Lua::ArgError(L, 1, "Usage: local voiceName = C_TTSSettings.GetVoiceOptionName(voiceType)");
    const int type = NumberArg(L, 1);
    Game::Lua::PushString(L, type >= 0 && type < kVoiceTypes ? Current().settings.voices[type].name.c_str() : "");
    return 1;
}

int __cdecl Script_MarkCharacterSettingsSaved(void *) {
    if (g_characterSaved != nullptr)
        CVar::Set(g_characterSaved, "1", true);
    return 0;
}

int __cdecl Script_SetChannelEnabled(void *L) {
    constexpr const char kUsage[] = "Usage: C_TTSSettings.SetChannelEnabled(channelInfo [, newVal])";
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_TABLE)
        return Game::Lua::ArgError(L, 1, kUsage);
    const bool enabled = Game::Lua::ToBoolean(L, 2) != 0;
    const std::string key = ChannelKey(L, 1);
    // A channel to narrate needs what its key names: a zone channel ID, or
    // a name.
    if (enabled && (key == "1:0" || key.back() == ':'))
        return 0;
    SetChannel(key, enabled);
    return 0;
}

int __cdecl Script_SetChannelKeyEnabled(void *L) {
    if (!IsStringArg(L, 1))
        return Game::Lua::ArgError(L, 1, "Usage: C_TTSSettings.SetChannelKeyEnabled(channelKey [, newVal])");
    SetChannel(Game::Lua::ToString(L, 1), Game::Lua::ToBoolean(L, 2) != 0);
    return 0;
}

int __cdecl Script_SetChatTypeEnabled(void *L) {
    if (!IsStringArg(L, 1))
        return Game::Lua::ArgError(L, 1, "Usage: C_TTSSettings.SetChatTypeEnabled(chatName [, newVal])");
    const int index = ChatTypeIndex(Game::Lua::ToString(L, 1));
    if (index < 0)
        return 0;
    Copy &copy = Current();
    const uint64_t bit = uint64_t{1} << index;
    if (Game::Lua::ToBoolean(L, 2) != 0)
        copy.settings.chatTypes |= bit;
    else
        copy.settings.chatTypes &= ~bit;
    Save(copy);
    return 0;
}

int __cdecl Script_SetDefaultSettings(void *) {
    Copy &copy = Current();
    Reset(copy.settings);
    Save(copy);
    return 0;
}

int __cdecl Script_SetSetting(void *L) {
    if (!IsNumberArg(L, 1))
        return Game::Lua::ArgError(L, 1, "Usage: C_TTSSettings.SetSetting(setting [, newVal])");
    const int setting = NumberArg(L, 1);
    if (setting < 0 || setting >= kBoolSettings)
        return 0;
    Copy &copy = Current();
    copy.settings.bools[setting] = Game::Lua::ToBoolean(L, 2) != 0;
    Save(copy);
    return 0;
}

int __cdecl Script_SetSpeechRate(void *L) {
    if (!IsNumberArg(L, 1))
        return Game::Lua::ArgError(L, 1, "Usage: C_TTSSettings.SetSpeechRate(newVal)");
    const int rate = NumberArg(L, 1);
    if (rate < kRateMin || rate > kRateMax)
        return 0;
    Copy &copy = Current();
    copy.settings.rate = rate;
    Save(copy);
    return 0;
}

int __cdecl Script_SetSpeechVolume(void *L) {
    if (!IsNumberArg(L, 1))
        return Game::Lua::ArgError(L, 1, "Usage: C_TTSSettings.SetSpeechVolume(newVal)");
    const int volume = NumberArg(L, 1);
    if (volume < kVolumeMin || volume > kVolumeMax)
        return 0;
    Copy &copy = Current();
    copy.settings.volume = volume;
    Save(copy);
    return 0;
}

// Sets the voice of `type` to the installed voice `match` accepts.
template <typename F>
void SetVoice(int type, F &&match) {
    if (type < 0 || type >= kVoiceTypes)
        return;
    for (const Tts::Voice &voice : Tts::InstalledVoices()) {
        if (!match(voice))
            continue;
        Copy &copy = Current();
        copy.settings.voices[type] = {voice.voiceID, voice.name};
        Save(copy);
        return;
    }
}

int __cdecl Script_SetVoiceOption(void *L) {
    constexpr const char kUsage[] = "Usage: C_TTSSettings.SetVoiceOption(voiceType, voiceID)";
    if (!IsNumberArg(L, 1))
        return Game::Lua::ArgError(L, 1, kUsage);
    if (!IsNumberArg(L, 2))
        return Game::Lua::ArgError(L, 2, kUsage);
    const int voiceID = NumberArg(L, 2);
    SetVoice(NumberArg(L, 1), [voiceID](const Tts::Voice &voice) { return voice.voiceID == voiceID; });
    return 0;
}

int __cdecl Script_SetVoiceOptionName(void *L) {
    constexpr const char kUsage[] = "Usage: C_TTSSettings.SetVoiceOptionName(voiceType, voiceName)";
    if (!IsNumberArg(L, 1))
        return Game::Lua::ArgError(L, 1, kUsage);
    if (!IsStringArg(L, 2))
        return Game::Lua::ArgError(L, 2, kUsage);
    const std::string name = Game::Lua::ToString(L, 2);
    SetVoice(NumberArg(L, 1), [&name](const Tts::Voice &voice) { return voice.name == name; });
    return 0;
}

int __cdecl Script_ShouldOverrideMessage(void *L) {
    constexpr const char kUsage[] =
        "Usage: local overrideMessage = C_TTSSettings.ShouldOverrideMessage(language, messageText)";
    if (!IsNumberArg(L, 1))
        return Game::Lua::ArgError(L, 1, kUsage);
    if (!IsStringArg(L, 2))
        return Game::Lua::ArgError(L, 2, kUsage);
    const int language = NumberArg(L, 1);
    bool overrideMessage = false;
    if (language != 0) {
        uint32_t skill = 0;
        if (void *player = Unit::LocalPlayer())
            reinterpret_cast<int(__thiscall *)(void *, uint32_t, uint32_t *)>(
                Offsets::FUN_PLAYER_GET_LANGUAGE_SKILL)(player, static_cast<uint32_t>(language), &skill);
        overrideMessage = skill < Offsets::LANGUAGE_SKILL_FULL;
    }
    Game::Lua::PushBool(L, overrideMessage);
    return 1;
}

// ---- Registration -----------------------------------------------------------

void RegisterCopy(Copy &copy) {
    const uint32_t flags = copy.scope | Offsets::CVAR_FLAG_HIDDEN;
    copy.main = CVar::Register(copy.mainName, nullptr, "", nullptr, flags);
    copy.voices = CVar::Register(copy.voicesName, nullptr, "", nullptr, flags);
    copy.channels = CVar::Register(copy.channelsName, nullptr, "", nullptr, flags);
    Load(copy);
}

const Game::Lua::EnumIntegerEntry kBoolSettingEntries[] = {
    {"PlaySoundSeparatingChatLineBreaks", 0}, {"AddCharacterNameToSpeech", 1}, {"PlayActivitySoundWhenNotFocused", 2},
    {"AlternateSystemVoice", 3},              {"NarrateMyMessages", 4},
};
const Game::Lua::EnumIntegerEntry kVoiceTypeEntries[] = {{"Standard", 0}, {"Alternate", 1}};

void RegisterLuaFunctions() {
    g_useCharacter = CVar::Register("TTSUseCharacterSettings", "If character-specific TTS settings are being used.",
                                    "0", nullptr, Offsets::CVAR_FLAG_CHARACTER);
    g_characterSaved = CVar::Register("TTSCharacterSettingsSaved", nullptr, "0", nullptr,
                                      Offsets::CVAR_FLAG_CHARACTER | Offsets::CVAR_FLAG_HIDDEN);
    RegisterCopy(g_account);
    RegisterCopy(g_character);

    Game::Lua::RegisterIntegerEnum("Enum", "TtsBoolSetting", kBoolSettingEntries,
                                   static_cast<int>(sizeof(kBoolSettingEntries) / sizeof(kBoolSettingEntries[0])));
    Game::Lua::RegisterIntegerEnum("Enum", "TtsVoiceType", kVoiceTypeEntries,
                                   static_cast<int>(sizeof(kVoiceTypeEntries) / sizeof(kVoiceTypeEntries[0])));

    struct Entry {
        const char *name;
        Game::Lua::CFunction func;
    };
    static constexpr Entry kFunctions[] = {
        {"GetChannelEnabled", &Script_GetChannelEnabled},
        {"GetCharacterSettingsSaved", &Script_GetCharacterSettingsSaved},
        {"GetChatTypeEnabled", &Script_GetChatTypeEnabled},
        {"GetSetting", &Script_GetSetting},
        {"GetSpeechRate", &Script_GetSpeechRate},
        {"GetSpeechVolume", &Script_GetSpeechVolume},
        {"GetVoiceOptionID", &Script_GetVoiceOptionID},
        {"GetVoiceOptionName", &Script_GetVoiceOptionName},
        {"MarkCharacterSettingsSaved", &Script_MarkCharacterSettingsSaved},
        {"SetChannelEnabled", &Script_SetChannelEnabled},
        {"SetChannelKeyEnabled", &Script_SetChannelKeyEnabled},
        {"SetChatTypeEnabled", &Script_SetChatTypeEnabled},
        {"SetDefaultSettings", &Script_SetDefaultSettings},
        {"SetSetting", &Script_SetSetting},
        {"SetSpeechRate", &Script_SetSpeechRate},
        {"SetSpeechVolume", &Script_SetSpeechVolume},
        {"SetVoiceOption", &Script_SetVoiceOption},
        {"SetVoiceOptionName", &Script_SetVoiceOptionName},
        {"ShouldOverrideMessage", &Script_ShouldOverrideMessage},
    };
    for (const Entry &entry : kFunctions)
        Game::Lua::RegisterTableFunction("C_TTSSettings", entry.name, entry.func);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace VoiceChat::TtsSettings
