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

// Text to speech: C_VoiceChat's TTS functions and events as 3.80.2 has
// them, spoken through Windows SAPI. The SAPI core is ClassicAPI's
// voicechat/Tts.cpp (itself from awesome_wotlk's VoiceChat.cpp).
//
//   C_VoiceChat.GetTtsVoices() / GetRemoteTtsVoices()
//       -> { {voiceID = n, name = s}, ... }; voiceID is the voice's index
//          from 0. All speech plays here, so the remote list is the same.
//   C_VoiceChat.SpeakText(voiceID, text, rate, volume [, overlap])
//       Each call takes the next utterance ID from one counter, as 3.80.2's
//       FUN_141ad7000 does; empty text speaks nothing. Rate is -10..10,
//       volume 0..100 (Constants.TTSConstants). Without overlap the text
//       replaces any speech playing (3.80.2's chat narration speaks without
//       it only once the last message finished; its cooldown alerts speak at
//       once with it); with overlap it plays alongside. The text may carry
//       SAPI XML, bookmarks included.
//   C_VoiceChat.StopSpeakingText()
//       Stops all speech; stopped speech fires nothing more.
//
//   VOICE_CHAT_TTS_SPEAK_TEXT_UPDATE(status, utteranceID): the text was
//       queued (Enum.VoiceTtsStatusCode.InputTextEnqueued);
//   VOICE_CHAT_TTS_PLAYBACK_STARTED(utteranceID) / FINISHED(utteranceID);
//   VOICE_CHAT_TTS_PLAYBACK_FAILED(utteranceID, status);
//   VOICE_CHAT_TTS_PLAYBACK_BOOKMARK(utteranceID, bookmarkName);
//   VOICE_CHAT_TTS_VOICES_UPDATE: the installed voices changed.
//
// Threading: each voice is created on the main thread under an STA, and its
// notify callback is a window message that thread pumps every frame, so the
// events fire on the main thread.

#include "voicechat/Tts.h"

#include "Game.h"
#include "event/Custom.h"

#include <initguid.h> // instantiate the SAPI GUIDs in this TU (no sapi.lib)
#include <sapi.h>
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace VoiceChat::Tts {

namespace {

constexpr const char kSpeakUsage[] = "Usage: C_VoiceChat.SpeakText(voiceID, text, rate, volume [, overlap])";

constexpr int kRateMin = -10;
constexpr int kRateMax = 10;
constexpr int kVolumeMin = 0;
constexpr int kVolumeMax = 100;

// Enum.VoiceTtsStatusCode.
enum Status : int {
    kSuccess = 0,
    kInvalidEngineType = 1,
    kEngineAllocationFailed = 2,
    kNotSupported = 3,
    kMaxCharactersExceeded = 4,
    kUtteranceBelowMinimumDuration = 5,
    kInputTextEnqueued = 6,
    kSdkNotInitialized = 7,
    kDestinationQueueFull = 8,
    kEnqueueNotNecessary = 9,
    kUtteranceNotFound = 10,
    kManagerNotFound = 11,
    kInvalidArgument = 12,
    kInternalError = 13,
};

constexpr const char kSpeakTextUpdate[] = "VOICE_CHAT_TTS_SPEAK_TEXT_UPDATE";
constexpr const char kPlaybackStarted[] = "VOICE_CHAT_TTS_PLAYBACK_STARTED";
constexpr const char kPlaybackFinished[] = "VOICE_CHAT_TTS_PLAYBACK_FINISHED";
constexpr const char kPlaybackFailed[] = "VOICE_CHAT_TTS_PLAYBACK_FAILED";
constexpr const char kPlaybackBookmark[] = "VOICE_CHAT_TTS_PLAYBACK_BOOKMARK";
constexpr const char kVoicesUpdate[] = "VOICE_CHAT_TTS_VOICES_UPDATE";

const Event::Custom::AutoReserve _speakTextUpdate{kSpeakTextUpdate};
const Event::Custom::AutoReserve _playbackStarted{kPlaybackStarted};
const Event::Custom::AutoReserve _playbackFinished{kPlaybackFinished};
const Event::Custom::AutoReserve _playbackFailed{kPlaybackFailed};
const Event::Custom::AutoReserve _playbackBookmark{kPlaybackBookmark};
const Event::Custom::AutoReserve _voicesUpdate{kVoicesUpdate};

// ---- UTF-8 / wide -----------------------------------------------------------

std::string WideToUtf8(const wchar_t *w) {
    if (w == nullptr || *w == L'\0')
        return {};
    const int need = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (need <= 1)
        return {};
    std::string out(static_cast<size_t>(need - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, &out[0], need - 1, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWide(const char *s) {
    if (s == nullptr || *s == '\0')
        return {};
    const int need = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (need <= 1)
        return {};
    std::wstring out(static_cast<size_t>(need - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, &out[0], need);
    return out;
}

// ---- COM / SAPI -------------------------------------------------------------

bool g_comInit = false;

void InitCom() {
    if (g_comInit)
        return;
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE)
        g_comInit = true;
}

// One SAPI voice and the utterances it is playing, by SAPI stream number.
// The main speaker plays speech without overlap; speech with overlap takes
// an idle overlap speaker, or a new one.
struct Utterance {
    ULONG stream;
    int id;
};

struct Speaker {
    ISpVoice *voice = nullptr;
    std::vector<Utterance> utterances;
};

std::unique_ptr<Speaker> g_main;
std::vector<std::unique_ptr<Speaker>> g_overlap;

int g_nextUtteranceID = 1;

int NextUtteranceID() {
    if (g_nextUtteranceID >= 0x7fffffff)
        g_nextUtteranceID = 1;
    return g_nextUtteranceID++;
}

int UtteranceOf(const Speaker &speaker, ULONG stream) {
    for (const Utterance &u : speaker.utterances)
        if (u.stream == stream)
            return u.id;
    return 0;
}

void Forget(Speaker &speaker, ULONG stream) {
    auto &list = speaker.utterances;
    list.erase(std::remove_if(list.begin(), list.end(), [stream](const Utterance &u) { return u.stream == stream; }),
               list.end());
}

// Frees what an event's lParam owns (sphelper's SpClearEvent).
void ClearEvent(SPEVENT &ev) {
    if (ev.elParamType == SPET_LPARAM_IS_STRING || ev.elParamType == SPET_LPARAM_IS_POINTER)
        CoTaskMemFree(reinterpret_cast<void *>(ev.lParam));
    else if ((ev.elParamType == SPET_LPARAM_IS_TOKEN || ev.elParamType == SPET_LPARAM_IS_OBJECT) && ev.lParam != 0)
        reinterpret_cast<IUnknown *>(ev.lParam)->Release();
    ev = SPEVENT{};
}

void __stdcall OnSpeechNotify(WPARAM, LPARAM param) {
    auto *speaker = reinterpret_cast<Speaker *>(param);
    if (speaker == nullptr || speaker->voice == nullptr)
        return;
    SPEVENT ev = {};
    ULONG fetched = 0;
    while (SUCCEEDED(speaker->voice->GetEvents(1, &ev, &fetched)) && fetched == 1) {
        const int id = UtteranceOf(*speaker, ev.ulStreamNum);
        if (id != 0) {
            if (ev.eEventId == SPEI_START_INPUT_STREAM) {
                Event::Custom::Fire(Event::Custom::Lookup(kPlaybackStarted), "%d", id);
            } else if (ev.eEventId == SPEI_END_INPUT_STREAM) {
                Forget(*speaker, ev.ulStreamNum);
                Event::Custom::Fire(Event::Custom::Lookup(kPlaybackFinished), "%d", id);
            } else if (ev.eEventId == SPEI_TTS_BOOKMARK) {
                const std::string name = WideToUtf8(reinterpret_cast<const wchar_t *>(ev.lParam));
                Event::Custom::Fire(Event::Custom::Lookup(kPlaybackBookmark), "%d%s", id, name.c_str());
            }
        }
        ClearEvent(ev);
    }
}

std::unique_ptr<Speaker> CreateSpeaker() {
    InitCom();
    auto speaker = std::make_unique<Speaker>();
    if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice,
                                reinterpret_cast<void **>(&speaker->voice))) ||
        speaker->voice == nullptr)
        return nullptr;
    speaker->voice->SetNotifyCallbackFunction(&OnSpeechNotify, 0, reinterpret_cast<LPARAM>(speaker.get()));
    const ULONGLONG interest =
        SPFEI(SPEI_START_INPUT_STREAM) | SPFEI(SPEI_END_INPUT_STREAM) | SPFEI(SPEI_TTS_BOOKMARK);
    speaker->voice->SetInterest(interest, interest);
    return speaker;
}

// Stops what the speaker plays and drops the events of what it cut off.
// SAPI queues START/END for the purged streams and numbers streams from 1
// again, so left queued they would land on the next utterance.
void Purge(Speaker &speaker) {
    speaker.voice->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr);
    SPEVENT ev = {};
    ULONG fetched = 0;
    while (SUCCEEDED(speaker.voice->GetEvents(1, &ev, &fetched)) && fetched == 1)
        ClearEvent(ev);
    speaker.utterances.clear();
}

Speaker *MainSpeaker() {
    if (g_main == nullptr)
        g_main = CreateSpeaker();
    return g_main.get();
}

Speaker *IdleOverlapSpeaker() {
    for (auto &speaker : g_overlap)
        if (speaker->utterances.empty())
            return speaker.get();
    auto speaker = CreateSpeaker();
    if (speaker == nullptr)
        return nullptr;
    g_overlap.push_back(std::move(speaker));
    return g_overlap.back().get();
}

// ---- Voices -----------------------------------------------------------------

struct VoiceEntry {
    int voiceID;
    std::wstring name;
};

std::vector<VoiceEntry> g_voices;

// Calls `visit(index, token)` for each installed voice until it returns
// true.
template <typename F>
void ForEachVoiceToken(F &&visit) {
    InitCom();
    ISpObjectTokenCategory *category = nullptr;
    if (FAILED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_ALL, IID_ISpObjectTokenCategory,
                                reinterpret_cast<void **>(&category))) ||
        category == nullptr)
        return;
    IEnumSpObjectTokens *tokens = nullptr;
    if (SUCCEEDED(category->SetId(SPCAT_VOICES, FALSE)) &&
        SUCCEEDED(category->EnumTokens(nullptr, nullptr, &tokens)) && tokens != nullptr) {
        ISpObjectToken *token = nullptr;
        ULONG fetched = 0;
        for (int index = 0; tokens->Next(1, &token, &fetched) == S_OK && fetched == 1; ++index) {
            const bool done = visit(index, token);
            token->Release();
            if (done)
                break;
        }
        tokens->Release();
    }
    category->Release();
}

std::vector<VoiceEntry> EnumerateVoices() {
    std::vector<VoiceEntry> voices;
    ForEachVoiceToken([&voices](int index, ISpObjectToken *token) {
        LPWSTR description = nullptr;
        if (SUCCEEDED(token->GetStringValue(nullptr, &description)) && description != nullptr) {
            voices.push_back({index, description});
            CoTaskMemFree(description);
        }
        return false;
    });
    return voices;
}

// Reads the installed voices again; VOICE_CHAT_TTS_VOICES_UPDATE when they
// changed.
void RefreshVoices() {
    std::vector<VoiceEntry> fresh = EnumerateVoices();
    const bool changed =
        fresh.size() != g_voices.size() ||
        !std::equal(fresh.begin(), fresh.end(), g_voices.begin(),
                    [](const VoiceEntry &a, const VoiceEntry &b) { return a.voiceID == b.voiceID && a.name == b.name; });
    g_voices = std::move(fresh);
    if (changed)
        Event::Custom::Fire(Event::Custom::Lookup(kVoicesUpdate), "");
}

bool SelectVoice(ISpVoice *voice, int voiceID) {
    bool set = false;
    ForEachVoiceToken([&](int index, ISpObjectToken *token) {
        if (index != voiceID)
            return false;
        set = SUCCEEDED(voice->SetVoice(token));
        return true;
    });
    return set;
}

// ---- Speak / stop -----------------------------------------------------------

void Fail(int id, Status status) { Event::Custom::Fire(Event::Custom::Lookup(kPlaybackFailed), "%d%d", id, status); }

void Speak(int voiceID, const std::wstring &text, int rate, int volume, bool overlap) {
    const int id = NextUtteranceID();
    Speaker *speaker = overlap ? IdleOverlapSpeaker() : MainSpeaker();
    if (speaker == nullptr) {
        Fail(id, kEngineAllocationFailed);
        return;
    }
    if (!overlap)
        Purge(*speaker);
    if (!SelectVoice(speaker->voice, voiceID)) {
        Fail(id, kInvalidArgument);
        return;
    }
    speaker->voice->SetRate(std::clamp(rate, kRateMin, kRateMax));
    speaker->voice->SetVolume(static_cast<USHORT>(std::clamp(volume, kVolumeMin, kVolumeMax)));
    ULONG stream = 0;
    if (FAILED(speaker->voice->Speak(text.c_str(), SPF_ASYNC, &stream))) {
        Fail(id, kInternalError);
        return;
    }
    speaker->utterances.push_back({stream, id});
    Event::Custom::Fire(Event::Custom::Lookup(kSpeakTextUpdate), "%d%d", kInputTextEnqueued, id);
}

void StopAll() {
    if (g_main != nullptr)
        Purge(*g_main);
    for (auto &speaker : g_overlap)
        Purge(*speaker);
}

// ---- Lua --------------------------------------------------------------------

void PushVoices(void *L) {
    Game::Lua::NewTable(L);
    for (size_t i = 0; i < g_voices.size(); ++i) {
        Game::Lua::PushNumber(L, static_cast<double>(i + 1));
        Game::Lua::NewTable(L);
        Game::Lua::SetFieldNumber(L, "voiceID", g_voices[i].voiceID);
        Game::Lua::SetFieldString(L, "name", WideToUtf8(g_voices[i].name.c_str()).c_str());
        Game::Lua::RawSet(L, -3);
    }
}

int __cdecl Script_GetTtsVoices(void *L) {
    RefreshVoices();
    PushVoices(L);
    return 1;
}

int __cdecl Script_SpeakText(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::ArgError(L, 1, kSpeakUsage);
    if (Game::Lua::Type(L, 2) != Game::Lua::TYPE_STRING && Game::Lua::Type(L, 2) != Game::Lua::TYPE_NUMBER)
        return Game::Lua::ArgError(L, 2, kSpeakUsage);
    if (!Game::Lua::IsNumber(L, 3))
        return Game::Lua::ArgError(L, 3, kSpeakUsage);
    if (!Game::Lua::IsNumber(L, 4))
        return Game::Lua::ArgError(L, 4, kSpeakUsage);
    const std::wstring text = Utf8ToWide(Game::Lua::ToString(L, 2));
    if (text.empty())
        return 0;
    Speak(static_cast<int>(Game::Lua::ToNumber(L, 1)), text, static_cast<int>(Game::Lua::ToNumber(L, 3)),
          static_cast<int>(Game::Lua::ToNumber(L, 4)), Game::Lua::ToBoolean(L, 5) != 0);
    return 0;
}

int __cdecl Script_StopSpeakingText(void *) {
    StopAll();
    return 0;
}

const Game::Lua::EnumIntegerEntry kStatusEntries[] = {
    {"Success", kSuccess},
    {"InvalidEngineType", kInvalidEngineType},
    {"EngineAllocationFailed", kEngineAllocationFailed},
    {"NotSupported", kNotSupported},
    {"MaxCharactersExceeded", kMaxCharactersExceeded},
    {"UtteranceBelowMinimumDuration", kUtteranceBelowMinimumDuration},
    {"InputTextEnqueued", kInputTextEnqueued},
    {"SdkNotInitialized", kSdkNotInitialized},
    {"DestinationQueueFull", kDestinationQueueFull},
    {"EnqueueNotNecessary", kEnqueueNotNecessary},
    {"UtteranceNotFound", kUtteranceNotFound},
    {"ManagerNotFound", kManagerNotFound},
    {"InvalidArgument", kInvalidArgument},
    {"InternalError", kInternalError},
};

const Game::Lua::EnumIntegerEntry kConstantEntries[] = {
    {"TTSRateMin", kRateMin},         {"TTSRateMax", kRateMax},       {"TTSRateDefault", 0},
    {"TTSVolumeMin", kVolumeMin},     {"TTSVolumeMax", kVolumeMax},   {"TTSVolumeDefault", kVolumeMax},
};

template <size_t N>
int Count(const Game::Lua::EnumIntegerEntry (&)[N]) {
    return static_cast<int>(N);
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterIntegerEnum("Enum", "VoiceTtsStatusCode", kStatusEntries, Count(kStatusEntries));
    Game::Lua::RegisterIntegerEnum("Constants", "TTSConstants", kConstantEntries, Count(kConstantEntries));
    Game::Lua::RegisterTableFunction("C_VoiceChat", "GetTtsVoices", &Script_GetTtsVoices);
    Game::Lua::RegisterTableFunction("C_VoiceChat", "GetRemoteTtsVoices", &Script_GetTtsVoices);
    Game::Lua::RegisterTableFunction("C_VoiceChat", "SpeakText", &Script_SpeakText);
    Game::Lua::RegisterTableFunction("C_VoiceChat", "StopSpeakingText", &Script_StopSpeakingText);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

std::vector<Voice> InstalledVoices() {
    std::vector<Voice> voices;
    for (const VoiceEntry &entry : EnumerateVoices())
        voices.push_back({entry.voiceID, WideToUtf8(entry.name.c_str())});
    return voices;
}

} // namespace VoiceChat::Tts
