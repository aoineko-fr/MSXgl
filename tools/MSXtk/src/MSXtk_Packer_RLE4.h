//_____________________________________________________________________________
//   ▄ ▄  ▄▄▄ ▄▄ ▄   ▄▄▄▄           ▄▄         ▄▄ ▄ ▄  ▄▄
//  ██▀█ ▀█▄  ▀█▄▀    ██  ▄█▀▄ ▄█▀▄ ██   ██▀   ██▄▀ ▄  ██▀
//  ██ █ ▄▄█▀ ██ █    ██  ▀█▄▀ ▀█▄▀ ▀█▄ ▄██    ██ █ ██ ▀█▄
//_____________________________________________________________________________
//
// by Guillaume "Aoineko" Blanchard (aoineko@free.fr)
// available on GitHub (https://github.com/aoineko-fr/MSXtk)
// under CC-BY-SA license (https://creativecommons.org/licenses/by-sa/2.0/)
//_____________________________________________________________________________
//
// RLE4 packer (4-bit runs)
//
// Data is a stream of 4-bit values (high nibble first, e.g. 4-bit pixels).
// Chunk: NNNNVVVV = N times the 4-bit value V (N: 1-15). 0x00 is the terminator.
//_____________________________________________________________________________
#pragma once

#include "MSXtk_Packer.h"

namespace MSX {

class MSXtk_Packer_RLE4 : public MSXtk_Packer
{
public:
	Compressor GetId() const override { return COMPRESS_RLE4; }
	const c8* GetName() const override { return "rle4"; }
	const c8* GetDesc() const override { return "RLE4 (4-bit run-length encoding)"; }
	const c8* GetUnpacker() const override { return "RLE4_UnpackToRAM/VRAM"; }

protected:
	bool OnPack(const std::vector<u8>& data, std::vector<u8>& out) override
	{
		std::vector<u8> nib;
		for (u8 b : data)
		{
			nib.push_back(b >> 4);
			nib.push_back(b & 0x0F);
		}
		for (u32 i = 0; i < nib.size(); )
		{
			u32 l = 1;
			while ((i + l < nib.size()) && (l < 15) && (nib[i + l] == nib[i]))
				l++;
			out.push_back((u8)((l << 4) | nib[i]));
			i += l;
		}
		out.push_back(0);
		return true;
	}

	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override
	{
		bool bLow = false;
		for (u8 h : in)
		{
			if (h == 0)
				return !bLow;
			for (u32 k = 0; k < (u32)(h >> 4); k++)
			{
				if (bLow)
					out.back() |= h & 0x0F;
				else
					out.push_back((u8)(h << 4));
				bLow = !bLow;
			}
		}
		return false;
	}
};

} // namespace MSX
