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
// RLE8 packer (8-bit runs)
//
// Chunk: [N][V] = N times the byte V (N: 1-255). N = 0 is the terminator.
//_____________________________________________________________________________
#pragma once

#include "MSXtk_Packer.h"

namespace MSX {

class MSXtk_Packer_RLE8 : public MSXtk_Packer
{
public:
	Compressor GetId() const override { return COMPRESS_RLE8; }
	const c8* GetName() const override { return "rle8"; }
	const c8* GetDesc() const override { return "RLE8 (8-bit run-length encoding)"; }
	const c8* GetUnpacker() const override { return "RLE8_UnpackToRAM/VRAM"; }

protected:
	bool OnPack(const std::vector<u8>& data, std::vector<u8>& out) override
	{
		for (u32 i = 0; i < data.size(); )
		{
			u32 l = 1;
			while ((i + l < data.size()) && (l < 255) && (data[i + l] == data[i]))
				l++;
			out.push_back((u8)l);
			out.push_back(data[i]);
			i += l;
		}
		out.push_back(0);
		return true;
	}

	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override
	{
		for (size_t pos = 0; pos < in.size(); pos += 2)
		{
			if (in[pos] == 0)
				return true;
			if (pos + 1 >= in.size())
				return false;
			out.insert(out.end(), in[pos], in[pos + 1]);
		}
		return false;
	}
};

} // namespace MSX
