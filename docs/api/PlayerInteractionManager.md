# PlayerInteractionManager

## `PLAYER_INTERACTION_MANAGER_FRAME_SHOW` / `PLAYER_INTERACTION_MANAGER_FRAME_HIDE` events

Payload: `type`

`PLAYER_INTERACTION_MANAGER_FRAME_SHOW` fires when the window of an NPC,
a player or an object opens, for example a merchant, a bank or a mailbox.
`PLAYER_INTERACTION_MANAGER_FRAME_HIDE` fires when the window closes.
`type` is an [`Enum.PlayerInteractionType`](#enumplayerinteractiontype)
value.

Each window also fires its own events, for example `MERCHANT_SHOW` and
`MERCHANT_CLOSED`. `..._SHOW` fires right after the window's open event.
`..._HIDE` fires right after its close event.

| Window | `type` | Open event |
|---|---|---|
| Trade | `TradePartner` (1) | `TRADE_SHOW` |
| Gossip | `Gossip` (3) | `GOSSIP_SHOW` |
| Merchant | `Merchant` (5) | `MERCHANT_SHOW` |
| Flight master | `TaxiNode` (6) | `TAXIMAP_OPENED` |
| Trainer | `Trainer` (7) | `TRAINER_SHOW` |
| Bank | `Banker` (8) | `BANKFRAME_OPENED` |
| Guild bank | `GuildBanker` (10) | `GUILDBANKFRAME_OPENED` |
| Guild registrar, arena charters | `Registrar` (11) | `GUILD_REGISTRAR_SHOW`, `PETITION_VENDOR_SHOW` |
| Guild tabard | `GuildTabardVendor` (14) | `OPEN_TABARD_FRAME` |
| Mailbox | `MailInfo` (17) | `MAIL_SHOW` |
| Auction house | `Auctioneer` (21) | `AUCTION_HOUSE_SHOW` |
| Stable | `StableMaster` (22) | `PET_STABLE_SHOW` |
| Battleground list | `BattleMaster` (23) | `BATTLEFIELDS_SHOW` |
| Item text (a book, a letter, a plaque) | `Item` (2) | `ITEM_TEXT_BEGIN` (no `..._SHOW`) |
| Quest frame | `QuestGiver` (4) | `QUEST_GREETING`, `QUEST_DETAIL`, `QUEST_PROGRESS`, `QUEST_COMPLETE` (no `..._SHOW`) |

When one window replaces another:

- A window of a different NPC fires `..._HIDE` for the old window first,
  then the new window's open event and `..._SHOW`.
- A new gossip page fires `..._SHOW` with `Gossip` again.
- When another window replaces a gossip window, for example after a vendor
  option, no `..._HIDE` fires for `Gossip`.
- A new list from the same NPC, for example a stable list after you
  stable a pet, fires nothing.
- Item text and the quest frame fire no `..._SHOW`. When one opens, the
  window it replaces fires `..._HIDE`, also a gossip window. Each new quest
  page fires `..._HIDE` with `QuestGiver` for the page before.

In the handlers of both events,
[`C_PlayerInteractionManager.IsInteractingWithNpcOfType(type)`](#c_playerinteractionmanagerisinteractingwithnpcoftypetype)
returns `true`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_INTERACTION_MANAGER_FRAME_SHOW")
f:RegisterEvent("PLAYER_INTERACTION_MANAGER_FRAME_HIDE")
f:SetScript("OnEvent", function(self, event, type)
    if type == Enum.PlayerInteractionType.Merchant then
        if event == "PLAYER_INTERACTION_MANAGER_FRAME_SHOW" then
            MyBags:Open()
        else
            MyBags:Close()
        end
    end
end)
```

## `C_PlayerInteractionManager.IsInteractingWithNpcOfType(type)`

Returns `true` if the open interaction has the type `type`, an
[`Enum.PlayerInteractionType`](#enumplayerinteractiontype) value, and
`false` if it does not. With no interaction open, the type is `None` (0).

```lua
if C_PlayerInteractionManager.IsInteractingWithNpcOfType(Enum.PlayerInteractionType.Banker) then
    -- the bank is open
end
```

`type` must be a number from 0 to 79. A number with a fraction is rounded
toward zero. Any other value raises
`Usage: local interacting = C_PlayerInteractionManager.IsInteractingWithNpcOfType(type)`.

## `Enum.PlayerInteractionType`

The interaction types, from `None` (0) to `TieredEntrance` (79). The types
in the table of
[`PLAYER_INTERACTION_MANAGER_FRAME_SHOW`](#player_interaction_manager_frame_show--player_interaction_manager_frame_hide-events)
are the ones that occur. `Enum.PlayerInteractionTypeMeta` is
`{ NumValues = 80, MinValue = 0, MaxValue = 79 }`.

| Value | Name | Value | Name |
|---|---|---|---|
| 0 | `None` | 40 | `ScrappingMachine` |
| 1 | `TradePartner` | 41 | `ContributionCollector` |
| 2 | `Item` | 42 | `AzeriteRespec` |
| 3 | `Gossip` | 43 | `IslandQueue` |
| 4 | `QuestGiver` | 44 | `ItemInteraction` |
| 5 | `Merchant` | 45 | `ChromieTime` |
| 6 | `TaxiNode` | 46 | `CovenantPreview` |
| 7 | `Trainer` | 47 | `AnimaDiversion` |
| 8 | `Banker` | 48 | `LegendaryCrafting` |
| 9 | `AlliedRaceDetailsGiver` | 49 | `WeeklyRewards` |
| 10 | `GuildBanker` | 50 | `Soulbind` |
| 11 | `Registrar` | 51 | `CovenantSanctum` |
| 12 | `Vendor` | 52 | `NewPlayerGuide` |
| 13 | `PetitionVendor` | 53 | `ItemUpgrade` |
| 14 | `GuildTabardVendor` | 54 | `AdventureJournal` |
| 15 | `TalentMaster` | 55 | `Renown` |
| 16 | `SpecializationMaster` | 56 | `AzeriteForge` |
| 17 | `MailInfo` | 57 | `PerksProgramVendor` |
| 18 | `SpiritHealer` | 58 | `ProfessionsCraftingOrder` |
| 19 | `AreaSpiritHealer` | 59 | `Professions` |
| 20 | `Binder` | 60 | `ProfessionsCustomerOrder` |
| 21 | `Auctioneer` | 61 | `TraitSystem` |
| 22 | `StableMaster` | 62 | `BarbersChoice` |
| 23 | `BattleMaster` | 63 | `JailersTowerBuffs` |
| 24 | `Transmogrifier` | 64 | `MajorFactionRenown` |
| 25 | `LFGDungeon` | 65 | `PersonalTabardVendor` |
| 26 | `VoidStorageBanker` | 66 | `ForgeMaster` |
| 27 | `BlackMarketAuctioneer` | 67 | `CharacterBanker` |
| 28 | `AdventureMap` | 68 | `AccountBanker` |
| 29 | `WorldMap` | 69 | `ProfessionRespec` |
| 30 | `GarrArchitect` | 70 | `CornerstoneInteraction` |
| 31 | `GarrTradeskill` | 71 | `RenameNeighborhood` |
| 32 | `GarrMission` | 72 | `HousingBulletinBoard` |
| 33 | `ShipmentCrafter` | 73 | `HousingPedestal` |
| 34 | `GarrRecruitment` | 74 | `CreateGuildNeighborhood` |
| 35 | `GarrTalent` | 75 | `NeighborhoodCharter` |
| 36 | `Trophy` | 76 | `GuildRename` |
| 37 | `PlayerChoice` | 77 | `OpenNeighborhoodCharterConfirmation` |
| 38 | `ArtifactForge` | 78 | `OpenHouseFinder` |
| 39 | `ObliterumForge` | 79 | `TieredEntrance` |
