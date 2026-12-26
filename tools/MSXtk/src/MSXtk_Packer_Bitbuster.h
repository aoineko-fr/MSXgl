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
// Bitbuster v1.2 packer (data format by Team Bomba)
//
// Same match model for both versions: literal (flag 0 + byte) or match
// (flag 1 + offset 1-2048 + length 2-65536 coded as Elias gamma of length-1).
// Offset: 1 byte (bit 7 = extension flag + offset-1 bits 0-6), then 4 bits
// (offset-1 bits 10 to 7) if the extension flag is set.
//  v1.2: offset before length, gamma = N ones + 0 + N bits, end = length overflow
//  v2  : length before offset, gamma = N (1 + bit) pairs + 0, end = length overflow
//_____________________________________________________________________________
#pragma once

#include "MSXtk_Packer.h"

namespace MSX {

class MSXtk_Packer_Bitbuster : public MSXtk_Packer
{
public:
	Compressor GetId() const override { return COMPRESS_Bitbuster; }
	const c8* GetName() const override { return "bitbuster"; }
	const c8* GetDesc() const override { return "Bitbuster v1.2 by Team Bomba"; }
	const c8* GetUnpacker() const override { return "Bitbuster_UnpackToRAM/VRAM"; }

protected:
	/// Bitbuster optimal parsing (same costs for both versions)
	static void Parse(const std::vector<u8>& data, std::vector<u32>& len, std::vector<u32>& off)
	{
		u32 n = (u32)data.size();
		Matches m;
		m.Build(data, 2048, 128, 65536);
		std::vector<u32> cost(n + 1, 0);
		len.assign(n + 1, 0);
		off.assign(n + 1, 0);
		for (i32 i = (i32)n - 1; i >= 0; i--)
		{
			const Matches::Entry& e = m.Pos[i];
			u32 best = 9 + cost[i + 1], bl = 1, bo = 0;
			auto test = [&](u32 l)
			{
				bool bShort = (l <= e.ShortLen);
				u32 c = 9 + (bShort ? 0 : 4) + GammaBits(l - 1) + cost[i + l];
				if (c < best)
				{
					best = c;
					bl = l;
					bo = bShort ? e.ShortOff : e.LongOff;
				}
			};
			// All lengths up to the limit, then only the longest short and long matches (in increasing order)
			for (u32 l = 2; (l <= e.LongLen) && (l <= PARSE_LENGTHS); l++)
				test(l);
			if ((e.ShortLen > PARSE_LENGTHS) && (e.ShortLen < e.LongLen))
				test(e.ShortLen);
			if (e.LongLen > PARSE_LENGTHS)
				test(e.LongLen);
			cost[i] = best;
			len[i] = bl;
			off[i] = bo;
		}
	}

	/// Write Bitbuster match offset (byte + 4 extension bits)
	static void WriteOffset(BitWriter& w, u32 offset)
	{
		u32 v = offset - 1;
		if (v < 128)
			w.Byte((u8)v);
		else
		{
			w.Byte((u8)(0x80 | (v & 0x7F)));
			for (i32 b = 10; b >= 7; b--)
				w.Bit((v >> b) & 1);
		}
	}

	/// Read Bitbuster match offset
	static u32 ReadOffset(BitReader& r)
	{
		u32 c = r.Byte(), b = 0;
		if (c & 0x80)
		{
			b = (b << 1) | (r.Bit() ? 1 : 0);
			b = (b << 1) | (r.Bit() ? 1 : 0);
			b = (b << 1) | (r.Bit() ? 1 : 0);
			if (!r.Bit())
				c &= 0x7F;
		}
		return ((b << 8) | c) + 1;
	}

	bool OnPack(const std::vector<u8>& data, std::vector<u8>& out) override
	{
		std::vector<u32> len, off;
		Parse(data, len, off);
		u32 n = (u32)data.size();
		for (u32 k = 0; k < 4; k++) // Unpacked size
			out.push_back((u8)(n >> (8 * k)));
		BitWriter w(out);
		for (u32 i = 0; i < n; )
		{
			if (len[i] == 1)
			{
				w.Bit(0);
				w.Byte(data[i++]);
				continue;
			}
			w.Bit(1);
			WriteOffset(w, off[i]);
			u32 v = len[i] - 1, k = 0;
			while ((v >> (k + 1)) != 0)
				k++;
			for (u32 b = 0; b < k; b++)
				w.Bit(1);
			w.Bit(0);
			for (i32 b = (i32)k - 1; b >= 0; b--)
				w.Bit((v >> b) & 1);
			i += len[i];
		}
		// End marker: match with a 17-bit length (16 ones then 0). The 16 value bits are
		// not written: the unpacker only checks the overflow of the length.
		w.Bit(1);
		w.Byte(0);
		for (u32 b = 0; b < 16; b++)
			w.Bit(1);
		w.Bit(0);
		return true;
	}

	/// Mirror of Bitbuster_UnpackToRAM
	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override
	{
		BitReader r(in, 4);
		while (!r.Error)
		{
			if (!r.Bit())
			{
				out.push_back(r.Byte());
				continue;
			}
			u32 offset = ReadOffset(r);
			u32 bits = 1;
			while (r.Bit())
				bits++;
			if (bits > 16) // End marker (length overflow, its value bits are not needed)
				return !r.Error;
			u32 v = 1;
			for (u32 b = 1; b < bits; b++)
				v = (v << 1) | (r.Bit() ? 1 : 0);
			if (!CopyMatch(out, offset, v + 1))
				return false;
		}
		return false;
	}
};

} // namespace MSX
