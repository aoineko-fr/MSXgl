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
// ZX0 packer (v2 format)
//
// ZX0 by Einar Saukas (compressor algorithm), under BSD-3-Clause license:
//  Copyright (c) 2021, Einar Saukas. All rights reserved.
//  Redistribution and use in source and binary forms, with or without
//  modification, are permitted provided that the following conditions are met:
//  * Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
//  * Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//  * The name of its author may not be used to endorse or promote products
//    derived from this software without specific prior written permission.
//  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
//  AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
//  IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
//  ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
//  LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
//  CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
//  SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
//  INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
//  CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
//  ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
//  POSSIBILITY OF SUCH DAMAGE.
//_____________________________________________________________________________
#pragma once

#include "MSXtk_Packer.h"

namespace MSX {

class MSXtk_Packer_ZX0 : public MSXtk_Packer
{
public:
	bool Quick = false; ///< Limit offsets to 2176 bytes (faster compression, bigger data)

	Compressor GetId() const override { return COMPRESS_ZX0; }
	const c8* GetName() const override { return "zx0"; }
	const c8* GetDesc() const override { return "ZX0 by Einar Saukas & Urusergi"; }
	const c8* GetUnpacker() const override { return "ZX0_UnpackToRAM/VRAM"; }

	CLIEntries GetOptions() override
	{
		return {
			CLIGroup("ZX0 options:"),
			{ "--quick", "", "Limit offsets to 2176 bytes (faster compression, bigger data)", Flag(Quick) },
		};
	}

protected:
	class Encoder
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

		static i32 EliasGammaBits(i32 value) { return (i32)GammaBits((u32)value); }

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

	bool OnPack(const std::vector<u8>& in, std::vector<u8>& out) override
	{
		Encoder enc;
		return enc.Compress(in, out, Quick ? 2176 : 32640);
	}

	/// Mirror of ZX0_UnpackToRAM
	bool OnUnpack(const std::vector<u8>& in, std::vector<u8>& out) const override
	{
		BitReader r(in, 0);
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
				if (!CopyMatch(out, lastOffset, length))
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
				if (!CopyMatch(out, lastOffset, length))
					return false;
				bNewOffset = bit();
			}
		}
		return false;
	}
};

} // namespace MSX
