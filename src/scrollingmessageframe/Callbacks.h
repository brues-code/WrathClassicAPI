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

namespace ScrollingMessageFrame::Callbacks {

// Marks a change to what the frame shows that the engine's own display paths
// (layout, add, refresh, clear, line limit) do not make; the frame's
// display-refreshed callbacks run at its next update.
void MarkDisplayDirty(void *smf);

// Holds the frame's scroll-changed callback while it lives, for a scroll the
// engine makes in steps, then runs it once if the offset moved.
class ScrollBatch {
  public:
    explicit ScrollBatch(void *smf);
    ~ScrollBatch();
    ScrollBatch(const ScrollBatch &) = delete;
    ScrollBatch &operator=(const ScrollBatch &) = delete;

  private:
    void *m_smf;
};

} // namespace ScrollingMessageFrame::Callbacks
