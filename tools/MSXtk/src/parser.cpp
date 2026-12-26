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
#include <cfloat>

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
u8 GetNearestColorIndex(u32 color, const u32* pal, i32 count, i32 offset, ColorDistMode dist)
{
	u8 bestIndex = 0;
	f32 bestWeight = FLT_MAX;

	RGB24 c = RGB24(color);

	for (i32 i = offset; i < count + offset; i++)
	{
		f32 weight = GetColorDistance(RGB24(pal[i]), c, dist);
		if (weight < bestWeight)
		{
			bestWeight = weight;
			bestIndex = (u8)i;
		}
	}

	return bestIndex;
}

//-----------------------------------------------------------------------------
// Ordered dithering matrix: size and type (Bayer: dispersed dots; cluster: clustered dots)
struct DitherMatrixInfo
{
	DitheringMethod Method;
	i32             Size;
	bool            bCluster;
};
const DitherMatrixInfo g_DitherMatrices[] =
{
	{ DITHER_Bayer4,    4,  false },
	{ DITHER_Bayer8,    8,  false },
	{ DITHER_Bayer16,   16, false },
	{ DITHER_Cluster6,  6,  true },
	{ DITHER_Cluster8,  8,  true },
	{ DITHER_Cluster16, 16, true },
};

//-----------------------------------------------------------------------------
// Build an ordered dithering threshold matrix (values in [0:1[)
std::vector<f32> GetDitherMatrix(const DitherMatrixInfo& info)
{
	i32 n = info.Size;
	std::vector<i32> rank(n * n);
	if (info.bCluster) // Rank the cells by distance from the center (dots grow from the center)
	{
		std::vector<i32> order(n * n);
		for (i32 i = 0; i < n * n; i++)
			order[i] = i;
		auto Dist = [n](i32 i) { f32 dx = (i % n) - (n - 1) / 2.f, dy = (i / n) - (n - 1) / 2.f; return dx * dx + dy * dy + atan2f(dy, dx) * 0.001f; };
		std::stable_sort(order.begin(), order.end(), [&](i32 a, i32 b) { return Dist(a) < Dist(b); });
		for (i32 i = 0; i < n * n; i++)
			rank[order[i]] = i;
	}
	else // Bayer matrix: M(2n) = [4M, 4M+2; 4M+3, 4M+1]
	{
		rank[0] = 0;
		for (i32 s = 1; s < n; s *= 2)
			for (i32 y = s - 1; y >= 0; y--)
				for (i32 x = s - 1; x >= 0; x--)
				{
					i32 v = 4 * rank[y * n + x];
					rank[y * n + x] = v;
					rank[y * n + x + s] = v + 2;
					rank[(y + s) * n + x] = v + 3;
					rank[(y + s) * n + x + s] = v + 1;
				}
	}
	std::vector<f32> m(n * n);
	for (i32 i = 0; i < n * n; i++)
		m[i] = (rank[i] + 0.5f) / (n * n);
	return m;
}

//-----------------------------------------------------------------------------
// Dither an image with the given palette entries [first:first+count[
// Each pixel is replaced by a palette color. Transparent pixels are kept and get no error.
bool DitherToPalette(u32* pixels, i32 width, i32 height, const u32* pal, i32 first, i32 count, DitheringMethod method, ColorDistMode dist, bool bUseTrans, u32 transRGB)
{
	auto IsTrans = [&](u32 c) { return bUseTrans && ((c & 0xFFFFFF) == transRGB); };
	auto Clamp = [](f32 v) { return (v < 0.f) ? 0.f : (v > 255.f) ? 255.f : v; };
	auto Nearest = [&](f32 r, f32 g, f32 b) { return GetNearestColorIndex(((u32)Clamp(r) << 16) | ((u32)Clamp(g) << 8) | (u32)Clamp(b), pal, count, first, dist); };

	if (method == DITHER_Floyd) // Error diffusion: 7/16 right, 3/16 bottom-left, 5/16 bottom, 1/16 bottom-right
	{
		std::vector<f32> err((size_t)(width + 2) * 2 * 3, 0.f); // 2 lines of errors (with 1 pixel margin on each side)
		for (i32 y = 0; y < height; y++)
		{
			f32* cur = &err[(size_t)((y & 1) * (width + 2)) * 3];
			f32* next = &err[(size_t)(((y + 1) & 1) * (width + 2)) * 3];
			std::fill(next, next + (width + 2) * 3, 0.f);
			for (i32 x = 0; x < width; x++)
			{
				u32& p = pixels[y * width + x];
				if (IsTrans(p))
					continue;
				RGB24 c(p);
				f32* e = &cur[(x + 1) * 3];
				f32 v[3] = { c.R + e[0], c.G + e[1], c.B + e[2] };
				u32 out = pal[Nearest(v[0], v[1], v[2])] & 0xFFFFFF;
				RGB24 o(out);
				f32 d[3] = { Clamp(v[0]) - o.R, Clamp(v[1]) - o.G, Clamp(v[2]) - o.B };
				for (i32 k = 0; k < 3; k++)
				{
					cur[(x + 2) * 3 + k] += d[k] * 7.f / 16.f;
					next[(x + 0) * 3 + k] += d[k] * 3.f / 16.f;
					next[(x + 1) * 3 + k] += d[k] * 5.f / 16.f;
					next[(x + 2) * 3 + k] += d[k] * 1.f / 16.f;
				}
				p = (p & 0xFF000000) | out;
			}
		}
		return true;
	}

	for (const DitherMatrixInfo& info : g_DitherMatrices) // Ordered dithering: threshold added to each component before the nearest color search
	{
		if (info.Method != method)
			continue;
		std::vector<f32> m = GetDitherMatrix(info);
		f32 spread = 255.f / cbrtf((f32)count); // Average gap between palette colors
		for (i32 y = 0; y < height; y++)
			for (i32 x = 0; x < width; x++)
			{
				u32& p = pixels[y * width + x];
				if (IsTrans(p))
					continue;
				RGB24 c(p);
				f32 t = (m[(y % info.Size) * info.Size + (x % info.Size)] - 0.5f) * spread;
				p = (p & 0xFF000000) | (pal[Nearest(c.R + t, c.G + t, c.B + t)] & 0xFFFFFF);
			}
		return true;
	}
	return false;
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
// Export data packed with a generic compressor (see MSXtk_Packer.h)
// The compressor options are the ones set from the command line (see MSX::ParsePackerOption).
bool ExportCompressed(ExportParameters* param, ExporterImg* exp, const std::vector<u8>& data)
{
	if (data.empty())
		return true;

	MSX::MSXtk_Packer* packer = MSX::GetPacker(param->comp);
	std::vector<u8> packed;
	if (!packer->PackChecked(data, packed))
	{
		printf("Error: %s compression failed!\n", packer->GetDesc());
		exp->SetError();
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
	std::unique_ptr<FIBITMAP, decltype(&FreeImage_Unload)> dib(LoadImage(filename.c_str()), FreeImage_Unload);
	if (!dib)
	{
		printf("Error: Fail to load %s!\n", filename.c_str());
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
	case MODE_MC:		return ExportMC(param, exp);
	case MODE_MGV:		return ExportMGV(param, exp);
	};
}
