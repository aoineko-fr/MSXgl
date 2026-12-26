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
// Each compressor is a MSXtk_Packer subclass (MSXtk_Packer_<Name>.h) that
// produces exactly the data expected by the MSXgl engine unpacker, and has a
// PC decoder that mirrors this unpacker (used to check the compressed data).
//
//  Compressor   Engine unpacker              Format
//  ----------   --------------------------   ------------------------------------
//  RLEp         RLEp_UnpackToRAM/VRAM        [default] chunks [0 terminator]
//  RLE0         RLE0_UnpackToRAM/VRAM        zero runs and raw chunks + 0 terminator
//  RLE4         RLE4_UnpackToRAM/VRAM        4-bit runs + 0 terminator
//  RLE8         RLE8_UnpackToRAM/VRAM        8-bit runs + 0 terminator
//  RLEb         RLEb_UnpackToRAM/VRAM        bit runs + 0,0 terminator
//  Pletter      Pletter_UnpackToRAM/VRAM     [unpacked size (2 bytes)] bitstream
//  Bitbuster    Bitbuster_UnpackToRAM/VRAM   unpacked size (4 bytes) + bitstream
//  Bitbuster2   Bitbuster2_UnpackToRAM/VRAM  block count (1 byte) + block size (2 bytes) + bitstream
//  ZX0          ZX0_UnpackToRAM/VRAM         bitstream (ZX0 v2 format)
//  LZ48         LZ48_UnpackToRAM/VRAM        first byte + LZ4-like sequences
//
// All compressors except Pletter (original algorithm) do an optimal parsing.
//
// Usage:
//	std::unique_ptr<MSX::MSXtk_Packer> packer = MSX::CreatePacker(MSX::COMPRESS_ZX0);
//	std::vector<u8> packed;
//	if (packer->PackChecked(data, packed))
//		...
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
// Packer interface
//=============================================================================

/// Generic compressor interface.
/// Each compressor is a MSXtk_Packer subclass that holds its own options, so that
/// tools can use any of them in the same way.
class MSXtk_Packer
{
public:
	virtual ~MSXtk_Packer() {}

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

	//-------------------------------------------------------------------------
	// Common helpers

	/// Bit stream writer: bits are packed MSB first in a byte reserved in the
	/// output when the first of its 8 bits is written (Z80 "add a,a" readers).
	struct BitWriter
	{
		std::vector<u8>& Out;
		size_t BitPos = 0;
		u8     Mask = 0;

		BitWriter(std::vector<u8>& out) : Out(out) {}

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
	struct BitReader
	{
		const std::vector<u8>& In;
		size_t Pos;
		u8     A = 0x80;
		bool   Error = false;

		BitReader(const std::vector<u8>& in, size_t pos) : In(in), Pos(pos) {}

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
	static u32 GammaBits(u32 value)
	{
		u32 bits = 1;
		while (value >>= 1)
			bits += 2;
		return bits;
	}

	/// Copy a match from the already unpacked data (overlap allowed, byte per byte like LDIR)
	static bool CopyMatch(std::vector<u8>& out, u32 offset, u32 length)
	{
		if ((offset == 0) || (offset > out.size()))
			return false;
		size_t src = out.size() - offset;
		for (u32 i = 0; i < length; i++)
			out.push_back(out[src + i]);
		return true;
	}

	/// Length of the run of identical values starting at each position
	static void GetRuns(const std::vector<u8>& data, std::vector<u32>& run)
	{
		u32 n = (u32)data.size();
		run.assign(n + 1, 0);
		for (i32 i = (i32)n - 1; i >= 0; i--)
			run[i] = ((u32)i + 1 < n && data[i + 1] == data[i]) ? run[i + 1] + 1 : 1;
	}

	/// Longest matches at each position for offsets from 1 to maxOffset.
	/// For each position, give the longest match among offsets <= shortLimit
	/// and the longest match among all offsets.
	struct Matches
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
	static const u32 PARSE_LENGTHS = 512;

protected:
	virtual bool OnPack(const std::vector<u8>& in, std::vector<u8>& out) = 0;
	virtual bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const = 0;
};

} // namespace MSX

//=============================================================================
// Packers
//=============================================================================

#include "MSXtk_Packer_RLEp.h"
#include "MSXtk_Packer_RLE0.h"
#include "MSXtk_Packer_RLE4.h"
#include "MSXtk_Packer_RLE8.h"
#include "MSXtk_Packer_RLEb.h"
#include "MSXtk_Packer_Pletter.h"
#include "MSXtk_Packer_Bitbuster.h"
#include "MSXtk_Packer_Bitbuster2.h"
#include "MSXtk_Packer_ZX0.h"
#include "MSXtk_Packer_LZ48.h"

namespace MSX {

//=============================================================================
// Packers list
//=============================================================================

/// Create a new packer with default options (NULL if the compressor is not a generic one)
inline std::unique_ptr<MSXtk_Packer> CreatePacker(Compressor comp)
{
	switch (comp)
	{
	case COMPRESS_RLEp:       return std::unique_ptr<MSXtk_Packer>(new MSXtk_Packer_RLEp);
	case COMPRESS_RLE0:       return std::unique_ptr<MSXtk_Packer>(new MSXtk_Packer_RLE0);
	case COMPRESS_RLE4:       return std::unique_ptr<MSXtk_Packer>(new MSXtk_Packer_RLE4);
	case COMPRESS_RLE8:       return std::unique_ptr<MSXtk_Packer>(new MSXtk_Packer_RLE8);
	case COMPRESS_RLEb:       return std::unique_ptr<MSXtk_Packer>(new MSXtk_Packer_RLEb);
	case COMPRESS_Pletter:    return std::unique_ptr<MSXtk_Packer>(new MSXtk_Packer_Pletter);
	case COMPRESS_Bitbuster:  return std::unique_ptr<MSXtk_Packer>(new MSXtk_Packer_Bitbuster);
	case COMPRESS_Bitbuster2: return std::unique_ptr<MSXtk_Packer>(new MSXtk_Packer_Bitbuster2);
	case COMPRESS_ZX0:        return std::unique_ptr<MSXtk_Packer>(new MSXtk_Packer_ZX0);
	case COMPRESS_LZ48:       return std::unique_ptr<MSXtk_Packer>(new MSXtk_Packer_LZ48);
	default:                  return NULL;
	}
}

/// Get the tool packers: one instance per generic compressor, which options are set from the command line
inline const std::vector<std::unique_ptr<MSXtk_Packer>>& GetPackers()
{
	static std::vector<std::unique_ptr<MSXtk_Packer>> list;
	if (list.empty())
		for (Compressor comp : { COMPRESS_RLEp, COMPRESS_RLE0, COMPRESS_RLE4, COMPRESS_RLE8, COMPRESS_RLEb, COMPRESS_Pletter, COMPRESS_Bitbuster, COMPRESS_Bitbuster2, COMPRESS_ZX0, COMPRESS_LZ48 })
			list.push_back(CreatePacker(comp));
	return list;
}

/// Get the tool packer of a compressor (NULL if not a generic compressor)
inline MSXtk_Packer* GetPacker(Compressor comp)
{
	for (const std::unique_ptr<MSXtk_Packer>& p : GetPackers())
		if (p->GetId() == comp)
			return p.get();
	return NULL;
}

/// Find the tool packer from its command line name (NULL if not found)
inline MSXtk_Packer* FindPacker(const std::string& name)
{
	for (const std::unique_ptr<MSXtk_Packer>& p : GetPackers())
		if (StrEqual(p->GetName(), name.c_str()))
			return p.get();
	return NULL;
}

/// Check if a compressor is a generic one (handled by a MSXtk_Packer)
inline bool IsGenericCompressor(Compressor comp) { return GetPacker(comp) != NULL; }

/// Get the command line options of all the tool packers
inline CLIEntries GetPackersOptions()
{
	CLIEntries entries;
	for (const std::unique_ptr<MSXtk_Packer>& p : GetPackers())
	{
		CLIEntries opt = p->GetOptions();
		entries.insert(entries.end(), opt.begin(), opt.end());
	}
	return entries;
}

} // namespace MSX
