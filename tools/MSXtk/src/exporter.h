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
#include <iostream>
#include <fstream>
#include <ctime>
// MSXi
#include "MSXimg.h"
#include "color.h"
#include "MGV.h"

/// Export mode
enum MSXi_Mode
{
	MODE_Bitmap,				///< Export each block as bitmap
	MODE_GM1,					///< Export name/pattern/color tables for Graphic 1 mode
	MODE_GM2,					///< Export name/pattern/color tables for Graphic 2 & 3 mode
	MODE_GM2i,					///< Export name/pattern/color tables for Graphic 2 & 3 mode using 2 interlaced images
	MODE_Sprite,				///< Export 16x16 sprites with specific block ordering (0,2,1,3)
	MODE_Text,					///< Export name/pattern tables for Text 1 & 2 mode
	MODE_MC,					///< Export name/pattern tables for Multicolor mode (Screen 3)
	MODE_MGV,					///< Export movie data in MGV format
};

/// Format of the data
enum TableFormat
{
	TABLE_U8,					///< 8-bits unsigned interger
	TABLE_U16,					///< 16-bits unsigned interger
	TABLE_U32,					///< 32-bits unsigned interger
	TABLE_S8,					///< 8-bits signed interger
	TABLE_S16,					///< 16-bits signed interger
	TABLE_S32,					///< 32-bits signed interger
	TABLE_Header,				///< Header structure (@see MSXi_Header)
};

/// Sprit layer information
struct Layer
{
	i32 posX = 0;				///< Start X position for the layer (relative to block coordinate)
	i32 posY = 0;				///< Start Y position for the layer (relative to block coordinate)
	u32 numX = 0;				///< Width of the layer (sprite mode: in sprite size unit; GM1/GM2 modes: in pixels)
	u32 numY = 0;				///< Height of the layer (sprite mode: in sprite size unit; GM1/GM2 modes: in pixels)
	bool size16 = false;		///< Sprite mode: 16x16 sprites (else 8x8)
	bool include = true;		///< Sprite mode: include the layer colors (else exclude them)
	std::vector<u32> colors;	///< Layer colors
};

/// Palette modifier
struct PaletteMod
{
	i32 id;
	i32 scale;					///< Additionnal scaled palette (if != 0)
	i32 contrast;				///< Contrast for additionnal palette
};

// Struct: ConfigMGV
// MGV video player parameters
struct ConfigMGV
{
	MGV_HEADER_MODE headerMode;			///< Header mode
	u8   segmentSize;			///< Segment size in KB (usually 8 or 16 KB)
	u8   frameSkip;				///< Number of frame to skip (depend of video FPS and display frequency)
	bool isLooping;				///< Is video looping when end is reached
	u8   freq;					///< Display frequency (50 or 60 Hz)
	u16  minSkip;				///< Minimal size of a skip chunk
	u16  minFill;				///< Minimal size of a fill chunk
	bool isDoubleBuffer;		///< Encode frames from frame N-2 (double buffer playback)
	u8   load;					///< Maximum decoding load in percent of the frame duration

	ConfigMGV():
		headerMode(MGV_HEADER_FULL),
		segmentSize(8),
		frameSkip(5),
		isLooping(false),
		freq(50),
		minSkip (MGV_SKIP_COUNT_MIN),
		minFill (MGV_FILL_COUNT_MIN),
		isDoubleBuffer(false),
		load(90)
	{}
};

/// Exporter parameters
struct ExportParameters
{
	std::string inFile;			///< Input filename
	std::string outFile;		///< Output filename
	std::string tabName;		///< Data table name
	MSXi_Mode mode;				///< Exporter mode
	i32 posX;					///< Start X position for data extracting
	i32 posY;					///< Start Y position for data extracting
	i32 sizeX;					///< Width of data block
	i32 sizeY;					///< Height of data block
	i32 gapX;					///< X gap between blocks
	i32 gapY;					///< Y gap between blocks
	i32 numX;					///< Number of columns of block to extract
	i32 numY;					///< Number of row of block to extract
	i32 bpc;					///< Bits Per Color (can be 1, 2, 4 or 8-bits)
	bool bUseTrans;				///< Use transparency color
	u32 transColor;				///< Transparency color (24-bits RGB)
	u8 alphaThreshold;			///< Alpha channel threshold
	bool bUseOpacity;			///< Use opacity color
	u32 opacityColor;			///< Opacity color (24-bits RGB)
	PaletteType palType;		///< Palette type (@see PaletteType)
	ColorMode colorMode;		///< Color mode (@see ColorMode)
	i32 palOutCount;			///< Number of colors in the output palette
	i32 palOffset;				///< Index offset of the palette
	bool pal24;					///< Use 24-bits palette (v9990)
	bool bPalCrop;				///< Generate the palette only from the exported area (bitmap mode)
	i32 palInCount;				///< Number of colors in the input palette
	std::vector<PaletteMod> palMod; ///< Palette modifier table
	std::vector<u32> palInput;	///< Use 24-bits palette (v9990)
	MSX::Compressor comp;		///< Compressor to use (@see MSX::Compressor)
	MSX::DataFormat format;		///< Data format to use for text export (@see MSX::DataFormat)
	MSX::AsmSyntax syntax;		///< Assember syntax (@see MSX::AsmSyntax)
	bool bSkipEmpty;			///< Skip empty block (be aware this option change the block index)
	DitheringMethod dither;		///< The dithering method to use (1-bit, palette color modes, GM1 and GM2)
	ColorDistMode colorDist;	///< Distance used to search the nearest palette color
	bool bAddCopy;				///< Add copyright information from file
	std::string copyFile;		///< Copyright filename
	bool bAddHeader;			///< Add export header table
	bool bAddIndex;				///< Add index table (should be necessary if bSkipEmpty is True)
	bool bAddFont;				///< Add font header information data (@see MSXi_Font)
	c8 fontFirst;				///< First character ASCII code (0-255; read as a byte)
	c8 fontLast;				///< Last character ASCII code (0-255; read as a byte)
	u8 fontX;					///< Font width (can be equal or greater than sizeX)
	u8 fontY;					///< Font height (can be equal or greater than sizeY)
	u8 offset;					///< Offset of layout index for GM1 et GM2 mode
	u8 gm2iFlickerPenalty;		///< GM2i luminance flicker penalty (0-100)
	u32 split;					///< Bitmap mode with a generic compressor: maximum packed size of each part (0: no split)
	bool bStartAddr;			///< Add starting address in the data definition
	u32 startAddr;				///< Data starting adress
	bool bDefine;				///< Add define block for C file that allow to add directive to table definition (to place data at a given address for e.g.)
	bool bTitle;				///< Display ASCII-art title on top of exported text file
	bool bDate;					///< Display generation date
	std::vector<Layer> layers;	///< Block layers
	bool bTilesCompressNames;	///< GM2 mode: Compress names/layout table
	bool bTilesUnique;			///< GM2 mode: Export all unique tiles
	bool bTilesName;			///< GM2 mode: Include name table
	bool bTilesLayerOnly;		///< GM1/GM2 modes: with user layers, don't export the name table of the main area (-pos/-size)
	bool bTilesPattern;			///< GM2 mode: Include pattern table
	bool bTilesColor;			///< GM2 mode: Include color table
	bool bTilesNearest;			///< GM1/GM2 modes: use the 2 nearest colors when a tile (GM1) or a line (GM2) has more than 2 colors
	bool bTiles3Banks;			///< GM2 mode: one patterns/colors bank per third of the screen (768 patterns)
	bool bBLOAD;				///< Add header for BLOAD image
	FilterMethod scaleFilter;
	u16 scaleX;
	u16 scaleY;
	bool flipH;
	bool flipV;
	f32 rotAngle;
	ConfigMGV mgvConfig;
	MSX::ExporterConfig layout;	///< Tables layout options (separate files, index, definition file; see MSX::GetExporterOptions)

	ExportParameters()
	{
		inFile = "";
		outFile = "";
		tabName = "table";
		mode = MODE_Bitmap;
		posX = 0;
		posY = 0;
		sizeX = 0;
		sizeY = 0;
		gapX = 0;
		gapY = 0;
		numX = 1;
		numY = 1;
		bpc = 8;
		bUseTrans = FALSE;
		transColor = 0x000000;
		alphaThreshold = 0;
		bUseOpacity = FALSE;
		opacityColor = 0x000000;
		palType = PALETTE_MSX1;
		colorMode = COLORMODE_RGB8;
		palOutCount = -1;
		palOffset = 1;
		pal24 = FALSE;
		bPalCrop = FALSE;
		palInCount = 0;
		comp = MSX::COMPRESS_None;
		format = MSX::DATAFORMAT_Hexa;
		syntax = MSX::ASMSYNTAX_sdasz80;
		bSkipEmpty = FALSE;
		dither = DITHER_None;
		colorDist = COLORDIST_RGB;
		bAddCopy = FALSE;
		copyFile = "";
		bAddHeader = FALSE;
		bAddIndex = FALSE;
		bAddFont = FALSE;
		fontFirst = 0;
		fontLast = 0;
		fontX = 0;
		fontY = 0;
		offset = 0;
		gm2iFlickerPenalty = 0;
		split = 0;
		bDefine = FALSE;
		bStartAddr = FALSE;
		startAddr = 0;
		bTitle = TRUE;
		bDate = TRUE;
		bTilesCompressNames = FALSE;
		bTilesUnique = FALSE;
		bTilesName = TRUE;
		bTilesLayerOnly = FALSE;
		bTilesPattern = TRUE;
		bTilesColor = TRUE;
		bTilesNearest = FALSE;
		bTiles3Banks = FALSE;
		bBLOAD = FALSE;
		scaleFilter = FILTER_Catmull;
		scaleX = 0;
		scaleY = 0;
		flipH = 0;
		flipV = 0;
		rotAngle = 0.f;
	}
};

// Get the short/long name of a given compressor
const char* GetCompressorName(MSX::Compressor comp, bool bShort = FALSE);

//
const char* GetModeName(MSXi_Mode mode);

/// MSXi compressor (bitmap mode): names, help and compatibility rules
struct MSXiCompressorInfo
{
	MSX::Compressor Id;
	const c8* Option;  ///< Name of the -compress value
	const c8* Short;   ///< Short name
	const c8* Long;    ///< Long name (file header)
	const c8* Help;    ///< Help text
	i32       MaxSize; ///< Maximum block width and height (0: no limit)
	bool      bNeedTrans; ///< Needs a transparency color
	u32       BpcMask; ///< Supported bits-per-color (BPC_x flags)
	bool      bYJK;    ///< Supports YJK/YUV color modes
};
extern const MSXiCompressorInfo g_MSXiCompressors[9];

// Get the information of a MSXi compressor (NULL for the other compressors)
const MSXiCompressorInfo* GetMSXiCompressor(MSX::Compressor comp);

// Get the reason why a MSXi compressor can't be used with the export parameters (empty if it can)
std::string GetCompressorIncompatibility(MSX::Compressor comp, const ExportParameters& param);

//---------------------------------------------------------------------------------
/**
 * MSXimg exporter: MSXimg table/line interface rendered by the common MSX::Exporter
 */
class ExporterImg
{
protected:
	ExportParameters* Param;
	MSX::Exporter Exp;
	bool bLineBits; ///< Current line contains bit patterns (Write8BitsData)
	bool bError;    ///< A conversion error occurred: nothing is exported

public:
	/// Target EXPORT_None: data is only computed (size, binary data), nothing is written
	ExporterImg(MSX::ExportTarget target, ExportParameters* p) : Param(p), bLineBits(false), bError(false)
	{
		MSX::ExporterConfig cfg = p->layout;
		cfg.Target = target;
		cfg.Format = p->format;
		cfg.Asm = p->syntax;
		if (p->bStartAddr)
			cfg.Address = p->startAddr;
		cfg.TableDefine = p->bDefine && !p->bStartAddr;
		Exp.Config = cfg;
	}
	virtual ~ExporterImg() {}

	/// Fill the file header (written on top of text files)
	void WriteHeader()
	{
		MSX::ExporterHeader& h = Exp.Header;
		if (Param->bTitle)
			h.Title = {
				u8"██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█ ▄",
				u8"██  ▀  █▄  ▀██▄ ▀ ▄█ ▄  ▄█▄█ ▄▀██",
				u8"█  █ █  ▀▀  ▄█  █  █ ██ ██ █  ▀██",
				u8"▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀          ▀▀" };
		h.Tool = "MSXimg";
		h.Version = MSXi_VERSION;
		h.Date = Param->bDate;
		if (Param->bAddCopy)
			h.CopyFile = Param->copyFile;
		h.Params.clear();
		h.Params.push_back(MSX::Format("Input file:     %s", Param->inFile.c_str()));
		h.Params.push_back(MSX::Format("Mode:           %s", GetModeName(Param->mode)));
		h.Params.push_back(MSX::Format("Start position: %i, %i", Param->posX, Param->posY));
		h.Params.push_back(MSX::Format("Sprite size:    %i, %i (gap: %i, %i)", Param->sizeX, Param->sizeY, Param->gapX, Param->gapY));
		h.Params.push_back(MSX::Format("Sprite count:   %i, %i", Param->numX, Param->numY));
		h.Params.push_back(MSX::Format("Color mode:     %s", GetColorModeName(Param->colorMode)));
		h.Params.push_back(MSX::Format("Color count:    %i (Transparent: #%06X)", 1 << Param->bpc, Param->transColor));
		h.Params.push_back(MSX::Format("Palette mode:   %s [%i:%i]", GetPaletteTypeName(Param->palType), Param->palOffset, Param->palOffset + Param->palOutCount - 1));
		if (Param->palInCount)
		{
			std::string str = MSX::Format("Palette input:  %i (", Param->palInCount);
			for (i32 i = 0; i < Param->palInCount; i++)
				str += MSX::Format("%s#%06X", i ? " " : "", Param->palInput[i]);
			str += ")";
			h.Params.push_back(str);
		}
		h.Params.push_back(MSX::Format("Compressor:     %s", GetCompressorName(Param->comp)));
		h.Params.push_back(MSX::Format("Skip empty:     %s", Param->bSkipEmpty ? "True" : "False"));
		if ((Param->mode == MODE_GM1) || (Param->mode == MODE_GM2) || (Param->mode == MODE_GM2i) || (Param->mode == MODE_MC))
			h.Params.push_back(MSX::Format("Offset:         %i", Param->offset));
	}

	void WriteSpriteHeader(i32 number)
	{
		Exp.AddComment(MSX::Format("Sprite[%i] (offset:%i)", number, GetTotalBytes()));
	}

	void WriteTableBegin(TableFormat format, std::string name, std::string comment = "")
	{
		u8 size = MSX::DATASIZE_8bits;
		switch (format)
		{
		case TABLE_U16: case TABLE_S16: size = MSX::DATASIZE_16bits; break;
		case TABLE_U32: case TABLE_S32: size = MSX::DATASIZE_32bits; break;
		default: break;
		}
		MSX::ExporterTable& t = Exp.BeginTable(name, size, comment);
		t.Signed = (format == TABLE_S8) || (format == TABLE_S16) || (format == TABLE_S32);
		if (format == TABLE_Header)
		{
			t.CType = "const struct MSXi_Header";
			t.Mixed = true;
			t.Array = false;
		}
	}

	void WriteTableEnd(std::string comment = "")
	{
		Exp.EndTable();
		if (!comment.empty())
			Exp.AddComment(comment);
	}

	void WriteLineBegin()
	{
		Exp.BeginLine();
		bLineBits = false;
	}

	void WriteLineEnd(std::string comment = "")
	{
		Exp.EndLine(comment, bLineBits);
		bLineBits = false;
	}

	void WriteCommentLine(std::string comment = "") { Exp.AddComment(comment); }

	void Write1ByteData(u8 data) { Exp.AddByte(data); }
	void Write8BitsData(u8 data) { Exp.AddByte(data); bLineBits = true; }
	void Write1WordData(u16 data) { Exp.AddWord(data); }

	void Write1ByteLine(u8 a, std::string comment = "")
	{
		WriteLineBegin();
		Write1ByteData(a);
		WriteLineEnd(comment);
	}
	void Write2BytesLine(u8 a, u8 b, std::string comment = "")
	{
		WriteLineBegin();
		Write1ByteData(a);
		Write1ByteData(b);
		WriteLineEnd(comment);
	}
	void Write4BytesLine(u8 a, u8 b, u8 c, u8 d, std::string comment = "")
	{
		WriteLineBegin();
		Write1ByteData(a);
		Write1ByteData(b);
		Write1ByteData(c);
		Write1ByteData(d);
		WriteLineEnd(comment);
	}
	void Write1WordLine(u16 a, std::string comment = "")
	{
		WriteLineBegin();
		Write1WordData(a);
		WriteLineEnd(comment);
	}
	void Write2WordsLine(u16 a, u16 b, std::string comment = "")
	{
		WriteLineBegin();
		Write1WordData(a);
		Write1WordData(b);
		WriteLineEnd(comment);
	}
	void WriteBytesList(std::vector<u8> data, std::string comment = "")
	{
		WriteLineBegin();
		for (u32 i = 0; i < data.size(); i++)
			Write1ByteData(data[i]);
		WriteLineEnd(comment);
	}

	/// Generated data size (all tables, without the -tabindex index): position in the data
	u32 GetTotalBytes() const { return Exp.GetDataSize(); }
	/// Exported size (tables and -tabindex index)
	u32 GetExportBytes() const { return Exp.GetTotalSize(); }

	/// Generated data of a table
	std::vector<u8> GetData(u32 idx = 0) const
	{
		return (idx < Exp.GetTableNum()) ? Exp.GetTableData(idx) : std::vector<u8>();
	}

	/// Flag a conversion error (e.g. compression failure): Export() then writes nothing
	void SetError() { bError = true; }
	bool HasError() const { return bError; }

	/// Write the output file (nothing is written for EXPORT_None)
	bool Export() { return !bError && Exp.Export(Param->outFile); }
};
