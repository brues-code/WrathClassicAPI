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

// Texture masks — see texture/Mask.cpp.

namespace Texture::Mask {

// Makes a texture region a mask texture, the state frame:CreateMaskTexture
// leaves: hidden, since a mask is only sampled, never drawn.
void MakeMask(void *region);

// base:AddMaskTexture(mask). Adding the same mask twice, or a texture to
// itself, does nothing.
void Add(void *base, void *mask);

// base:SetMask(path): a mask spanning the texture itself; "" clears it. A
// file that does not load leaves the current mask as it is and returns false.
bool SetPath(void *region, const char *path);

} // namespace Texture::Mask
