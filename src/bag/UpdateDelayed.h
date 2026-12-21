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

namespace Bag::UpdateDelayed {

// "A bag changed this frame", the signal behind `BAG_UPDATE_DELAYED`, for C++
// work that runs once per frame in which a bag changed instead of every frame.
// Subscribers run at the frame's end, after every BAG_UPDATE of the frame (so
// the bag contents are settled) and before BAG_UPDATE_DELAYED fires, and only
// while the player is in the world. Order across subscribers is unspecified.
//
//   static const Bag::UpdateDelayed::AutoSubscribe _bagChange{&OnBagChange};
struct AutoSubscribe {
    using Callback = void (*)();
    explicit AutoSubscribe(Callback cb);
    Callback cb;
    AutoSubscribe *next;
};

} // namespace Bag::UpdateDelayed
