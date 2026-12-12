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
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <map>
// FreeImage
#include "FreeImage.h"
// MSXtk
#include "MSXtk.h"
// MSXimg
#include "MSXimg.h"
#include "color.h"
#include "exporter.h"
#include "image.h"
#include "parser.h"

/// Remove the filename extension (if any)
std::string RemoveExt(const std::string& str)
{
	size_t lastdot = str.find_last_of(".");
	if (lastdot == std::string::npos)
		return str;
	return str.substr(0, lastdot);
}

/// Check if a file exist
bool FileExists(const std::string& filename)
{
	FILE* file;
	file = fopen(filename.c_str(), "r");
	if (file != NULL)
	{
		fclose(file);
		return true;
	}
	return false;
}

/// Check if 2 string are equal
//bool MSX::StrEqual(const c8* str1, const c8* str2)
//{
//	return (_stricmp(str1, str2) == 0);
//}

//-----------------------------------------------------------------------------
// Main
//-----------------------------------------------------------------------------

// Debug
//const char* ARGV[] = { "", "testcases/cars.png", "-out", "testcases/sprt_car_1.h", "-pos", "0", "0", "-size", "13", "11", "-num", "16", "1", "-name", "g_Car1", "-trans", "0xE300E3", "-compress", "cropline16", "-copy", "testcases/cmsx.txt" };
//const char* ARGV[] = { "", "testcases/cars.png", "-out", "testcases/sprt_car_1.h", "-pos", "0", "0", "-size", "13", "11", "-num", "16", "1", "-name", "g_Car1", "-trans", "0xE300E3", "-compress", "cropline32" };
//const char* ARGV[] = { "", "testcases/track_tiles.png", "-out", "testcases/sprt_track.h", "-pos", "0", "0", "-size", "32", "32", "-num", "8", "4", "-name", "g_TrackTiles", "-trans", "0xDA48AA", "-bpc", "1", "-compress", "crop256", "-dither", "cluster8" };
//const char* ARGV[] = { "", "testcases/test_sprt.png", "-out", "testcases/sprt_player.h", "-pos", "0", "0", "-size", "16", "16", "-num", "11", "8", "-name", "g_PlayerSprite", "-trans", "0x336600", "-bpc", "4", "-pal", "custom", "-compress", "best" };
//const char* ARGV[] = { "", "testcases/cmsx_9.png", "-out", "testcases/cmsx_9.h", "-pos", "0", "0", "-size", "8", "12", "-gap", "0", "4", "-num", "16", "6", "-name", "cmsx_9", "-trans", "0x000000", "-bpc", "1", "-skip", "-font", "8", "8", "!", "_" };
//const char* ARGV[] = { "", "testcases/Court.png", "-out", "testcases/court.h", "-name", "g_Court", "-mode", "g2" };
//const char* ARGV[] = { "", "testcases/players16.png", "-out", "testcases/players16.h", "-mode", "s16", "-pos", "0", "0", "-size", "16", "24", "-num", "13", "1", };
//const char* ARGV[] = { "", "testcases/players.png", "-out", "testcases/players.h", "-mode", "sprt", "-pos", "0", "0", "-size", "16", "32", "-num", "9", "3", "-name", "g_Player1", "-compress", "rlep", "-at", "0x0010",
//	"-l", "i16", "0", "0",  "1", "1", "0x010101",													// Black 1
//	"-l", "i16", "0", "0",  "1", "1", "0x010101", "0x5955E0", "0x3AA241", "0xCCCCCC", "0xDB6559",	// Black 2
//	"-l", "i16", "0", "8",  "1", "1", "0x8076F1", "0x3EB849", "0x5955E0", "0x3AA241",				// Cloth
//	"-l", "i16", "0", "0",  "1", "1", "0xFFFFFF", "0xCCCCCC",										// White
//	"-l", "i16", "0", "0",  "1", "1", "0xFF897D", "0xDB6559",										// Skin
//	"-l", "i8",  "0", "16", "2", "1", "0x010101",													// Black 1
//	"-l", "i8",  "0", "16", "2", "1", "0x010101", "0x5955E0", "0x3AA241", "0xCCCCCC", "0xDB6559",	// Black 2
//	"-l", "i8",  "0", "16", "2", "1", "0xFFFFFF", "0xCCCCCC",										// White
//	"-l", "i8",  "0", "16", "2", "1", "0xFF897D", "0xDB6559" };										// Skin
//const char* ARGV[] = { "", "testcases/score.png", "-out", "testcases/data_score.h", "-mode", "gm2", "-def", "-name", "g_DataScore", "-pos", "0", "0", "-size", "216", "80", "-compress", "rlep",
//	"-l", "gm2",   "0",  "88", "112", "96",
//	"-l", "gm2", "112",  "80",  "72", "24",
//	"-l", "gm2", "184",  "80",  "72", "24",
//	"-l", "gm2", "112", "104",  "72", "16",
//	"-l", "gm2", "184", "104",  "72", "16", };
//const char* ARGV[] = { "", "testcases/menu.png", "-out", "select.h", "-mode", "gm2", "-name", "g_DataSelect", "-pos", "0", "0", "-size", "256", "96" };
//const char* ARGV[] = { "", "../testcases/poc2.png", "-out", "../testcases/room5.h", "-mode", "gm1", "--noTilesName", "", "-name", "g_DataRoom0", "-pos", "0", "0", "-size", "256", "192" };
//const char* ARGV[] = { "", "../testcases/poc2.png", "-out", "../testcases/room5.bas", "-format", "bas", "-data", "hexaraw", "-mode", "gm1", "-name", "g_DataRoom0", "-pos", "0", "0", "-size", "256", "192" };
//const char* ARGV[] = { "", "../testcases/JoyAndHeron", "-out", "../testcases/JoyAndHeron.mglv", "-mode", "mglv", "-format", "bin", "-size", "256", "144", "-bpc", "4", "-pal", "custom" };
//const char* ARGV[] = { "", "../testcases/JoyAndHeron", "-out", "../testcases/JoyAndHeron.h", "-mode", "mglv", "-format", "c", "-size", "256", "144", "-bpc", "4", "-pal", "custom" };
//const char* ARGV[] = { "", "../testcases/image03.png", "-out", "../testcases/screen0.h", "-mode", "sc0", "-size", "150", "150" };
//const char* ARGV[] = { "", "../testcases/cursor.png", "-out", "../testcases/cursor.h", "-mode", "bmp", "-bpc", "4", "-pal", "partial", "2", "0x000000", "0xFFFFFF", "--paloff", "0", "--palcount", "16", "-pos", "0", "32", "-size", "256", "16" };
//const char* ARGV[] = { "", "C:/dev/MSX/MSXgl/projects/samples/datasrc/img/data_bg.png", "-out", "../testcases/gm2i.h", "-mode", "gm2i", "-pos", "0", "96", "-size", "256", "40" };
//#define DEBUG_ARGS

/** Main entry point
	Usage: MSXimg inFile -pos x y -size x y -num x y -out outFile -palette [16|256]
*/
int main(int argc, const char* argv[])
{
	// for debug purpose
#ifdef DEBUG_ARGS
	argc = sizeof(ARGV) / sizeof(ARGV[0]);
	argv = ARGV;
#endif

	MSX::FileFormat outFormat = MSX::FILEFORMAT_Auto;
	ExportParameters param;
	bool bAutoCompress = false;
	bool bBestCompress = false;
	bool bCopyDefault = false;

	// Set the export mode, color mode and bits-per-color
	auto setMode = [&param](MSXi_Mode mode, i32 bpc, ColorMode color)
	{
		param.mode = mode;
		param.bpc = bpc;
		param.colorMode = color;
	};
	// Set the color mode and bits-per-color
	auto setColor = [&param](ColorMode color, i32 bpc)
	{
		param.colorMode = color;
		param.bpc = bpc;
	};
	// Read the input palette colors count and values
	auto readPalette = [&param](MSX::CLIArgs& a)
	{
		param.palInCount = (i32)a.Int(1, 64);
		param.palInput.clear();
		for (i32 j = 0; (j < param.palInCount) && !a.HasError(); j++)
			param.palInput.push_back(a.UInt());
	};
	// Read a layer parameters and colors
	auto readLayer = [&param](MSX::CLIArgs& a, bool size16, bool include)
	{
		Layer l;
		l.size16 = size16;
		l.include = include;
		l.posX = a.Int();
		l.posY = a.Int();
		l.numX = a.UInt();
		l.numY = a.UInt();
		while (a.HasValue() && !a.HasError())
			l.colors.push_back(a.UInt());
		if (l.colors.size() == 0)
			l.colors.push_back(include ? 0xFFFFFF : 0x000000);
		param.layers.push_back(l);
	};

	MSX::CLI cli("MSXimg", MSXi_VERSION, "Image converter for MSX development");
	cli.SetUsage("MSXimg <filename> [options]");
	cli.SetWidth(16);

	//.........................................................................
	cli.AddGroup("General options:");
	cli.AddPositional("filename", "Input filename. Can be 8, 16, 24 or 32 bits image\nSupported format: BMP, JPEG, PCX, PNG, TGA, PSD, GIF, etc.", [&param](MSX::CLIArgs& a) { param.inFile = a.Str(); });
	cli.AddOption("-out", "outFile", "Output filename", [&param](MSX::CLIArgs& a) { param.outFile = a.Str(); });
	cli.AddOption("-format", "?", "Output file format")
		.Value("auto", "Auto-detected from output file extension (default)", [&outFormat](MSX::CLIArgs&) { outFormat = MSX::FILEFORMAT_Auto; })
		.Value("c|h", "C header file output (auto selected for .H or .INC file)", [&outFormat](MSX::CLIArgs&) { outFormat = MSX::FILEFORMAT_C; })
		.Value("asm", "Assembler header file output (auto selected for .ASM or .S file)", [&outFormat](MSX::CLIArgs&) { outFormat = MSX::FILEFORMAT_Asm; })
		.Value("bas", "BASIC listing file output (auto selected for .BAS or .LST file)", [&outFormat](MSX::CLIArgs&) { outFormat = MSX::FILEFORMAT_BASIC; })
		.Value("bin", "Raw binary data image (auto selected for .BIN or .ROW file)", [&outFormat](MSX::CLIArgs&) { outFormat = MSX::FILEFORMAT_Bin; });
	cli.AddOption("-name", "name", "Name of the table to generate", [&param](MSX::CLIArgs& a) { param.tabName = a.Str(); });
	cli.AddOption("-mode", "?", "Exporter mode")
		.Value("bmp", "Export image as bitmap (default)", [&param](MSX::CLIArgs&) { param.mode = MODE_Bitmap; })
		.Value("txt", "Generate all tables for Text mode 1 or 2 (Screen 0)", [setMode](MSX::CLIArgs&) { setMode(MODE_Text, 1, COLORMODE_P1); })
		.Value("gm1", "Generate all tables for Graphic mode 1 (Screen 1)", [setMode](MSX::CLIArgs&) { setMode(MODE_GM1, 4, COLORMODE_P4); })
		.Value("gm2", "Generate all tables for Graphic mode 2 or 3 (Screen 2 or 4)", [setMode](MSX::CLIArgs&) { setMode(MODE_GM2, 4, COLORMODE_P4); })
		.Value("gm2i", "Generate all tables for Graphic mode 2 with interlaced colors", [setMode](MSX::CLIArgs&) { setMode(MODE_GM2i, 4, COLORMODE_P4); })
		.Value("sprt", "Export 16x16 sprites with specific block ordering", [&param](MSX::CLIArgs&) { param.mode = MODE_Sprite; })
		.Value("mglv", "MGLV video format from multiple image", [&param](MSX::CLIArgs&) { param.mode = MODE_MGLV; })
		.Text("Can also be any of those presets:")
		.Value("sc0|t1", "Screen mode 0 (text, 40x24)", [setMode](MSX::CLIArgs&) { setMode(MODE_Text, 1, COLORMODE_P1); })
		.Value("sc1", "Screen mode 1 (tile, 32x24)", [setMode](MSX::CLIArgs&) { setMode(MODE_GM1, 4, COLORMODE_P4); })
		.Value("sc2", "Screen mode 2 (tile, 32x24)", [setMode](MSX::CLIArgs&) { setMode(MODE_GM2, 4, COLORMODE_P4); })
		.Value("sc0_w80|t2", "Screen mode 0 (text, 80x24)", [setMode](MSX::CLIArgs&) { setMode(MODE_Text, 2, COLORMODE_P2); })
		.Value("sc4|gm3", "Screen mode 4 (tile, 32x24)", [setMode](MSX::CLIArgs&) { setMode(MODE_GM2, 4, COLORMODE_P4); })
		.Value("sc5|gm4", "Screen mode 5 (bmp, 256x212, 16 colors)", [setMode](MSX::CLIArgs&) { setMode(MODE_Bitmap, 4, COLORMODE_P4); })
		.Value("sc6|gm5", "Screen mode 6 (bmp, 512x212, 4 colors)", [setMode](MSX::CLIArgs&) { setMode(MODE_Bitmap, 2, COLORMODE_P2); })
		.Value("sc7|gm6", "Screen mode 7 (bmp, 512x212, 16 colors)", [setMode](MSX::CLIArgs&) { setMode(MODE_Bitmap, 4, COLORMODE_P4); })
		.Value("sc8|gm7", "Screen mode 8 (bmp, 256x212, 256 colors)", [setMode](MSX::CLIArgs&) { setMode(MODE_Bitmap, 8, COLORMODE_RGB8); })
		.Value("sc10|sc11|yjkp", "Screen mode 10 (bmp, 256x212, 12499 colors)", [setMode](MSX::CLIArgs&) { setMode(MODE_Bitmap, 8, COLORMODE_YJKP); })
		.Value("sc12|yjk", "Screen mode 12 (bmp, 256x212, 19268 colors)", [setMode](MSX::CLIArgs&) { setMode(MODE_Bitmap, 8, COLORMODE_YJK); })
		.Value("b0|b1|b2|b3|b4|b5|b6|b7", "V9990's bitmap screen mode (same as bmp)", [&param](MSX::CLIArgs&) { param.mode = MODE_Bitmap; });
	cli.AddOption("-pos", "x y", "Start position in the input image", [&param](MSX::CLIArgs& a) { param.posX = a.Int(); param.posY = a.Int(); });
	cli.AddOption("-size", "x y", "Width/height of a block to export (if 0, use image size)", [&param](MSX::CLIArgs& a) { param.sizeX = a.Int(); param.sizeY = a.Int(); });
	cli.AddOption("-num", "x y", "Number of block to export (columns/rows number)", [&param](MSX::CLIArgs& a) { param.numX = a.Int(); param.numY = a.Int(); });
	cli.AddOption("-gap", "x y", "Gap between blocks in pixels", [&param](MSX::CLIArgs& a) { param.gapX = a.Int(); param.gapY = a.Int(); });
	cli.AddOption("-l", "? sx sy nx ny col1 [col2 col3 ...]", "\nLayer including the given color(s) (coordinate are relative to each expoted block)")
		.Value("i8", "Include 8x8 sprites layer with only provided colors", [readLayer](MSX::CLIArgs& a) { readLayer(a, false, true); })
		.Value("i16", "Include 16x16 sprites layer with only provided colors", [readLayer](MSX::CLIArgs& a) { readLayer(a, true, true); })
		.Value("e8", "Exclude 8x8 sprites layer with all colors but the provided ones", [readLayer](MSX::CLIArgs& a) { readLayer(a, false, false); })
		.Value("e16", "Exclude 16x16 sprites layer with all colors but the provided ones", [readLayer](MSX::CLIArgs& a) { readLayer(a, true, false); })
		.Value("gm2", "Tiles layout layer (GM1 & GM2 modes; nx/ny are in pixels)", [readLayer](MSX::CLIArgs& a) { readLayer(a, false, true); })
		.Text(" sx/sy is layer start position in pixel in a block")
		.Text(" nx/ny is layer size in sprite count (1 equal 8 or 16 according to sprite size)")
		.Text(" Colors are in RGB 24 bits format (0xFFFFFF)");
	cli.AddReturnSize();
	cli.AddOption("-ret0", "", "Return 0 on success and 1 on error (default; kept for compatibility)");
	cli.AddHelp("-help");

	//.........................................................................
	cli.AddGroup("Color options:");
	cli.AddOption("-trans", "color", "Transparency color (in RGB 24 bits format : 0xFFFFFF)", [&param](MSX::CLIArgs& a) { param.transColor = a.UInt(); param.bUseTrans = true; });
	cli.AddOption("-opacity", "color", "Opacity color (in RGB 24 bits format : 0xFFFFFF). All other colors are considered transparent", [&param](MSX::CLIArgs& a) { param.opacityColor = a.UInt(); param.bUseOpacity = true; });
	cli.AddOption("-bpc", "?", "Number of bits per color for the output image (support 1, 4 and 8-bits)")
		.Value("1", "1-bit black & white (0: tranparency or black, 1: other colors)", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_P1, 1); })
		.Value("2", "2-bit index in 4 colors palette", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_P2, 2); })
		.Value("4", "4-bits index in 16 colors palette", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_P4, 4); })
		.Value("8", "8 bits RGB 256 colors (format: [G:3|R:3|B2]; default)", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_RGB8, 8); })
		.Value("16", "16-bits RGB colors  (format: [G:5|R:5|B5])", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_RGB16, 16); });
	cli.AddOption("-color", "?", "Color mode for bitmap export (override -bpc)")
		.Value("p1", "1-bit black & white (same as -bpc 1)", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_P1, 1); })
		.Value("p2", "2-bit palette (4 colors; same as -bpc 2)", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_P2, 2); })
		.Value("p4", "4-bit palette (16 colors; same as -bpc 4)", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_P4, 4); })
		.Value("p6", "6-bit palette (64 colors; v9990 only)", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_P6, 8); })
		.Value("rgb8", "8-bit RGB (256 colors; same as -bpc 8)", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_RGB8, 8); })
		.Value("rgb16", "16-bit RGB (32768 colors; same as -bpc 16; v9990 only)", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_RGB16, 16); })
		.Value("yjk", "8-bit YJK decoder (19268 colors; width must be a multiple of 4)", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_YJK, 8); })
		.Value("yjkp", "8-bit YJK Decoder + palette (12615 colors; width must be a multiple of 4)", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_YJKP, 8); })
		.Value("yuv", "8-bit YUV decoder (19268 colors; width must be a multiple of 4; v9990 only)", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_YUV, 8); })
		.Value("yuvp", "8-bit YUV Decoder + palette (12615 colors; width must be a multiple of 4; v9990 only)", [setColor](MSX::CLIArgs&) { setColor(COLORMODE_YUVP, 8); });
	cli.AddOption("-pal", "?", "Palette to use for 16 colors mode")
		.Value("msx1", "Use default MSX1 palette", [&param](MSX::CLIArgs&) { param.palType = PALETTE_MSX1; })
		.Value("msx2", "Use default MSX2 palette", [&param](MSX::CLIArgs&) { param.palType = PALETTE_MSX2; })
		.Value("custom", "Generate a custom palette and add it to the output file", [&param](MSX::CLIArgs&) { param.palType = PALETTE_Custom; })
		.ValueArgs("input", "n [c1 c2 ...]", "Use the following colors for conversion", [&param, readPalette](MSX::CLIArgs& a)
			{
				param.palType = PALETTE_Input;
				readPalette(a);
				param.palOutCount = param.palInCount;
			})
		.ValueArgs("partial", "n [c1 c2 ...]", "Use the following colors as base for custom palette", [&param, readPalette](MSX::CLIArgs& a)
			{
				param.palType = PALETTE_Partial;
				readPalette(a);
			});
	cli.AddOption("--palcount|-palcount", "n", "Number of color in the custom palette to create (default: 15)", [&param](MSX::CLIArgs& a) { param.palOutCount = a.Int(); });
	cli.AddOption("--paloff|-paloff", "n", "Index offset of the palette (default: 1)", [&param](MSX::CLIArgs& a) { param.palOffset = a.Int(); });
	cli.AddFlag("--pal24|-pal24", "Use 24-bits palette (for v9990; default: false)", param.pal24);
	cli.AddFlag("--palcrop|-palcrop", "Generate the palette only from the exported area instead of the whole image (bitmap mode; default: false)", param.bPalCrop);
	cli.AddOption("--palmod|-palmod", "s c", "Create a modified version of the palette (percentage of scale and contrast)", [&param](MSX::CLIArgs& a)
		{
			PaletteMod mod;
			mod.id = (i32)param.palMod.size();
			mod.scale = a.Int();
			mod.contrast = a.Int();
			param.palMod.push_back(mod);
		});
	cli.AddOption("-dither", "?", "Dithering method (for 1-bit color only)")
		.Value("none", "No dithering (default)", [&param](MSX::CLIArgs&) { param.dither = DITHER_None; })
		.Value("floyd", "Floyd & Steinberg error diffusion algorithm", [&param](MSX::CLIArgs&) { param.dither = DITHER_Floyd; })
		.Value("bayer4", "Bayer ordered dispersed dot dithering (order 2 - 4x4 - dithering matrix)", [&param](MSX::CLIArgs&) { param.dither = DITHER_Bayer4; })
		.Value("bayer8", "Bayer ordered dispersed dot dithering (order 3 - 8x8 - dithering matrix)", [&param](MSX::CLIArgs&) { param.dither = DITHER_Bayer8; })
		.Value("bayer16", "Bayer ordered dispersed dot dithering (order 4 - 16x16 dithering matrix)", [&param](MSX::CLIArgs&) { param.dither = DITHER_Bayer16; })
		.Value("cluster6", "Ordered clustered dot dithering (order 3 - 6x6 matrix)", [&param](MSX::CLIArgs&) { param.dither = DITHER_Cluster6; })
		.Value("cluster8", "Ordered clustered dot dithering (order 4 - 8x8 matrix)", [&param](MSX::CLIArgs&) { param.dither = DITHER_Cluster8; })
		.Value("cluster16", "Ordered clustered dot dithering (order 8 - 16x16 matrix)", [&param](MSX::CLIArgs&) { param.dither = DITHER_Cluster16; });

	//.........................................................................
	cli.AddGroup("Transformations:");
	cli.AddFlag("-vflip", "Vertical flip", param.flipV);
	cli.AddFlag("-hflip", "Horizontal flip", param.flipH);
	cli.AddOption("-rot", "x", "Rotate image by X degrees (integer value)", [&param](MSX::CLIArgs& a) { param.rotAngle = (f32)a.Int(); });
	cli.AddOption("-resize", "x y", "Resize the image to the given width & height (before starting export)", [&param](MSX::CLIArgs& a) { param.scaleX = (u16)a.UInt(UINT16_MAX); param.scaleY = (u16)a.UInt(UINT16_MAX); });
	cli.AddOption("-filter", "?", "Resize image filter")
		.Value("box", "Box, pulse, Fourier window, 1st order (constant) B-Spline", [&param](MSX::CLIArgs&) { param.scaleFilter = FILTER_Box; })
		.Value("bilinear", "Bilinear filter", [&param](MSX::CLIArgs&) { param.scaleFilter = FILTER_Bilinear; })
		.Value("bspline", "4th order(cubic) B - Spline", [&param](MSX::CLIArgs&) { param.scaleFilter = FILTER_BSpline; })
		.Value("bicubic", "Mitchell and Netravali's two-param cubic filter", [&param](MSX::CLIArgs&) { param.scaleFilter = FILTER_Bicubic; })
		.Value("catmull", "Catmull - Rom spline, Overhauser spline (default)", [&param](MSX::CLIArgs&) { param.scaleFilter = FILTER_Catmull; })
		.Value("lanczos", "Lanczos - windowed sinc filter", [&param](MSX::CLIArgs&) { param.scaleFilter = FILTER_Lanczos; });
	MSX::CLIOption& comp = cli.AddOption("-compress", "?", "Compress mode");
	comp.Value("none", "No compression (default)", [&param](MSX::CLIArgs&) { param.comp = MSX::COMPRESS_None; })
		.Text("Bitmap mode:")
		.Value("crop16", "Crop image to non transparent area (4-bits, max size 16x16)", [&param](MSX::CLIArgs&) { param.comp = MSX::COMPRESS_Crop16; })
		.Value("cropline16", "Crop image to non transparent area (4-bits per line, max size 16x16)", [&param](MSX::CLIArgs&) { param.comp = MSX::COMPRESS_CropLine16; })
		.Value("crop32", "Crop image to non transparent area (5-bits, max size 32x32)", [&param](MSX::CLIArgs&) { param.comp = MSX::COMPRESS_Crop32; })
		.Value("cropline32", "Crop image to non transparent area (5-bits per line, max size 32x32)", [&param](MSX::CLIArgs&) { param.comp = MSX::COMPRESS_CropLine32; })
		.Value("crop256", "Crop image to non transparent area (8-bits, max size 256x256)", [&param](MSX::CLIArgs&) { param.comp = MSX::COMPRESS_Crop256; })
		.Value("cropline256", "Crop image to non transparent area (8-bits per line, max size 256x256)", [&param](MSX::CLIArgs&) { param.comp = MSX::COMPRESS_CropLine256; })
		.Value("rle0", "Run-length encoding of transparent blocs (7-bits for block length)", [&param](MSX::CLIArgs&) { param.comp = MSX::COMPRESS_RLE0; })
		.Value("rle4", "Run-length encoding for all colors (4-bits for block length)", [&param](MSX::CLIArgs&) { param.comp = MSX::COMPRESS_RLE4; })
		.Value("rle8", "Run-length encoding for all colors (8-bits for block length)", [&param](MSX::CLIArgs&) { param.comp = MSX::COMPRESS_RLE8; })
		.Value("auto", "Determine a good compression method according to parameters", [&bAutoCompress](MSX::CLIArgs&) { bAutoCompress = true; })
		.Value("best", "Search for best compressor according to input parameters (smallest data)", [&bBestCompress](MSX::CLIArgs&) { bBestCompress = true; })
		.Text("Sprite, GM1, GM2 and text modes:");
	for (const std::unique_ptr<MSX::Packer>& p : MSX::GetPackers())
	{
		MSX::Compressor id = p->GetId();
		comp.Value(p->GetName(), MSX::Format("%s (unpack: %s)", p->GetDesc(), p->GetUnpacker()), [&param, id](MSX::CLIArgs&) { param.comp = id; });
	}
	cli.AddFlag("-skip", "Skip empty sprites (default: false)", param.bSkipEmpty);

	//.........................................................................
	cli.AddGroup("Exporter options:");
	cli.AddOption("-data", "?", "Text format for numbers")
		.Value("dec", "Decimal data (c & asm)", [&param](MSX::CLIArgs&) { param.format = MSX::DATAFORMAT_Decimal; })
		.Value("hexa", "Default hexadecimal data (depend on langage; default)", [&param](MSX::CLIArgs&) { param.format = MSX::DATAFORMAT_Hexa; })
		.Value("hexa0x", "Hexadecimal data (0xFF; c & asm)", [&param](MSX::CLIArgs&) { param.format = MSX::DATAFORMAT_HexaC; })
		.Value("hexaH", "Hexadecimal data (0FFh; asm only)", [&param](MSX::CLIArgs&) { param.format = MSX::DATAFORMAT_HexaASM; })
		.Value("hexa$", "Hexadecimal data ($FF; asm only)", [&param](MSX::CLIArgs&) { param.format = MSX::DATAFORMAT_HexaPascal; })
		.Value("hexa&H", "Hexadecimal data (&HFF; basic only)", [&param](MSX::CLIArgs&) { param.format = MSX::DATAFORMAT_HexaBasic; })
		.Value("hexa&", "Hexadecimal data (&FF)", [&param](MSX::CLIArgs&) { param.format = MSX::DATAFORMAT_HexaAnd; })
		.Value("hexa#", "Hexadecimal data (#FF; asm only)", [&param](MSX::CLIArgs&) { param.format = MSX::DATAFORMAT_HexaSharp; })
		.Value("hexaraw", "Hexadecimal data without prefix (FF)", [&param](MSX::CLIArgs&) { param.format = MSX::DATAFORMAT_HexaRaw; })
		.Value("bin", "Binary data (11001100b; asm only)", [&param](MSX::CLIArgs&) { param.format = MSX::DATAFORMAT_Binary; })
		.Value("bin0b", "Binary data (0b11001100)", [&param](MSX::CLIArgs&) { param.format = MSX::DATAFORMAT_BinaryC; })
		.Value("binB", "Binary data (11001100B)", [&param](MSX::CLIArgs&) { param.format = MSX::DATAFORMAT_BinaryASM; });
	cli.AddOption("-asm", "?", "Assembler number format")
		.Value("sdasz80", "SDCC format (default)", [&param](MSX::CLIArgs&) { param.syntax = MSX::ASMSYNTAX_sdasz80; })
		.Value("tniasm", "tniASM format", [&param](MSX::CLIArgs&) { param.syntax = MSX::ASMSYNTAX_tniASM; })
		.Value("asmsx", "asMSX format", [&param](MSX::CLIArgs&) { param.syntax = MSX::ASMSYNTAX_asMSX; })
		.Value("sjasm", "Sjasm format", [&param](MSX::CLIArgs&) { param.syntax = MSX::ASMSYNTAX_Sjasm; });
	cli.AddFlag("-idx", "Add images index table (default: false)", param.bAddIndex);
	cli.AddFlag("-notitle", "Don't print the ASCII-art title in top of exported text file", param.bTitle, false);
	cli.AddFlag("-nodate", "Don't print the generation date", param.bDate, false);
	cli.AddOption("-copy", "[file]", "Add copyright information from text file\nIf file name is empty, search for <inputFile>.txt", [&param, &bCopyDefault](MSX::CLIArgs& a)
		{
			param.bAddCopy = true;
			if (a.HasValue())
				param.copyFile = a.Str();
			else
				bCopyDefault = true;
		});
	cli.AddFlag("-head", "Add a header table contening input parameters (default: false)", param.bAddHeader);
	cli.AddFlag("-bload|--bload", "Add header for BLOAD image (default: false)", param.bBLOAD);
	cli.AddOption("-font", "x y f l", "Add font header (default: false)\nx/y: Font width/heigt in pixels\nf/l: ASCII code of the first/last character to export\nCan be a character (like: &) or an integer", [&param](MSX::CLIArgs& a)
		{
			param.bAddFont = true;
			param.fontX = (u8)a.UInt(UINT8_MAX);
			param.fontY = (u8)a.UInt(UINT8_MAX);
			param.fontFirst = (c8)a.Char();
			param.fontLast = (c8)a.Char();
		});
	cli.AddOption("-at", "x", "Data starting address", [&param](MSX::CLIArgs& a) { param.bStartAddr = true; param.startAddr = a.UInt(); });
	cli.AddFlag("-def", "Add defines for each table", param.bDefine);
	MSX::AddPackersOptions(cli);

	//.........................................................................
	cli.AddGroup("GM1 & GM2 specific options:");
	cli.AddOption("-offset", "x", "Offset of layout index for GM1 et GM2 mode (default: 0)", [&param](MSX::CLIArgs& a) { param.offset = (u8)a.UInt(UINT8_MAX); });
	cli.AddFlag("--tilesComp|--gm2compnames", "Compress also names/layout table (default: false)", param.bTilesCompressNames);
	cli.AddOption("--tilesUnique|--gm2unique", "", "Export all tiles as unique (default: false)", [&param](MSX::CLIArgs&) { param.bTilesUnique = true; param.bTilesName = false; });
	cli.AddFlag("--noTilesName", "Exclude name table (default: false)", param.bTilesName, false);
	cli.AddFlag("--noTilesPattern", "Exclude pattern table (default: false)", param.bTilesPattern, false);
	cli.AddFlag("--noTilesColor", "Exclude color table (default: false)", param.bTilesColor, false);

	//.........................................................................
	cli.AddGroup("GM2i specific options:");
	cli.AddOption("-flickerPenalty", "n", "Luminance flicker penalty (0-100; 0=off, 100=identical colors)", [&param](MSX::CLIArgs& a) { param.gm2iFlickerPenalty = (u8)a.UInt(100); });

	//.........................................................................
	cli.AddGroup("MGLV options:");
	cli.AddOption("-mglvHead", "x", "File header")
		.Value("full", "Full data header (default)", [&param](MSX::CLIArgs&) { param.mglvConfig.headerMode = MGLV_HEADER_FULL; })
		.Value("short", "Short data header without image information", [&param](MSX::CLIArgs&) { param.mglvConfig.headerMode = MGLV_HEADER_SHORT; })
		.Value("none", "No header", [&param](MSX::CLIArgs&) { param.mglvConfig.headerMode = MGLV_HEADER_NONE; });
	cli.AddOption("-mglvSeg", "x", "Segment size (default: 8)", [&param](MSX::CLIArgs& a) { param.mglvConfig.segmentSize = (u8)a.UInt(UINT8_MAX); });
	cli.AddOption("-mglvFreq", "x", "Movie frequency (default: 60)", [&param](MSX::CLIArgs& a) { param.mglvConfig.freq = (u8)a.UInt(UINT8_MAX); });
	cli.AddOption("-mglvTime", "x", "Duration of image in screen frames (default: 5, for 12 fps at 60 Hz)", [&param](MSX::CLIArgs& a) { param.mglvConfig.frameSkip = (u8)a.UInt(UINT8_MAX); });
	cli.AddFlag("-mglvLoop", "Loop the movie when the end is reached", param.mglvConfig.isLooping);
	cli.AddOption("-mglvMinSkip", "x", "Minimal size of skip chunk (default: 8)", [&param](MSX::CLIArgs& a) { param.mglvConfig.minSkip = (u16)a.UInt(UINT16_MAX); });
	cli.AddOption("-mglvMinFill", "x", "Minimal size of fill chunk (default: 60)", [&param](MSX::CLIArgs& a) { param.mglvConfig.minFill = (u16)a.UInt(UINT16_MAX); });
	cli.AddText(std::string("\n") + MSX::CLI_INTEGER_HELP);

	if (!cli.Parse(argc, argv))
		return cli.GetExitCode();

	//-------------------------------------------------------------------------
	// Validate parameters

	if (bCopyDefault)
		param.copyFile = RemoveExt(param.inFile) + ".txt";

	//.........................................................................
	// Errors
	if (param.outFile == "")
	{
		switch (outFormat)
		{
		case MSX::FILEFORMAT_C:
			param.outFile = RemoveExt(param.inFile) + ".h";
			break;
		case MSX::FILEFORMAT_Asm:
			param.outFile = RemoveExt(param.inFile) + ".asm";
			break;
		case MSX::FILEFORMAT_BASIC:
			param.outFile = RemoveExt(param.inFile) + ".bas";
			break;
		case MSX::FILEFORMAT_Bin:
			param.outFile = RemoveExt(param.inFile) + ".bin";
			break;
		case MSX::FILEFORMAT_Auto:
		default:
			printf("Error: Output file is required if format is set to 'auto'!\n");
			return cli.Exit(false);
		}
	}
	if (param.bBLOAD && (param.mode != MODE_Bitmap))
	{
		printf("Error: BLOAD header is supported only for bitmap mode.\n");
		return cli.Exit(false);
	}
	if ((param.bAddCopy) && (!FileExists(param.copyFile)))
	{
		printf("Error: Copyright file not found (%s)!\n", param.copyFile.c_str());
		return cli.Exit(false);
	}
	if (param.bUseTrans && param.bUseOpacity)
	{
		printf("Error: Transparency and Opacity can't be use together!\n");
		return cli.Exit(false);
	}

	//.........................................................................
	// Warnings
	if ((param.sizeX == 0) || (param.sizeY == 0))
	{
		printf("Warning: sizeX or sizeY is 0. The whole image will be exported.\n");
	}
	if (!param.bUseTrans && (param.comp & MSX::COMPRESS_Crop_Mask))
	{
		printf("Warning: Crop compressor can't be use without transparency color. Crop compressor removed.\n");
		param.comp = MSX::COMPRESS_None;
	}
	if (!param.bUseTrans && (param.comp == MSX::COMPRESS_RLE0))
	{
		printf("Warning: RLE0 compressor can't be use without transparency color. RLE0 compressor removed.\n");
		param.comp = MSX::COMPRESS_None;
	}
	if (((param.bpc == 1) || (param.bpc == 2)) && (param.comp & MSX::COMPRESS_RLE_Mask) && !MSX::IsGenericCompressor(param.comp))
	{
		printf("Warning: RLE compressor can be use only with 4 and 8-bits color format. RLE compressor removed.\n");
		param.comp = MSX::COMPRESS_None;
	}
	if ((param.bpc == 8) && (param.comp == MSX::COMPRESS_RLE4))
	{
		printf("Warning: RLE4 compressor have no advantage with 8-bits color format. RLE8 compressor will be use instead.\n");
		param.comp = MSX::COMPRESS_RLE8;
	}
	if (!param.bUseTrans && param.bSkipEmpty)
	{
		printf("Warning: -skip as no effect without transparency color.\n");
	}
	if ((param.dither != DITHER_None) && (param.bpc != 1))
	{
		printf("Warning: Dithering only work with 1-bit color format (current is %i-bits). Dithering value will be ignored.\n", param.bpc);
	}
	if (IsYJKColorMode(param.colorMode) && (param.comp & MSX::COMPRESS_RLE_Mask) && !MSX::IsGenericCompressor(param.comp))
	{
		printf("Warning: RLE compressor can't be use with YJK/YUV color modes. RLE compressor removed.\n");
		param.comp = MSX::COMPRESS_None;
	}
	if (IsYJKColorMode(param.colorMode) && ((param.sizeX % 4) != 0))
	{
		printf("Error: Block width must be a multiple of 4 with YJK/YUV color modes (current is %i).\n", param.sizeX);
		return cli.Exit(false);
	}
	if (IsV9990ColorMode(param.colorMode) && IsPaletteColorMode(param.colorMode) && !param.pal24)
	{
		printf("Warning: %s color mode is only available on V9990. 24-bits palette enabled.\n", GetColorModeName(param.colorMode));
		param.pal24 = true;
	}

	//.........................................................................
	// Check palette
	if (IsPaletteColorMode(param.colorMode))
	{
		i32 paletteSize = GetColorModePaletteSize(param.colorMode);
		if ((param.palType == PALETTE_MSX1) || (param.palType == PALETTE_MSX2))
			paletteSize = 16; // Default palettes only have 16 colors
		if (param.palOffset >= paletteSize)
		{
			printf("Error: Palette offset must be between 0 and %i for %s color mode.\n", paletteSize - 1, GetColorModeName(param.colorMode));
			return cli.Exit(false);
		}
		if (param.palInCount > paletteSize)
		{
			printf("Error: Input palette can't have more than %i colors for %s color mode.\n", paletteSize, GetColorModeName(param.colorMode));
			return cli.Exit(false);
		}

		if (param.palOutCount < 0)
			param.palOutCount = paletteSize - param.palOffset;
		if (param.palOutCount < 1)
		{
			printf("Error: Palette count must be at least 1 with palette color modes.\n");
			return cli.Exit(false);
		}
		if (param.palOutCount > paletteSize - param.palOffset)
		{
			printf("Warning: Palette offset is %i and palette count is %i, but the total cannot exceed %i. Palette count reduced.\n",
				param.palOffset, param.palOutCount, paletteSize);
			param.palOutCount = paletteSize - param.palOffset;
		}
	}

	//-------------------------------------------------------------------------
	// Determine a valid compression method according to input parameters
	if (bAutoCompress)
	{
		param.comp = MSX::COMPRESS_None;
		if ((param.sizeX != 0) && (param.sizeY != 0))
		{
			if (param.bUseTrans)
			{
				if ((param.bpc == 1) || (param.bpc == 2))
				{
					if ((param.sizeX <= 16) && (param.sizeY <= 16))
						param.comp = MSX::COMPRESS_Crop16;
					else if ((param.sizeX <= 32) && (param.sizeY <= 32))
						param.comp = MSX::COMPRESS_Crop32;
					else if ((param.sizeX <= 256) && (param.sizeY <= 256))
						param.comp = MSX::COMPRESS_Crop256;
				}
				else // bpc == 4 or 8
				{
					if ((param.sizeX <= 16) && (param.sizeY <= 16))
						param.comp = MSX::COMPRESS_CropLine16;
					else if ((param.sizeX <= 32) && (param.sizeY <= 32))
						param.comp = MSX::COMPRESS_CropLine32;
					else if ((param.sizeX <= 256) && (param.sizeY <= 256))
						param.comp = MSX::COMPRESS_CropLine256;
				}
			}
			else
			{
				if (param.bpc == 4)
					param.comp = MSX::COMPRESS_RLE4;
			}
		}
		printf("Auto compress: %s method selected\n", GetCompressorName(param.comp));
	}
	
	FreeImage_Initialise();

	//-------------------------------------------------------------------------
	// Search for best compressor according to input parameters
	if (bBestCompress)
	{
		printf("Start benchmark to find the best compressor\n");
		static const MSX::Compressor compTable[] =
		{
			MSX::COMPRESS_None,
			MSX::COMPRESS_Crop16,
			MSX::COMPRESS_CropLine16,
			MSX::COMPRESS_Crop32,
			MSX::COMPRESS_CropLine32,
			MSX::COMPRESS_Crop256,
			MSX::COMPRESS_CropLine256,
			MSX::COMPRESS_RLE0,
			MSX::COMPRESS_RLE4,
			MSX::COMPRESS_RLE8
		};

		u32 bestSize = 0;
		MSX::Compressor bestComp = MSX::COMPRESS_None;

		for (u32 i = 0; i < numberof(compTable); i++)
		{
			param.comp = compTable[i];
			printf("- Check %s... ", GetCompressorName(param.comp, true));
			if (IsCompressorCompatible(param.comp, param))
			{
				ExporterImg* exp = new ExporterImg(MSX::EXPORT_None, &param);
				bool bSucceed = ParseImage(&param, exp);
				if (bSucceed)
				{
					printf("Generated data: %i bytes\n", exp->GetTotalBytes());
					if ((bestSize == 0) || (exp->GetTotalBytes() < bestSize))
					{
						bestSize = exp->GetTotalBytes();
						bestComp = param.comp;
					}
				}
				else
				{
					printf("Parse error!\n");
				}
				delete exp;
			}
			else
			{
				printf("Incompatible!\n");
			}
		}

		printf("- Best compressor selected: %s\n", GetCompressorName(bestComp));
		param.comp = bestComp;
	}

	//-------------------------------------------------------------------------
	// Check the compressor against the export mode
	// - Sprite, GM1, GM2 and text modes: generic compressors (RLEp, Pletter, Bitbuster, Bitbuster2, ZX0, LZ48)
	// - Bitmap mode: crop and RLE compressors (MSXi format)
	// - Other modes: no compressor
	if (param.comp != MSX::COMPRESS_None)
	{
		bool bGeneric = MSX::IsGenericCompressor(param.comp);
		bool bValid;
		switch (param.mode)
		{
		case MODE_Sprite: case MODE_GM1: case MODE_GM2: case MODE_Text: bValid = bGeneric; break;
		case MODE_Bitmap: bValid = !bGeneric; break;
		default: bValid = false; break;
		}
		if (!bValid)
		{
			printf("Warning: %s compressor can't be used in %s mode. Compressor removed.\n", GetCompressorName(param.comp, true), GetModeName(param.mode));
			param.comp = MSX::COMPRESS_None;
		}
		else if (bGeneric)
		{
			std::string err = MSX::GetPacker(param.comp)->CheckOptions();
			if (!err.empty())
			{
				printf("Error: %s!\n", err.c_str());
				return cli.Exit(false);
			}
		}
	}

	//-------------------------------------------------------------------------
	// Convert

	bool bSucceed = false;
	u32 size = 0;

	if((param.inFile != "") && (param.outFile != ""))
	{
		// Output target: from -format option or from the output file extension
		MSX::ExportTarget target = MSX::EXPORT_None;
		switch (outFormat)
		{
		case MSX::FILEFORMAT_C:     target = MSX::EXPORT_C;     break;
		case MSX::FILEFORMAT_Asm:   target = MSX::EXPORT_Asm;   break;
		case MSX::FILEFORMAT_BASIC: target = MSX::EXPORT_BASIC; break;
		case MSX::FILEFORMAT_Bin:   target = MSX::EXPORT_Bin;   break;
		default:
			target = MSX::GetExportTarget(param.outFile, MSX::EXPORT_None);
			if (target == MSX::EXPORT_None)
			{
				std::string ext = MSX::ToLower(param.outFile.substr(param.outFile.find_last_of('.') + 1));
				if (ext == "inc")
					target = MSX::EXPORT_C;
				else if (ext == "lst")
					target = MSX::EXPORT_BASIC;
			}
			break;
		}

		ExporterImg* exp = NULL;
		if (target != MSX::EXPORT_None)
			exp = new ExporterImg(target, &param);

		if (exp)
		{
			bSucceed = ParseImage(&param, exp);
			size = exp->GetTotalBytes();
			delete exp;
		}
		else
		{
			FIBITMAP *dib = LoadImage(param.inFile.c_str()); // open and load the file using the default load option
			if (dib == NULL)
			{
				printf("Error: Fail to load %s\n", param.inFile.c_str());
			}
			else
			{
				bSucceed = SaveImage(dib, param.outFile.c_str()); // save the file
				size = FreeImage_GetDIBSize(dib);
				FreeImage_Unload(dib); // free the dib
			}
		}
	}

	FreeImage_DeInitialise();
	if(bSucceed)
		printf("Succeed!\n");
	else
		printf("Error: Fatal error!\n");

	return cli.Exit(bSucceed, size);
}
