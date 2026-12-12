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
#include <assert.h>
#include <cstdint>
#include <array>
#include <limits>
#include <stdexcept>
#include <iostream>
#include <cmath>
#include <memory>

// MSXi
#include "parser.h"

u32 CustomPalette[64];

//-----------------------------------------------------------------------------
// MSX interface
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Get palette
u32* GetPalette(ExportParameters* param)
{
	if (param->palType == PALETTE_MSX1)
		return PaletteMSX1;

	if (param->palType == PALETTE_MSX2)
		return PaletteMSX2;

	return CustomPalette;
}

//-----------------------------------------------------------------------------
// Get nearest color index
u8 GetNearestColorIndex(u32 color, u32* pal, i32 count, i32 offset)
{
	u8 bestIndex = 0;
	i32 bestWeight = 256 * 4;

	RGB24 c = RGB24(color);

	for (i32 i = offset; i < count + offset; i++)
	{
		RGB24 p = RGB24(pal[i]);

		i32 weight = abs(p.R - c.R) + abs(p.G - c.G) + abs(p.B - c.B);
		if (weight < bestWeight)
		{
			bestWeight = weight;
			bestIndex = (u8)i;
		}
	}

	return bestIndex;
}

//-----------------------------------------------------------------------------
// Get 8-bit GRB color
u8 GetGBR8(u32 color, bool bUseTrans, u32 transRGB)
{
	RGB24 c24 = RGB24(color);
	u8 c8 = GRB8(c24);

	if (bUseTrans)
	{
		if (color == transRGB) // force color 0 for transparent pixel
		{
			c8 = 0;
		}
		else if (c8 == 0) // prevent color 0 for non-transparent pixel
		{
			if (c24.G > c24.R)
				c8 = 0x20;
			else
				c8 = 0x04;
		}
	}
	return c8;
}

//-----------------------------------------------------------------------------
// Get 16-bit GBR color
u16 GetGBR16(u32 color, bool bUseTrans, u32 transRGB)
{
	RGB24 c24 = RGB24(color);
	u16 c16 = GRB16(c24);

	if (bUseTrans)
	{
		if (color == transRGB) // force color 0 for transparent pixel
		{
			c16 = 0;
		}
		else if (c16 == 0) // prevent color 0 for non-transparent pixel
		{
			c16 = GRB16(RGB24(1, 1, 1));
		}
	}
	return c16;
}

//-----------------------------------------------------------------------------
// Export a table
void ExportTable(ExportParameters* param, ExporterImg* exp, const std::vector<u8>& data, u32 modX)
{
	u32 i = 0;
	for (; i < data.size(); )
	{
		if (i % modX == 0)
			exp->WriteLineBegin();

		exp->Write1ByteData(data[i++]);

		if (i % modX == 0)
			exp->WriteLineEnd();
	}
	if (i % modX != 0)
		exp->WriteLineEnd();
}

//-----------------------------------------------------------------------------
// Export data packed with a generic compressor (see MSXtk_compress.h)
// The compressor options are the ones set from the command line (see MSX::ParsePackerOption).
bool ExportCompressed(ExportParameters* param, ExporterImg* exp, const std::vector<u8>& data)
{
	if (data.empty())
		return true;

	MSX::Packer* packer = MSX::GetPacker(param->comp);
	std::vector<u8> packed;
	if (!packer->PackChecked(data, packed))
	{
		printf("Error: %s compression failed!\n", packer->GetDesc());
		return false;
	}

	exp->WriteCommentLine(MSX::Format("%s: %i -> %i bytes (unpack with %s)", GetCompressorName(param->comp, true), (i32)data.size(), (i32)packed.size(), packer->GetUnpacker()));
	ExportTable(param, exp, packed, 16);
	return true;
}

//-----------------------------------------------------------------------------
// Check that a rectangle is inside the image (display an error if not)
bool CheckImageRect(const c8* name, i64 x, i64 y, i64 width, i64 height, i32 imageX, i32 imageY)
{
	if ((x < 0) || (y < 0) || (width < 0) || (height < 0) || (x + width > imageX) || (y + height > imageY))
	{
		printf("Error: %s (x=%lld y=%lld w=%lld h=%lld) is outside the image bounds (%ix%i).\n", name, (long long)x, (long long)y, (long long)width, (long long)height, imageX, imageY);
		return false;
	}
	return true;
}

//-----------------------------------------------------------------------------
// Prepare image for export
FIBITMAP* GetPreparedImage(std::string filename, ExportParameters* param, bool bCrop)
{
	// Open and load the file using the default load option
	std::unique_ptr<FIBITMAP, decltype(&FreeImage_Unload)> dib(LoadImage(param->inFile.c_str()), FreeImage_Unload);
	if (!dib)
	{
		printf("Error: Fail to load %s!\n", param->inFile.c_str());
		return NULL;
	}

	// Apply transformations
	if (param->scaleX && param->scaleY)
	{
		std::unique_ptr<FIBITMAP, decltype(&FreeImage_Unload)> dibScale(
			FreeImage_Rescale(dib.get(), param->scaleX, param->scaleY, (FREE_IMAGE_FILTER)param->scaleFilter), FreeImage_Unload);
		if (!dibScale)
		{
			printf("Error: Fail to rescale image (x:%i, y:%i, filter:%i)!\n", param->scaleX, param->scaleY, param->scaleFilter);
			return NULL;
		}
		dib = std::move(dibScale);
	}
	if (param->flipH)
	{
		if (!FreeImage_FlipHorizontal(dib.get()))
		{
			printf("Error: Fail to apply horizontal flip!\n");
			return NULL;
		}
	}
	if (param->flipV)
	{
		if (!FreeImage_FlipVertical(dib.get()))
		{
			printf("Error: Fail to apply vertical flip!\n");
			return NULL;
		}
	}
	if (param->rotAngle != 0)
	{
		std::unique_ptr<FIBITMAP, decltype(&FreeImage_Unload)> dibRot(
			FreeImage_Rotate(dib.get(), param->rotAngle, NULL), FreeImage_Unload);
		if (!dibRot)
		{
			printf("Error: Fail to rotate image (angle:%i)!\n", (i32)param->rotAngle);
			return NULL;
		}
		dib = std::move(dibRot);
	}
	if (bCrop)
	{
		if ((param->sizeX == 0) || (param->sizeY == 0))
		{
			printf("Error: Can't crop image if size is not defined! Define size using '-size' parameter.\n");
			return NULL;
		}
		i32 imageX = FreeImage_GetWidth(dib.get());
		i32 imageY = FreeImage_GetHeight(dib.get());
		if (!CheckImageRect("Crop rectangle", param->posX, param->posY, param->sizeX, param->sizeY, imageX, imageY))
			return NULL;
		std::unique_ptr<FIBITMAP, decltype(&FreeImage_Unload)> dibCrop(
			FreeImage_Copy(dib.get(), param->posX, param->posY, param->posX + param->sizeX, param->posY + param->sizeY), FreeImage_Unload);
		if (!dibCrop)
		{
			printf("Error: Fail to crop image!\n");
			return NULL;
		}
		dib = std::move(dibCrop);
	}

	// Convert to 32-bit image
	std::unique_ptr<FIBITMAP, decltype(&FreeImage_Unload)> dib32(FreeImage_ConvertTo32Bits(dib.get()), FreeImage_Unload);
	return dib32.release();
}

//-----------------------------------------------------------------------------
// Build 256 colors palette
void Create256ColorsPalette(const char* filename)
{
	RGB24 ColorTable[256];
	FILE* file;
	// Create table
	for(int i=0; i<256; i++)
	{
		ColorTable[i] = RGB24(GRB8(i));
	}
	// Save
	file = fopen(filename, "wb");
	fwrite(ColorTable, sizeof(ColorTable), 1, file);
	fclose(file);
}

//-----------------------------------------------------------------------------
// Build 16 colors palette
void Create16ColorsPalette(const char* filename)
{
	RGB24 ColorTable[256];
	FILE* file;
	// Create table
	for(int i=0; i<256; i++)
	{
		switch(i)
		{
			case 2:  ColorTable[i] = RGB24(36,  218, 36); break;
			case 3:  ColorTable[i] = RGB24(109, 255, 109); break;
			case 4:  ColorTable[i] = RGB24(36,  255, 36); break;
			case 5:  ColorTable[i] = RGB24(72,  109, 255); break;
			case 6:  ColorTable[i] = RGB24(182, 36,  36); break;
			case 7:  ColorTable[i] = RGB24(72,  218, 255); break;
			case 8:  ColorTable[i] = RGB24(255, 36,  36); break;
			case 9:  ColorTable[i] = RGB24(255, 109, 109); break;
			case 10: ColorTable[i] = RGB24(218, 218, 36); break;
			case 11: ColorTable[i] = RGB24(218, 218, 145); break;
			case 12: ColorTable[i] = RGB24(36,  145, 36); break;
			case 13: ColorTable[i] = RGB24(218, 72,  182); break;
			case 14: ColorTable[i] = RGB24(182, 182, 182); break;
			case 15: ColorTable[i] = RGB24(255, 255, 255); break;
			default: ColorTable[i] = RGB24(0, 0, 0);
		}
	}
	// Save
	file = fopen(filename, "wb");
	fwrite(ColorTable, sizeof(ColorTable), 1, file);
	fclose(file);
}

//-----------------------------------------------------------------------------
// PARSE IMAGE
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Invoke the selected mode's exporter
bool ParseImage(ExportParameters* param, ExporterImg* exp)
{
	switch (param->mode)
	{
	default:
	case MODE_Bitmap:	return ExportBitmap(param, exp);
	case MODE_GM1:		return ExportGM1(param, exp);
	case MODE_GM2:		return ExportGM2(param, exp);
	case MODE_GM2i:		return ExportGM2i(param, exp);
	case MODE_Sprite:	return ExportSprite(param, exp);
	case MODE_Text:		return ExportText(param, exp);
	case MODE_MGLV:		return ExportMGLV(param, exp);
	};
}
