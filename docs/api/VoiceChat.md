# VoiceChat

Text to speech, spoken with the voices installed on the computer.

## `C_VoiceChat.GetTtsVoices()` / `GetRemoteTtsVoices()`

Returns an array of the installed text-to-speech voices. Each entry is
`{ voiceID = number, name = string }`. The first voice has `voiceID` `0`.
The array is empty when the computer has no speech engine. Both functions
return the same voices, because all speech plays on this computer.

When the installed voices change, a call fires
`VOICE_CHAT_TTS_VOICES_UPDATE`.

## `C_VoiceChat.SpeakText(voiceID, text, rate, volume [, overlap])`

Speaks `text` with the voice `voiceID`.

- `rate` is from `-10` (slowest) to `10` (fastest); `0` is normal.
  `volume` is from `0` to `100`. Values outside these ranges are clamped.
  `Constants.TTSConstants` holds the limits and the defaults.
- Without `overlap`, the text replaces the speech that is playing. With
  `overlap` `true`, the text plays at the same time as other speech.
- `text` can contain SAPI XML tags, for example
  `<bookmark mark="name"/>`, `<silence msec="500"/>` or
  `<rate absspeed="5">`.
- Empty text speaks nothing and fires no event.

Each call gets a new utterance ID. The events give the ID of the speech
they are about:

| Event | Payload | When |
|---|---|---|
| `VOICE_CHAT_TTS_SPEAK_TEXT_UPDATE` | `status, utteranceID` | at once, with `status` `Enum.VoiceTtsStatusCode.InputTextEnqueued` |
| `VOICE_CHAT_TTS_PLAYBACK_STARTED` | `utteranceID` | the speech starts to play |
| `VOICE_CHAT_TTS_PLAYBACK_BOOKMARK` | `utteranceID, bookmarkName` | the speech reaches a `<bookmark>` tag |
| `VOICE_CHAT_TTS_PLAYBACK_FINISHED` | `utteranceID` | the speech has played to its end |
| `VOICE_CHAT_TTS_PLAYBACK_FAILED` | `utteranceID, status` | the speech cannot play: `status` is `EngineAllocationFailed` (no speech engine), `InvalidArgument` (no voice with that ID) or `InternalError` |

Speech that is replaced or stopped fires no more events.

## `C_VoiceChat.StopSpeakingText()`

Stops all speech that is playing.

```lua
local voices = C_VoiceChat.GetTtsVoices()
if voices[1] then
    C_VoiceChat.SpeakText(voices[1].voiceID, "Pull in five seconds", 0, 100)
end
```

## `C_TTSSettings`

The saved text-to-speech settings. `C_VoiceChat.SpeakText` does not read
them: an addon that narrates reads them and passes them to `SpeakText`.

There are two sets of settings, one for the account and one for each
character. The CVar `TTSUseCharacterSettings` (default `0`, saved per
character) selects the set: `0` the account's, `1` the character's. Every
function below reads and changes the selected set, and every change is
saved at once.

| Function | Returns / does |
|---|---|
| `GetSpeechRate()` / `SetSpeechRate(newVal)` | The rate, from `-10` to `10` (default `0`). A value outside the range changes nothing. |
| `GetSpeechVolume()` / `SetSpeechVolume(newVal)` | The volume, from `0` to `100` (default `100`). A value outside the range changes nothing. |
| `GetVoiceOptionID(voiceType)` / `SetVoiceOption(voiceType, voiceID)` | The voice for `Enum.TtsVoiceType.Standard` or `Alternate`. Set changes nothing for a `voiceID` that no installed voice has. |
| `GetVoiceOptionName(voiceType)` / `SetVoiceOptionName(voiceType, voiceName)` | The same voice by its name, as `C_VoiceChat.GetTtsVoices` gives it. |
| `GetSetting(setting)` / `SetSetting(setting [, newVal])` | A switch of `Enum.TtsBoolSetting`. |
| `GetChatTypeEnabled(chatName)` / `SetChatTypeEnabled(chatName [, newVal])` | Whether messages of a chat type are narrated, by its name without `CHAT_MSG_` (for example `"SAY"`). |
| `GetChannelEnabled(channelInfo)` / `SetChannelEnabled(channelInfo [, newVal])` | Whether a chat channel is narrated. `channelInfo` is a table with `channelType`, and `zoneChannelID` for a zone channel (`channelType` `1`) or `name` for another. |
| `SetChannelKeyEnabled(channelKey [, newVal])` | The same, by the channel's key: `"1:<zoneChannelID>"` for a zone channel, `"<channelType>:<name>"` for another. |
| `SetDefaultSettings()` | Sets the selected set back to the defaults. |
| `GetCharacterSettingsSaved()` / `MarkCharacterSettingsSaved()` | A flag for the character that an addon sets once it has saved the character's settings. |
| `ShouldOverrideMessage(language, messageText)` | `true` when the player cannot read `language` (a language ID from a chat event), so the message shows in a form different from the sent text. `false` for language `0`. |

A missing `newVal` is `false`.

The defaults:

- Voices: the first installed voice is the standard voice and the second
  is the alternate voice.
- Switches: `PlaySoundSeparatingChatLineBreaks`, `AddCharacterNameToSpeech`,
  `PlayActivitySoundWhenNotFocused` and `AlternateSystemVoice` on;
  `NarrateMyMessages` off.
- Chat types on: `SYSTEM`, `SAY`, `PARTY`, `PARTY_LEADER`, `RAID`,
  `RAID_LEADER`, `RAID_WARNING`, `GUILD`, `OFFICER`, `YELL`, `WHISPER`,
  `EMOTE`, `LOOT`, `MONEY`, `CURRENCY`, `ACHIEVEMENT`, `GUILD_ACHIEVEMENT`,
  `BN_WHISPER`, `INSTANCE_CHAT`, `INSTANCE_CHAT_LEADER` and
  `ENCOUNTER_EVENT`. The other chat types are `MONSTER_SAY`,
  `MONSTER_YELL`, `MONSTER_EMOTE`, `MONSTER_WHISPER`, `RAID_BOSS_EMOTE`,
  `RAID_BOSS_WHISPER`, `CHANNEL`, `AFK`, `DND`, `BN`,
  `BN_WHISPER_INFORM` and `VOICE_TEXT`. Other names are always off.
- No channels.

```lua
local voiceID = C_TTSSettings.GetVoiceOptionID(Enum.TtsVoiceType.Standard)
C_VoiceChat.SpeakText(voiceID, "Hello", C_TTSSettings.GetSpeechRate(), C_TTSSettings.GetSpeechVolume())
```
