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

#include <cstdint>

namespace Quest::Data {

// The quest's cached record (the OFF_QUEST_* fields), or null. A miss asks the
// server for it, as 3.80.2's quest reads do with the quest log's callback
// (FUN_1416E7B30): when the record arrives QUEST_LOG_UPDATE fires, so a UI
// that redraws on it shows the quest. A non-positive questID is null and asks
// nothing.
const uint8_t *Load(int questID);

} // namespace Quest::Data
