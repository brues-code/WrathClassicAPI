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

// `inherit="prepend"` / `inherit="append"` on <Scripts> handlers — see
// ScriptInherit.cpp. Xml::FrameLoad calls these around each node a frame loads.

namespace Xml::ScriptInherit {

// Before the engine loads `node`: notes the scripts whose handler in `node`
// joins the one its templates set.
void Open(void *frame, const void *node);

// After `node` has loaded and its `method` handlers are bound: joins each
// noted script's handler with the one its templates set.
void Close(void *frame, const void *node);

// After any node of `frame` has loaded: keeps the frame's handlers for the
// node still loading on it that joins onto them.
void Capture(void *frame);

} // namespace Xml::ScriptInherit
