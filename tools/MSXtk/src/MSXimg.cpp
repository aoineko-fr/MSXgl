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

/// Check if 2 string are equal
//bool MSX::StrEqual(const c8* str1, const c8* str2)
//{
//	return (_stricmp(str1, str2) == 0);
//}

//-----------------------------------------------------------------------------
// Command line tables
//-----------------------------------------------------------------------------

/// Export mode preset (-mode)
struct ModePreset
{
	const c8* Names; ///< Command line names (NULL: help text)
	const c8* Desc;  ///< Description (help)
	MSXi_Mode Mode;  ///< Exporter mode
	i32       Bpc;   ///< Bits per color (0: keep the current color mode)
	ColorMode Color; ///< Color mode
};

const ModePreset g_ModePresets[] =
{
	{ "bmp",                      "Export image as bitmap (default)",                              MODE_Bitmap, 0, COLORMODE_RGB8 },
	{ "txt",                      "Generate all tables for Text mode 1 or 2 (Screen 0)",           MODE_Text,   1, COLORMODE_P1 },
	{ "gm1",                      "Generate all tables for Graphic mode 1 (Screen 1)",             MODE_GM1,    4, COLORMODE_P4 },
	{ "gm2",                      "Generate all tables for Graphic mode 2 or 3 (Screen 2 or 4)",   MODE_GM2,    4, COLORMODE_P4 },
	{ "gm2i",                     "Generate all tables for Graphic mode 2 with interlaced colors", MODE_GM2i,   4, COLORMODE_P4 },
	{ "mc",                       "Generate all tables for Multicolor mode (Screen 3)",            MODE_MC,     4, COLORMODE_P4 },
	{ "sprt",                     "Export 16x16 sprites with specific block ordering",             MODE_Sprite, 0, COLORMODE_RGB8 },
	{ "mgv",                      "MGV video from multiple images with a common palette",         MODE_MGV,   0, COLORMODE_RGB8 },
	{ NULL,                       "Can also be any of those presets:",                             MODE_Bitmap, 0, COLORMODE_RGB8 },
	{ "sc0|t1",                   "Screen mode 0 (text, 40x24)",                                   MODE_Text,   1, COLORMODE_P1 },
	{ "sc1",                      "Screen mode 1 (tile, 32x24)",                                   MODE_GM1,    4, COLORMODE_P4 },
	{ "sc2",                      "Screen mode 2 (tile, 32x24)",                                   MODE_GM2,    4, COLORMODE_P4 },
	{ "sc3",                      "Screen mode 3 (multicolor, 64x48 blocks of 4x4 pixels)",        MODE_MC,     4, COLORMODE_P4 },
	{ "sc0_w80|t2",               "Screen mode 0 (text, 80x24)",                                   MODE_Text,   2, COLORMODE_P2 },
	{ "sc4|gm3",                  "Screen mode 4 (tile, 32x24)",                                   MODE_GM2,    4, COLORMODE_P4 },
	{ "sc5|gm4",                  "Screen mode 5 (bmp, 256x212, 16 colors)",                       MODE_Bitmap, 4, COLORMODE_P4 },
	{ "sc6|gm5",                  "Screen mode 6 (bmp, 512x212, 4 colors)",                        MODE_Bitmap, 2, COLORMODE_P2 },
	{ "sc7|gm6",                  "Screen mode 7 (bmp, 512x212, 16 colors)",                       MODE_Bitmap, 4, COLORMODE_P4 },
	{ "sc8|gm7",                  "Screen mode 8 (bmp, 256x212, 256 colors)",                      MODE_Bitmap, 8, COLORMODE_RGB8 },
	{ "sc10|sc11|yjkp",           "Screen mode 10 (bmp, 256x212, 12499 colors)",                   MODE_Bitmap, 8, COLORMODE_YJKP },
	{ "sc12|yjk",                 "Screen mode 12 (bmp, 256x212, 19268 colors)",                   MODE_Bitmap, 8, COLORMODE_YJK },
	{ "b0|b1|b2|b3|b4|b5|b6|b7", "V9990's bitmap screen mode (same as bmp)",                      MODE_Bitmap, 0, COLORMODE_RGB8 },
};

/// Color mode preset (-bpc and -color)
struct ColorPreset
{
	const c8* Names; ///< Command line names
	const c8* Desc;  ///< Description (help)
	ColorMode Color; ///< Color mode
	i32       Bpc;   ///< Bits per color
};

const ColorPreset g_BpcPresets[] =
{
	{ "1",  "1-bit black & white (0: tranparency or black, 1: other colors)", COLORMODE_P1,    1 },
	{ "2",  "2-bit index in 4 colors palette",                                COLORMODE_P2,    2 },
	{ "4",  "4-bits index in 16 colors palette",                              COLORMODE_P4,    4 },
	{ "8",  "8 bits RGB 256 colors (format: [G:3|R:3|B2]; default)",          COLORMODE_RGB8,  8 },
	{ "16", "16-bits RGB colors  (format: [G:5|R:5|B5])",                     COLORMODE_RGB16, 16 },
};

const ColorPreset g_ColorPresets[] =
{
	{ "p1",    "1-bit black & white (same as -bpc 1)",                                                COLORMODE_P1,    1 },
	{ "p2",    "2-bit palette (4 colors; same as -bpc 2)",                                            COLORMODE_P2,    2 },
	{ "p4",    "4-bit palette (16 colors; same as -bpc 4)",                                           COLORMODE_P4,    4 },
	{ "p6",    "6-bit palette (64 colors; v9990 only)",                                               COLORMODE_P6,    8 },
	{ "rgb8",  "8-bit RGB (256 colors; same as -bpc 8)",                                              COLORMODE_RGB8,  8 },
	{ "rgb16", "16-bit RGB (32768 colors; same as -bpc 16; v9990 only)",                              COLORMODE_RGB16, 16 },
	{ "yjk",   "8-bit YJK decoder (19268 colors; width must be a multiple of 4)",                     COLORMODE_YJK,   8 },
	{ "yjkp",  "8-bit YJK Decoder + palette (12615 colors; width must be a multiple of 4)",           COLORMODE_YJKP,  8 },
	{ "yuv",   "8-bit YUV decoder (19268 colors; width must be a multiple of 4; v9990 only)",         COLORMODE_YUV,   8 },
	{ "yuvp",  "8-bit YUV Decoder + palette (12615 colors; width must be a multiple of 4; v9990 only)", COLORMODE_YUVP, 8 },
};

/// Layer type (-l)
struct LayerType
{
	const c8* Names;   ///< Command line names (NULL: help text)
	const c8* Desc;    ///< Description (help)
	bool      Size16;  ///< 16x16 sprites
	bool      Include; ///< Include the given colors (or exclude them)
};

const LayerType g_LayerTypes[] =
{
	{ "i8",  "Include 8x8 sprites layer with only provided colors",              false, true },
	{ "i16", "Include 16x16 sprites layer with only provided colors",            true,  true },
	{ "e8",  "Exclude 8x8 sprites layer with all colors but the provided ones",   false, false },
	{ "e16", "Exclude 16x16 sprites layer with all colors but the provided ones", true,  false },
	{ "gm2", "Tiles layout layer (GM1 & GM2 modes; nx/ny are in pixels)",        false, true },
	{ NULL,  " sx/sy is layer start position in pixel in a block",                false, false },
	{ NULL,  " nx/ny is layer size in sprite count (1 equal 8 or 16 according to sprite size; in pixels for gm2 layers)", false, false },
	{ NULL,  " Colors are in RGB 24 bits format (0xFFFFFF)",                      false, false },
};

/// Special values of -compress
const i64 COMPRESS_AUTO = -1; ///< Determine a good compression method
const i64 COMPRESS_BEST = -2; ///< Search for best compressor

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
//const char* ARGV[] = { "", "../testcases/JoyAndHeron", "-out", "../testcases/JoyAndHeron.mgv", "-mode", "mgv", "-format", "bin", "-size", "256", "144", "-bpc", "4", "-pal", "custom" };
//const char* ARGV[] = { "", "../testcases/JoyAndHeron", "-out", "../testcases/JoyAndHeron.h", "-mode", "mgv", "-format", "c", "-size", "256", "144", "-bpc", "4", "-pal", "custom" };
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

	MSX::ExportTarget outFormat = MSX::EXPORT_None; // None: auto-detected from the output file extension
	ExportParameters param;
	bool bAutoCompress = false;
	bool bBestCompress = false;
	bool bCopyDefault = false;

	// Compressors: bitmap ones, then the generic packers
	MSX::CLIValues compValues =
	{
		{ "none",        MSX::COMPRESS_None,        "No compression (default)" },
		MSX::CLIValueText("Bitmap mode:"),
	};
	for (const MSXiCompressorInfo& c : g_MSXiCompressors)
		compValues.push_back({ c.Option, c.Id, c.Help, "" });
	compValues.insert(compValues.end(),
	{
		{ "auto",        COMPRESS_AUTO,             "Determine a good compression method according to parameters" },
		{ "best",        COMPRESS_BEST,             "Search for best compressor according to input parameters (smallest data)" },
		MSX::CLIValueText("Sprite, GM1, GM2, GM2i and text modes:"),
	});
	for (const std::unique_ptr<MSX::MSXtk_Packer>& p : MSX::GetPackers())
		compValues.push_back({ p->GetName(), p->GetId(), MSX::Format("%s (unpack: %s)", p->GetDesc(), p->GetUnpacker()), "" });

	MSX::CLI cli("MSXimg", MSXi_VERSION, "Image converter for MSX development");
	cli.SetUsage("MSXimg <filename> [options]");
	cli.SetWidth(16);

	cli.Add({
		//.....................................................................
		MSX::CLIGroup("General options:"),
		MSX::CLIPositional("filename", "Input filename. Can be 8, 16, 24 or 32 bits image\nSupported format: BMP, JPEG, PCX, PNG, TGA, PSD, GIF, etc.", MSX::Bind(param.inFile)),
		{ "-out",    "outFile", "Output filename", MSX::Bind(param.outFile) },
		{ "-format", "?",       "Output file format", MSX::Choice(outFormat, {
			{ "auto", MSX::EXPORT_None,  "Auto-detected from output file extension (default)" },
			{ "c|h",  MSX::EXPORT_C,     "C header file output (auto selected for .H or .INC file)" },
			{ "asm",  MSX::EXPORT_Asm,   "Assembler header file output (auto selected for .ASM or .S file)" },
			{ "bas",  MSX::EXPORT_BASIC, "BASIC listing file output (auto selected for .BAS or .LST file)" },
			{ "bin",  MSX::EXPORT_Bin,   "Raw binary data image (auto selected for .BIN, .DAT or .RAW file)" } }) },
		{ "-name",   "name",    "Name of the table to generate", MSX::Bind(param.tabName) },
		{ "-mode",   "?",       "Exporter mode", MSX::ChoiceTable(g_ModePresets, [&param](const ModePreset& p, MSX::CLIArgs&)
			{
				param.mode = p.Mode;
				if (p.Bpc)
				{
					param.bpc = p.Bpc;
					param.colorMode = p.Color;
				}
			}) },
		{ "-pos",    "x y",     "Start position in the input image",                       MSX::Bind(param.posX, param.posY) },
		{ "-size",   "x y",     "Width/height of a block to export (if 0, use image size)", MSX::Bind(param.sizeX, param.sizeY) },
		{ "-num",    "x y",     "Number of block to export (columns/rows number)",         MSX::Bind(param.numX, param.numY) },
		{ "-gap",    "x y",     "Gap between blocks in pixels",                            MSX::Bind(param.gapX, param.gapY) },
		{ "-l",      "? sx sy nx ny col1 [col2 col3 ...]", "\nLayer including the given color(s) (coordinate are relative to each expoted block)", MSX::ChoiceTable(g_LayerTypes, [&param](const LayerType& t, MSX::CLIArgs& a)
			{
				Layer l;
				l.size16 = t.Size16;
				l.include = t.Include;
				a.ReadAll(l.posX, l.posY);
				l.numX = a.UInt();
				l.numY = a.UInt();
				while (a.HasValue() && !a.HasError())
					l.colors.push_back(a.UInt());
				if (l.colors.size() == 0)
					l.colors.push_back(t.Include ? 0xFFFFFF : 0x000000);
				param.layers.push_back(l);
			}) },
		MSX::CLIReturnSize(),
		{ "-ret0",   "",        "Return 0 on success and 1 on error (default; kept for compatibility)" },
		MSX::CLIHelp(),

		//.....................................................................
		MSX::CLIGroup("Color options:"),
		{ "-trans",   "color",  "Transparency color (in RGB 24 bits format : 0xFFFFFF)", MSX::Bind(param.transColor) + MSX::Flag(param.bUseTrans) },
		{ "-opacity", "color",  "Opacity color (in RGB 24 bits format : 0xFFFFFF). All other colors are considered transparent", MSX::Bind(param.opacityColor) + MSX::Flag(param.bUseOpacity) },
		{ "-bpc",     "?",      "Number of bits per color for the output image", MSX::ChoiceTable(g_BpcPresets, [&param](const ColorPreset& p, MSX::CLIArgs&) { param.colorMode = p.Color; param.bpc = p.Bpc; }) },
		{ "-color",   "?",      "Color mode for bitmap export (override -bpc)",                            MSX::ChoiceTable(g_ColorPresets, [&param](const ColorPreset& p, MSX::CLIArgs&) { param.colorMode = p.Color; param.bpc = p.Bpc; }) },
		{ "-pal",     "?",      "Palette to use for 16 colors mode", MSX::ChoiceCall({
			{ "msx1",    PALETTE_MSX1,    "Use default MSX1 palette" },
			{ "msx2",    PALETTE_MSX2,    "Use default MSX2 palette" },
			{ "custom",  PALETTE_Custom,  "Generate a custom palette and add it to the output file" },
			{ "input",   PALETTE_Input,   "Use the following colors for conversion",             "n [c1 c2 ...]" },
			{ "partial", PALETTE_Partial, "Use the following colors as base for custom palette", "n [c1 c2 ...]" } },
			[&param](const MSX::CLIValue& v, MSX::CLIArgs& a)
			{
				param.palType = (PaletteType)v.Value;
				if (v.Args.empty())
					return;
				param.palInCount = (i32)a.Int(1, 64);
				param.palInput.clear();
				for (i32 j = 0; (j < param.palInCount) && !a.HasError(); j++)
					param.palInput.push_back(a.UInt());
				if (param.palType == PALETTE_Input)
					param.palOutCount = param.palInCount;
			}) },
		{ "--palcount|-palcount", "n", "Number of color in the custom palette to create (default: 15)", MSX::Bind(param.palOutCount) },
		{ "--paloff|-paloff",     "n", "Index offset of the palette (default: 1)",                      MSX::Bind(param.palOffset) },
		{ "--pal24|-pal24",       "",  "Use 24-bits palette (for v9990; default: false)",               MSX::Flag(param.pal24) },
		{ "--palcrop|-palcrop",   "",  "Generate the palette only from the exported area instead of the whole image (bitmap mode; default: false)", MSX::Flag(param.bPalCrop) },
		{ "--palmod|-palmod",     "s c", "Create a modified version of the palette (percentage of scale and contrast)", MSX::Call([&param](MSX::CLIArgs& a)
			{
				PaletteMod mod;
				mod.id = (i32)param.palMod.size();
				a.ReadAll(mod.scale, mod.contrast);
				param.palMod.push_back(mod);
			}) },
		{ "-dither",  "?",      "Dithering method (1-bit color, palette color modes, text, GM1 and GM2 modes)", MSX::Choice(param.dither, {
			{ "none",      DITHER_None,      "No dithering (default)" },
			{ "floyd",     DITHER_Floyd,     "Floyd & Steinberg error diffusion algorithm" },
			{ "bayer4",    DITHER_Bayer4,    "Bayer ordered dispersed dot dithering (order 2 - 4x4 - dithering matrix)" },
			{ "bayer8",    DITHER_Bayer8,    "Bayer ordered dispersed dot dithering (order 3 - 8x8 - dithering matrix)" },
			{ "bayer16",   DITHER_Bayer16,   "Bayer ordered dispersed dot dithering (order 4 - 16x16 dithering matrix)" },
			{ "cluster6",  DITHER_Cluster6,  "Ordered clustered dot dithering (order 3 - 6x6 matrix)" },
			{ "cluster8",  DITHER_Cluster8,  "Ordered clustered dot dithering (order 4 - 8x8 matrix)" },
			{ "cluster16", DITHER_Cluster16, "Ordered clustered dot dithering (order 8 - 16x16 matrix)" } }) },
		{ "-colordist", "?",    "Distance used to search the nearest palette color", MSX::Choice(param.colorDist, {
			{ "rgb",       COLORDIST_RGB,      "Sum of the R, G and B differences (default)" },
			{ "weighted",  COLORDIST_Weighted, "Distance weighted for human perception (\"redmean\")" },
			{ "lab",       COLORDIST_Lab,      "Distance in CIE L*a*b* color space (slower)" } }) },

		//.....................................................................
		MSX::CLIGroup("Transformations:"),
		{ "-vflip",    "",    "Vertical flip",   MSX::Flag(param.flipV) },
		{ "-hflip",    "",    "Horizontal flip", MSX::Flag(param.flipH) },
		{ "-rot",      "x",   "Rotate image by X degrees", MSX::Bind(param.rotAngle) },
		{ "-resize",   "x y", "Resize the image to the given width & height (before starting export)", MSX::Bind(param.scaleX, param.scaleY) },
		{ "-filter",   "?",   "Resize image filter", MSX::Choice(param.scaleFilter, {
			{ "box",      FILTER_Box,      "Box, pulse, Fourier window, 1st order (constant) B-Spline" },
			{ "bilinear", FILTER_Bilinear, "Bilinear filter" },
			{ "bspline",  FILTER_BSpline,  "4th order(cubic) B - Spline" },
			{ "bicubic",  FILTER_Bicubic,  "Mitchell and Netravali's two-param cubic filter" },
			{ "catmull",  FILTER_Catmull,  "Catmull - Rom spline, Overhauser spline (default)" },
			{ "lanczos",  FILTER_Lanczos,  "Lanczos - windowed sinc filter" } }) },
		{ "-compress", "?",   "Compress mode", MSX::ChoiceCall(compValues, [&param, &bAutoCompress, &bBestCompress](const MSX::CLIValue& v, MSX::CLIArgs&)
			{
				if (v.Value == COMPRESS_AUTO)
					bAutoCompress = true;
				else if (v.Value == COMPRESS_BEST)
					bBestCompress = true;
				else
					param.comp = (MSX::Compressor)v.Value;
			}) },
		{ "-skip",     "",    "Skip empty sprites (default: false)", MSX::Flag(param.bSkipEmpty) },
		{ "--split",   "n",   "Bitmap mode with a generic compressor: cut each image on line boundaries\ninto packed parts of at most n bytes, one table per part (ex: 16K for 16 KB segments)", MSX::Bind(param.split) },

		//.....................................................................
		MSX::CLIGroup("Exporter options:"),
		{ "-data",    "?",       "Text format for numbers", MSX::Choice(param.format, {
			{ "dec",     MSX::DATAFORMAT_Decimal,    "Decimal data (210)" },
			{ "hexa|~hex", MSX::DATAFORMAT_Hexa,      "Default hexadecimal data of the output language (0xD2, $D2 or &HD2; default)" },
			{ "hexa0x",  MSX::DATAFORMAT_HexaC,      "Hexadecimal data (0xD2; C and assembler)" },
			{ "hexaH",   MSX::DATAFORMAT_HexaASM,    "Hexadecimal data (0D2h; assembler only, except sdasz80)" },
			{ "hexa$",   MSX::DATAFORMAT_HexaPascal, "Hexadecimal data ($D2; assembler only, except sdasz80)" },
			{ "hexa&H",  MSX::DATAFORMAT_HexaBasic,  "Hexadecimal data (&HD2; BASIC only)" },
			{ "hexa&",   MSX::DATAFORMAT_HexaAnd,    "Hexadecimal data (&D2; BASIC only)" },
			{ "hexa#",   MSX::DATAFORMAT_HexaSharp,  "Hexadecimal data (#D2; assembler only, except sdasz80)" },
			{ "hexaraw", MSX::DATAFORMAT_HexaRaw,    "Hexadecimal data without prefix (D2; BASIC only, to be read as string)" },
			{ "bin",     MSX::DATAFORMAT_Binary,     "Default binary data of the output language (0b11010010, 11010010b or &B11010010)" },
			{ "bin0b",   MSX::DATAFORMAT_BinaryC,    "Binary data (0b11010010; C and assembler)" },
			{ "binB",    MSX::DATAFORMAT_BinaryASM,  "Binary data (11010010b; assembler only, except sdasz80)" } }) },
		{ "-asm",     "?",       "Assembler number format", MSX::Choice(param.syntax, {
			{ "sdasz80", MSX::ASMSYNTAX_sdasz80, "SDCC format (default)" },
			{ "tniasm",  MSX::ASMSYNTAX_tniASM,  "tniASM format" },
			{ "asmsx",   MSX::ASMSYNTAX_asMSX,   "asMSX format" },
			{ "sjasm",   MSX::ASMSYNTAX_Sjasm,   "Sjasm format" } }) },
		{ "-idx",     "",        "Add images index table (default: false)", MSX::Flag(param.bAddIndex) },
		{ "-notitle", "",        "Don't print the ASCII-art title in top of exported text file", MSX::Flag(param.bTitle, false) },
		{ "-nodate",  "",        "Don't print the generation date", MSX::Flag(param.bDate, false) },
		{ "-copy",    "[file]",  "Add copyright information from text file\nIf file name is empty, search for <inputFile>.txt", MSX::Flag(param.bAddCopy) + MSX::Call([&param, &bCopyDefault](MSX::CLIArgs& a)
			{
				if (a.HasValue())
					param.copyFile = a.Str();
				else
					bCopyDefault = true;
			}) },
		{ "-head",    "",        "Add a header table contening input parameters (default: false)", MSX::Flag(param.bAddHeader) },
		{ "-bload|--bload", "",  "Add header for BLOAD image (default: false)", MSX::Flag(param.bBLOAD) },
		{ "-font",    "x y f l", "Add font header (default: false)\nx/y: Font width/heigt in pixels\nf/l: ASCII code of the first/last character to export\nCan be a character (like: &) or an integer", MSX::Bind(param.fontX, param.fontY, param.fontFirst, param.fontLast) + MSX::Flag(param.bAddFont) },
		{ "-at",      "x",       "Data starting address", MSX::Bind(param.startAddr) + MSX::Flag(param.bStartAddr) },
		{ "-def",     "",        "Add defines for each table", MSX::Flag(param.bDefine) },
	});
	cli.Add(MSX::GetExporterOptions(param.layout));
	cli.Add(MSX::GetPackersOptions());
	cli.Add({
		//.....................................................................
		MSX::CLIGroup("GM1, GM2 & MC specific options:"),
		{ "-offset",                     "x", "Offset of layout index for GM1, GM2 and MC modes (default: 0)", MSX::Bind(param.offset) },
		{ "--tilesComp|--gm2compnames",  "",  "Compress also names/layout table (default: false)",       MSX::Flag(param.bTilesCompressNames) },
		{ "--tilesUnique|--gm2unique",   "",  "Export all tiles as unique (default: false)",             MSX::Flag(param.bTilesUnique) + MSX::Flag(param.bTilesName, false) },
		{ "--noTilesName",               "",  "Exclude name table (default: false)",                     MSX::Flag(param.bTilesName, false) },
		{ "--layerOnly",                 "",  "With layers (-l), export only the layers name tables: the main area (-pos/-size)\nonly selects the tiles to include (default: false)", MSX::Flag(param.bTilesLayerOnly) },
		{ "--noTilesPattern",            "",  "Exclude pattern table (default: false)",                  MSX::Flag(param.bTilesPattern, false) },
		{ "--noTilesColor",              "",  "Exclude color table (default: false)",                    MSX::Flag(param.bTilesColor, false) },
		{ "--nearest",                   "",  "Use the 2 nearest colors when a tile (GM1) or a line of 8 pixels (GM2)\nhas more than 2 colors (default: the other colors use the first color)", MSX::Flag(param.bTilesNearest) },
		{ "--tiles3Banks",               "",  "GM2: one patterns/colors bank per third of the screen (up to 768 patterns)\nThe bank is selected by the tile row (0-7: bank 0, 8-15: bank 1, 16-23: bank 2)", MSX::Flag(param.bTiles3Banks) },

		//.....................................................................
		MSX::CLIGroup("GM2i specific options:"),
		{ "-flickerPenalty", "n", "Luminance flicker penalty (0-100; 0=off, 100=identical colors)", MSX::BindRange(param.gm2iFlickerPenalty, 0, 100) },

		//.....................................................................
		MSX::CLIGroup("MGV options:"),
		{ "-mgvHead",    "x", "File header", MSX::Choice(param.mgvConfig.headerMode, {
			{ "full",  MGV_HEADER_FULL,  "Full data header (default)" },
			{ "short", MGV_HEADER_SHORT, "Short data header without image information" },
			{ "none",  MGV_HEADER_NONE,  "No header" } }) },
		{ "-mgvSeg",     "x", "Segment size (default: 8)",                                          MSX::Bind(param.mgvConfig.segmentSize) },
		{ "-mgvFreq",    "x", "Movie frequency (default: 50)",                                      MSX::Bind(param.mgvConfig.freq) },
		{ "-mgvTime",    "x", "Duration of image in screen frames (default: 5, for 12 fps at 60 Hz)", MSX::Bind(param.mgvConfig.frameSkip) },
		{ "-mgvLoop",    "",  "Loop the movie when the end is reached",                             MSX::Flag(param.mgvConfig.isLooping) },
		{ "-mgvDouble",  "",  "Encode for double buffer playback (frames encoded from frame N-2)\nThe player must be built with MGV_USE_DOUBLE_BUFFER set to TRUE", MSX::Flag(param.mgvConfig.isDoubleBuffer) },
		{ "-mgvLoad",    "x", "Maximum decoding load in percent of a frame duration (default: 90)\nFrames that can be decoded faster are encoded smaller", MSX::BindRange(param.mgvConfig.load, 1, 100) },
		{ "-mgvMinSkip", "x", "Minimal size of skip chunk (default: 1)",                            MSX::Bind(param.mgvConfig.minSkip) },
		{ "-mgvMinFill", "x", "Minimal size of fill chunk (default: 1)",                            MSX::Bind(param.mgvConfig.minFill) },
		MSX::CLIIntegerHelp(),
	});

	if (!cli.Parse(argc, argv))
		return cli.GetExitCode();

	//-------------------------------------------------------------------------
	// Validate parameters

	if (bCopyDefault)
		param.copyFile = MSX::RemoveExt(param.inFile) + ".txt";

	//.........................................................................
	// Errors
	if (param.outFile == "")
	{
		if (outFormat == MSX::EXPORT_None)
		{
			printf("Error: Output file is required if format is set to 'auto'!\n");
			return cli.Exit(false);
		}
		param.outFile = MSX::RemoveExt(param.inFile) + "." + MSX::GetExportExtension(outFormat);
	}
	if (param.bBLOAD && (param.mode != MODE_Bitmap))
	{
		printf("Error: BLOAD header is supported only for bitmap mode.\n");
		return cli.Exit(false);
	}
	if ((param.bAddCopy) && (!MSX::File::Exists(param.copyFile)))
	{
		printf("Error: Copyright file not found (%s)!\n", param.copyFile.c_str());
		return cli.Exit(false);
	}
	if (param.bUseTrans && param.bUseOpacity)
	{
		printf("Error: Transparency and Opacity can't be use together!\n");
		return cli.Exit(false);
	}
	if ((param.mode == MODE_MGV) && param.layout.IndexTable)
	{
		printf("Error: -tabindex can't be used with MGV mode (the index would shift the segments boundaries)!\n");
		return cli.Exit(false);
	}

	//.........................................................................
	// Warnings
	if ((param.sizeX == 0) || (param.sizeY == 0))
	{
		printf("Warning: sizeX or sizeY is 0. The whole image will be exported.\n");
	}
	if ((param.bpc == 8) && (param.comp == MSX::COMPRESS_RLE4))
	{
		printf("Warning: RLE4 compressor have no advantage with 8-bits color format. RLE8 compressor will be use instead.\n");
		param.comp = MSX::COMPRESS_RLE8;
	}
	{
		std::string why = GetCompressorIncompatibility(param.comp, param);
		if (!why.empty())
		{
			printf("Warning: %s compressor can't be used (%s). Compressor removed.\n", GetCompressorName(param.comp, true), why.c_str());
			param.comp = MSX::COMPRESS_None;
		}
	}
	if (!param.bUseTrans && param.bSkipEmpty)
	{
		printf("Warning: -skip as no effect without transparency color.\n");
	}
	if ((param.dither != DITHER_None) && (param.bpc != 1) && (param.mode != MODE_Text) && (param.mode != MODE_GM1) && (param.mode != MODE_GM2) && (param.mode != MODE_MC) && !((param.mode == MODE_Bitmap) && IsPaletteColorMode(param.colorMode)))
	{
		printf("Warning: Dithering only work with 1-bit color format, palette color modes, text, GM1 and GM2 modes (current is %s). Dithering value will be ignored.\n", GetColorModeName(param.colorMode));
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
		if ((param.palOffset < 0) || (param.palOffset >= paletteSize))
		{
			printf("Error: Palette offset must be between 0 and %i for %s color mode.\n", paletteSize - 1, GetColorModeName(param.colorMode));
			return cli.Exit(false);
		}
		if (param.palInCount > paletteSize)
		{
			printf("Error: Input palette can't have more than %i colors for %s color mode.\n", paletteSize, GetColorModeName(param.colorMode));
			return cli.Exit(false);
		}
		if ((param.palType == PALETTE_Partial) && (param.palOffset + param.palInCount > paletteSize))
		{
			printf("Error: Palette offset (%i) and partial palette colors (%i) exceed the %i colors of %s color mode.\n", param.palOffset, param.palInCount, paletteSize, GetColorModeName(param.colorMode));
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
		u32 bestSize = 0;
		MSX::Compressor bestComp = MSX::COMPRESS_None;

		std::vector<MSX::Compressor> compTable = { MSX::COMPRESS_None, MSX::COMPRESS_RLE0, MSX::COMPRESS_RLE4, MSX::COMPRESS_RLE8 }; // No compression, RLE, then all MSXi compressors
		for (const MSXiCompressorInfo& c : g_MSXiCompressors)
			compTable.push_back(c.Id);
		for (MSX::Compressor comp : compTable)
		{
			param.comp = comp;
			printf("- Check %s... ", GetCompressorName(param.comp, true));
			std::string why = GetCompressorIncompatibility(param.comp, param);
			if (why.empty())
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
				printf("Incompatible (%s)\n", why.c_str());
			}
		}

		printf("- Best compressor selected: %s\n", GetCompressorName(bestComp));
		param.comp = bestComp;
	}

	//-------------------------------------------------------------------------
	// Check the compressor against the export mode
	// - Sprite, GM1, GM2, GM2i, MC and text modes: generic compressors (RLEp, RLE0, RLE4, RLE8, RLEb, Pletter, Bitbuster, Bitbuster2, ZX0, LZ48)
	// - Bitmap mode: crop compressors (MSXi format), or generic compressors (each image packed separately)
	// - Other modes: no compressor
	if (param.comp != MSX::COMPRESS_None)
	{
		bool bGeneric = MSX::IsGenericCompressor(param.comp);
		bool bValid;
		switch (param.mode)
		{
		case MODE_Sprite: case MODE_GM1: case MODE_GM2: case MODE_GM2i: case MODE_Text: case MODE_MC: bValid = bGeneric; break;
		case MODE_Bitmap: bValid = true; break;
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
	if (param.split)
	{
		if ((param.mode != MODE_Bitmap) || !MSX::IsGenericCompressor(param.comp))
		{
			printf("Error: --split requires bitmap mode and a generic compressor (rlep, rle0, rle4, rle8, rleb, pletter, bitbuster, bitbuster2, zx0 or lz48)!\n");
			return cli.Exit(false);
		}
		if (param.bAddIndex || param.bAddFont)
		{
			printf("Error: --split can't be used with -idx or -font (each part is a separate table)!\n");
			return cli.Exit(false);
		}
	}

	//-------------------------------------------------------------------------
	// Convert

	bool bSucceed = false;
	u32 size = 0;

	if((param.inFile != "") && (param.outFile != ""))
	{
		// Output target: from -format option or from the output file extension
		MSX::ExportTarget target = (outFormat != MSX::EXPORT_None) ? outFormat : MSX::GetExportTarget(param.outFile, MSX::EXPORT_None);

		ExporterImg* exp = NULL;
		if (target != MSX::EXPORT_None)
			exp = new ExporterImg(target, &param);

		if (exp)
		{
			bSucceed = ParseImage(&param, exp);
			size = exp->GetExportBytes();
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
