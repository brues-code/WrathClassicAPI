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

// A frame script's three bindings — see ScriptBindings.cpp.

namespace Frame::ScriptBindings {

// After an intrinsic definition `def` has loaded onto `frame`, moves the
// handler each of its <Scripts> elements set into that script's intrinsic
// binding: the postcall for `intrinsicOrder="postcall"`, the precall
// otherwise.
void CaptureIntrinsic(void *frame, const void *def);

// After any node of `frame` has loaded, and after every step that writes its
// script slots for that node: a slot that took a new handler keeps it as its
// extrinsic binding, and gets its bindings' dispatcher back.
void Normalize(void *frame);

// The registry ref of the handler GetScript(script) answers for a frame's
// script slot (an Xml::ScriptSlot::ScriptIx) — its extrinsic binding — or 0
// for none.
int ExtrinsicRef(void *slot);

} // namespace Frame::ScriptBindings
