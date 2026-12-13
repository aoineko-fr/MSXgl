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
// Common generic compressors for all MSXtk tools.
//
// Each compressor produces exactly the data expected by the MSXgl engine
// unpacker, and has a PC decoder that mirrors this unpacker (used to check the
// compressed data).
//
//  Compressor   Engine unpacker              Format
//  ----------   --------------------------   ------------------------------------
//  RLEp         RLEp_UnpackToRAM             [default] chunks [0 terminator]
//  Pletter      Pletter_UnpackToRAM/VRAM     [unpacked size (2 bytes)] bitstream
//  Bitbuster    Bitbuster_UnpackToRAM/VRAM   unpacked size (4 bytes) + bitstream
//  Bitbuster2   Bitbuster2_UnpackToRAM       block count (1 byte) + block size (2 bytes) + bitstream
//  ZX0          ZX0_UnpackToRAM              bitstream (ZX0 v2 format)
//  LZ48         LZ48_UnpackToRAM             first byte + LZ4-like sequences
//
// All compressors except Pletter (original algorithm) do an optimal parsing.
//
// Usage:
//	std::unique_ptr<MSX::Packer> packer = MSX::CreatePacker(MSX::COMPRESS_ZX0);
//	std::vector<u8> packed;
//	if (packer->PackChecked(data, packed))
//		...
//
// Third party:
//  - Pletter v0.5c1 by XL2S Entertainment (compressor algorithm).
//  - ZX0 by Einar Saukas (compressor algorithm), under BSD-3-Clause license:
//    Copyright (c) 2021, Einar Saukas. All rights reserved.
//    Redistribution and use in source and binary forms, with or without
//    modification, are permitted provided that the following conditions are met:
//    * Redistributions of source code must retain the above copyright notice,
//      this list of conditions and the following disclaimer.
//    * Redistributions in binary form must reproduce the above copyright notice,
//      this list of conditions and the following disclaimer in the documentation
//      and/or other materials provided with the distribution.
//    * The name of its author may not be used to endorse or promote products
//      derived from this software without specific prior written permission.
//    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
//    AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
//    IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
//    ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
//    LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
//    CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
//    SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
//    INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
//    CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
//    ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
//    POSSIBILITY OF SUCH DAMAGE.
//  - Bitbuster v1.2 by Team Bomba, Bitbuster 2 by Arjan Bakker, LZ48 by
//    Roudoudou: only the data formats are used (encoders written for MSXtk).
//_____________________________________________________________________________
#pragma once

// std
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <cstdlib>

// MSX Tool Kit
#include "MSXtk_types.h"
#include "MSXtk_string.h"
#include "MSXtk_data.h"
#include "MSXtk_command.h"

namespace MSX {

//=============================================================================
// Bit streams
//=============================================================================

/// Bit stream writer: bits are packed MSB first in a byte reserved in the
/// output when the first of its 8 bits is written (Z80 "add a,a" readers).
struct CompressBitWriter
{
	std::vector<u8>& Out;
	size_t BitPos = 0;
	u8     Mask = 0;

	CompressBitWriter(std::vector<u8>& out) : Out(out) {}

	void Byte(u8 value) { Out.push_back(value); }

	void Bit(bool bit)
	{
		if (Mask == 0)
		{
			Mask = 0x80;
			BitPos = Out.size();
			Out.push_back(0);
		}
		if (bit)
			Out[BitPos] |= Mask;
		Mask >>= 1;
	}
};

/// Bit stream reader mirroring the Z80 code: add a,a / jp nz / ld a,(hl) / inc hl / rla
struct CompressBitReader
{
	const std::vector<u8>& In;
	size_t Pos;
	u8     A = 0x80;
	bool   Error = false;

	CompressBitReader(const std::vector<u8>& in, size_t pos) : In(in), Pos(pos) {}

	u8 Byte()
	{
		if (Pos >= In.size())
		{
			Error = true;
			return 0;
		}
		return In[Pos++];
	}

	bool Bit()
	{
		bool carry = (A & 0x80) != 0;
		A <<= 1;
		if (A == 0) // Sentinel reached: load 8 new bits
		{
			u8 b = Byte();
			carry = (b & 0x80) != 0;
			A = (u8)((b << 1) | 1);
		}
		return carry;
	}
};

/// Number of bits of an Elias gamma value (value >= 1)
inline u32 CompressGammaBits(u32 value)
{
	u32 bits = 1;
	while (value >>= 1)
		bits += 2;
	return bits;
}

/// Copy a match from the already unpacked data (overlap allowed, byte per byte like LDIR)
inline bool CompressCopyMatch(std::vector<u8>& out, u32 offset, u32 length)
{
	if ((offset == 0) || (offset > out.size()))
		return false;
	size_t src = out.size() - offset;
	for (u32 i = 0; i < length; i++)
		out.push_back(out[src + i]);
	return true;
}

//=============================================================================
// Match finder
//=============================================================================

/// Longest matches at each position for offsets from 1 to maxOffset.
/// For each position, give the longest match among offsets <= shortLimit
/// and the longest match among all offsets.
struct CompressMatches
{
	struct Entry { u32 ShortLen = 0, ShortOff = 0, LongLen = 0, LongOff = 0; };
	std::vector<Entry> Pos;

	void Build(const std::vector<u8>& data, u32 maxOffset, u32 shortLimit, u32 maxLength)
	{
		u32 n = (u32)data.size();
		Pos.assign(n + 1, Entry());

		// Previous position of the same byte value: only these offsets can match, the others have a length of 0.
		// Following this chain gives the offsets in increasing order (same result as testing all offsets).
		const u32 NONE = 0xFFFFFFFF;
		std::vector<u32> prev(n, NONE);
		u32 last[256];
		for (u32 v = 0; v < 256; v++)
			last[v] = NONE;
		for (u32 i = 0; i < n; i++)
		{
			prev[i] = last[data[i]];
			last[data[i]] = i;
		}

		// Match length for each offset, valid only if it was computed at the next position (stamp)
		std::vector<u32> len(maxOffset + 1, 0), stamp(maxOffset + 1, NONE);
		for (i32 i = (i32)n - 1; i >= 0; i--)
		{
			Entry& e = Pos[i];
			for (u32 p = prev[i]; (p != NONE) && ((u32)i - p <= maxOffset); p = prev[p])
			{
				u32 o = (u32)i - p;
				u32 l = ((stamp[o] == (u32)i + 1) ? len[o] : 0) + 1;
				len[o] = l;
				stamp[o] = (u32)i;
				if (l > maxLength)
					l = maxLength;
				if (l > e.LongLen)
				{
					e.LongLen = l;
					e.LongOff = o;
				}
				if ((o <= shortLimit) && (l > e.ShortLen))
				{
					e.ShortLen = l;
					e.ShortOff = o;
				}
			}
		}
	}
};

/// Upper limit of the match lengths tested at each position by the optimal parsers
/// (lengths above it are only tested for the longest match).
const u32 COMPRESS_PARSE_LENGTHS = 512;

//=============================================================================
// RLEp
//=============================================================================
// Chunk header: TTCCCCCC
//  T: Type (0: default value, 1: 1 byte repeated, 2: 2 bytes repeated, 3: raw data)
//  C: Count-1 (1 to 64 bytes, or 1 to 64 pairs for type 2)
// Header 0x00 (type 0, count 1) is the terminator, so it is never used as a chunk
// when RLEpZeroTerminator is set.

/// RLEp optimal parsing for a given default value; return the packed size
inline u32 RLEp_Parse(const std::vector<u8>& data, u8 def, bool bZeroTerm, std::vector<u8>* out)
{
	u32 n = (u32)data.size();
	std::vector<u32> run(n + 1, 0), pairs(n + 2, 0), cost(n + 1, 0), type(n + 1, 0), count(n + 1, 0);
	for (i32 i = (i32)n - 1; i >= 0; i--)
	{
		run[i] = ((u32)i + 1 < n && data[i + 1] == data[i]) ? run[i + 1] + 1 : 1;
		if ((u32)i + 1 < n)
			pairs[i] = ((u32)i + 3 < n && data[i + 2] == data[i] && data[i + 3] == data[i + 1]) ? pairs[i + 2] + 1 : 1;
	}
	for (i32 i = (i32)n - 1; i >= 0; i--)
	{
		u32 best = 0xFFFFFFFF, bt = 0, bc = 0;
		u32 maxRun = (run[i] < 64) ? run[i] : 64;
		// Type 0: default value repeated
		if (data[i] == def)
			for (u32 l = bZeroTerm ? 2 : 1; l <= maxRun; l++)
				if (1 + cost[i + l] < best) { best = 1 + cost[i + l]; bt = 0; bc = l; }
		// Type 1: 1 byte repeated
		for (u32 l = 1; l <= maxRun; l++)
			if (2 + cost[i + l] < best) { best = 2 + cost[i + l]; bt = 1; bc = l; }
		// Type 2: 2 bytes repeated
		u32 maxPairs = (pairs[i] < 64) ? pairs[i] : 64;
		for (u32 k = 1; k <= maxPairs; k++)
			if (3 + cost[i + 2 * k] < best) { best = 3 + cost[i + 2 * k]; bt = 2; bc = k; }
		// Type 3: raw data
		u32 maxRaw = (n - i < 64) ? n - i : 64;
		for (u32 l = 1; l <= maxRaw; l++)
			if (1 + l + cost[i + l] < best) { best = 1 + l + cost[i + l]; bt = 3; bc = l; }
		cost[i] = best;
		type[i] = bt;
		count[i] = bc;
	}

	if (out)
	{
		for (u32 i = 0; i < n; )
		{
			out->push_back((u8)((type[i] << 6) | (count[i] - 1)));
			switch (type[i])
			{
			case 0: i += count[i]; break;
			case 1: out->push_back(data[i]); i += count[i]; break;
			case 2: out->push_back(data[i]); out->push_back(data[i + 1]); i += 2 * count[i]; break;
			case 3: out->insert(out->end(), data.begin() + i, data.begin() + i + count[i]); i += count[i]; break;
			}
		}
	}
	return cost[0];
}

/// Compress data with RLEp
inline bool RLEp_Compress(const std::vector<u8>& data, std::vector<u8>& out, u8 defValue, bool bDefAuto, bool bIncDef, bool bZeroTerm, u8* defUsed = NULL)
{
	u8 def = defValue;
	if (bDefAuto && !data.empty())
	{
		// Score each value by the number of repeated chunks it could save, then parse with the best candidates
		std::vector<u32> score(256, 0);
		for (u32 i = 0; i < data.size(); )
		{
			u32 l = 1;
			while ((i + l < data.size()) && (data[i + l] == data[i]))
				l++;
			if (l > 1)
				score[data[i]] += (l + 63) / 64;
			i += l;
		}
		std::vector<u32> cand = { defValue };
		for (u32 c = 0; c < 8; c++)
		{
			u32 bestVal = 0, bestScore = 0;
			for (u32 v = 0; v < 256; v++)
				if ((score[v] > bestScore) && (std::find(cand.begin(), cand.end(), v) == cand.end()))
				{
					bestScore = score[v];
					bestVal = v;
				}
			if (bestScore == 0)
				break;
			cand.push_back(bestVal);
		}
		u32 bestSize = 0xFFFFFFFF;
		for (u32 v : cand)
		{
			u32 size = RLEp_Parse(data, (u8)v, bZeroTerm, NULL);
			if (size < bestSize)
			{
				bestSize = size;
				def = (u8)v;
			}
		}
	}

	if (bIncDef)
		out.push_back(def);
	RLEp_Parse(data, def, bZeroTerm, &out);
	if (bZeroTerm)
		out.push_back(0);
	if (defUsed)
		*defUsed = def;
	return true;
}

/// Uncompress RLEp data (mirror of RLEp_UnpackToRAM). Without terminator, the whole input is unpacked.
inline bool RLEp_Uncompress(const std::vector<u8>& in, std::vector<u8>& out, bool bIncDef, bool bZeroTerm)
{
	size_t pos = 0;
	u8 def = 0;
	if (bIncDef)
	{
		if (in.empty())
			return false;
		def = in[pos++];
	}
	while (true)
	{
		if (pos >= in.size())
			return !bZeroTerm;
		if (bZeroTerm && (in[pos] == 0))
			return true;
		u8 type = in[pos] >> 6;
		u32 count = (in[pos] & 0x3F) + 1;
		pos++;
		switch (type)
		{
		case 0:
			out.insert(out.end(), count, def);
			break;
		case 1:
			if (pos + 1 > in.size()) return false;
			out.insert(out.end(), count, in[pos]);
			pos += 1;
			break;
		case 2:
			if (pos + 2 > in.size()) return false;
			for (u32 i = 0; i < count; i++)
			{
				out.push_back(in[pos]);
				out.push_back(in[pos + 1]);
			}
			pos += 2;
			break;
		case 3:
			if (pos + count > in.size()) return false;
			out.insert(out.end(), in.begin() + pos, in.begin() + pos + count);
			pos += count;
			break;
		}
	}
}

//=============================================================================
// Pletter v0.5c1
//=============================================================================
// Original compressor algorithm by XL2S Entertainment, ported without global data.

class PletterEncoder
{
public:
	bool Compress(const std::vector<u8>& in, std::vector<u8>& out, bool bIncludeSize)
	{
		if (in.empty() || (in.size() > 0xFFFF))
			return false;
		Length = (u32)in.size();
		Data = in;
		Data.push_back(0);
		InitVarCost();
		CreateMetadata();

		u32 minLen = 0xFFFFFFFF, minBlock = 0;
		for (u32 q = 1; q != 7; ++q)
		{
			Pak[q].assign(Length + 1, PakData());
			u32 l = GetLength(Pak[q], q);
			if (l < minLen)
			{
				minLen = l;
				minBlock = q;
			}
		}
		Save(Pak[minBlock], minBlock, out, bIncludeSize);
		return true;
	}

private:
	struct Metadata { u32 Reeks = 0; u32 CPos[7] = {}, CLen[7] = {}; };
	struct PakData { u32 Cost = 0, Mode = 0, MLen = 0; };

	std::vector<u8>       Data;
	u32                   Length = 0;
	std::vector<u32>      VarCost;
	std::vector<Metadata> Meta;
	std::vector<PakData>  Pak[7];

	static u32 MaxLen(u32 q)
	{
		static const u32 maxlen[7] = { 128, 128 + 128, 512 + 128, 1024 + 128, 2048 + 128, 4096 + 128, 8192 + 128 };
		return maxlen[q];
	}

	void InitVarCost()
	{
		VarCost.assign(65536, 0);
		u32 v = 1, b = 1, r = 1;
		while (r != 65536)
		{
			for (u32 j = 0; j != r; ++j)
				VarCost[v++] = b;
			b += 2;
			r *= 2;
		}
	}

	void CreateMetadata()
	{
		const u32 NONE = 0xFFFFFFFF;
		Meta.assign(Length + 1, Metadata());
		std::vector<u32> last(65536, NONE);
		std::vector<u32> prev(Length + 1, NONE);
		for (u32 i = 0; i != Length; ++i)
		{
			u32 key = Data[i] + Data[i + 1] * 256;
			prev[i] = last[key];
			last[key] = i;
		}
		u32 r = NONE, t = 0;
		for (u32 i = Length - 1; i != NONE; --i)
		{
			if (Data[i] == r)
				Meta[i].Reeks = ++t;
			else
			{
				r = Data[i];
				Meta[i].Reeks = t = 1;
			}
		}
		for (u32 bl = 0; bl != 7; ++bl)
		{
			for (u32 i = 0; i < Length; ++i)
			{
				u32 p = i;
				if (bl)
				{
					Meta[i].CLen[bl] = Meta[i].CLen[bl - 1];
					Meta[i].CPos[bl] = Meta[i].CPos[bl - 1];
					p = i - Meta[i].CPos[bl];
				}
				while ((p = prev[p]) != NONE)
				{
					if (i - p > MaxLen(bl))
						break;
					u32 l = 0;
					while ((Data[p + l] == Data[i + l]) && ((i + l) < Length))
					{
						if (Meta[i + l].Reeks > 1)
						{
							u32 j = Meta[i + l].Reeks;
							if (j > Meta[p + l].Reeks)
								j = Meta[p + l].Reeks;
							l += j;
						}
						else
							++l;
					}
					if (l > Meta[i].CLen[bl])
					{
						Meta[i].CLen[bl] = l;
						Meta[i].CPos[bl] = i - p;
					}
				}
			}
		}
	}

	u32 GetLength(std::vector<PakData>& p, u32 q)
	{
		p[Length].Cost = 0;
		for (u32 i = Length - 1; i != 0xFFFFFFFF; --i)
		{
			u32 kmode = 0, kl = 0;
			u32 kc = 9 + p[i + 1].Cost;

			u32 j = Meta[i].CLen[0];
			while (j > 1)
			{
				u32 cc = 9 + VarCost[j - 1] + p[i + j].Cost;
				if (cc < kc)
				{
					kc = cc;
					kmode = 1;
					kl = j;
				}
				--j;
			}

			j = Meta[i].CLen[q];
			u32 ccc = (q == 1) ? 9 : 9 + q;
			while (j > 1)
			{
				u32 cc = ccc + VarCost[j - 1] + p[i + j].Cost;
				if (cc < kc)
				{
					kc = cc;
					kmode = 2;
					kl = j;
				}
				--j;
			}

			p[i].Cost = kc;
			p[i].Mode = kmode;
			p[i].MLen = kl;
		}
		return p[0].Cost;
	}

	static void AddVar(CompressBitWriter& w, u32 i)
	{
		u32 j = 32768;
		while (!(i & j))
			j /= 2;
		while (true)
		{
			if (j == 1)
			{
				w.Bit(0);
				return;
			}
			j /= 2;
			w.Bit(1);
			w.Bit((i & j) != 0);
		}
	}

	void Save(std::vector<PakData>& p, u32 q, std::vector<u8>& out, bool bIncludeSize)
	{
		CompressBitWriter w(out);
		if (bIncludeSize)
		{
			w.Byte(Length & 0xFF);
			w.Byte((u8)(Length >> 8));
		}

		w.Bit(((q - 1) & 4) != 0);
		w.Bit(((q - 1) & 2) != 0);
		w.Bit(((q - 1) & 1) != 0);
		w.Byte(Data[0]);

		u32 i = 1;
		while (i < Length)
		{
			switch (p[i].Mode)
			{
			case 0:
				w.Bit(0);
				w.Byte(Data[i]);
				++i;
				break;
			case 1:
				w.Bit(1);
				AddVar(w, p[i].MLen - 1);
				w.Byte((u8)(Meta[i].CPos[0] - 1));
				i += p[i].MLen;
				break;
			case 2:
			{
				w.Bit(1);
				AddVar(w, p[i].MLen - 1);
				u32 j = Meta[i].CPos[q] - 1 - 128;
				w.Byte((u8)(128 | (j & 127)));
				if (q > 1) // q=2: bits 8-7, q=3: bits 9-7... q=6: bits 12-7
					for (i32 b = (i32)q + 6; b >= 7; b--)
						w.Bit((j & (1 << b)) != 0);
				i += p[i].MLen;
				break;
			}
			}
		}

		for (u32 k = 0; k != 34; ++k)
			w.Bit(1);
	}
};

/// Compress data with Pletter
inline bool Pletter_Compress(const std::vector<u8>& data, std::vector<u8>& out, bool bIncSize)
{
	PletterEncoder enc;
	return enc.Compress(data, out, bIncSize);
}

/// Uncompress Pletter data (mirror of Pletter_UnpackToRAM)
inline bool Pletter_Uncompress(const std::vector<u8>& in, std::vector<u8>& out, bool bIncSize)
{
	CompressBitReader r(in, bIncSize ? 2 : 0);
	// Mode from the 3 first bits
	r.A = r.Byte();
	bool b2 = (r.A & 0x80) != 0; r.A = (u8)((r.A << 1) | 1);
	bool b1 = r.Bit();
	bool b0 = r.Bit();
	u32 mode = (b2 ? 4 : 0) | (b1 ? 2 : 0) | (b0 ? 1 : 0);
	if (mode > 5)
		return false;
	out.push_back(r.Byte()); // First byte is a literal
	while (!r.Error)
	{
		if (!r.Bit()) // Literal
		{
			out.push_back(r.Byte());
			continue;
		}
		// Match length (interlaced Elias gamma)
		u32 len = 1;
		if (r.Bit())
		{
			do
			{
				len = (len << 1) | (r.Bit() ? 1 : 0);
				if (len > 0xFFFF)
					return !r.Error; // End marker
			} while (r.Bit());
		}
		len++;
		// Match offset
		u32 c = r.Byte(), b = 0;
		if ((c & 0x80) && (mode > 0))
		{
			for (u32 k = 0; k < mode; k++)
				b = (b << 1) | (r.Bit() ? 1 : 0);
			if (r.Bit())
			{
				b++;
				c &= 0x7F;
			}
		}
		u32 offset = ((b << 8) | c) + 1;
		if (!CompressCopyMatch(out, offset, len))
			return false;
	}
	return false;
}

//=============================================================================
// Bitbuster v1.2 & Bitbuster 2
//=============================================================================
// Same match model for both versions: literal (flag 0 + byte) or match
// (flag 1 + offset 1-2048 + length 2-65536 coded as Elias gamma of length-1).
// Offset: 1 byte (bit 7 = extension flag + offset-1 bits 0-6), then 4 bits
// (offset-1 bits 10 to 7) if the extension flag is set.
//  v1.2: offset before length, gamma = N ones + 0 + N bits, end = length overflow
//  v2  : length before offset, gamma = N (1 + bit) pairs + 0, end = length overflow

/// Bitbuster optimal parsing (same costs for both versions)
inline void Bitbuster_Parse(const std::vector<u8>& data, std::vector<u32>& len, std::vector<u32>& off)
{
	u32 n = (u32)data.size();
	CompressMatches m;
	m.Build(data, 2048, 128, 65536);
	std::vector<u32> cost(n + 1, 0);
	len.assign(n + 1, 0);
	off.assign(n + 1, 0);
	for (i32 i = (i32)n - 1; i >= 0; i--)
	{
		const CompressMatches::Entry& e = m.Pos[i];
		u32 best = 9 + cost[i + 1], bl = 1, bo = 0;
		auto test = [&](u32 l)
		{
			bool bShort = (l <= e.ShortLen);
			u32 c = 9 + (bShort ? 0 : 4) + CompressGammaBits(l - 1) + cost[i + l];
			if (c < best)
			{
				best = c;
				bl = l;
				bo = bShort ? e.ShortOff : e.LongOff;
			}
		};
		// All lengths up to the limit, then only the longest short and long matches (in increasing order)
		for (u32 l = 2; (l <= e.LongLen) && (l <= COMPRESS_PARSE_LENGTHS); l++)
			test(l);
		if ((e.ShortLen > COMPRESS_PARSE_LENGTHS) && (e.ShortLen < e.LongLen))
			test(e.ShortLen);
		if (e.LongLen > COMPRESS_PARSE_LENGTHS)
			test(e.LongLen);
		cost[i] = best;
		len[i] = bl;
		off[i] = bo;
	}
}

/// Write Bitbuster match offset (byte + 4 extension bits)
inline void Bitbuster_WriteOffset(CompressBitWriter& w, u32 offset)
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
inline u32 Bitbuster_ReadOffset(CompressBitReader& r)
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

/// Compress data with Bitbuster v1.2
inline bool Bitbuster_Compress(const std::vector<u8>& data, std::vector<u8>& out)
{
	std::vector<u32> len, off;
	Bitbuster_Parse(data, len, off);
	u32 n = (u32)data.size();
	for (u32 k = 0; k < 4; k++) // Unpacked size
		out.push_back((u8)(n >> (8 * k)));
	CompressBitWriter w(out);
	for (u32 i = 0; i < n; )
	{
		if (len[i] == 1)
		{
			w.Bit(0);
			w.Byte(data[i++]);
			continue;
		}
		w.Bit(1);
		Bitbuster_WriteOffset(w, off[i]);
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

/// Uncompress Bitbuster v1.2 data (mirror of Bitbuster_UnpackToRAM)
inline bool Bitbuster_Uncompress(const std::vector<u8>& in, std::vector<u8>& out)
{
	CompressBitReader r(in, 4);
	while (!r.Error)
	{
		if (!r.Bit())
		{
			out.push_back(r.Byte());
			continue;
		}
		u32 offset = Bitbuster_ReadOffset(r);
		u32 bits = 1;
		while (r.Bit())
			bits++;
		if (bits > 16) // End marker (length overflow, its value bits are not needed)
			return !r.Error;
		u32 v = 1;
		for (u32 b = 1; b < bits; b++)
			v = (v << 1) | (r.Bit() ? 1 : 0);
		if (!CompressCopyMatch(out, offset, v + 1))
			return false;
	}
	return false;
}

/// Compress one Bitbuster 2 block (without its size)
inline void Bitbuster2_CompressBlock(const std::vector<u8>& data, std::vector<u8>& block)
{
	std::vector<u32> len, off;
	Bitbuster_Parse(data, len, off);
	u32 n = (u32)data.size();
	CompressBitWriter w(block);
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
		Bitbuster_WriteOffset(w, off[i]);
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
const u32 BITBUSTER2_BLOCK_INPUT = 32 * 1024;

/// Compress data with Bitbuster 2: one block if its packed size fits in 64 KB, else blocks of 32 KB of input (up to 255 blocks).
/// Blocks are packed independently: matches never cross a block boundary.
inline bool Bitbuster2_Compress(const std::vector<u8>& data, std::vector<u8>& out)
{
	std::vector<std::vector<u8>> blocks(1);
	Bitbuster2_CompressBlock(data, blocks[0]);
	if (blocks[0].size() > 0xFFFF)
	{
		blocks.clear();
		for (size_t pos = 0; pos < data.size(); pos += BITBUSTER2_BLOCK_INPUT)
		{
			size_t end = std::min(pos + BITBUSTER2_BLOCK_INPUT, data.size());
			blocks.emplace_back();
			Bitbuster2_CompressBlock(std::vector<u8>(data.begin() + pos, data.begin() + end), blocks.back());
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

/// Uncompress Bitbuster 2 data (all blocks)
inline bool Bitbuster2_Uncompress(const std::vector<u8>& in, std::vector<u8>& out)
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
		CompressBitReader r(in, pos + 2);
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
			u32 offset = Bitbuster_ReadOffset(r);
			if (!CompressCopyMatch(out, offset, v + 1))
				return false;
		}
		if (r.Error)
			return false;
		pos = next;
	}
	return true;
}

//=============================================================================
// ZX0 (v2 format)
//=============================================================================
// Optimal compressor algorithm by Einar Saukas (BSD-3-Clause, see top of file).

class ZX0Encoder
{
public:
	bool Compress(const std::vector<u8>& in, std::vector<u8>& out, u32 offsetLimit)
	{
		if (in.empty())
			return false;
		Block* optimal = Optimize(in, offsetLimit);
		Write(optimal, in, out);
		return true;
	}

private:
	static const i32 INITIAL_OFFSET = 1;

	struct Block
	{
		i32    Bits = 0, Index = 0, Offset = 0;
		Block* Chain = NULL;
		Block* Ghost = NULL;
		i32    References = 0;
	};

	std::vector<std::unique_ptr<Block[]>> Pool;
	u32    PoolUsed = 0;
	Block* GhostRoot = NULL;

	// Output state
	std::vector<u8>* Out = NULL;
	size_t BitIndex = 0;
	u8     BitMask = 0;
	bool   Backtrack = true;

	Block* Allocate(i32 bits, i32 index, i32 offset, Block* chain)
	{
		Block* ptr;
		if (GhostRoot)
		{
			ptr = GhostRoot;
			GhostRoot = ptr->Ghost;
			if (ptr->Chain && !--ptr->Chain->References)
			{
				ptr->Chain->Ghost = GhostRoot;
				GhostRoot = ptr->Chain;
			}
		}
		else
		{
			const u32 POOL_SIZE = 65536;
			if (Pool.empty() || (PoolUsed == POOL_SIZE))
			{
				Pool.push_back(std::unique_ptr<Block[]>(new Block[POOL_SIZE]));
				PoolUsed = 0;
			}
			ptr = &Pool.back()[PoolUsed++];
		}
		ptr->Bits = bits;
		ptr->Index = index;
		ptr->Offset = offset;
		if (chain)
			chain->References++;
		ptr->Chain = chain;
		ptr->References = 0;
		return ptr;
	}

	void Assign(Block** ptr, Block* chain)
	{
		chain->References++;
		if (*ptr && !--(*ptr)->References)
		{
			(*ptr)->Ghost = GhostRoot;
			GhostRoot = *ptr;
		}
		*ptr = chain;
	}

	static i32 OffsetCeiling(i32 index, i32 offsetLimit)
	{
		return (index > offsetLimit) ? offsetLimit : (index < INITIAL_OFFSET) ? INITIAL_OFFSET : index;
	}

	static i32 EliasGammaBits(i32 value) { return (i32)CompressGammaBits((u32)value); }

	Block* Optimize(const std::vector<u8>& data, u32 offsetLimit)
	{
		i32 size = (i32)data.size();
		i32 maxOffset = OffsetCeiling(size - 1, (i32)offsetLimit);
		std::vector<Block*> lastLiteral(maxOffset + 1, NULL);
		std::vector<Block*> lastMatch(maxOffset + 1, NULL);
		std::vector<Block*> optimal(size, NULL);
		std::vector<i32> matchLength(maxOffset + 1, 0);
		std::vector<i32> bestLength(size + 1, 0);
		if (size > 2)
			bestLength[2] = 2;

		// Start with fake block
		Assign(&lastMatch[INITIAL_OFFSET], Allocate(-1, -1, INITIAL_OFFSET, NULL));

		for (i32 index = 0; index < size; index++)
		{
			i32 bestLengthSize = 2;
			maxOffset = OffsetCeiling(index, (i32)offsetLimit);
			for (i32 offset = 1; offset <= maxOffset; offset++)
			{
				if ((index != 0) && (index >= offset) && (data[index] == data[index - offset]))
				{
					// Copy from last offset
					if (lastLiteral[offset])
					{
						i32 length = index - lastLiteral[offset]->Index;
						i32 bits = lastLiteral[offset]->Bits + 1 + EliasGammaBits(length);
						Assign(&lastMatch[offset], Allocate(bits, index, offset, lastLiteral[offset]));
						if (!optimal[index] || (optimal[index]->Bits > bits))
							Assign(&optimal[index], lastMatch[offset]);
					}
					// Copy from new offset
					if (++matchLength[offset] > 1)
					{
						if (bestLengthSize < matchLength[offset])
						{
							i32 bits = optimal[index - bestLength[bestLengthSize]]->Bits + EliasGammaBits(bestLength[bestLengthSize] - 1);
							do
							{
								bestLengthSize++;
								i32 bits2 = optimal[index - bestLengthSize]->Bits + EliasGammaBits(bestLengthSize - 1);
								if (bits2 <= bits)
								{
									bestLength[bestLengthSize] = bestLengthSize;
									bits = bits2;
								}
								else
									bestLength[bestLengthSize] = bestLength[bestLengthSize - 1];
							} while (bestLengthSize < matchLength[offset]);
						}
						i32 length = bestLength[matchLength[offset]];
						i32 bits = optimal[index - length]->Bits + 8 + EliasGammaBits((offset - 1) / 128 + 1) + EliasGammaBits(length - 1);
						if (!lastMatch[offset] || (lastMatch[offset]->Index != index) || (lastMatch[offset]->Bits > bits))
						{
							Assign(&lastMatch[offset], Allocate(bits, index, offset, optimal[index - length]));
							if (!optimal[index] || (optimal[index]->Bits > bits))
								Assign(&optimal[index], lastMatch[offset]);
						}
					}
				}
				else
				{
					// Copy literals
					matchLength[offset] = 0;
					if (lastMatch[offset])
					{
						i32 length = index - lastMatch[offset]->Index;
						i32 bits = lastMatch[offset]->Bits + 1 + EliasGammaBits(length) + length * 8;
						Assign(&lastLiteral[offset], Allocate(bits, index, 0, lastMatch[offset]));
						if (!optimal[index] || (optimal[index]->Bits > bits))
							Assign(&optimal[index], lastLiteral[offset]);
					}
				}
			}
		}
		return optimal[size - 1];
	}

	void WriteByte(u8 value) { Out->push_back(value); }

	void WriteBit(bool value)
	{
		if (Backtrack)
		{
			if (value)
				Out->back() |= 1;
			Backtrack = false;
		}
		else
		{
			if (!BitMask)
			{
				BitMask = 128;
				BitIndex = Out->size();
				WriteByte(0);
			}
			if (value)
				(*Out)[BitIndex] |= BitMask;
			BitMask >>= 1;
		}
	}

	void WriteEliasGamma(i32 value, bool bInvert)
	{
		i32 i;
		for (i = 2; i <= value; i <<= 1) {}
		i >>= 1;
		while (i >>= 1)
		{
			WriteBit(0);
			WriteBit(bInvert ? !(value & i) : ((value & i) != 0));
		}
		WriteBit(1);
	}

	void Write(Block* optimal, const std::vector<u8>& data, std::vector<u8>& out)
	{
		Out = &out;
		BitMask = 0;
		Backtrack = true;

		// Un-reverse optimal sequence
		Block* next = NULL;
		while (optimal)
		{
			Block* prev = optimal->Chain;
			optimal->Chain = next;
			next = optimal;
			optimal = prev;
		}

		i32 lastOffset = INITIAL_OFFSET;
		i32 inputIndex = 0;
		Block* prev = next;
		for (optimal = next->Chain; optimal; prev = optimal, optimal = optimal->Chain)
		{
			i32 length = optimal->Index - prev->Index;
			if (!optimal->Offset)
			{
				// Copy literals
				WriteBit(0);
				WriteEliasGamma(length, false);
				for (i32 i = 0; i < length; i++)
					WriteByte(data[inputIndex++]);
			}
			else if (optimal->Offset == lastOffset)
			{
				// Copy from last offset
				WriteBit(0);
				WriteEliasGamma(length, false);
				inputIndex += length;
			}
			else
			{
				// Copy from new offset
				WriteBit(1);
				WriteEliasGamma((optimal->Offset - 1) / 128 + 1, true);
				WriteByte((u8)((127 - (optimal->Offset - 1) % 128) << 1));
				Backtrack = true;
				WriteEliasGamma(length - 1, false);
				inputIndex += length;
				lastOffset = optimal->Offset;
			}
		}

		// End marker
		WriteBit(1);
		WriteEliasGamma(256, true);
	}
};

/// Compress data with ZX0
inline bool ZX0_Compress(const std::vector<u8>& data, std::vector<u8>& out, bool bQuick)
{
	ZX0Encoder enc;
	return enc.Compress(data, out, bQuick ? 2176 : 32640);
}

/// Uncompress ZX0 data (mirror of ZX0_UnpackToRAM)
inline bool ZX0_Uncompress(const std::vector<u8>& in, std::vector<u8>& out)
{
	CompressBitReader r(in, 0);
	bool backtrack = false;
	u8 lastByte = 0;
	auto bit = [&]() -> bool
	{
		if (backtrack)
		{
			backtrack = false;
			return (lastByte & 1) != 0;
		}
		return r.Bit();
	};
	auto elias = [&](bool bInvert) -> u32
	{
		u32 value = 1;
		while (!bit() && !r.Error && (value <= 0xFFFF))
			value = (value << 1) | ((bit() ? 1 : 0) ^ (bInvert ? 1 : 0));
		return value;
	};

	u32 lastOffset = 1;
	while (!r.Error)
	{
		// Literals
		u32 length = elias(false);
		for (u32 i = 0; i < length; i++)
			out.push_back(r.Byte());
		bool bNewOffset = bit();
		if (!bNewOffset)
		{
			// Copy from last offset
			length = elias(false);
			if (!CompressCopyMatch(out, lastOffset, length))
				return false;
			bNewOffset = bit();
			if (!bNewOffset)
				continue;
		}
		// Copy from new offset (loop while a new offset follows)
		while (bNewOffset && !r.Error)
		{
			u32 msb = elias(true);
			if (msb == 256)
				return !r.Error; // End marker
			lastByte = r.Byte();
			lastOffset = msb * 128 - (lastByte >> 1);
			backtrack = true;
			length = elias(false) + 1;
			if (!CompressCopyMatch(out, lastOffset, length))
				return false;
			bNewOffset = bit();
		}
	}
	return false;
}

//=============================================================================
// LZ48
//=============================================================================
// First byte is a literal, then sequences: token (literal count << 4 | match
// length-3), [extra literal count], literals, [extra match length], offset-1.
// Count 15 is extended by bytes added until one is not 255. Offset 1 to 255;
// offset byte 0xFF is the end marker.

/// Size of the extra length bytes for a 4-bit counter value
inline u32 LZ48_ExtraBytes(u32 value) { return (value >= 15) ? 1 + (value - 15) / 255 : 0; }

/// Write the extra length bytes
inline void LZ48_WriteExtra(std::vector<u8>& out, u32 value)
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

/// Compress data with LZ48 (optimal parsing)
inline bool LZ48_Compress(const std::vector<u8>& data, std::vector<u8>& out)
{
	if (data.empty())
		return false;
	u32 n = (u32)data.size();
	const u32 INF = 0xFFFFFFFF;
	CompressMatches m;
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
			u32 c = LZ48_ExtraBytes(l - 3) + 1 + S[i + l];
			if (c < B[i])
			{
				B[i] = c;
				BLen[i] = l;
			}
		};
		// All lengths up to the limit, then only the longest match
		for (u32 l = 3; (l <= maxLen) && (l <= COMPRESS_PARSE_LENGTHS); l++)
			test(l);
		if (maxLen > COMPRESS_PARSE_LENGTHS)
			test(maxLen);
		nextMatch[i] = (B[i] != INF) ? i : nextMatch[i + 1];
		// Sequence at i: literals up to a match position
		for (u32 k = nextMatch[i]; ; k = nextMatch[k + 1])
		{
			u32 lit = k - i;
			u32 base = 1 + lit + LZ48_ExtraBytes(lit);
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
		LZ48_WriteExtra(out, lit);
		out.insert(out.end(), data.begin() + i, data.begin() + k);
		if (k == n)
		{
			out.push_back(0xFF); // End marker
			break;
		}
		LZ48_WriteExtra(out, mlen - 3);
		out.push_back((u8)(m.Pos[k].LongOff - 1));
		i = k + mlen;
	}
	return true;
}

/// Uncompress LZ48 data (mirror of LZ48_UnpackToRAM)
inline bool LZ48_Uncompress(const std::vector<u8>& in, std::vector<u8>& out)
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
		if (!CompressCopyMatch(out, offset, mlen))
			return false;
	}
}

//=============================================================================
// Packer interface
//=============================================================================

/// Generic compressor interface.
/// Each compressor is a Packer subclass that holds its own options, so that
/// tools can use any of them in the same way.
class Packer
{
public:
	virtual ~Packer() {}

	//-------------------------------------------------------------------------
	// Description

	/// Get the compressor identifier
	virtual Compressor GetId() const = 0;
	/// Get the command line name
	virtual const c8* GetName() const = 0;
	/// Get the description
	virtual const c8* GetDesc() const = 0;
	/// Get the MSXgl engine unpack function(s)
	virtual const c8* GetUnpacker() const = 0;

	//-------------------------------------------------------------------------
	// Options

	/// Get the compressor command line options (with their help section)
	virtual CLIEntries GetOptions() { return CLIEntries(); }
	/// Check the options consistency. Return an error message (empty if options are valid).
	virtual std::string CheckOptions() const { return ""; }
	/// Get the data format information of the last packed data (to be written in the file header)
	virtual void GetInfo(std::vector<std::string>& info) const {}

	//-------------------------------------------------------------------------
	// Compression

	/// Pack data. Return false if the data can't be packed.
	bool Pack(const std::vector<u8>& in, std::vector<u8>& out)
	{
		out.clear();
		if (OnPack(in, out))
			return true;
		if (in.empty()) // Some formats can't represent empty data: give the reason of the failure
			printf("Error: %s can't pack empty data!\n", GetDesc());
		return false;
	}

	/// Unpack data (PC version of the MSXgl engine unpacker). Return false if the data is invalid.
	bool Unpack(const std::vector<u8>& in, std::vector<u8>& out) const
	{
		out.clear();
		return OnUnpack(in, out);
	}

	/// Pack data and check that the engine unpacker gives back the input data
	bool PackChecked(const std::vector<u8>& in, std::vector<u8>& out)
	{
		if (!Pack(in, out))
			return false;
		std::vector<u8> check;
		return Unpack(out, check) && (check == in);
	}

	/// Get the packed size of the data (0 if the data can't be packed)
	u32 GetSize(const std::vector<u8>& in)
	{
		std::vector<u8> out;
		return Pack(in, out) ? (u32)out.size() : 0;
	}

protected:
	virtual bool OnPack(const std::vector<u8>& in, std::vector<u8>& out) = 0;
	virtual bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const = 0;

};

//-----------------------------------------------------------------------------
/// RLEp packer
class PackerRLEp : public Packer
{
public:
	u8   Default        = 0;     ///< Value repeated by type 0 chunks
	bool DefaultAuto    = false; ///< Search the default value that gives the smallest data
	bool IncludeDefault = false; ///< Write the default value as first byte (engine: COMPRESS_USE_RLEP_DEFAULT)
	bool ZeroTerminator = true;  ///< Write a 0 terminator (engine: COMPRESS_USE_RLEP_FIXSIZE = FALSE)

	Compressor GetId() const override { return COMPRESS_RLEp; }
	const c8* GetName() const override { return "rlep"; }
	const c8* GetDesc() const override { return "RLEp (pattern based run-length encoding)"; }
	const c8* GetUnpacker() const override { return "RLEp_UnpackToRAM"; }

	CLIEntries GetOptions() override
	{
		return {
			CLIGroup("RLEp options:"),
			{ "--def",     "auto|X", "Default value for type 0 chunk (default: 0)", Call([this](CLIArgs& a)
				{
					DefaultAuto = StrEqual(a.Peek().c_str(), "auto");
					if (DefaultAuto)
						a.Str();
					else
						a.Read(Default);
				}) },
			{ "--incdef",  "", "Include default value (as first data)", Flag(IncludeDefault) },
			{ "--inczero", "", ZeroTerminator ? "Include 0 terminator (as last data; default)" : "Include 0 terminator (as last data)", Flag(ZeroTerminator, true) },
			{ "--nozero",  "", ZeroTerminator ? "Don't include 0 terminator" : "Don't include 0 terminator (default)", Flag(ZeroTerminator, false) },
		};
	}

	std::string CheckOptions() const override
	{
		if (!IncludeDefault && (DefaultAuto || (Default != 0)))
			return "RLEp default value other than 0 requires --incdef (the unpacker reads it from the data)";
		return "";
	}

	void GetInfo(std::vector<std::string>& info) const override
	{
		if (IncludeDefault)
			info.push_back(Format("Default value: %i (first byte)", m_DefaultUsed));
		info.push_back(ZeroTerminator ? "Zero terminator: yes" : "Zero terminator: no (COMPRESS_USE_RLEP_FIXSIZE)");
	}

protected:
	u8 m_DefaultUsed = 0; ///< Default value used by the last packing

	bool OnPack(const std::vector<u8>& in, std::vector<u8>& out) override
	{
		return RLEp_Compress(in, out, Default, DefaultAuto, IncludeDefault, ZeroTerminator, &m_DefaultUsed);
	}
	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override
	{
		return RLEp_Uncompress(in, out, IncludeDefault, ZeroTerminator);
	}
};

//-----------------------------------------------------------------------------
/// Pletter packer
class PackerPletter : public Packer
{
public:
	bool IncludeSize = false; ///< Write the unpacked size as first 2 bytes (engine: PLETTER_LENGTHINDATA)

	Compressor GetId() const override { return COMPRESS_Pletter; }
	const c8* GetName() const override { return "pletter"; }
	const c8* GetDesc() const override { return "Pletter v0.5c1 by XL2S Entertainment"; }
	const c8* GetUnpacker() const override { return "Pletter_UnpackToRAM/VRAM"; }

	CLIEntries GetOptions() override
	{
		return {
			CLIGroup("Pletter options:"),
			{ "--incsize", "", "Include unpacked size (as first 2 bytes)", Flag(IncludeSize) },
		};
	}

	void GetInfo(std::vector<std::string>& info) const override
	{
		if (IncludeSize)
			info.push_back("Unpacked size: first 2 bytes (PLETTER_LENGTHINDATA)");
	}

protected:
	bool OnPack(const std::vector<u8>& in, std::vector<u8>& out) override { return Pletter_Compress(in, out, IncludeSize); }
	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override { return Pletter_Uncompress(in, out, IncludeSize); }
};

//-----------------------------------------------------------------------------
/// Bitbuster v1.2 packer
class PackerBitbuster : public Packer
{
public:
	Compressor GetId() const override { return COMPRESS_Bitbuster; }
	const c8* GetName() const override { return "bitbuster"; }
	const c8* GetDesc() const override { return "Bitbuster v1.2 by Team Bomba"; }
	const c8* GetUnpacker() const override { return "Bitbuster_UnpackToRAM/VRAM"; }

protected:
	bool OnPack(const std::vector<u8>& in, std::vector<u8>& out) override { return Bitbuster_Compress(in, out); }
	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override { return Bitbuster_Uncompress(in, out); }
};

//-----------------------------------------------------------------------------
/// Bitbuster 2 packer
class PackerBitbuster2 : public Packer
{
public:
	Compressor GetId() const override { return COMPRESS_Bitbuster2; }
	const c8* GetName() const override { return "bitbuster2"; }
	const c8* GetDesc() const override { return "Bitbuster 2 by Arjan Bakker"; }
	const c8* GetUnpacker() const override { return "Bitbuster2_UnpackToRAM"; }

protected:
	bool OnPack(const std::vector<u8>& in, std::vector<u8>& out) override { return Bitbuster2_Compress(in, out); }
	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override { return Bitbuster2_Uncompress(in, out); }
};

//-----------------------------------------------------------------------------
/// ZX0 packer
class PackerZX0 : public Packer
{
public:
	bool Quick = false; ///< Limit offsets to 2176 bytes (faster compression, bigger data)

	Compressor GetId() const override { return COMPRESS_ZX0; }
	const c8* GetName() const override { return "zx0"; }
	const c8* GetDesc() const override { return "ZX0 by Einar Saukas & Urusergi"; }
	const c8* GetUnpacker() const override { return "ZX0_UnpackToRAM"; }

	CLIEntries GetOptions() override
	{
		return {
			CLIGroup("ZX0 options:"),
			{ "--quick", "", "Limit offsets to 2176 bytes (faster compression, bigger data)", Flag(Quick) },
		};
	}

protected:
	bool OnPack(const std::vector<u8>& in, std::vector<u8>& out) override { return ZX0_Compress(in, out, Quick); }
	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override { return ZX0_Uncompress(in, out); }
};

//-----------------------------------------------------------------------------
/// LZ48 packer
class PackerLZ48 : public Packer
{
public:
	Compressor GetId() const override { return COMPRESS_LZ48; }
	const c8* GetName() const override { return "lz48"; }
	const c8* GetDesc() const override { return "LZ48 by Roudoudou"; }
	const c8* GetUnpacker() const override { return "LZ48_UnpackToRAM"; }

protected:
	bool OnPack(const std::vector<u8>& in, std::vector<u8>& out) override { return LZ48_Compress(in, out); }
	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override { return LZ48_Uncompress(in, out); }
};

//=============================================================================
// Packers list
//=============================================================================

/// Create a new packer with default options (NULL if the compressor is not a generic one)
inline std::unique_ptr<Packer> CreatePacker(Compressor comp)
{
	switch (comp)
	{
	case COMPRESS_RLEp:       return std::unique_ptr<Packer>(new PackerRLEp);
	case COMPRESS_Pletter:    return std::unique_ptr<Packer>(new PackerPletter);
	case COMPRESS_Bitbuster:  return std::unique_ptr<Packer>(new PackerBitbuster);
	case COMPRESS_Bitbuster2: return std::unique_ptr<Packer>(new PackerBitbuster2);
	case COMPRESS_ZX0:        return std::unique_ptr<Packer>(new PackerZX0);
	case COMPRESS_LZ48:       return std::unique_ptr<Packer>(new PackerLZ48);
	default:                  return NULL;
	}
}

/// Get the tool packers: one instance per generic compressor, which options are set from the command line
inline const std::vector<std::unique_ptr<Packer>>& GetPackers()
{
	static std::vector<std::unique_ptr<Packer>> list;
	if (list.empty())
		for (Compressor comp : { COMPRESS_RLEp, COMPRESS_Pletter, COMPRESS_Bitbuster, COMPRESS_Bitbuster2, COMPRESS_ZX0, COMPRESS_LZ48 })
			list.push_back(CreatePacker(comp));
	return list;
}

/// Get the tool packer of a compressor (NULL if not a generic compressor)
inline Packer* GetPacker(Compressor comp)
{
	for (const std::unique_ptr<Packer>& p : GetPackers())
		if (p->GetId() == comp)
			return p.get();
	return NULL;
}

/// Find the tool packer from its command line name (NULL if not found)
inline Packer* FindPacker(const std::string& name)
{
	for (const std::unique_ptr<Packer>& p : GetPackers())
		if (StrEqual(p->GetName(), name.c_str()))
			return p.get();
	return NULL;
}

/// Check if a compressor is a generic one (handled by a Packer)
inline bool IsGenericCompressor(Compressor comp) { return GetPacker(comp) != NULL; }

/// Get the command line options of all the tool packers
inline CLIEntries GetPackersOptions()
{
	CLIEntries entries;
	for (const std::unique_ptr<Packer>& p : GetPackers())
	{
		CLIEntries opt = p->GetOptions();
		entries.insert(entries.end(), opt.begin(), opt.end());
	}
	return entries;
}

} // namespace MSX
