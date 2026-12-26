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
// LZ48 packer (data format by Roudoudou)
//
// First byte is a literal, then sequences: token (literal count << 4 | match
// length-3), [extra literal count], literals, [extra match length], offset-1.
// Count 15 is extended by bytes added until one is not 255. Offset 1 to 255;
// offset byte 0xFF is the end marker.
//_____________________________________________________________________________
#pragma once

#include "MSXtk_Packer.h"

namespace MSX {

class MSXtk_Packer_LZ48 : public MSXtk_Packer
{
public:
	Compressor GetId() const override { return COMPRESS_LZ48; }
	const c8* GetName() const override { return "lz48"; }
	const c8* GetDesc() const override { return "LZ48 by Roudoudou"; }
	const c8* GetUnpacker() const override { return "LZ48_UnpackToRAM/VRAM"; }

protected:
	/// Size of the extra length bytes for a 4-bit counter value
	static u32 ExtraBytes(u32 value) { return (value >= 15) ? 1 + (value - 15) / 255 : 0; }

	/// Write the extra length bytes
	static void WriteExtra(std::vector<u8>& out, u32 value)
	{
		if (value < 15)
			return;
		value -= 15;
		while (value >= 255)
		{
			out.push_back(0xFF);
			value -= 255;
		}
		out.push_back((u8)value);
	}

	bool OnPack(const std::vector<u8>& data, std::vector<u8>& out) override
	{
		if (data.empty())
			return false;
		u32 n = (u32)data.size();
		const u32 INF = 0xFFFFFFFF;
		Matches m;
		m.Build(data, 255, 255, 0xFFFFFFFF);

		// B[k]: best cost from k when a match (or the end marker) starts at k
		// S[i]: best cost from i when a sequence (literals + match) starts at i
		std::vector<u32> B(n + 1, INF), S(n + 1, INF), BLen(n + 1, 0), SLit(n + 1, 0), nextMatch(n + 2, n);
		B[n] = 1;
		S[n] = 2;
		nextMatch[n] = n;
		for (i32 i = (i32)n - 1; i >= 1; i--)
		{
			// Match at i
			u32 maxLen = m.Pos[i].LongLen;
			auto test = [&](u32 l)
			{
				if (S[i + l] == INF)
					return;
				u32 c = ExtraBytes(l - 3) + 1 + S[i + l];
				if (c < B[i])
				{
					B[i] = c;
					BLen[i] = l;
				}
			};
			// All lengths up to the limit, then only the longest match
			for (u32 l = 3; (l <= maxLen) && (l <= PARSE_LENGTHS); l++)
				test(l);
			if (maxLen > PARSE_LENGTHS)
				test(maxLen);
			nextMatch[i] = (B[i] != INF) ? i : nextMatch[i + 1];
			// Sequence at i: literals up to a match position
			for (u32 k = nextMatch[i]; ; k = nextMatch[k + 1])
			{
				u32 lit = k - i;
				u32 base = 1 + lit + ExtraBytes(lit);
				if (base + 1 >= S[i])
					break;
				if (base + B[k] < S[i])
				{
					S[i] = base + B[k];
					SLit[i] = lit;
				}
				if (k == n)
					break;
			}
		}

		// Write
		out.push_back(data[0]);
		u32 i = 1;
		while (true)
		{
			u32 lit = SLit[i];
			u32 k = i + lit;
			u32 mlen = (k < n) ? BLen[k] : 3;
			u32 tok = ((lit < 15 ? lit : 15) << 4) | ((mlen - 3) < 15 ? (mlen - 3) : 15);
			out.push_back((u8)tok);
			WriteExtra(out, lit);
			out.insert(out.end(), data.begin() + i, data.begin() + k);
			if (k == n)
			{
				out.push_back(0xFF); // End marker
				break;
			}
			WriteExtra(out, mlen - 3);
			out.push_back((u8)(m.Pos[k].LongOff - 1));
			i = k + mlen;
		}
		return true;
	}

	/// Mirror of LZ48_UnpackToRAM
	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override
	{
		size_t pos = 0;
		auto byte = [&](u8& b) -> bool { if (pos >= in.size()) return false; b = in[pos++]; return true; };
		auto extra = [&](u32& value) -> bool
		{
			u8 b;
			do
			{
				if (!byte(b))
					return false;
				value += b;
			} while (b == 0xFF);
			return true;
		};
		u8 b;
		if (!byte(b))
			return false;
		out.push_back(b);
		while (true)
		{
			u8 tok;
			if (!byte(tok))
				return false;
			u32 lit = tok >> 4;
			if ((lit == 15) && !extra(lit))
				return false;
			for (u32 k = 0; k < lit; k++)
			{
				if (!byte(b))
					return false;
				out.push_back(b);
			}
			u32 mlen = (tok & 0x0F) + 3;
			if ((mlen == 18) && !extra(mlen))
				return false;
			if (pos >= in.size())
				return false;
			if (in[pos] == 0xFF)
				return true; // End marker
			u32 offset = in[pos++] + 1;
			if (!CopyMatch(out, offset, mlen))
				return false;
		}
	}
};

} // namespace MSX
