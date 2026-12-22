//_____________________________________________________________________________
//   ▄ ▄  ▄▄▄ ▄▄ ▄ ▄                                                      
//  ██▀█ ▀█▄  ▀█▄▀ ▄  ▄█▄█ ▄▀██                                           
//  ██ █ ▄▄█▀ ██ █ ██ ██ █  ▀██                                           
//__________________________▀▀_________________________________________________
//
// by Guillaume "Aoineko" Blanchard (aoineko@free.fr)
// available on GitHub (https://github.com/aoineko-fr/MSXimg)
// under CC BY-SA license (https://creativecommons.org/licenses/by-sa/2.0/)

// std
#include <algorithm>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <array>
#include <assert.h>

// MSXi
#include "parser.h"
#include <cmath>
#include <cfloat>

//#############################################################################
//
// EXPORT GRAPHIC 1
// 
//#############################################################################

// GM1 chunk structure
struct ChunkGM1
{
	u8 Color0;
	u8 Color1 = 0xFF;
	u8 Pattern[8];

	bool IsPlain() { return Color1 == 0xFF;  }

	void InvertPattern()
	{
		for (i32 i = 0; i < 8; i++)
			Pattern[i] = ~Pattern[i];
	}

	void Invert()
	{
		assert(!IsPlain());
		u8 tmp = Color1;
		Color1 = Color0;
		Color0 = tmp;
		InvertPattern();
	}
};

// GM1 group structure
struct GroupGM1
{
	u8 Color0;
	u8 Color1 = 0xFF;
	std::vector<ChunkGM1> Chunks;

	bool IsPlain() { return Color1 == 0xFF; }

	bool Insert(ChunkGM1& chunk)
	{
		if (Chunks.size() >= 8)
			return false;

		if (!chunk.IsPlain() && !IsPlain()) // Chunk and group not plain
		{
			if ((chunk.Color0 != Color0) || (chunk.Color1 != Color1))
				return false;
		}
		else if (chunk.IsPlain() && IsPlain()) // Chunk and group plain
		{
			if (chunk.Color0 != Color0)
			{
				if (chunk.Color0 > Color0)
				{
					Color1 = chunk.Color0;
					chunk.InvertPattern();
				}
				else
				{
					Color1 = Color0;
					Color0 = chunk.Color0;
					for (u8 i = 0; i < Chunks.size(); i++)
						Chunks[i].InvertPattern();
				}
			}
		}
		else if (!chunk.IsPlain() && IsPlain()) // Chunk not plain and group plain
		{
			if (chunk.Color0 == Color0)
			{
				Color1 = chunk.Color1;
			}
			else if (chunk.Color1 == Color0)
			{
				Color0 = chunk.Color0;
				Color1 = chunk.Color1;
				for (u8 i = 0; i < Chunks.size(); i++)
					Chunks[i].InvertPattern();
			}
			else
				return false;
		}
		else if (chunk.IsPlain() && !IsPlain()) // Chunk plain and group not plain
		{
			if (chunk.Color0 == Color1)
			{
				chunk.InvertPattern();
			}
			else if (chunk.Color0 != Color0)
				return false;
		}

		Chunks.push_back(chunk);
		return true;
	}
};

//-----------------------------------------------------------------------------
// Get GM1 chunk ID
// Returns false if the image needs more than 32 color groups
bool GetChunkIdGM1(std::vector<GroupGM1>& group, ChunkGM1& chunk, ExportParameters* param, u8& id)
{
	// Force color0 to be smaller than color1
	if (chunk.Color0 > chunk.Color1)
		chunk.Invert();

	// Unique tiles: add the chunk to the last group (a new group is created if it is full or if the chunk colors don't match)
	if (param->bTilesUnique)
	{
		if (group.size() && group.back().Insert(chunk))
		{
			id = static_cast<u8>(((group.size() - 1) * 8) + group.back().Chunks.size() - 1);
			return true;
		}
	}
	else
	{
		for (u8 i = 0; i < group.size(); i++)
		{
			for (u8 j = 0; j < group[i].Chunks.size(); j++)
			{
				if (chunk.IsPlain() && group[i].Chunks[j].IsPlain() && (chunk.Color0 == group[i].Chunks[j].Color0)) // Don't check pattern
				{
					id = (i * 8) + j;
					return true;
				}

				if (memcmp(&group[i].Chunks[j], &chunk, sizeof(ChunkGM1)) == 0)
				{
					id = (i * 8) + j;
					return true;
				}
			}
		}

		// Check for matching color group
		for (u8 i = 0; i < group.size(); i++)
		{
			if (group[i].Chunks.size() == 8) // Is group full?
				continue;

			if (!chunk.IsPlain() && !group[i].IsPlain()) // Chunk and group not plain
			{
				if ((chunk.Color0 == group[i].Color0) && (chunk.Color1 == group[i].Color1))
				{
					group[i].Chunks.push_back(chunk);
					id = static_cast<u8>((i * 8) + group[i].Chunks.size() - 1);
					return true;
				}
			}
			else if (chunk.IsPlain() && group[i].IsPlain()) // Chunk and group plain
			{
				assert(chunk.Color0 != group[i].Color0);
				assert(group[i].Chunks.size() == 1);
				chunk.InvertPattern();
				group[i].Color1 = chunk.Color0;
				group[i].Chunks.push_back(chunk);
				id = static_cast<u8>((i * 8) + group[i].Chunks.size() - 1);
				return true;
			}
			else if (!chunk.IsPlain() && group[i].IsPlain()) // Chunk not plain and group plain
			{
				assert(group[i].Chunks.size() == 1);
				if (chunk.Color0 == group[i].Color0)
				{
					group[i].Color1 = chunk.Color1;
					group[i].Chunks.push_back(chunk);
					id = static_cast<u8>((i * 8) + group[i].Chunks.size() - 1);
					return true;
				}
				else if (chunk.Color1 == group[i].Color0)
				{
					group[i].Chunks[0].InvertPattern();
					group[i].Color0 = chunk.Color0;
					group[i].Color1 = chunk.Color1;
					group[i].Chunks.push_back(chunk);
					id = static_cast<u8>((i * 8) + group[i].Chunks.size() - 1);
					return true;
				}
			}
			else if (chunk.IsPlain() && !group[i].IsPlain())
			{
				if (chunk.Color0 == group[i].Color0)
				{
					group[i].Chunks.push_back(chunk);
					id = static_cast<u8>((i * 8) + group[i].Chunks.size() - 1);
					return true;
				}
				else if (chunk.Color0 == group[i].Color1)
				{
					chunk.InvertPattern();
					group[i].Chunks.push_back(chunk);
					id = static_cast<u8>((i * 8) + group[i].Chunks.size() - 1);
					return true;
				}
			}
		}
	}

	// Check for free group
	if (group.size() >= 32)
	{
		printf("Error: Image need more than 32 color groups (256 patterns)!\n");
		return false;
	}

	// Create new group
	GroupGM1 grp;
	grp.Color0 = chunk.Color0;
	grp.Color1 = chunk.Color1;
	grp.Chunks.push_back(chunk);
	group.push_back(grp);
	id = static_cast<u8>((group.size() - 1) * 8);
	return true;
}

//#############################################################################
//
// TILES COLORS (GM1, GM2 and GM2i)
//
//#############################################################################

//-----------------------------------------------------------------------------
// Prepare the colors of the tile modes: palette (default, input or custom) and dithering
bool PrepareTilesColors(FIBITMAP* dib32, std::vector<BYTE>& rawData, i32 imageX, i32 imageY, ExportParameters* param, bool bDither)
{
	u32 transRGB = 0xFFFFFF & param->transColor;
	i32 right = (param->sizeX > 0) ? param->posX + param->sizeX : imageX;
	i32 bottom = (param->sizeY > 0) ? param->posY + param->sizeY : imageY;
	if (!PreparePalette(dib32, param, transRGB, false, param->posX, param->posY, std::min(right, imageX), std::min(bottom, imageY)))
		return false;

	if (bDither && (param->dither != DITHER_None))
	{
		i32 first = GetFirstColorIndex(param);
		DitherToPalette((u32*)rawData.data(), imageX, imageY, GetPalette(param), first, param->palOffset + param->palOutCount - first, param->dither, param->colorDist, param->bUseTrans, transRGB);
	}
	return true;
}

//-----------------------------------------------------------------------------
// Get the 2 colors of a group of pixels (8x8 tile in GM1, 8x1 line in GM2)
// - c0/c1: palette indexes (c1 is 0xFF if all pixels have the same color)
// - useC1: pixels that use the color c1
// Returns false if the pixels have more than 2 colors:
// - with --nearest, the 2 colors that give the smallest error are used
// - else, the pixels of the other colors use c0
bool GetTwoColors(const std::vector<u32>& px, ExportParameters* param, u8& c0, u8& c1, std::vector<bool>& useC1)
{
	u32 transRGB = 0xFFFFFF & param->transColor;
	std::vector<u8> idx(px.size());
	std::vector<u8> colors;
	for (u32 i = 0; i < px.size(); i++)
	{
		idx[i] = GetPaletteIndex(px[i], param, transRGB);
		if (std::find(colors.begin(), colors.end(), idx[i]) == colors.end())
			colors.push_back(idx[i]);
	}
	useC1.assign(px.size(), false);
	c0 = colors[0];
	c1 = (colors.size() > 1) ? colors[1] : 0xFF;

	if ((colors.size() > 2) && param->bTilesNearest)
	{
		// Error of each pixel for each palette entry (transparent pixels can only use index 0, opaque pixels can't)
		const f32 BAD = FLT_MAX / 256;
		const u32* pal = GetPalette(param);
		i32 first = GetFirstColorIndex(param);
		i32 last = param->palOffset + param->palOutCount - 1;
		std::vector<std::array<f32, 16>> cost(px.size());
		bool bTrans = false;
		for (u32 i = 0; i < px.size(); i++)
		{
			bool t = param->bUseTrans && ((px[i] & 0xFFFFFF) == transRGB);
			bTrans |= t;
			for (i32 k = 0; k < 16; k++)
				cost[i][k] = t ? ((k == 0) ? 0 : BAD) : ((k == 0) || (k < first) || (k > last)) ? BAD : GetColorDistance(RGB24(pal[k]), RGB24(px[i]), param->colorDist);
		}

		// Search the pair of colors with the smallest error
		f32 best = FLT_MAX;
		for (i32 a = bTrans ? 0 : first; a <= last; a++)
		{
			if ((a > 0) && (a < first))
				continue;
			for (i32 b = a + 1; b <= last; b++)
			{
				if (b < first)
					continue;
				f32 err = 0;
				for (u32 i = 0; (i < px.size()) && (err < best); i++)
					err += std::min(cost[i][a], cost[i][b]);
				if (err < best)
				{
					best = err;
					c0 = (u8)a;
					c1 = (u8)b;
				}
			}
		}
		for (u32 i = 0; i < px.size(); i++)
			useC1[i] = cost[i][c1] < cost[i][c0];
		return false;
	}

	for (u32 i = 0; i < px.size(); i++)
		useC1[i] = (idx[i] == c1);
	return colors.size() <= 2;
}

//-----------------------------------------------------------------------------
// Report of the tiles with more than 2 colors
struct ColorConflicts
{
	u32 Count = 0;

	void Add(ExportParameters* param, i32 x, i32 y, const c8* area)
	{
		if (!param->bTilesNearest && (Count < 8))
			printf("Warning: More than 2 colors on %s at (%i, %i)\n", area, x, y);
		Count++;
	}

	void End(ExportParameters* param, const c8* area)
	{
		if (Count == 0)
			return;
		if (param->bTilesNearest)
			printf("%u %s(s) with more than 2 colors use the 2 nearest colors\n", Count, area);
		else
			printf("Warning: %u %s(s) with more than 2 colors: the other colors are replaced by the first one (use --nearest to use the 2 nearest colors)\n", Count, area);
	}
};

//-----------------------------------------------------------------------------
// Check a layer size (must be a multiple of 8 pixels)
void CheckLayerSize(const Layer* layer, u32 l)
{
	if ((layer->numX % 8) || (layer->numY % 8))
		printf("Warning: Size of layer %u (%ux%u) is not a multiple of 8 pixels: the last %u column(s) and %u line(s) are ignored.\n", l, layer->numX, layer->numY, layer->numX % 8, layer->numY % 8);
}

//-----------------------------------------------------------------------------
// Get the name table index of a pattern (display an error if the -offset parameter makes it exceed 255)
bool GetNameIndex(u32 patIdx, ExportParameters* param, u8& name)
{
	if (patIdx + param->offset > 255)
	{
		printf("Error: Pattern index %u + offset %u exceeds 255!\n", patIdx, param->offset);
		return false;
	}
	name = (u8)(patIdx + param->offset);
	return true;
}

//#############################################################################
//
// EXPORT GRAPHIC 1
//
//#############################################################################

//-----------------------------------------------------------------------------
// Export GM1 image
bool ExportGM1(ExportParameters* param, ExporterImg* exp)
{
	std::vector<GroupGM1> chunkList;
	FIBITMAP *dib32;

	// A color table entry is shared by 8 consecutive patterns: the groups of 8 patterns must match the VDP ones
	if ((param->offset % 8) != 0)
	{
		printf("Warning: GM1 layout offset must be a multiple of 8 (a color entry is shared by 8 patterns): %i rounded up to %i.\n", param->offset, (param->offset + 7) & ~7);
		param->offset = (param->offset + 7) & ~7;
	}

	//-------------------------------------------------------------------------
	// Prepare image

	dib32 = GetPreparedImage(param->inFile.c_str(), param); // open and load the file using the default load option
	if (dib32 == NULL)
	{
		printf("Error: Fail to prepare 32-bit image\n");
		return false;
	}

	// Get 32-bit raw datas
	i32 imageX = FreeImage_GetWidth(dib32);
	i32 imageY = FreeImage_GetHeight(dib32);
	i32 scanWidth = FreeImage_GetPitch(dib32);
	std::vector<BYTE> rawData((size_t)scanWidth * imageY);
	FreeImage_ConvertToRawBits(rawData.data(), dib32, scanWidth, 32, FI_RGBA_RED_MASK, FI_RGBA_GREEN_MASK, FI_RGBA_BLUE_MASK, TRUE);
	bool bColors = PrepareTilesColors(dib32, rawData, imageX, imageY, param, true);
	FreeImage_Unload(dib32);
	if (!bColors)
		return false;

	// Check image size
	if (!CheckImageRect("Start position", param->posX, param->posY, 0, 0, imageX, imageY))
		return false;
	if ((param->sizeX == 0) || (param->sizeY == 0))
	{
		param->sizeX = imageX - param->posX;
		param->sizeY = imageY - param->posY;
	}
	if ((param->posX + param->sizeX) > imageX)
		param->sizeX = imageX - param->posX;
	if ((param->posY + param->sizeY) > imageY)
		param->sizeY = imageY - param->posY;

	// Convert default extract param into a layer
	{
		Layer l;
		l.posX = param->posX;
		l.posY = param->posY;
		l.numX = param->sizeX;
		l.numY = param->sizeY;
		param->layers.insert(param->layers.begin(), l);
	}

	// File header
	exp->WriteHeader();

	ColorConflicts conflicts;
	for (u32 l = 0; l < param->layers.size(); l++)
	{
		Layer* layer = &param->layers[l];

		CheckLayerSize(layer, l);
		u32 numX = layer->numX / 8;
		u32 numY = layer->numY / 8;
		if (!CheckImageRect("Layer", layer->posX, layer->posY, (i64)numX * 8, (i64)numY * 8, imageX, imageY))
			return false;

		// Parse image
		std::vector<u8> layoutTable;
		for (u32 ny = 0; ny < numY; ny++)
		{
			for (u32 nx = 0; nx < numX; nx++)
			{
				ChunkGM1 chunk;

				// Generate chunk: 2 colors for the 8x8 pixels
				std::vector<u32> px(64);
				for (i32 j = 0; j < 8; j++) // Y
					for (i32 i = 0; i < 8; i++) // X
						px[j * 8 + i] = 0xFFFFFF & ((u32*)rawData.data())[layer->posX + i + (nx * 8) + ((layer->posY + j + (ny * 8)) * imageX)];
				u8 c0, c1;
				std::vector<bool> useC1;
				if (!GetTwoColors(px, param, c0, c1, useC1))
					conflicts.Add(param, layer->posX + (nx * 8), layer->posY + (ny * 8), "8x8 tile");
				for (i32 j = 0; j < 8; j++)
				{
					u8 pattern = 0;
					for (i32 i = 0; i < 8; i++)
						if (useC1[j * 8 + i])
							pattern |= 1 << (7 - i);
					chunk.Pattern[j] = pattern;
				}
				chunk.Color0 = c0;
				chunk.Color1 = c1;

				u8 patIdx, name;
				if (!GetChunkIdGM1(chunkList, chunk, param, patIdx) || !GetNameIndex(patIdx, param, name))
					return false;
				layoutTable.push_back(name);
			}
		}

		//-------------------------------------------------------------------------
		// LAYOUT TABLE

		// With user layers and --layerOnly, the main area (layer 0) only selects the tiles to include: it has no name table
		if (param->bTilesName && !(param->bTilesLayerOnly && (l == 0) && (param->layers.size() > 1)))
		{
			if (param->layers.size() == 1) // Default
				exp->WriteTableBegin(TABLE_U8, param->tabName + "_Names", "Names Table");
			else
				exp->WriteTableBegin(TABLE_U8, MSX::Format("%sL%i_Names", param->tabName.c_str(), l), "Names Table");

			if (param->bTilesCompressNames && MSX::IsGenericCompressor(param->comp))
				ExportCompressed(param, exp, layoutTable);
			else
				ExportTable(param, exp, layoutTable, numX);

			exp->WriteTableEnd("");
		}
	}
	conflicts.End(param, "8x8 tile");
	i32 namesSize = exp->GetTotalBytes();
	exp->WriteCommentLine(MSX::Format("Names size: %i Bytes", namesSize));

	//-------------------------------------------------------------------------
	// PATTERNS TABLE

	i32 patternsSize = 0;
	if (param->bTilesPattern)
	{
		exp->WriteTableBegin(TABLE_U8, param->tabName + "_Patterns", "Patterns Table");
		if (param->comp != MSX::COMPRESS_None)
		{
			// Build data
			std::vector<u8> bytes;
			for (u64 i = 0; i < chunkList.size(); i++)
			{
				for (u64 j = 0; j < 8; j++)
				{
					if ((i == chunkList.size() - 1) && (j >= chunkList[i].Chunks.size())) // skip last empty chunk
						continue;

					for (i32 k = 0; k < 8; k++)
						if (j < chunkList[i].Chunks.size())
							bytes.push_back(chunkList[i].Chunks[j].Pattern[k]);
						else
							bytes.push_back(0);
				}
			}

			// Compress
			if (MSX::IsGenericCompressor(param->comp))
				ExportCompressed(param, exp, bytes);
		}
		else
		{
			for (u64 i = 0; i < chunkList.size(); i++) // group
			{
				for (u64 j = 0; j < 8; j++) // chunk
				{
					if ((i == chunkList.size() - 1) && (j >= chunkList[i].Chunks.size()))
						continue;

					// Print sprite header
					exp->WriteSpriteHeader((i32)(i * 8 + j + param->offset));
					for (i32 k = 0; k < 8; k++) // line
					{
						exp->WriteLineBegin();
						if (j < chunkList[i].Chunks.size())
							exp->Write8BitsData(chunkList[i].Chunks[j].Pattern[k]);
						else
							exp->Write8BitsData(0x00); // Same filling as the compressed data
						exp->WriteLineEnd();
					}
				}
			}
		}
		patternsSize = exp->GetTotalBytes() - namesSize;
		exp->WriteTableEnd(MSX::Format("Patterns size: %i Bytes", patternsSize));
	}

	//-------------------------------------------------------------------------
	// COLORS TABLE

	if (param->bTilesColor)
	{
		exp->WriteTableBegin(TABLE_U8, param->tabName + "_Colors", "Colors Table");
		if (param->offset)
			exp->WriteCommentLine(MSX::Format("To be loaded at color table entry %i (patterns %i-%i)", param->offset / 8, param->offset, param->offset + (i32)chunkList.size() * 8 - 1));
		for (i32 i = 0; i < (i32)chunkList.size(); i++)
		{
			// Print sprite header
			exp->WriteSpriteHeader(i + param->offset / 8);
			exp->WriteLineBegin();
			exp->Write1ByteData(chunkList[i].Color0 + (chunkList[i].Color1 << 4));
			exp->WriteLineEnd();
		}
		i32 colorsSize = exp->GetTotalBytes() - namesSize - patternsSize;
		exp->WriteTableEnd(MSX::Format("Colors size: %i Bytes", colorsSize));
	}

	//-------------------------------------------------------------------------
	// PALETTE TABLE

	ExportPalettes(param, exp);

	exp->WriteLineEnd();
	exp->WriteCommentLine(MSX::Format("Total size: %i Bytes", exp->GetTotalBytes()));

	//-------------------------------------------------------------------------
	// Write file
	bool bSaved = exp->Export();

	return bSaved;
}

//#############################################################################
//
// EXPORT GRAPHIC 2
//
//#############################################################################

// GM2 chunk
struct ChunkGM2
{
	u8 Pattern[8];
	u8 Color[8];
};

//-----------------------------------------------------------------------------
// Get GM2 chunk ID (identical patterns are shared unless unique tiles are requested)
bool GetChunkIdGM2(std::vector<ChunkGM2>& list, const ChunkGM2& chunk, ExportParameters* param, u8& id)
{
	if (!param->bTilesUnique)
	{
		for (u32 i = 0; i < list.size(); i++)
		{
			if (memcmp(&list[i], &chunk, sizeof(ChunkGM2)) == 0)
			{
				id = (u8)i;
				return true;
			}
		}
	}
	if (list.size() >= 256) // Only checked for new patterns
	{
		printf("Error: Image have more than 256 patterns%s!\n", param->bTiles3Banks ? " in a bank" : " (see --tiles3Banks option)");
		return false;
	}
	list.push_back(chunk);
	id = (u8)(list.size() - 1);
	return true;
}

//-----------------------------------------------------------------------------
// Export GM2
bool ExportGM2(ExportParameters* param, ExporterImg* exp)
{
	const u32 GM2_BANK_ROWS = 8; // Each third of the screen (8 rows of tiles) has its own patterns/colors bank
	u32 bankNum = param->bTiles3Banks ? 3 : 1;
	std::vector<ChunkGM2> chunkList[3];
	FIBITMAP *dib32;

	//-------------------------------------------------------------------------
	// Prepare image

	dib32 = GetPreparedImage(param->inFile.c_str(), param); // open and load the file using the default load option
	if (dib32 == NULL)
	{
		printf("Error: Fail to prepare 32-bit image\n");
		return false;
	}

	// Get 32-bit raw datas
	i32 imageX = FreeImage_GetWidth(dib32);
	i32 imageY = FreeImage_GetHeight(dib32);
	i32 scanWidth = FreeImage_GetPitch(dib32);
	std::vector<BYTE> rawData((size_t)scanWidth * imageY);
	FreeImage_ConvertToRawBits(rawData.data(), dib32, scanWidth, 32, FI_RGBA_RED_MASK, FI_RGBA_GREEN_MASK, FI_RGBA_BLUE_MASK, TRUE);
	bool bColors = PrepareTilesColors(dib32, rawData, imageX, imageY, param, true);
	FreeImage_Unload(dib32);
	if (!bColors)
		return false;

	// Check image size
	if (!CheckImageRect("Start position", param->posX, param->posY, 0, 0, imageX, imageY))
		return false;
	if ((param->sizeX == 0) || (param->sizeY == 0))
	{
		param->sizeX = imageX - param->posX;
		param->sizeY = imageY - param->posY;
	}
	if ((param->posX + param->sizeX) > imageX)
		param->sizeX = imageX - param->posX;
	if ((param->posY + param->sizeY) > imageY)
		param->sizeY = imageY - param->posY;

	// Convert default extract param into a layer
	{
		Layer l;
		l.posX = param->posX;
		l.posY = param->posY;
		l.numX = param->sizeX;
		l.numY = param->sizeY;
		param->layers.insert(param->layers.begin(), l);
	}

	// File header
	exp->WriteHeader();

	ColorConflicts conflicts;
	for (u32 l = 0; l < param->layers.size(); l++)
	{
		Layer* layer = &param->layers[l];

		CheckLayerSize(layer, l);
		u32 numX = layer->numX / 8;
		u32 numY = layer->numY / 8;
		if (!CheckImageRect("Layer", layer->posX, layer->posY, (i64)numX * 8, (i64)numY * 8, imageX, imageY))
			return false;
		if (param->bTiles3Banks && (numY > 3 * GM2_BANK_ROWS))
			printf("Warning: Layer %u has %u rows of tiles but the screen has only 24: rows 24 and more use the third bank.\n", l, numY);

		// Parse image
		std::vector<u8> layoutTable;
		for (u32 ny = 0; ny < numY; ny++)
		{
			u32 bank = std::min(ny / GM2_BANK_ROWS, bankNum - 1); // Bank of the tile row
			for (u32 nx = 0; nx < numX; nx++)
			{
				ChunkGM2 chunk;

				// Generate chunk: 2 colors for each line of 8 pixels
				bool bConflict = false;
				for (i32 j = 0; j < 8; j++)
				{
					std::vector<u32> px(8);
					for (i32 i = 0; i < 8; i++)
						px[i] = 0xFFFFFF & ((u32*)rawData.data())[layer->posX + i + (nx * 8) + ((layer->posY + j + (ny * 8)) * imageX)];
					u8 c0, c1;
					std::vector<bool> useC1;
					if (!GetTwoColors(px, param, c0, c1, useC1))
						bConflict = true;
					if (c1 == 0xFF)
						c1 = c0;

					u8 pattern = 0;
					for (i32 i = 0; i < 8; i++)
						if (useC1[i])
							pattern |= 1 << (7 - i);

					if (c0 > c1)
					{
						chunk.Pattern[j] = ~pattern;
						chunk.Color[j] = (c0 << 4) + c1;
					}
					else
					{
						chunk.Pattern[j] = pattern;
						chunk.Color[j] = (c1 << 4) + c0;
					}
				}
				if (bConflict)
					conflicts.Add(param, layer->posX + (nx * 8), layer->posY + (ny * 8), "8x8 tile");

				u8 patIdx, name;
				if (!GetChunkIdGM2(chunkList[bank], chunk, param, patIdx) || !GetNameIndex(patIdx, param, name))
					return false;
				layoutTable.push_back(name);
			}
		}

		//-------------------------------------------------------------------------
		// LAYOUT TABLE

		// With user layers and --layerOnly, the main area (layer 0) only selects the tiles to include: it has no name table
		if (param->bTilesName && !(param->bTilesLayerOnly && (l == 0) && (param->layers.size() > 1)))
		{
			if (param->layers.size() == 1) // Default
				exp->WriteTableBegin(TABLE_U8, param->tabName + "_Names", "Names Table");
			else
				exp->WriteTableBegin(TABLE_U8, MSX::Format("%sL%i_Names", param->tabName.c_str(), l), "Names Table");

			if (param->bTilesCompressNames && MSX::IsGenericCompressor(param->comp))
				ExportCompressed(param, exp, layoutTable);
			else
				ExportTable(param, exp, layoutTable, numX);

			exp->WriteTableEnd("");
		}
	}
	conflicts.End(param, "8x8 tile");
	i32 namesSize = exp->GetTotalBytes();
	exp->WriteCommentLine(MSX::Format("Names size: %i Bytes", namesSize));

	//-------------------------------------------------------------------------
	// PATTERNS TABLE (one per bank)

	for (u32 b = 0; (b < bankNum) && param->bTilesPattern; b++)
	{
		i32 start = exp->GetTotalBytes();
		std::string suffix = (bankNum > 1) ? MSX::Format("%u", b) : "";
		exp->WriteTableBegin(TABLE_U8, param->tabName + "_Patterns" + suffix, (bankNum > 1) ? MSX::Format("Patterns Table (bank %u)", b) : "Patterns Table");
		if (param->comp != MSX::COMPRESS_None)
		{
			// Build data
			std::vector<u8> bytes;
			for (i32 i = 0; i < (i32)chunkList[b].size(); i++)
				for (i32 j = 0; j < 8; j++)
					bytes.push_back(chunkList[b][i].Pattern[j]);

			// Compress
			if (MSX::IsGenericCompressor(param->comp))
				ExportCompressed(param, exp, bytes);
		}
		else
		{
			for (i32 i = 0; i < (i32)chunkList[b].size(); i++)
			{
				// Print sprite header
				exp->WriteSpriteHeader(i + param->offset);
				for (i32 j = 0; j < 8; j++)
				{
					exp->WriteLineBegin();
					exp->Write8BitsData(chunkList[b][i].Pattern[j]);
					exp->WriteLineEnd();
				}
			}
		}
		exp->WriteTableEnd(MSX::Format("Patterns size: %i Bytes", exp->GetTotalBytes() - start));
	}

	//-------------------------------------------------------------------------
	// COLORS TABLE (one per bank)

	for (u32 b = 0; (b < bankNum) && param->bTilesColor; b++)
	{
		i32 start = exp->GetTotalBytes();
		std::string suffix = (bankNum > 1) ? MSX::Format("%u", b) : "";
		exp->WriteTableBegin(TABLE_U8, param->tabName + "_Colors" + suffix, (bankNum > 1) ? MSX::Format("Colors Table (bank %u)", b) : "Colors Table");
		if (param->comp != MSX::COMPRESS_None)
		{
			// Build data
			std::vector<u8> bytes;
			for (i32 i = 0; i < (i32)chunkList[b].size(); i++)
				for (i32 j = 0; j < 8; j++)
					bytes.push_back(chunkList[b][i].Color[j]);

			// Compress
			if (MSX::IsGenericCompressor(param->comp))
				ExportCompressed(param, exp, bytes);
		}
		else
		{
			for (i32 i = 0; i < (i32)chunkList[b].size(); i++)
			{
				// Print sprite header
				exp->WriteSpriteHeader(i + param->offset);
				exp->WriteLineBegin();
				for (i32 j = 0; j < 8; j++)
				{
					exp->Write1ByteData(chunkList[b][i].Color[j]);
				}
				exp->WriteLineEnd();
			}
		}
		exp->WriteTableEnd(MSX::Format("Colors size: %i Bytes", exp->GetTotalBytes() - start));
	}

	//-------------------------------------------------------------------------
	// PALETTE TABLE

	ExportPalettes(param, exp);

	exp->WriteLineEnd();
	exp->WriteCommentLine(MSX::Format("Total size: %i Bytes", exp->GetTotalBytes()));

	//-------------------------------------------------------------------------
	// Write file
	bool bSaved = exp->Export();

	return bSaved;
}

//#############################################################################
//
// EXPORT GM2-i
// 
//#############################################################################


// Structure of the combination for 1 frame
struct GM2i_Combo
{
	u8 Pattern; // Bitfield of 8x1 pixels chunk (0:Color0, 1:Color1)
	u8 Color0;  // Color index [0:15]
	u8 Color1;  // Color index [0:15]
};

// Final structure of the Chunk
struct GM2i_Chunk
{
	std::array<RGB24, 8> SourcePixels; // Original 8 pixels RGB
	GM2i_Combo Frame1; // Combination for frame 1
	GM2i_Combo Frame2; // Combination for frame 2
};

//-----------------------------------------------------------------------------
// Square distance between 2 RGB colors
inline i32 ColorDistance(const RGB24& c1, const RGB24& c2)
{
	i32 dr = static_cast<i32>(c1.R) - static_cast<i32>(c2.R);
	i32 dg = static_cast<i32>(c1.G) - static_cast<i32>(c2.G);
	i32 db = static_cast<i32>(c1.B) - static_cast<i32>(c2.B);
	return dr * dr + dg * dg + db * db;
}

//-----------------------------------------------------------------------------
// Perceived luminance of an RGB color in the 0-255 range.
inline i32 ColorLuminance(const RGB24& color)
{
	return (77 * color.R + 150 * color.G + 29 * color.B + 128) >> 8;
}

//-----------------------------------------------------------------------------
// Chunk optimization algorithm
GM2i_Chunk ConvertChunk(const std::array<RGB24, 8>& src, u32* pal, u8 first, u8 last, u8 flickerPenalty)
{
	GM2i_Chunk bestChunk;
	bestChunk.SourcePixels = src;

	std::array<RGB24, 16> colors;
	std::array<i32, 16> luminance;
	for (u8 i = first; i <= last; ++i)
	{
		colors[i] = RGB24(pal[i]);
		luminance[i] = ColorLuminance(colors[i]);
	}

	u64 minTotalError = std::numeric_limits<u64>::max();

	// Test all possible color pairs for Frame 1
	for (u8 f1_c1 = first; f1_c1 <= last; f1_c1++)
	{
		for (u8 f1_c0 = f1_c1; f1_c0 <= last; f1_c0++)
		{
			// Test all possible color pairs for Frame 2
			for (u8 f2_c1 = first; f2_c1 <= last; f2_c1++)
			{
				for (u8 f2_c0 = f2_c1; f2_c0 <= last; f2_c0++)
				{
					if ((flickerPenalty == 100) && ((f1_c0 != f2_c0) || (f1_c1 != f2_c1)))
						continue;

					// The 4 possible color choices for a pixel based on bits F1 and F2:
					// Bit F1=1, Bit F2=1 -> f1_c1 + f2_c1
					// Bit F1=1, Bit F2=0 -> f1_c1 + f2_c0
					// Bit F1=0, Bit F2=1 -> f1_c0 + f2_c1
					// Bit F1=0, Bit F2=0 -> f1_c0 + f2_c0
					RGB24 option11 = RGB24::Blend(colors[f1_c1], colors[f2_c1]);
					RGB24 option10 = RGB24::Blend(colors[f1_c1], colors[f2_c0]);
					RGB24 option01 = RGB24::Blend(colors[f1_c0], colors[f2_c1]);
					RGB24 option00 = RGB24::Blend(colors[f1_c0], colors[f2_c0]);

					u64 currentError = 0;
					u8 f1_pat = 0;
					u8 f2_pat = 0;

					// For each pixel in the chunk (0 through 7), choose the best combination of bits
					for (i32 p = 0; p < 8; p++)
					{
						const RGB24& target = src[p];

						i32 d11 = ColorDistance(target, option11);
						i32 d10 = ColorDistance(target, option10);
						i32 d01 = ColorDistance(target, option01);
						i32 d00 = ColorDistance(target, option00);

						i32 flicker11 = luminance[f1_c1] - luminance[f2_c1];
						i32 flicker10 = luminance[f1_c1] - luminance[f2_c0];
						i32 flicker01 = luminance[f1_c0] - luminance[f2_c1];
						i32 flicker00 = luminance[f1_c0] - luminance[f2_c0];
						u64 bestPixelError = (flickerPenalty == 100) ? (u64)d11 : (u64)d11 * (100 - flickerPenalty) + (u64)(flicker11 * flicker11) * flickerPenalty * 3;
						bool bestBit1 = true, bestBit2 = true;

						if (flickerPenalty < 100)
						{
							u64 error10 = (u64)d10 * (100 - flickerPenalty) + (u64)(flicker10 * flicker10) * flickerPenalty * 3;
							u64 error01 = (u64)d01 * (100 - flickerPenalty) + (u64)(flicker01 * flicker01) * flickerPenalty * 3;
							if (error10 < bestPixelError)
							{
								bestPixelError = error10;
								bestBit1 = true;
								bestBit2 = false;
							}
							if (error01 < bestPixelError)
							{
								bestPixelError = error01;
								bestBit1 = false;
								bestBit2 = true;
							}
						}

						u64 error00 = (flickerPenalty == 100) ? (u64)d00 : (u64)d00 * (100 - flickerPenalty) + (u64)(flicker00 * flicker00) * flickerPenalty * 3;
						if (error00 < bestPixelError)
						{
							bestPixelError = error00;
							bestBit1 = false;
							bestBit2 = false;
						}

						currentError += bestPixelError;

						// Updates the bitmasks (the first pixel corresponds to the MSB—bit 7)
						if (bestBit1) f1_pat |= (1 << (7 - p));
						if (bestBit2) f2_pat |= (1 << (7 - p));
					}

					// If this overall combination is the best, we record
					if (currentError < minTotalError)
					{
						minTotalError = currentError;
						bestChunk.Frame1 = { f1_pat, f1_c0, f1_c1 };
						bestChunk.Frame2 = { f2_pat, f2_c0, f2_c1 };
					}
				}
			}
		}
	}

	return bestChunk;
}

//-----------------------------------------------------------------------------
// Export a GM2i table (compressed with a generic compressor, or 1 tile per line block)
void ExportGM2iTable(ExportParameters* param, ExporterImg* exp, const std::vector<u8>& data, const std::string& name, const c8* comment, bool bPattern)
{
	exp->WriteTableBegin(TABLE_U8, param->tabName + name, comment);
	if (MSX::IsGenericCompressor(param->comp))
		ExportCompressed(param, exp, data);
	else
	{
		loop(i, data.size())
		{
			if ((i % 8) == 0)
				exp->WriteCommentLine(MSX::Format("Tile[%i] (offset:%i)", i / 8, i));
			if (bPattern) // One line per pattern byte
			{
				exp->WriteLineBegin();
				exp->Write8BitsData(data[i]);
				exp->WriteLineEnd();
			}
			else // One line per tile
			{
				if ((i % 8) == 0)
					exp->WriteLineBegin();
				exp->Write1ByteData(data[i]);
				if ((i % 8) == 7)
					exp->WriteLineEnd();
			}
		}
	}
	exp->WriteTableEnd();
}

//-----------------------------------------------------------------------------
// Export GM2i (interlace mode with 2 images)
bool ExportGM2i(ExportParameters* param, ExporterImg* exp)
{
	if (((param->sizeX % 8) != 0) || ((param->sizeY % 8) != 0))
	{
		printf("Warning: GM2i size (%ix%i) is not a multiple of 8 pixels: rounded down to %ix%i.\n", param->sizeX, param->sizeY, param->sizeX & ~7, param->sizeY & ~7);
		param->sizeX &= ~7;
		param->sizeY &= ~7;
	}
	if ((param->sizeX <= 0) || (param->sizeY <= 0))
	{
		printf("Error: GM2i requires an image size of at least 8x8 pixels.\n");
		return false;
	}

	//-------------------------------------------------------------------------
	// Prepare image
	FIBITMAP* dib32 = GetPreparedImage(param->inFile.c_str(), param, true); // open and load the file using the default load option
	if (dib32 == NULL)
	{
		printf("Error: Fail to prepare 32-bit image\n");
		return false;
	}

	// Get 32-bit raw datas
	i32 imageX = FreeImage_GetWidth(dib32);
	i32 imageY = FreeImage_GetHeight(dib32);
	i32 scanWidth = FreeImage_GetPitch(dib32);
	std::vector<BYTE> rawData((size_t)scanWidth * imageY);
	FreeImage_ConvertToRawBits(rawData.data(), dib32, scanWidth, 32, FI_RGBA_RED_MASK, FI_RGBA_GREEN_MASK, FI_RGBA_BLUE_MASK, TRUE);
	bool bColors = PreparePalette(dib32, param, 0xFFFFFF & param->transColor, false, 0, 0, imageX, imageY); // The image is already cropped
	FreeImage_Unload(dib32);
	if (!bColors)
		return false;
	u32* rgb = (u32*)rawData.data();

	if ((imageX <= 0) || (imageY <= 0) || ((imageX % 8) != 0) || ((imageY % 8) != 0))
	{
		printf("Error: GM2i image width and height must be positive multiples of 8 pixels.\n");
		return false;
	}

	// File header
	exp->WriteHeader();

	i32 chunkNum = (imageX / 8) * imageY;
	std::vector<u8> patternFrame1(chunkNum);
	std::vector<u8> colorFrame1(chunkNum);
	std::vector<u8> patternFrame2(chunkNum);
	std::vector<u8> colorFrame2(chunkNum);

	u32* pal = GetPalette(param);
	u8 first = (u8)GetFirstColorIndex(param);
	u8 last = (u8)(param->palOffset + param->palOutCount - 1);
	for (i32 y = 0; y < imageY; y++)
	{
		for (i32 x = 0; x < imageX; x += 8)
		{
			std::array<RGB24, 8> pixels;
			loop(i, 8)
				pixels[i] = RGB24(rgb[y * imageX + x + i]);
			GM2i_Chunk chunk = ConvertChunk(pixels, pal, first, last, param->gm2iFlickerPenalty);

			i32 idx = x + y % 8 + ((y / 8) * imageX);

			patternFrame1[idx] = chunk.Frame1.Pattern;
			colorFrame1[idx]   = (chunk.Frame1.Color1 << 4) + chunk.Frame1.Color0;
			patternFrame2[idx] = chunk.Frame2.Pattern;
			colorFrame2[idx]   = (chunk.Frame2.Color1 << 4) + chunk.Frame2.Color0;
		}
	}

	// Names table: each tile has its own pattern, in the bank of its third of the screen (tile rows 0-7: bank 0, 8-15: bank 1, 16-23: bank 2)
	// The patterns and colors of bank N start at the first tile of row N*8: these tiles must be loaded at the start of the bank
	if (param->bTilesName)
	{
		i32 rowTiles = imageX / 8;
		std::vector<u8> names(chunkNum / 8);
		loop(i, names.size())
		{
			i32 bankFirst = ((i32)i / rowTiles / 8) * 8 * rowTiles; // First tile of the bank
			if (!GetNameIndex((u32)(i - bankFirst), param, names[i]))
				return false;
		}
		exp->WriteTableBegin(TABLE_U8, param->tabName + "_Names", "Names Table");
		for (i32 b = 1; b * 8 * rowTiles < (i32)names.size(); b++)
			exp->WriteCommentLine(MSX::Format("Bank %i patterns and colors start at offset %i (tile %i)", b, b * 8 * rowTiles * 8, b * 8 * rowTiles));
		if (param->bTilesCompressNames && MSX::IsGenericCompressor(param->comp))
			ExportCompressed(param, exp, names);
		else
			ExportTable(param, exp, names, imageX / 8);
		exp->WriteTableEnd();
	}

	ExportGM2iTable(param, exp, patternFrame1, "_pattern1", "Frame 1 pattern data", true);
	ExportGM2iTable(param, exp, colorFrame1, "_color1", "Frame 1 color data", false);
	ExportGM2iTable(param, exp, patternFrame2, "_pattern2", "Frame 2 pattern data", true);
	ExportGM2iTable(param, exp, colorFrame2, "_color2", "Frame 2 color data", false);

	ExportPalettes(param, exp);

	bool bSaved = exp->Export();
	return bSaved;
}

//#############################################################################
//
// EXPORT MULTICOLOR
//
//#############################################################################

//-----------------------------------------------------------------------------
// Export Multicolor mode image (Screen 3)
// Each block of 4x4 pixels has one color (the most used one in the block).
// A pattern gives the colors of 2x2 blocks for each of the 4 tile rows of a group:
// the tile row N uses the bytes 2*(N%4) (top blocks) and 2*(N%4)+1 (bottom blocks); high nibble: left block, low nibble: right block.
// The names follow the standard layout: the 4 tile rows of a group share the same names.
bool ExportMC(ExportParameters* param, ExporterImg* exp)
{
	//-------------------------------------------------------------------------
	// Prepare image
	FIBITMAP* dib32 = GetPreparedImage(param->inFile.c_str(), param);
	if (dib32 == NULL)
	{
		printf("Error: Fail to prepare 32-bit image\n");
		return false;
	}
	i32 imageX = FreeImage_GetWidth(dib32);
	i32 imageY = FreeImage_GetHeight(dib32);
	i32 scanWidth = FreeImage_GetPitch(dib32);
	std::vector<BYTE> rawData((size_t)scanWidth * imageY);
	FreeImage_ConvertToRawBits(rawData.data(), dib32, scanWidth, 32, FI_RGBA_RED_MASK, FI_RGBA_GREEN_MASK, FI_RGBA_BLUE_MASK, TRUE);
	bool bColors = PrepareTilesColors(dib32, rawData, imageX, imageY, param, true);
	FreeImage_Unload(dib32);
	if (!bColors)
		return false;
	const u32* rgb = (const u32*)rawData.data();

	// Check image size
	if (!CheckImageRect("Start position", param->posX, param->posY, 0, 0, imageX, imageY))
		return false;
	if ((param->sizeX == 0) || (param->sizeY == 0))
	{
		param->sizeX = imageX - param->posX;
		param->sizeY = imageY - param->posY;
	}
	if (((param->sizeX % 8) != 0) || ((param->sizeY % 8) != 0) || (param->sizeX > 256) || (param->sizeY > 192))
	{
		printf("Error: Multicolor mode requires a size multiple of 8 pixels and up to 256x192 (current is %ix%i)!\n", param->sizeX, param->sizeY);
		return false;
	}
	if (!CheckImageRect("Exported area", param->posX, param->posY, param->sizeX, param->sizeY, imageX, imageY))
		return false;

	// File header
	exp->WriteHeader();

	//-------------------------------------------------------------------------
	// Build the tables
	i32 tilesX = param->sizeX / 8;
	i32 tilesY = param->sizeY / 8;
	std::vector<u8> patterns((size_t)((tilesY + 3) / 4) * tilesX * 8, 0);
	std::vector<u8> names((size_t)tilesX * tilesY);
	u32 transRGB = 0xFFFFFF & param->transColor;
	for (i32 ty = 0; ty < tilesY; ty++)
	{
		for (i32 tx = 0; tx < tilesX; tx++)
		{
			i32 pat = (ty / 4) * tilesX + tx;
			if (!GetNameIndex((u32)pat, param, names[ty * tilesX + tx]))
				return false;
			for (i32 by = 0; by < 2; by++) // Top and bottom blocks
			{
				for (i32 bx = 0; bx < 2; bx++) // Left and right blocks
				{
					// Most used color of the 4x4 pixels block (the lowest index on a tie)
					u32 count[256] = { 0 };
					for (i32 j = 0; j < 4; j++)
						for (i32 i = 0; i < 4; i++)
							count[GetPaletteIndex(0xFFFFFF & rgb[param->posX + tx * 8 + bx * 4 + i + (param->posY + ty * 8 + by * 4 + j) * imageX], param, transRGB)]++;
					u8 color = (u8)(std::max_element(count, count + 256) - count);
					patterns[pat * 8 + (ty % 4) * 2 + by] |= (bx == 0) ? (u8)((color & 0x0F) << 4) : (u8)(color & 0x0F);
				}
			}
		}
	}

	//-------------------------------------------------------------------------
	// Names table
	i32 namesSize = 0;
	if (param->bTilesName)
	{
		exp->WriteTableBegin(TABLE_U8, param->tabName + "_Names", "Names Table");
		if (param->bTilesCompressNames && MSX::IsGenericCompressor(param->comp))
			ExportCompressed(param, exp, names);
		else
			ExportTable(param, exp, names, tilesX);
		exp->WriteTableEnd();
		namesSize = exp->GetTotalBytes();
		exp->WriteCommentLine(MSX::Format("Names size: %i Bytes", namesSize));
	}

	//-------------------------------------------------------------------------
	// Patterns table
	if (param->bTilesPattern)
	{
		exp->WriteTableBegin(TABLE_U8, param->tabName + "_Patterns", "Patterns Table (2 bytes per tile row: [left:4|right:4] colors of the top and bottom blocks)");
		if (MSX::IsGenericCompressor(param->comp))
			ExportCompressed(param, exp, patterns);
		else
		{
			for (u32 p = 0; p < (u32)patterns.size() / 8; p++)
			{
				exp->WriteSpriteHeader((i32)p + param->offset);
				exp->WriteLineBegin();
				for (u32 k = 0; k < 8; k++)
					exp->Write1ByteData(patterns[p * 8 + k]);
				exp->WriteLineEnd();
			}
		}
		exp->WriteTableEnd(MSX::Format("Patterns size: %i Bytes", exp->GetTotalBytes() - namesSize));
	}

	//-------------------------------------------------------------------------
	// Palette table
	ExportPalettes(param, exp);

	exp->WriteLineEnd();
	exp->WriteCommentLine(MSX::Format("Total size: %i Bytes", exp->GetTotalBytes()));

	return exp->Export();
}
