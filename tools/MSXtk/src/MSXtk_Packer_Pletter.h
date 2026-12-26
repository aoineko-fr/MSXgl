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
// Pletter v0.5c1 packer
//
// Original compressor algorithm by XL2S Entertainment, ported without global data.
//_____________________________________________________________________________
#pragma once

#include "MSXtk_Packer.h"

namespace MSX {

class MSXtk_Packer_Pletter : public MSXtk_Packer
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
	class Encoder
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

		static void AddVar(BitWriter& w, u32 i)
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
			BitWriter w(out);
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

	bool OnPack(const std::vector<u8>& in, std::vector<u8>& out) override
	{
		Encoder enc;
		return enc.Compress(in, out, IncludeSize);
	}

	/// Mirror of Pletter_UnpackToRAM
	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override
	{
		BitReader r(in, IncludeSize ? 2 : 0);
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
			if (!CopyMatch(out, offset, len))
				return false;
		}
		return false;
	}
};

} // namespace MSX
