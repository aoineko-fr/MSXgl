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
// RLEb packer (bit runs)
//
// Data is a stream of bits (MSB first). Bytes give alternately the number of
// 0 and of 1 (0-255), starting with 0. A run longer than 255 is coded as 255,
// 0 (empty run of the other bit), then the rest of the run.
// Two 0 in a row never appear in the data: 0,0 is the terminator.
//_____________________________________________________________________________
#pragma once

#include "MSXtk_Packer.h"

namespace MSX {

class MSXtk_Packer_RLEb : public MSXtk_Packer
{
public:
	Compressor GetId() const override { return COMPRESS_RLEb; }
	const c8* GetName() const override { return "rleb"; }
	const c8* GetDesc() const override { return "RLEb (1-bit run-length encoding)"; }
	const c8* GetUnpacker() const override { return "RLEb_UnpackToRAM/VRAM"; }

protected:
	bool OnPack(const std::vector<u8>& data, std::vector<u8>& out) override
	{
		u32 n = (u32)data.size() * 8;
		bool bit = false;
		for (u32 i = 0; i < n; )
		{
			u32 l = 0;
			while ((i + l < n) && (((data[(i + l) / 8] >> (7 - (i + l) % 8)) & 1) == (u32)bit))
				l++;
			i += l;
			for (; l > 255; l -= 255)
			{
				out.push_back(255);
				out.push_back(0);
			}
			out.push_back((u8)l);
			bit = !bit;
		}
		out.push_back(0);
		out.push_back(0);
		return true;
	}

	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override
	{
		u32 bits = 0, acc = 0;
		bool bit = false;
		for (size_t pos = 0; pos < in.size(); pos++)
		{
			if ((in[pos] == 0) && (pos + 1 < in.size()) && (in[pos + 1] == 0))
				return (bits == 0);
			for (u32 k = 0; k < in[pos]; k++)
			{
				acc = (acc << 1) | (bit ? 1 : 0);
				if (++bits == 8)
				{
					out.push_back((u8)acc);
					bits = acc = 0;
				}
			}
			bit = !bit;
		}
		return false;
	}
};

} // namespace MSX
