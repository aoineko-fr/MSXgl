//_____________________________________________________________________________
//   ▄ ▄  ▄▄▄ ▄▄ ▄ ▄                                                      
//  ██▀█ ▀█▄  ▀█▄▀ ▄  ▄█▄█ ▄▀██                                           
//  ██ █ ▄▄█▀ ██ █ ██ ██ █  ▀██                                           
//__________________________▀▀_________________________________________________
//
// by Guillaume "Aoineko" Blanchard (aoineko@free.fr)
// available on GitHub (https://github.com/aoineko-fr/MSXimg)
// under CC BY-SA license (https://creativecommons.org/licenses/by-sa/2.0/)

// MSXi
#include "exporter.h"

//-----------------------------------------------------------------------------
// MSXi compressors (bitmap mode): names, help and compatibility rules
//-----------------------------------------------------------------------------

// Bits-per-color mask of the rules table
#define BPC_1	0x01
#define BPC_2	0x02
#define BPC_4	0x04
#define BPC_8	0x08
#define BPC_16	0x10
#define BPC_ALL	(BPC_1 | BPC_2 | BPC_4 | BPC_8 | BPC_16)

const MSXiCompressorInfo g_MSXiCompressors[] =
{
	// Id                         Option         Short name     Long name                                       Help                                                                     Max  Transparency BPC                    YJK
	{ MSX::COMPRESS_Crop16,      "crop16",      "Crop16",      "Crop16 (4-bits, max 16x16)",                   "Crop image to non transparent area (4-bits, max size 16x16)",           16,  true,        BPC_ALL,               true  },
	{ MSX::COMPRESS_CropLine16,  "cropline16",  "CropLine16",  "CropLine16 (4-bits per line, max 16x16)",      "Crop image to non transparent area (4-bits per line, max size 16x16)",  16,  true,        BPC_ALL,               true  },
	{ MSX::COMPRESS_Crop32,      "crop32",      "Crop32",      "Crop32 (5-bits, max 32x32)",                   "Crop image to non transparent area (5-bits, max size 32x32)",           32,  true,        BPC_ALL,               true  },
	{ MSX::COMPRESS_CropLine32,  "cropline32",  "CropLine32",  "CropLine32 (5-bits per line, max 32x32)",      "Crop image to non transparent area (5-bits per line, max size 32x32)",  32,  true,        BPC_ALL,               true  },
	{ MSX::COMPRESS_Crop256,     "crop256",     "Crop256",     "Crop256 (8-bits, max 256x256)",                "Crop image to non transparent area (8-bits, max size 256x256)",         256, true,        BPC_ALL,               true  },
	{ MSX::COMPRESS_CropLine256, "cropline256", "CropLine256", "CropLine256 (8-bits per line, max 256x256)",   "Crop image to non transparent area (8-bits per line, max size 256x256)", 256, true,        BPC_ALL,               true  },
	{ MSX::COMPRESS_RLE0,        "rle0",        "RLE0",        "RLE0 (7-bits Run-length encoding for transparency)", "Run-length encoding of transparent blocs (7-bits for block length)", 0, true,  BPC_4 | BPC_8 | BPC_16, false },
	{ MSX::COMPRESS_RLE4,        "rle4",        "RLE4",        "RLE4 (4-bits Run-length encoding)",            "Run-length encoding for all colors (4-bits for block length)",          0,   false,       BPC_4,                 false },
	{ MSX::COMPRESS_RLE8,        "rle8",        "RLE8",        "RLE8 (8-bits Run-length encoding)",            "Run-length encoding for all colors (8-bits for block length)",          0,   false,       BPC_4 | BPC_8,         false },
};

// Get the information of a MSXi compressor (NULL for the other compressors)
const MSXiCompressorInfo* GetMSXiCompressor(MSX::Compressor comp)
{
	for (const MSXiCompressorInfo& c : g_MSXiCompressors)
		if (c.Id == comp)
			return &c;
	return NULL;
}

// Get the reason why a MSXi compressor can't be used with the export parameters (empty if it can).
// The size is only checked if it is known (not 0, i.e. not the whole image before it is loaded).
std::string GetCompressorIncompatibility(MSX::Compressor comp, const ExportParameters& param)
{
	const MSXiCompressorInfo* c = GetMSXiCompressor(comp);
	if (c == NULL)
		return "";
	if (c->bNeedTrans && !param.bUseTrans)
		return "a transparency color is needed";
	u32 bpcMask = (param.bpc == 1) ? BPC_1 : (param.bpc == 2) ? BPC_2 : (param.bpc == 4) ? BPC_4 : (param.bpc == 8) ? BPC_8 : BPC_16;
	if ((c->BpcMask & bpcMask) == 0)
		return MSX::Format("%i-bits color format is not supported", param.bpc);
	if (!c->bYJK && IsYJKColorMode(param.colorMode))
		return "YJK/YUV color modes are not supported";
	if ((c->MaxSize > 0) && ((param.sizeX > c->MaxSize) || (param.sizeY > c->MaxSize)))
		return MSX::Format("block size %ix%i exceeds %ix%i", param.sizeX, param.sizeY, c->MaxSize, c->MaxSize);
	return "";
}

// Get compressor name (MSXi compressors from the table, generic ones from their packer)
const char* GetCompressorName(MSX::Compressor comp, bool bShort)
{
	if (comp == MSX::COMPRESS_None)
		return "None";
	const MSXiCompressorInfo* c = GetMSXiCompressor(comp);
	if (c != NULL)
		return bShort ? c->Short : c->Long;
	const MSX::Packer* p = MSX::GetPacker(comp);
	if (p != NULL)
		return bShort ? p->GetName() : p->GetDesc();
	return "Invalid";
}

// Get image mode name
const char* GetModeName(MSXi_Mode mode)
{
	switch (mode)
	{
	case MODE_Bitmap:	return "Bitmap";
	case MODE_GM1:		return "Graphic Mode 1";
	case MODE_GM2:		return "Graphic Mode 2";
	case MODE_Sprite:	return "Sprite";
	case MODE_Text:		return "Text (SC0)";
	case MODE_MC:		return "Multicolor (SC3)";
	case MODE_MGV:		return "MSXgl Video";
	case MODE_GM2i:		return "Graphic Mode 2 (interlaced)";
	};
	return "Unknown";
}
