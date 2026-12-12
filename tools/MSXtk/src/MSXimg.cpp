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

#define KILO(x) (1024*(x))
#define MEGA(x) (1024*1024*(x))
#define GIGA(x) (1024*1024*1024*(x))
#define TERA(x) (1024*1024*1024*1024*(x))

// Named values table
std::map<const c8*, u32> g_NamedValue =
{
	{ "1K",   KILO(1) },
	{ "2K",   KILO(2) },
	{ "4K",   KILO(4) },
	{ "8K",   KILO(8) },
	{ "16K",  KILO(16) },
	{ "24K",  KILO(24) },
	{ "32K",  KILO(32) },
	{ "48K",  KILO(48) },
	{ "64K",  KILO(64) },
	{ "128K", KILO(128) },
	{ "256K", KILO(256) },
	{ "512K", KILO(512) },
	{ "1M",   MEGA(1) },
	{ "2M",   MEGA(2) },
	{ "4M",   MEGA(4) },
	{ "8M",   MEGA(8) },
	{ "16M",  MEGA(16) },
	{ "32M",  MEGA(32) },
	{ "64M",  MEGA(64) },
	{ "128M", MEGA(128) },
	{ "256M", MEGA(256) },
	{ "512M", MEGA(512) },
	{ "1G",   GIGA(1) },
};

// Number of required arguments for each command-line option
const std::map<std::string, i32> g_OptionArgumentCount =
{
	{ "-help", 0 },
	{ "-out", 1 }, { "-format", 1 }, { "-name", 1 },
	{ "-pos", 2 }, { "-size", 2 }, { "-num", 2 }, { "-gap", 2 },
	{ "-bpc", 1 }, { "-color", 1 }, { "-trans", 1 }, { "-opacity", 1 },
	{ "-pal", 1 }, { "--palcount", 1 }, { "-palcount", 1 },
	{ "--paloff", 1 }, { "-paloff", 1 }, { "-pal24", 0 }, { "--pal24", 0 }, { "-palcrop", 0 }, { "--palcrop", 0 },
	{ "--palmod", 2 }, { "-palmod", 2 },
	{ "-compress", 1 }, { "-dither", 1 }, { "-data", 1 }, { "-asm", 1 },
	{ "-mode", 1 }, { "-skip", 0 }, { "-idx", 0 }, { "-copy", 0 },
	{ "-head", 0 }, { "-font", 4 }, { "-at", 1 }, { "-def", 0 },
	{ "-ret0", 0 }, { "-offset", 1 }, { "-notitle", 0 }, { "-nodate", 0 },
	{ "-l", 5 }, { "-bload", 0 }, { "--bload", 0 },
	{ "--tilesComp", 0 }, { "--gm2compnames", 0 },
	{ "--tilesUnique", 0 }, { "--gm2unique", 0 },
	{ "--noTilesName", 0 }, { "--noTilesPattern", 0 }, { "--noTilesColor", 0 },
	{ "-flickerPenalty", 1 },
	{ "-vflip", 0 }, { "-hflip", 0 }, { "-rot", 1 }, { "-resize", 2 },
	{ "-filter", 1 }, { "-mglvHead", 1 }, { "-mglvSeg", 1 },
	{ "-mglvFreq", 1 }, { "-mglvTime", 1 }, { "-mglvLoop", 0 },
	{ "-mglvMinSkip", 1 }, { "-mglvMinFill", 1 }
};

//-----------------------------------------------------------------------------
// 
u32 GetValue(std::string name)
{
	if (name.empty())
		return 0;

	// Named value
	for (std::map<const c8*, u32>::iterator it = g_NamedValue.begin(); it != g_NamedValue.end(); ++it)
		if (MSX::StrEqual(name.c_str(), it->first))
			return it->second;

	// Hexadecimal
	if ((name.size() >= 2) && (name[0] == '0') && ((name[1] == 'x') || (name[1] == 'X')))
		return strtol(name.c_str(), NULL, 16);

	// Decimal
	return atol(name.c_str());
}

/// Get the number of required arguments for a command-line option
i32 GetRequiredArgCount(const c8* option)
{
	auto it = g_OptionArgumentCount.find(option);
	return (it != g_OptionArgumentCount.end()) ? it->second : -1;
}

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

void PrintHelp()
{
	printf("MSXimg %s - Image converter for MSX development\n", MSXi_VERSION);
	printf("Usage: MSXimg <filename> [options]\n");
	printf("\n");
	printf("General options:\n");
	printf(" filename         Input filename. Can be 8, 16, 24 or 32 bits image\n");
	printf("                   Supported format: BMP, JPEG, PCX, PNG, TGA, PSD, GIF, etc.\n");
	printf(" -out outFile     Output filename\n");
	printf(" -format ?        Output file format\n");
	printf("    auto           Auto-detected from output file extension (default)\n");
	printf("    c              C header file output (auto selected for .H or .INC file)\n");
	printf("    asm            Assembler header file output (auto selected for .ASM or .S file)\n");
	printf("    bas            BASIC listing file output (auto selected for .BAS or .LST file)\n");
	printf("    bin            Raw binary data image (auto selected for .BIN or .ROW file)\n");
	printf(" -name name       Name of the table to generate\n");
	printf(" -mode ?          Exporter mode\n");
	printf("    bmp            Export image as bitmap (default)\n");
	printf("    txt            Generate all tables for Text mode 1 or 2 (Screen 0)\n");
	printf("    gm1            Generate all tables for Graphic mode 1 (Screen 1)\n");
	printf("    gm2            Generate all tables for Graphic mode 2 or 3 (Screen 2 or 4)\n");
	printf("    sprt           Export 16x16 sprites with specific block ordering\n");
	printf("    mglv           MGLV video format from multiple image\n");
	printf("                  Can also be any of those presets:\n");
	printf("    sc0|t1         Screen mode 0 (text, 40x24)\n");
	printf("    sc1|gm1        Screen mode 1 (tile, 32x24)\n");
	printf("    sc2|gm2        Screen mode 2 (tile, 32x24)\n");
	printf("    sc3|mc         Screen mode 3 (muticolor)\n");
	printf("    sc0_w80|t2     Screen mode 0 (text, 80x24)\n");
	printf("    sc4|gm3        Screen mode 4 (tile, 32x24)\n");
	printf("    sc5|gm4        Screen mode 5 (bmp, 256x212, 16 colors)\n");
	printf("    sc6|gm5        Screen mode 6 (bmp, 512x212, 4 colors)\n");
	printf("    sc7|gm6        Screen mode 7 (bmp, 512x212, 16 colors)\n");
	printf("    sc8|gm7        Screen mode 8 (bmp, 256x212, 256 colors)\n");
	printf("    sc10|sc11|yae  Screen mode 10 (bmp, 256x212, 12499 colors)\n");
	printf("    sc12|yjk       Screen mode 12 (bmp, 256x212, 19268 colors)\n");
	printf("    p1|p2          V9990's pattern screen mode\n");
	printf("    b0~b7          V9990's bitmap screen mode\n");
	printf(" -pos x y         Start position in the input image\n");
	printf(" -size x y        Width/height of a block to export (if 0, use image size)\n");
	printf(" -num x y         Number of block to export (columns/rows number)\n");
	printf(" -gap x y         Gap between blocks in pixels\n");
	printf(" -l ? sx sy nx ny col1 [col2 col3 ...]\n");
	printf("                   Layer including the given color(s) (coordinate are relative to each expoted block)\n");
	printf("    i8             Include 8x8 sprites layer with only provided colors\n");
	printf("    i16            Include 16x16 sprites layer with only provided colors\n");
	printf("    e8             Exclude 8x8 sprites layer with all colors but the provided ones\n");
	printf("    e16            Exclude 16x16 sprites layer with all colors but the provided ones\n");
	printf("                   sx/sy is layer start position in pixel in a block\n");
	printf("                   nx/ny is layer size in sprite count (1 equal 8 or 16 according to sprite size)\n");
	printf("                   Colors are in RGB 24 bits format (0xFFFFFF)\n");
	printf(" -help            Display this help\n");
	printf("\n");
	printf("Color options:\n");
	printf(" -trans color     Transparency color (in RGB 24 bits format : 0xFFFFFF)\n");
	printf(" -opacity color   Opacity color (in RGB 24 bits format : 0xFFFFFF). All other colors are considered transparent\n");
	printf(" -bpc ?           Number of bits per color for the output image (support 1, 4 and 8-bits)\n");
	printf("    1	           1-bit black & white (0: tranparency or black, 1: other colors)\n");
	printf("    2	           2-bit index in 4 colors palette\n");
	printf("    4	           4-bits index in 16 colors palette\n");
	printf("    8	           8 bits RGB 256 colors (format: [G:3|R:3|B2]; default)\n");
	printf("    16	           16-bits RGB colors  (format: [G:5|R:5|B5])\n");
	printf(" -color ?         Color mode for bitmap export (override -bpc)\n");
	printf("    p1             1-bit black & white (same as -bpc 1)\n");
	printf("    p2             2-bit palette (4 colors; same as -bpc 2)\n");
	printf("    p4             4-bit palette (16 colors; same as -bpc 4)\n");
	printf("    p6             6-bit palette (64 colors; v9990 only)\n");
	printf("    rgb8           8-bit RGB (256 colors; same as -bpc 8)\n");
	printf("    rgb16          16-bit RGB (32768 colors; same as -bpc 16; v9990 only)\n");
	printf("    yjk            8-bit YJK decoder (19268 colors; width must be a multiple of 4)\n");
	printf("    yjkp           8-bit YJK Decoder + palette (12615 colors; width must be a multiple of 4)\n");
	printf("    yuv            8-bit YUV decoder (19268 colors; width must be a multiple of 4; v9990 only)\n");
	printf("    yuvp           8-bit YUV Decoder + palette (12615 colors; width must be a multiple of 4; v9990 only)\n");
	printf(" -pal ?           Palette to use for 16 colors mode\n");
	printf("    msx1           Use default MSX1 palette\n");
	printf("    custom         Generate a custom palette and add it to the output file\n");
	printf("    input n [c1 c2 ...] Use the following colors for conversion\n");
	printf("    partial n [c1 c2 ...] Use the following colors as base for custom palette\n");
	printf(" --palcount n     Number of color in the custom palette to create (default: 15)\n");
	printf(" --paloff n       Index offset of the palette (default: 1)\n");
	printf(" --pal24          Use 24-bits palette (for v9990; default: false)\n");
	printf(" --palcrop        Generate the palette only from the exported area instead of the whole image (bitmap mode; default: false)\n");
	printf(" --palmod s c     Create a modified version of the palette (percentage of scale and contrast)\n");
	printf(" -dither ?        Dithering method (for 1-bit color only)\n");
	printf("    none           No dithering (default)\n");
	printf("    floyd          Floyd & Steinberg error diffusion algorithm\n");
	printf("    bayer4         Bayer ordered dispersed dot dithering (order 2 – 4x4 - dithering matrix)\n");
	printf("    bayer8         Bayer ordered dispersed dot dithering (order 3 – 8x8 - dithering matrix)\n");
	printf("    bayer16        Bayer ordered dispersed dot dithering (order 4 – 16x16 dithering matrix)\n");
	printf("    cluster6       Ordered clustered dot dithering (order 3 - 6x6 matrix)\n");
	printf("    cluster8       Ordered clustered dot dithering (order 4 - 8x8 matrix)\n");
	printf("    cluster16      Ordered clustered dot dithering (order 8 - 16x16 matrix)\n");
	printf("\n");
	printf("Transformations\n");
	printf(" -vflip           Vertical flip\n");
	printf(" -hflip           Horizontal flip\n");
	printf(" -rot x           Rotate image by X° (positive integer value)\n");
	printf(" -resize x y      Resize the image to the given width & height (before starting export)\n");
	printf(" -filter ?        Resize image filter\n");
	printf("    box            Box, pulse, Fourier window, 1st order (constant) B-Spline\n");
	printf("    bilinear       Bilinear filter\n");
	printf("    bspline        4th order(cubic) B - Spline\n");
	printf("    bicubic        Mitchell and Netravali's two-param cubic filter\n");
	printf("    catmull        Catmull - Rom spline, Overhauser spline (default)\n");
	printf("    lanczos        Lanczos - windowed sinc filter\n");
	printf(" -compress ?      Compress mode\n");
	printf("    none           No compression (default)\n");
	printf("   Bitmap mode:\n");
	printf("    crop16         Crop image to non transparent area (4-bits, max size 16x16)\n");
	printf("    cropline16     Crop image to non transparent area (4-bits per line, max size 16x16)\n");
	printf("    crop32         Crop image to non transparent area (5-bits, max size 32x32)\n");
	printf("    cropline32     Crop image to non transparent area (5-bits per line, max size 32x32)\n");
	printf("    crop256        Crop image to non transparent area (8-bits, max size 256x256)\n");
	printf("    cropline256    Crop image to non transparent area (8-bits per line, max size 256x256)\n");
	printf("    rle0           Run-length encoding of transparent blocs (7-bits for block length)\n");
	printf("    rle4           Run-length encoding for all colors (4-bits for block length)\n");
	printf("    rle8           Run-length encoding for all colors (8-bits for block length)\n");
	printf("    auto           Determine a good compression method according to parameters\n");
	printf("    best           Search for best compressor according to input parameters (smallest data)\n");
	printf("   Sprite, GM1, GM2 and text modes:\n");
	for (const std::unique_ptr<MSX::Packer>& p : MSX::GetPackers())
		printf("    %-14s %s (unpack: %s)\n", p->GetName(), p->GetDesc(), p->GetUnpacker());
	printf(" -skip            Skip empty sprites (default: false)\n");
	printf("\n");
	printf("Exporter options:\n");
	printf(" -data ?          Text format for numbers\n");
	printf("    dec            Decimal data (c & asm)\n");
	printf("    hexa           Default hexadecimal data (depend on langage; default)\n");
	printf("    hexa0x         Hexadecimal data (0xFF; c & asm)\n");
	printf("    hexaH          Hexadecimal data (0FFh; asm only)\n");
	printf("    hexa$          Hexadecimal data ($FF; asm only)\n");
	printf("    hexa#          Hexadecimal data (#FF; asm only)\n");
	printf("    bin            Binary data (11001100b; asm only)\n");
	printf(" -asm ?           Assembler number format\n");
	printf("    sdasz80        SDCC format (default)\n");
	printf("    tniasm         tniASM format\n");
	printf("    asmsx          asMSX format\n");
	printf("    sjasm          Sjasm format\n");
	printf(" -idx             Add images index table (default: false)\n");
	printf(" -notitle         Don't print the ASCII-art title in top of exported text file\n");
	printf(" -nodate          Don't print the generation date\n");
	printf(" -copy (file)     Add copyright information from text file\n");
	printf("                   If file name is empty, search for <inputFile>.txt\n");
	printf(" -head            Add a header table contening input parameters (default: false)\n");
	printf(" -bload           Add header for BLOAD image (default: false)\n");
	printf(" -font x y f l    Add font header (default: false)\n");
	printf("                   x/y: Font width/heigt in pixels\n");
	printf("                   f/l: ASCII code of the first/last character to export\n");
	printf("                   Can be character (like: &) or hexadecimal value (0xFF format)\n");
	printf(" -at x            Data starting address (can be decimal or hexadecimal starting with '0x')\n");
	printf(" -def             Add defines for each table\n");
	printf(" -ret0            Program return 0 for success instead of data size (default: data size)\n");
	printf("\n");
	MSX::PrintPackersHelp(17);
	printf("\n");
	printf("GM1 & GM2 specific options:\n");
	printf(" -offset x        Offset of layout index for GM1 et GM2 mode (default: 0)\n");
	printf(" --tilesComp      Compress also names/layout table (default: false)\n");
	printf(" --tilesUnique    Export all tiles as unique (default: false)\n");
	printf(" --noTilesName    Exclude name table (default: false)\n");
	printf(" --noTilesPattern Exclude pattern table (default: false)\n");
	printf(" --noTilesColor   Exclude color table (default: false)\n");
	printf("\n");
	printf("GM2i specific options:\n");
	printf(" -flickerPenalty n Luminance flicker penalty (0-100; 0=off, 100=identical colors)\n");
	printf("\n");
	printf("MGLV options:\n");
	printf(" -mglvHead x      File header\n");
	printf("    full          Full data header (default)\n");
	printf("    short         Short data header without image information\n");
	printf("    none          No header\n");
	printf(" -mglvSeg x       Segment size (default: 8)\n");
	printf(" -mglvFreq x      Movie frequency (default: 60)\n");
	printf(" -mglvTime x      Duration of image in screen frames (default: 5, for 12 fps at 60 Hz)\n");
	printf(" -mglvLoop        \n");
	printf(" -mglvMinSkip x   Minimal size of skip chunk (default: 8)\n");
	printf(" -mglvMinFill x   Minimal size of fill chunk (default: 60)\n");
}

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
	i32 i;
	bool bAutoCompress = false;
	bool bBestCompress = false;

	// Search for -help option
	for (i32 i = 1; i < argc; ++i)
	{
		if (MSX::StrEqual(argv[i], "-help"))
		{
			PrintHelp();
			return 0;
		}
	}

	// Error check
	if (argc < 2)
	{
		printf("Error: No enough parameters!\n");
		PrintHelp();
		return 0;
	}
	param.inFile = argv[1];


	//-------------------------------------------------------------------------
	// Parse parameters
	for(i = 2; i < argc; i++)
	{
		i32 requiredArgs = GetRequiredArgCount(argv[i]);
		if ((requiredArgs >= 0) && (i + requiredArgs >= argc))
		{
			printf("Error: Option %s requires %i argument(s).\n", argv[i], requiredArgs);
			return 1;
		}

		if (MSX::StrEqual(argv[i], "-out")) // Output filename
		{
			param.outFile = argv[++i];
		}
		else if (MSX::StrEqual(argv[i], "-format")) // Output format
		{
			i++;
			if (MSX::StrEqual(argv[i], "auto"))
				outFormat = MSX::FILEFORMAT_Auto;
			else if (MSX::StrEqual(argv[i], "c") || MSX::StrEqual(argv[i], "h"))
				outFormat = MSX::FILEFORMAT_C;
			else if (MSX::StrEqual(argv[i], "asm"))
				outFormat = MSX::FILEFORMAT_Asm;
			else if (MSX::StrEqual(argv[i], "bas"))
				outFormat = MSX::FILEFORMAT_BASIC;
			else if (MSX::StrEqual(argv[i], "bin"))
				outFormat = MSX::FILEFORMAT_Bin;
		}
		else if(MSX::StrEqual(argv[i], "-pos")) // Extract start position
		{
			param.posX = GetValue(argv[++i]);
			param.posY = GetValue(argv[++i]);
		}
		else if(MSX::StrEqual(argv[i], "-size")) // Block size
		{
			param.sizeX = GetValue(argv[++i]);
			param.sizeY = GetValue(argv[++i]);
		}
		else if (MSX::StrEqual(argv[i], "-gap")) // Gap between blocks
		{
			param.gapX = GetValue(argv[++i]);
			param.gapY = GetValue(argv[++i]);
		}		
		else if(MSX::StrEqual(argv[i], "-num")) // Column/rows blocks count
		{
			param.numX = GetValue(argv[++i]);
			param.numY = GetValue(argv[++i]);
		}
		else if (MSX::StrEqual(argv[i], "-name")) // Data table name
		{
			param.tabName = argv[++i];
		}
		else if(MSX::StrEqual(argv[i], "-bpc")) // Byte per color
		{
			param.bpc = GetValue(argv[++i]);
			switch (param.bpc)
			{
			case 1:		param.colorMode = COLORMODE_P1; break;
			case 2:		param.colorMode = COLORMODE_P2; break;
			case 4:		param.colorMode = COLORMODE_P4; break;
			case 8:		param.colorMode = COLORMODE_RGB8; break;
			case 16:	param.colorMode = COLORMODE_RGB16; break;
			}
		}
		else if (MSX::StrEqual(argv[i], "-color")) // Color mode
		{
			i++;
			if (MSX::StrEqual(argv[i], "p1"))
			{
				param.colorMode = COLORMODE_P1;
				param.bpc = 1;
			}
			else if (MSX::StrEqual(argv[i], "p2"))
			{
				param.colorMode = COLORMODE_P2;
				param.bpc = 2;
			}
			else if (MSX::StrEqual(argv[i], "p4"))
			{
				param.colorMode = COLORMODE_P4;
				param.bpc = 4;
			}
			else if (MSX::StrEqual(argv[i], "p6"))
			{
				param.colorMode = COLORMODE_P6;
				param.bpc = 8;
			}
			else if (MSX::StrEqual(argv[i], "rgb8"))
			{
				param.colorMode = COLORMODE_RGB8;
				param.bpc = 8;
			}
			else if (MSX::StrEqual(argv[i], "rgb16"))
			{
				param.colorMode = COLORMODE_RGB16;
				param.bpc = 16;
			}
			else if (MSX::StrEqual(argv[i], "yjk"))
			{
				param.colorMode = COLORMODE_YJK;
				param.bpc = 8;
			}
			else if (MSX::StrEqual(argv[i], "yjkp"))
			{
				param.colorMode = COLORMODE_YJKP;
				param.bpc = 8;
			}
			else if (MSX::StrEqual(argv[i], "yuv"))
			{
				param.colorMode = COLORMODE_YUV;
				param.bpc = 8;
			}
			else if (MSX::StrEqual(argv[i], "yuvp"))
			{
				param.colorMode = COLORMODE_YUVP;
				param.bpc = 8;
			}
			else
			{
				printf("Error: Unknown color mode '%s'!\n", argv[i]);
				return 1;
			}
		}
		else if(MSX::StrEqual(argv[i], "-trans")) // Use transparency color
		{
			sscanf(argv[++i], "%i", &param.transColor);
			param.bUseTrans = true;
		}
		else if (MSX::StrEqual(argv[i], "-opacity")) // Use opacity color
		{
			sscanf(argv[++i], "%i", &param.opacityColor);
			param.bUseOpacity = true;
		}
		else if (MSX::StrEqual(argv[i], "-pal")) // Palette type
		{
			i++;
			if (MSX::StrEqual(argv[i], "msx1"))
				param.palType = PALETTE_MSX1;
			else if (MSX::StrEqual(argv[i], "msx2"))
				param.palType = PALETTE_MSX2;
			else if (MSX::StrEqual(argv[i], "custom"))
				param.palType = PALETTE_Custom;
			else if (MSX::StrEqual(argv[i], "input"))
			{
				param.palType = PALETTE_Input;
				if (i + 1 >= argc)
				{
					printf("Error: Palette input requires a color count.\n");
					return 1;
				}
				param.palInCount = GetValue(argv[++i]);
				if ((param.palInCount < 1) || (param.palInCount > 64) || (i + param.palInCount >= argc))
				{
					printf("Error: Palette input count must be between 1 and 64 and include that many color values.\n");
					return 1;
				}
				param.palInput.clear();
				for (i32 j = 0; j < param.palInCount; j++)
					param.palInput.push_back(GetValue(argv[++i]));
				param.palOutCount = param.palInCount;
			}
			else if (MSX::StrEqual(argv[i], "partial"))
			{
				param.palType = PALETTE_Partial;
				if (i + 1 >= argc)
				{
					printf("Error: Partial palette requires a color count.\n");
					return 1;
				}
				param.palInCount = GetValue(argv[++i]);
				if ((param.palInCount < 1) || (param.palInCount > 64) || (i + param.palInCount >= argc))
				{
					printf("Error: Partial palette count must be between 1 and 64 and include that many color values.\n");
					return 1;
				}
				param.palInput.clear();
				for (i32 j = 0; j < param.palInCount; j++)
					param.palInput.push_back(GetValue(argv[++i]));
			}
		}
		else if (MSX::StrEqual(argv[i], "--palcount") || MSX::StrEqual(argv[i], "-palcount")) // Palette count
		{
			param.palOutCount = GetValue(argv[++i]);
		}		
		else if (MSX::StrEqual(argv[i], "--paloff") || MSX::StrEqual(argv[i], "-paloff")) // Palette offset
		{
			param.palOffset = GetValue(argv[++i]);
		}
		else if (MSX::StrEqual(argv[i], "--pal24") || MSX::StrEqual(argv[i], "-pal24")) // Palette 24b
		{
			param.pal24 = true;
		}
		else if (MSX::StrEqual(argv[i], "--palcrop") || MSX::StrEqual(argv[i], "-palcrop")) // Palette from exported area
		{
			param.bPalCrop = true;
		}
		else if (MSX::StrEqual(argv[i], "--palmod") || MSX::StrEqual(argv[i], "-palmod")) // Palette scale
		{
			PaletteMod mod;
			mod.id = (i32)param.palMod.size();
			mod.scale = GetValue(argv[++i]);
			mod.contrast = GetValue(argv[++i]);
			param.palMod.push_back(mod);
		}
		else if(MSX::StrEqual(argv[i], "-compress")) // Compression method
		{
			i++;
			if (MSX::StrEqual(argv[i], "crop16"))
				param.comp = MSX::COMPRESS_Crop16;
			else if (MSX::StrEqual(argv[i], "cropline16"))
				param.comp = MSX::COMPRESS_CropLine16;
			else if (MSX::StrEqual(argv[i], "crop32"))
				param.comp = MSX::COMPRESS_Crop32;
			else if (MSX::StrEqual(argv[i], "cropline32"))
				param.comp = MSX::COMPRESS_CropLine32;
			else if (MSX::StrEqual(argv[i], "crop256"))
				param.comp = MSX::COMPRESS_Crop256;
			else if (MSX::StrEqual(argv[i], "cropline256"))
				param.comp = MSX::COMPRESS_CropLine256;
			else if (MSX::StrEqual(argv[i], "rle0"))
				param.comp = MSX::COMPRESS_RLE0;
			else if (MSX::StrEqual(argv[i], "rle4"))
				param.comp = MSX::COMPRESS_RLE4;
			else if (MSX::StrEqual(argv[i], "rle8"))
				param.comp = MSX::COMPRESS_RLE8;
			else if (MSX::FindPacker(argv[i]))
				param.comp = MSX::FindPacker(argv[i])->GetId();
			else if (MSX::StrEqual(argv[i], "auto"))
				bAutoCompress = true;
			else if (MSX::StrEqual(argv[i], "best"))
				bBestCompress = true;
			else if (MSX::StrEqual(argv[i], "none"))
				param.comp = MSX::COMPRESS_None;
			else
			{
				printf("Error: Unknown compressor '%s'!\n", argv[i]);
				return 1;
			}
		}
		else if (MSX::StrEqual(argv[i], "-dither")) // Dithering method
		{
			i++;
			if (MSX::StrEqual(argv[i], "none"))
				param.dither = DITHER_None;
			else if (MSX::StrEqual(argv[i], "floyd"))
				param.dither = DITHER_Floyd;
			else if (MSX::StrEqual(argv[i], "bayer4"))
				param.dither = DITHER_Bayer4;
			else if (MSX::StrEqual(argv[i], "bayer8"))
				param.dither = DITHER_Bayer8;
			else if (MSX::StrEqual(argv[i], "bayer16"))
				param.dither = DITHER_Bayer16;
			else if (MSX::StrEqual(argv[i], "cluster6"))
				param.dither = DITHER_Cluster6;
			else if (MSX::StrEqual(argv[i], "cluster8"))
				param.dither = DITHER_Cluster8;
			else if (MSX::StrEqual(argv[i], "cluster16"))
				param.dither = DITHER_Cluster16;
		}
		else if(MSX::StrEqual(argv[i], "-data")) // Text data format
		{
			i++;
			if(MSX::StrEqual(argv[i], "dec"))
				param.format = MSX::DATAFORMAT_Decimal;
			else if(MSX::StrEqual(argv[i], "hexa"))
				param.format = MSX::DATAFORMAT_Hexa;
			else if(MSX::StrEqual(argv[i], "hexa0x"))
				param.format = MSX::DATAFORMAT_HexaC;
			else if(MSX::StrEqual(argv[i], "hexaH"))
				param.format = MSX::DATAFORMAT_HexaASM;
			else if(MSX::StrEqual(argv[i], "hexa$"))
				param.format = MSX::DATAFORMAT_HexaPascal;
			else if (MSX::StrEqual(argv[i], "hexa&H"))
				param.format = MSX::DATAFORMAT_HexaBasic;
			else if (MSX::StrEqual(argv[i], "hexa&"))
				param.format = MSX::DATAFORMAT_HexaAnd;
			else if (MSX::StrEqual(argv[i], "hexa#"))
				param.format = MSX::DATAFORMAT_HexaSharp;
			else if (MSX::StrEqual(argv[i], "hexaraw"))
				param.format = MSX::DATAFORMAT_HexaRaw;
			else if(MSX::StrEqual(argv[i], "bin"))
				param.format = MSX::DATAFORMAT_Binary;
			else if (MSX::StrEqual(argv[i], "bin0b"))
				param.format = MSX::DATAFORMAT_BinaryC;
			else if (MSX::StrEqual(argv[i], "binB"))
				param.format = MSX::DATAFORMAT_BinaryASM;
		}
		else if (MSX::StrEqual(argv[i], "-asm")) // Text data format
		{
			i++;
			if (MSX::StrEqual(argv[i], "sdasz80"))
				param.syntax = MSX::ASMSYNTAX_sdasz80;
			else if (MSX::StrEqual(argv[i], "tniasm"))
				param.syntax = MSX::ASMSYNTAX_tniASM;
			else if (MSX::StrEqual(argv[i], "asmsx"))
				param.syntax = MSX::ASMSYNTAX_asMSX;
			else if (MSX::StrEqual(argv[i], "sjasm"))
				param.syntax = MSX::ASMSYNTAX_Sjasm;
		}
		else if (MSX::StrEqual(argv[i], "-mode")) // Exporter mode
		{
			i++;
			//.................................................................
			// Tiles
			if (MSX::StrInList(argv[i], {"txt", "t1", "sc0"}))
			{
				param.mode = MODE_Text;
				param.bpc = 1;
				param.colorMode = COLORMODE_P1;
			}
			if (MSX::StrInList(argv[i], {"t2", "sc0_w80"}))
			{
				param.mode = MODE_Text;
				param.bpc = 2;
				param.colorMode = COLORMODE_P2;
			}
			else if (MSX::StrInList(argv[i], {"gm1", "sc1"}))
			{
				param.mode = MODE_GM1;
				param.bpc = 4;
				param.colorMode = COLORMODE_P4;
			}
			else if (MSX::StrInList(argv[i], {"gm2", "sc2", "gm3", "sc4"}))
			{
				param.mode = MODE_GM2;
				param.bpc = 4;
				param.colorMode = COLORMODE_P4;
			}
			else if (MSX::StrEqual(argv[i], "gm2i"))
			{
				param.mode = MODE_GM2i;
				param.bpc = 4;
				param.colorMode = COLORMODE_P4;
			}
			//.................................................................
			// Bitmap
			else if (MSX::StrInList(argv[i], {"bmp", "b0", "b1", "b2", "b3", "b4", "b5", "b6", "b7"}))
			{
				param.mode = MODE_Bitmap;
			}
			else if (MSX::StrInList(argv[i], {"gm4", "sc5"}))
			{
				param.mode = MODE_Bitmap;
				param.bpc = 4;
				param.colorMode = COLORMODE_P4;
			}
			else if (MSX::StrInList(argv[i], {"gm5", "sc6"}))
			{
				param.mode = MODE_Bitmap;
				param.bpc = 2;
				param.colorMode = COLORMODE_P2;
			}
			else if (MSX::StrInList(argv[i], {"gm6", "sc7"}))
			{
				param.mode = MODE_Bitmap;
				param.bpc = 4;
				param.colorMode = COLORMODE_P4;
			}
			else if (MSX::StrInList(argv[i], {"gm7", "sc8"}))
			{
				param.mode = MODE_Bitmap;
				param.bpc = 8;
				param.colorMode = COLORMODE_RGB8;
			}
			else if (MSX::StrInList(argv[i], {"yjkp", "sc10", "sc11"}))
			{
				param.mode = MODE_Bitmap;
				param.bpc = 8;
				param.colorMode = COLORMODE_YJKP;
			}
			else if (MSX::StrInList(argv[i], {"yjk", "sc12"}))
			{
				param.mode = MODE_Bitmap;
				param.bpc = 8;
				param.colorMode = COLORMODE_YJK;
			}
			//.................................................................
			// Sprite
			else if (MSX::StrEqual(argv[i], "sprt"))
			{
				param.mode = MODE_Sprite;
			}
			//.................................................................
			// Movie
			else if (MSX::StrEqual(argv[i], "mglv"))
			{
				param.mode = MODE_MGLV;
			}
		}
		else if (MSX::StrEqual(argv[i], "-skip")) // Skip empty blocks
		{
			param.bSkipEmpty = true;
		}
		else if (MSX::StrEqual(argv[i], "-idx")) // Index table
		{
			param.bAddIndex = true;
		}
		else if (MSX::StrEqual(argv[i], "-copy")) // Copyright file
		{
			param.bAddCopy = true;
			if ((i < argc - 1) && *argv[i + 1] != '-')
			{
				param.copyFile = argv[++i];
			}
			else
			{
				param.copyFile = RemoveExt(param.inFile) + ".txt";
			}
		}
		else if (MSX::StrEqual(argv[i], "-head")) // Add export data header
		{
			param.bAddHeader = true;
		}
		else if (MSX::StrEqual(argv[i], "-font")) // Add font data header
		{
			param.bAddFont = true;
			param.fontX = GetValue(argv[++i]);
			param.fontY = GetValue(argv[++i]);
			i++;
			if(strlen(argv[i]) > 1) // is hexadecimal? (in '0xFF' format)
				param.fontFirst = (c8)strtol(argv[i], NULL, 16);
			else
				param.fontFirst = *argv[i];
			i++;
			if (strlen(argv[i]) > 1) // is hexadecimal? (in '0xFF' format)
				param.fontLast = (c8)strtol(argv[i], NULL, 16);
			else
				param.fontLast = *argv[i];
		}
		else if (MSX::StrEqual(argv[i], "-at")) // Starting address
		{
			param.bStartAddr = true;
			i++;
			sscanf(argv[i], "%i", &param.startAddr);
		}
		else if (MSX::StrEqual(argv[i], "-def")) // Add C define
		{
			param.bDefine= true;
		}
		else if (MSX::StrEqual(argv[i], "-ret0")) // Return 0
		{
			param.bReturn0 = true;
		}
		
		else if (MSX::StrEqual(argv[i], "-offset")) // Offset
		{
			param.offset = GetValue(argv[++i]);
		}
		else if (MSX::StrEqual(argv[i], "-notitle")) // Remove title
		{
			param.bTitle = false;
		}
		else if (MSX::StrEqual(argv[i], "-nodate")) // Remove date
		{
			param.bDate = false;
		}
		else if (MSX::StrEqual(argv[i], "-l")) // Block layers
		{
			Layer l;
			i++;
			if (MSX::StrEqual(argv[i], "i8"))
			{
				l.size16 = false;
				l.include = true;
			}
			else if (MSX::StrEqual(argv[i], "i16"))
			{
				l.size16 = true;
				l.include = true;
			}
			else if (MSX::StrEqual(argv[i], "e8"))
			{
				l.size16 = false;
				l.include = false;
			}
			else if (MSX::StrEqual(argv[i], "e16"))
			{
				l.size16 = true;
				l.include = false;
			}
			l.posX = GetValue(argv[++i]);
			l.posY = GetValue(argv[++i]);
			l.numX = GetValue(argv[++i]);
			l.numY = GetValue(argv[++i]);
			while((i < argc - 1) && (argv[i+1][0] != '-'))
			{
				u32 c24;
				sscanf(argv[++i], "%i", &c24);
				l.colors.push_back(c24);
			}
			if (l.colors.size() == 0)
			{
				if (l.include)
					l.colors.push_back(0xFFFFFF);
				else // LAYER_Exclude
					l.colors.push_back(0x000000);
			}
			param.layers.push_back(l);
		}
		else if (MSX::StrEqual(argv[i], "-bload") || MSX::StrEqual(argv[i], "--bload")) // Add header for BLOAD image
		{
			param.bBLOAD = true;
		}
		else if ((MSX::StrEqual(argv[i], "--tilesComp")) || (MSX::StrEqual(argv[i], "--gm2compnames"))) // GM1/2 names compression
		{
			param.bTilesCompressNames = true;
		}
		else if ((MSX::StrEqual(argv[i], "--tilesUnique")) || (MSX::StrEqual(argv[i], "--gm2unique"))) // GM1/2 full export
		{
			param.bTilesUnique = true;
			param.bTilesName = false;
		}
		else if (MSX::StrEqual(argv[i], "--noTilesName")) // GM2 include name table
		{
			param.bTilesName = false;
		}
		else if (MSX::StrEqual(argv[i], "--noTilesPattern")) // GM2 include pattern table
		{
			param.bTilesPattern = false;
		}
		else if (MSX::StrEqual(argv[i], "--noTilesColor")) // GM2 include color table
		{
			param.bTilesColor = false;
		}
		else if (MSX::StrEqual(argv[i], "-vflip")) // Vertical flip
		{
			param.flipV = true;
		}
		else if (MSX::StrEqual(argv[i], "-hflip")) // Horizontal flip
		{
			param.flipH = true;
		}
		else if (MSX::StrEqual(argv[i], "-rot")) // Rotate image by X°
		{
			param.rotAngle = (f32)GetValue(argv[++i]);
		}
		else if (MSX::StrEqual(argv[i], "-resize")) // Resize the image to the given width & height (before starting export)
		{
			param.scaleX = GetValue(argv[++i]);
			param.scaleY = GetValue(argv[++i]);
		}
		else if (MSX::StrEqual(argv[i], "-filter")) // Resize image filter
		{
			i++;
			if (MSX::StrEqual(argv[i], "box"))
				param.scaleFilter = FILTER_Box;
			else if (MSX::StrEqual(argv[i], "bilinear"))
				param.scaleFilter = FILTER_Bilinear;
			else if (MSX::StrEqual(argv[i], "bspline"))
				param.scaleFilter = FILTER_BSpline;
			else if (MSX::StrEqual(argv[i], "bicubic"))
				param.scaleFilter = FILTER_Bicubic;
			else if (MSX::StrEqual(argv[i], "catmull"))
				param.scaleFilter = FILTER_Catmull;
			else if (MSX::StrEqual(argv[i], "lanczos"))
				param.scaleFilter = FILTER_Lanczos;
		}
		else if (MSX::StrEqual(argv[i], "-flickerPenalty"))
		{
			i32 penalty = GetValue(argv[++i]);
			if ((penalty < 0) || (penalty > 100))
			{
				printf("Error: Invalid GM2i flicker penalty (%i)! Must be between 0 and 100.\n", penalty);
				return 1;
			}
			param.gm2iFlickerPenalty = (u8)penalty;
		}
		else if (MSX::StrEqual(argv[i], "-mglvHead")) // File header
		{
			i++;
			if (MSX::StrEqual(argv[i], "full"))
				param.mglvConfig.headerMode = MGLV_HEADER_FULL;
			else if (MSX::StrEqual(argv[i], "short"))
				param.mglvConfig.headerMode = MGLV_HEADER_SHORT;
			else if (MSX::StrEqual(argv[i], "none"))
				param.mglvConfig.headerMode = MGLV_HEADER_NONE;
		}
		else if (MSX::StrEqual(argv[i], "-mglvSeg")) // Segment size
		{
			param.mglvConfig.segmentSize = GetValue(argv[++i]);
		}
		else if (MSX::StrEqual(argv[i], "-mglvFreq")) // Movie frequency
		{
			param.mglvConfig.freq = GetValue(argv[++i]);
		}
		else if (MSX::StrEqual(argv[i], "-mglvTime")) // 
		{
			param.mglvConfig.frameSkip = GetValue(argv[++i]);
		}
		else if (MSX::StrEqual(argv[i], "-mglvLoop")) // 
		{
			param.mglvConfig.isLooping = true;
		}
		else if (MSX::StrEqual(argv[i], "-mglvMinSkip")) // Minimal size of skip chunk (default: 8)
		{
			param.mglvConfig.minSkip = GetValue(argv[++i]);
		}
		else if (MSX::StrEqual(argv[i], "-mglvMinFill")) // Minimal size of fill chunk (default: /)
		{
			param.mglvConfig.minFill = GetValue(argv[++i]);
		}
		else if (MSX::ParsePackerOption(argc, argv, i)) // Generic compressors options
		{
		}
		else
		{
			printf("Error: Unknown option %s!\n", argv[i]);
			return 1;
		}
	}


	//-------------------------------------------------------------------------
	// Validate parameters

	//.........................................................................
	// Errors
	if (param.inFile == "")
	{
		printf("Error: Input file required!\n");
		return 1;
	}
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
			return 1;
		}
	}
	if ((param.bpc != 1) && (param.bpc != 2) && (param.bpc != 4) && (param.bpc != 8) && (param.bpc != 16))
	{
		printf("Error: Invalid bits-per-color value (%i). Only 1, 2, 4, 8 or 16-bits colors are supported!\n", param.bpc);
		return 1;
	}
	if (param.bBLOAD && (param.mode != MODE_Bitmap))
	{
		printf("Error: BLOAD header is supported only for bitmap mode.\n");
		return 1;
	}
	if ((param.bAddCopy) && (!FileExists(param.copyFile)))
	{
		printf("Error: Copyright file not found (%s)!\n", param.copyFile.c_str());
		return 1;
	}
	if (param.bUseTrans && param.bUseOpacity)
	{
		printf("Error: Transparency and Opacity can't be use together!\n");
		return 1;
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
		return 1;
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
			return 1;
		}
		if (param.palInCount > paletteSize)
		{
			printf("Error: Input palette can't have more than %i colors for %s color mode.\n", paletteSize, GetColorModeName(param.colorMode));
			return 1;
		}

		if (param.palOutCount < 0)
			param.palOutCount = paletteSize - param.palOffset;
		if (param.palOutCount < 1)
		{
			printf("Error: Palette count must be at least 1 with palette color modes.\n");
			return 1;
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
				return 1;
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

	if (param.bReturn0)
		return bSucceed ? 0 : 1;

	return bSucceed ? param.startAddr + size : 0;
}
