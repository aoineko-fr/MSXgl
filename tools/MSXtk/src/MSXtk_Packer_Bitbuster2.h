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
// Bitbuster 2 packer (data format by Arjan Bakker)
//
// Same match model as Bitbuster v1.2 (see MSXtk_Packer_Bitbuster.h).
//_____________________________________________________________________________
#pragma once

#include "MSXtk_Packer_Bitbuster.h"

namespace MSX {

class MSXtk_Packer_Bitbuster2 : public MSXtk_Packer_Bitbuster
{
public:
	Compressor GetId() const override { return COMPRESS_Bitbuster2; }
	const c8* GetName() const override { return "bitbuster2"; }
	const c8* GetDesc() const override { return "Bitbuster 2 by Arjan Bakker"; }
	const c8* GetUnpacker() const override { return "Bitbuster2_UnpackToRAM/VRAM"; }

protected:
	/// Compress one Bitbuster 2 block (without its size)
	static void CompressBlock(const std::vector<u8>& data, std::vector<u8>& block)
	{
		std::vector<u32> len, off;
		Parse(data, len, off);
		u32 n = (u32)data.size();
		BitWriter w(block);
		for (u32 i = 0; i < n; )
		{
			if (len[i] == 1)
			{
				w.Bit(0);
				w.Byte(data[i++]);
				continue;
			}
			w.Bit(1);
			u32 v = len[i] - 1, k = 0;
			while ((v >> (k + 1)) != 0)
				k++;
			for (i32 b = (i32)k - 1; b >= 0; b--)
			{
				w.Bit(1);
				w.Bit((v >> b) & 1);
			}
			w.Bit(0);
			WriteOffset(w, off[i]);
			i += len[i];
		}
		// End marker: match with a 17-bit length. The last value bit is not written:
		// the unpacker only checks the overflow of the length.
		w.Bit(1);
		for (u32 b = 0; b < 16; b++)
		{
			w.Bit(1);
			if (b < 15)
				w.Bit(0);
		}
	}

	/// Input size of each block when the data don't fit in one block (a packed block is at most 9/8 of its input, so it fits in 64 KB)
	static const u32 BLOCK_INPUT = 32 * 1024;

	/// Compress data with Bitbuster 2: one block if its packed size fits in 64 KB, else blocks of 32 KB of input (up to 255 blocks).
	/// Blocks are packed independently: matches never cross a block boundary.
	bool OnPack(const std::vector<u8>& data, std::vector<u8>& out) override
	{
		std::vector<std::vector<u8>> blocks(1);
		CompressBlock(data, blocks[0]);
		if (blocks[0].size() > 0xFFFF)
		{
			blocks.clear();
			for (size_t pos = 0; pos < data.size(); pos += BLOCK_INPUT)
			{
				size_t end = std::min(pos + BLOCK_INPUT, data.size());
				blocks.emplace_back();
				CompressBlock(std::vector<u8>(data.begin() + pos, data.begin() + end), blocks.back());
			}
		}
		if (blocks.size() > 255)
			return false;
		out.push_back((u8)blocks.size()); // Block count
		for (const std::vector<u8>& block : blocks)
		{
			out.push_back((u8)(block.size() & 0xFF)); // Block size
			out.push_back((u8)(block.size() >> 8));
			out.insert(out.end(), block.begin(), block.end());
		}
		return true;
	}

	/// Mirror of Bitbuster2_UnpackToRAM (all blocks)
	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override
	{
		if (in.empty())
			return false;
		u32 blocks = in[0];
		size_t pos = 1;
		for (u32 blk = 0; blk < blocks; blk++)
		{
			if (pos + 2 > in.size())
				return false;
			size_t next = pos + 2 + (in[pos] | (in[pos + 1] << 8));
			BitReader r(in, pos + 2);
			bool bEnd = false;
			while (!bEnd && !r.Error)
			{
				if (!r.Bit())
				{
					out.push_back(r.Byte());
					continue;
				}
				u32 v = 1;
				while (r.Bit())
				{
					bool bError = r.Error; // Last bit of the end marker can be missing
					v = (v << 1) | (r.Bit() ? 1 : 0);
					if (v > 0xFFFF)
					{
						bEnd = true;
						r.Error = bError;
						break;
					}
				}
				if (bEnd)
					break;
				u32 offset = ReadOffset(r);
				if (!CopyMatch(out, offset, v + 1))
					return false;
			}
			if (r.Error)
				return false;
			pos = next;
		}
		return true;
	}
};

} // namespace MSX
