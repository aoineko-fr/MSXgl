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
// RLE0 packer (zero runs)
//
// Chunk header:
//  1nnnnnnn: n zeros (1-127)
//  0nnnnnnn: n raw bytes (1-127) follow
//  00000000: terminator
//_____________________________________________________________________________
#pragma once

#include "MSXtk_Packer.h"

namespace MSX {

class MSXtk_Packer_RLE0 : public MSXtk_Packer
{
public:
	Compressor GetId() const override { return COMPRESS_RLE0; }
	const c8* GetName() const override { return "rle0"; }
	const c8* GetDesc() const override { return "RLE0 (zero runs and raw data)"; }
	const c8* GetUnpacker() const override { return "RLE0_UnpackToRAM/VRAM"; }

protected:
	bool OnPack(const std::vector<u8>& data, std::vector<u8>& out) override
	{
		u32 n = (u32)data.size();
		std::vector<u32> run, cost(n + 1, 0), count(n + 1, 0);
		GetRuns(data, run);
		for (i32 i = (i32)n - 1; i >= 0; i--)
		{
			u32 best = 0xFFFFFFFF, bc = 0;
			if (data[i] == 0)
				for (u32 l = 1; l <= std::min<u32>(run[i], 127); l++)
					if (1 + cost[i + l] < best) { best = 1 + cost[i + l]; bc = 0x80 | l; }
			for (u32 l = 1; l <= std::min<u32>(n - i, 127); l++)
				if (1 + l + cost[i + l] < best) { best = 1 + l + cost[i + l]; bc = l; }
			cost[i] = best;
			count[i] = bc;
		}
		for (u32 i = 0; i < n; i += count[i] & 0x7F)
		{
			out.push_back((u8)count[i]);
			if ((count[i] & 0x80) == 0)
				out.insert(out.end(), data.begin() + i, data.begin() + i + count[i]);
		}
		out.push_back(0);
		return true;
	}

	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override
	{
		for (size_t pos = 0; pos < in.size(); )
		{
			u8 h = in[pos++];
			if (h == 0)
				return true;
			u32 l = h & 0x7F;
			if (h & 0x80)
				out.insert(out.end(), l, 0);
			else
			{
				if (pos + l > in.size())
					return false;
				out.insert(out.end(), in.begin() + pos, in.begin() + pos + l);
				pos += l;
			}
		}
		return false;
	}
};

} // namespace MSX
