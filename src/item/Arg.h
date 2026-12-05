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

#pragma once

namespace Item::Arg {

// Resolved item-arg shape. `itemID` covers number and link inputs;
// `name` is set only when the arg was a string with no recognizable
// link, for callers that support name-based matching. Callers that
// only want the itemID can ignore `name` and treat `itemID == 0` as
// "no usable input".
struct Resolved {
    int itemID = 0;
    const char *name = nullptr;
    // Random-enchant fields parsed from an item link: `suffix` is the
    // random-property/suffix ID (link field 6, negative for a random suffix like
    // "… of the Bear", positive for a random property), `seed` the random seed
    // (field 7). Both 0 for a bare itemID / name / non-random link.
    int suffix = 0;
    int seed = 0;
    // The permanent enchant (SpellItemEnchantment ID) from an item link's
    // field 2, 0 for none.
    int enchant = 0;
    // The three socketed gems (link fields 3..5), 0 for an empty socket.
    int gems[3] = {0, 0, 0};
};

// Resolves a Lua arg at 1-based stack `idx` to an item reference, matching
// retail's item-arg forms (itemID / itemGUID / itemLink / itemName). Accepts:
//   - number                 → itemID
//   - "0x…" item GUID        → the held instance's itemID
//   - "|cff…|Hitem:N…|h…"    → ID parsed from the item link
//   - "item:N..." (bare)     → ID parsed after `item:`
//   - "12345" (numeric)      → atoi → itemID
//   - item name (of a cached item) → itemID via the engine's name index
//   - any other string       → returned via `name` for name-match callers
// Returns `{0, nullptr}` for nil, tables, or unresolved input.
Resolved Resolve(void *L, int idx);

// The itemInfo argument at `idx`: raises `usage` as an argument error unless it
// is a number or a string (the modern client's itemInfo contract, 3.80
// FUN_140b0bde0), then resolves it as Resolve does. An unknown item still
// resolves to itemID 0 without raising.
Resolved Require(void *L, int idx, const char *usage);

// Convenience: itemID only, dropping any name info. Equivalent to
// `Resolve(L, idx).itemID`. Suitable for callers that don't support
// name-based matching.
int ResolveItemID(void *L, int idx);

} // namespace Item::Arg
