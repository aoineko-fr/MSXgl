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
// RLEp packer
//
// Chunk header: TTCCCCCC
//  T: Type (0: default value, 1: 1 byte repeated, 2: 2-value mask, 3: raw data)
//  C: Count-1 (1 to 64 bytes), or 6-bit mask for type 2
// Type 2 is followed by 2 values [V0][V1] and gives 6 bytes: from bit 5 to bit 0,
// each bit selects V0 (0) or V1 (1).
// Header 0x00 (type 0, count 1) is the terminator, so it is never used as a chunk
// when ZeroTerminator is set.
//_____________________________________________________________________________
#pragma once

#include "MSXtk_Packer.h"

namespace MSX {

class MSXtk_Packer_RLEp : public MSXtk_Packer
{
public:
	u8   Default        = 0;     ///< Value repeated by type 0 chunks
	bool DefaultAuto    = false; ///< Search the default value that gives the smallest data
	bool IncludeDefault = true;  ///< Write the default value as first byte (engine: COMPRESS_USE_RLEP_DEFAULT)
	bool ZeroTerminator = true;  ///< Write a 0 terminator (engine: COMPRESS_USE_RLEP_FIXSIZE = FALSE)

	Compressor GetId() const override { return COMPRESS_RLEp; }
	const c8* GetName() const override { return "rlep"; }
	const c8* GetDesc() const override { return "RLEp (pattern based run-length encoding)"; }
	const c8* GetUnpacker() const override { return "RLEp_UnpackToRAM/VRAM"; }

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
			{ "--incdef",  "", "Include default value (as first data; default)", Flag(IncludeDefault, true) },
			{ "--nodef",   "", "Don't include default value (0 is used)", Flag(IncludeDefault, false) },
			{ "--inczero", "", "Include 0 terminator (as last data; default)", Flag(ZeroTerminator, true) },
			{ "--nozero",  "", "Don't include 0 terminator", Flag(ZeroTerminator, false) },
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
		info.push_back(IncludeDefault ? Format("Default value: %i (first byte)", m_DefaultUsed) : "Default value: 0 (COMPRESS_USE_RLEP_DEFAULT = FALSE)");
		info.push_back(ZeroTerminator ? "Zero terminator: yes" : "Zero terminator: no (COMPRESS_USE_RLEP_FIXSIZE)");
	}

protected:
	u8 m_DefaultUsed = 0; ///< Default value used by the last packing

	/// Get the type 2 mask of the 6 bytes at i (-1 if they don't use only 2 values)
	static i32 GetMask(const std::vector<u8>& data, u32 i, u8& v1)
	{
		if (i + 6 > data.size())
			return -1;
		u8 v0 = data[i];
		v1 = v0;
		i32 mask = 0;
		for (u32 k = 1; k < 6; k++)
		{
			u8 v = data[i + k];
			if ((v != v0) && (v1 == v0))
				v1 = v;
			if ((v != v0) && (v != v1))
				return -1;
			mask = (mask << 1) | (v != v0);
		}
		return (v1 != v0) ? mask : -1; // A single value is better coded with type 1
	}

	/// Optimal parsing for a given default value; return the packed size
	static u32 Parse(const std::vector<u8>& data, u8 def, bool bZeroTerm, std::vector<u8>* out)
	{
		u32 n = (u32)data.size();
		std::vector<u32> run, cost(n + 1, 0), type(n + 1, 0), count(n + 1, 0);
		GetRuns(data, run);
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
			// Type 2: 6 bytes from 2 values
			u8 v1;
			if ((GetMask(data, i, v1) >= 0) && (3 + cost[i + 6] < best)) { best = 3 + cost[i + 6]; bt = 2; bc = 6; }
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
			for (u32 i = 0; i < n; i += count[i])
			{
				if (type[i] == 2)
				{
					u8 v1;
					out->push_back((u8)(0x80 | GetMask(data, i, v1)));
					out->push_back(data[i]);
					out->push_back(v1);
					continue;
				}
				out->push_back((u8)((type[i] << 6) | (count[i] - 1)));
				if (type[i] == 1)
					out->push_back(data[i]);
				else if (type[i] == 3)
					out->insert(out->end(), data.begin() + i, data.begin() + i + count[i]);
			}
		}
		return cost[0];
	}

	bool OnPack(const std::vector<u8>& data, std::vector<u8>& out) override
	{
		u8 def = Default;
		if (DefaultAuto && !data.empty())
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
			std::vector<u32> cand = { Default };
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
				u32 size = Parse(data, (u8)v, ZeroTerminator, NULL);
				if (size < bestSize)
				{
					bestSize = size;
					def = (u8)v;
				}
			}
		}

		if (IncludeDefault)
			out.push_back(def);
		Parse(data, def, ZeroTerminator, &out);
		if (ZeroTerminator)
			out.push_back(0);
		m_DefaultUsed = def;
		return true;
	}

	/// Mirror of RLEp_UnpackToRAM. Without terminator, the whole input is unpacked.
	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override
	{
		size_t pos = 0;
		u8 def = 0;
		if (IncludeDefault)
		{
			if (in.empty())
				return false;
			def = in[pos++];
		}
		while (true)
		{
			if (pos >= in.size())
				return !ZeroTerminator;
			if (ZeroTerminator && (in[pos] == 0))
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
				for (i32 b = 5; b >= 0; b--)
					out.push_back(in[pos + (((count - 1) >> b) & 1)]);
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
};

} // namespace MSX
