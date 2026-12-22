//_____________________________________________________________________________
//   ▄ ▄  ▄▄▄ ▄▄ ▄ ▄                                                      
//  ██▀█ ▀█▄  ▀█▄▀ ▄  ▄█▄█ ▄▀██                                           
//  ██ █ ▄▄█▀ ██ █ ██ ██ █  ▀██                                           
//__________________________▀▀_________________________________________________
//
// by Guillaume "Aoineko" Blanchard (aoineko@free.fr)
// available on GitHub (https://github.com/aoineko-fr/MSXimg)
// under CC BY-SA license (https://creativecommons.org/licenses/by-sa/2.0/)
#pragma once

// std
#include <string>
#include <vector>

// FreeImage
#include "FreeImage.h"
// MSXi
#include "color.h"
#include "exporter.h"
#include "image.h"

//-----------------------------------------------------------------------------
// Public interface
//-----------------------------------------------------------------------------

// Invoke the selected mode's exporter
bool ParseImage(ExportParameters* param, ExporterImg* exp);


//-----------------------------------------------------------------------------
// Shared helpers (parser.cpp)
//-----------------------------------------------------------------------------

extern u32 CustomPalette[64];

// Get palette
u32* GetPalette(ExportParameters* param);

// Get nearest color index in the palette entries [offset:offset+count[
u8 GetNearestColorIndex(u32 color, const u32* pal, i32 count, i32 offset, ColorDistMode dist = COLORDIST_RGB);

// Dither an image with the given palette entries [first:first+count[ (Floyd-Steinberg or ordered dithering)
// Each pixel is replaced by a palette color. Transparent pixels are kept and get no error.
bool DitherToPalette(u32* pixels, i32 width, i32 height, const u32* pal, i32 first, i32 count, DitheringMethod method, ColorDistMode dist, bool bUseTrans, u32 transRGB);

// Get 8-bit GRB color
u8 GetGBR8(u32 color, bool bUseTrans, u32 transRGB);

// Get 16-bit GBR color
u16 GetGBR16(u32 color, bool bUseTrans, u32 transRGB);

// Export a table
void ExportTable(ExportParameters* param, ExporterImg* exp, const std::vector<u8>& data, u32 modX);

// Export data packed with a generic compressor (see MSXtk_compress.h)
bool ExportCompressed(ExportParameters* param, ExporterImg* exp, const std::vector<u8>& data);

// Prepare image for export
FIBITMAP* GetPreparedImage(std::string filename, ExportParameters* param, bool bCrop = false);

// Check that a rectangle is inside the image (display an error if not)
bool CheckImageRect(const c8* name, i64 x, i64 y, i64 width, i64 height, i32 imageX, i32 imageY);

//-----------------------------------------------------------------------------
// Palette helpers (parser_bitmap.cpp)
//-----------------------------------------------------------------------------

// Prepare the palette of the palette color modes (input, custom or partial palette in CustomPalette)
bool PreparePalette(FIBITMAP* dib32, ExportParameters* param, u32 transRGB, bool bReduceColor, i32 left, i32 top, i32 right, i32 bottom);

// Export the palette tables (input, custom or partial palette, and their modified versions)
void ExportPalettes(ExportParameters* param, ExporterImg* exp);

// Reduce color to the 9-bit precision of the VDP (except with 24-bits palette)
u32 ColorRGB(u32 color, ExportParameters* param);

// Reduce color to the precision of the output palette (R5G5B5 for 24-bits palette, else R3G3B3)
u32 ReducePaletteColor(u32 color, ExportParameters* param);

// Get the first palette index usable by opaque pixels (index 0 is reserved for transparent pixels)
i32 GetFirstColorIndex(ExportParameters* param);

// Get palette index of a color (transparent pixel use index 0)
u8 GetPaletteIndex(u32 rgb, ExportParameters* param, u32 transRGB);

//-----------------------------------------------------------------------------
// Mode exporters
//-----------------------------------------------------------------------------

// Export bitmap image (parser_bitmap.cpp)
bool ExportBitmap(ExportParameters* param, ExporterImg* exp);

// Export GM1 image (parser_tilemap.cpp)
bool ExportGM1(ExportParameters* param, ExporterImg* exp);

// Export GM2 image (parser_tilemap.cpp)
bool ExportGM2(ExportParameters* param, ExporterImg* exp);

// Export GM2i image (parser_tilemap.cpp)
bool ExportGM2i(ExportParameters* param, ExporterImg* exp);

// Export sprite sheet (parser_sprite.cpp)
bool ExportSprite(ExportParameters* param, ExporterImg* exp);

// Export TEXT image (parser_text.cpp)
bool ExportText(ExportParameters* param, ExporterImg* exp);

// Export Multicolor image (parser_tilemap.cpp)
bool ExportMC(ExportParameters* param, ExporterImg* exp);

// Convert multiple images into MGV video data (parser_mgv.cpp)
bool ExportMGV(ExportParameters* param, ExporterImg* exp);