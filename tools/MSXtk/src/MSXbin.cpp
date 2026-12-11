// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄   ▄  
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██▄  ▄  ██▀▄ 
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██▄▀ ██ ██ █ 
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume "Aoineko" Blanchard (aoineko@free.fr)
//  available on GitHub (https://github.com/aoineko-fr/MSXgl/tree/main/tools/MSXtk)
//  under CC-BY-SA free license (https://creativecommons.org/licenses/by-sa/2.0/)
//─────────────────────────────────────────────────────────────────────────────

// std
#include <stdlib.h>
#include <stdio.h>
#include <string>
#include <ctime>
#include <algorithm>
#include <vector>
#include <iostream>
#include <fstream>
#include <cstdarg>

// MSXtk
#include "MSXtk.h"

//-----------------------------------------------------------------------------
// DEFINES

const char* VERSION = "1.4.5";

// Data size enum
enum DATA_SIZE
{
	DATA_SIZE_8B,		//< Bytes data
	DATA_SIZE_16B,		//< Words data
	DATA_SIZE_32B,		//< DWords data
};

// Data format enum
enum DATA_FORMAT
{
	DATA_FORMAT_DEC,	//< Decimal number
	DATA_FORMAT_HEXA,	//< Hexadecimal number (0xFF)
	DATA_FORMAT_BIN,	//< Binary number (0b10101010)
};

// Data language enum (C or Assembler)
enum DATA_LANGUAGE
{
	DATA_LANG_C,		//< C language
	DATA_LANG_ASM,		//< Assembler language (asxxx style)
};

// Address offset
enum ADDR_OFFSET
{
	ADDR_NONE,			//< Don't display address offset
	ADDR_DEC,			//< Display address offset in decimal format
	ADDR_HEXA,			//< Display address offset in hexadecimal format
};

struct SkipData
{
	u32 From;
	u32 Size;
};

//-----------------------------------------------------------------------------
// VARIABLES

// Settings
std::string				g_InputFile;
std::string				g_OutputFile;
std::string				g_TableName;
DATA_SIZE				g_Size = DATA_SIZE_8B;
DATA_FORMAT				g_Format = DATA_FORMAT_HEXA;
DATA_LANGUAGE			g_Lang = DATA_LANG_C;
bool					g_AddStartAddr = false;
u32						g_StartAddr = 0;
i32						g_ValuePerLine = 16; // 0: not limit (only 1 line)
std::vector<SkipData>	g_Skip;
bool					g_ASCII = false; // Display ASCII code of each line (only for 8-bits data)
bool					g_PT3 = false;
bool					g_AddDefine = false;
bool					g_AddSize = false;
ADDR_OFFSET				g_Address = ADDR_NONE;
bool					g_Decoration = true;
bool					g_Date = true;
std::string				g_CopyFile;


//-----------------------------------------------------------------------------

// Remode all non-alphanumeric character 
std::string ConvertToAlphaNum(const std::string& str)
{
	std::string ret;
	for (u32 i = 0; i < str.length(); ++i)
	{
		if ((str[i] >= '0' && str[i] <= '9') || (str[i] >= 'a' && str[i] <= 'z') || (str[i] >= 'A' && str[i] <= 'Z'))
			ret += str[i];
		else
			ret += '_';
	}
	return ret;
}

// Read a little-endian value (missing bytes after the end of the file are read as 0)
u32 ReadValue(const std::vector<u8>& data, u32 pos, u32 size)
{
	u32 value = 0;
	for (u32 i = 0; i < size; i++)
		if (pos + i < data.size())
			value |= (u32)data[pos + i] << (8 * i);
	return value;
}

//
i32 Export()
{
	// Read binary file
	FILE* file = fopen(g_InputFile.c_str(), "rb");
	if (file == NULL)
	{
		printf("Error: Fail to open file %s\n", g_InputFile.c_str());
		return 0;
	}
	fseek(file, 0, SEEK_END);
	u32 fileSize = ftell(file);
	std::vector<u8> binData(fileSize);
	fseek(file, 0, SEEK_SET);
	if (fread(binData.data(), sizeof(u8), fileSize, file) != fileSize)
	{
		fclose(file);
		printf("Error: Fail to read file %s\n", g_InputFile.c_str());
		return 0;
	}
	fclose(file);

	// Exporter setup
	MSX::ExporterConfig cfg;
	cfg.Target = (g_Lang == DATA_LANG_ASM) ? MSX::EXPORT_Asm : MSX::EXPORT_C;
	switch (g_Format)
	{
	case DATA_FORMAT_DEC: cfg.Format = MSX::DATAFORMAT_Decimal; break;
	case DATA_FORMAT_BIN: cfg.Format = MSX::DATAFORMAT_Binary;  break;
	default:              cfg.Format = MSX::DATAFORMAT_Hexa;    break;
	}
	if (g_AddStartAddr)
		cfg.Address = g_StartAddr;
	cfg.TableDefine = g_AddDefine;
	cfg.SizeDefine = g_AddSize;
	MSX::Exporter exp(cfg);

	// Header
	if (g_Decoration)
		exp.Header.Title = {
			u8"██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█ ▄▄   ▄",
			u8"██  ▀  █▄  ▀██▄ ▀ ▄█ ██▄  ▄  ██▀▄",
			u8"█  █ █  ▀▀  ▄█  █  █ ██▄▀ ██ ██ █",
			u8"▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀" };
	exp.Header.Tool = "MSXbin";
	exp.Header.Version = VERSION;
	exp.Header.Date = g_Date;
	exp.Header.CopyFile = g_CopyFile;
	exp.Header.Params.push_back(MSX::Format("Source file: %s", g_InputFile.c_str()));
	for (u32 i = 0; i < g_Skip.size(); i++)
		exp.Header.Params.push_back(MSX::Format("Skip area: from=%i size=%i", g_Skip[i].From, g_Skip[i].Size));

	if (g_PT3 && (fileSize >= 100))
	{
		std::string str((const c8*)binData.data() + 0, 14);
		exp.Header.Params.push_back("PT3 version: " + str);
		str.assign((const c8*)binData.data() + 30, 32);
		exp.Header.Params.push_back("PT3 module:  " + str);
		str.assign((const c8*)binData.data() + 66, 32);
		exp.Header.Params.push_back("PT3 author:  " + str);
		switch (binData[99])
		{
		case 0:		exp.Header.Params.push_back("PT3 freq:    (0) Pro Tracker");	break;
		case 1:		exp.Header.Params.push_back("PT3 freq:    (1) Sound Tracker");	break;
		case 2:		exp.Header.Params.push_back("PT3 freq:    (2) ASM/PSC");		break;
		case 3:		exp.Header.Params.push_back("PT3 freq:    (3) RealSound");	break;
		default:	exp.Header.Params.push_back(MSX::Format("PT3 freq:    (%i) Unknown", binData[99])); break;
		};
	}

	u32 elemSize = (g_Size == DATA_SIZE_32B) ? 4 : (g_Size == DATA_SIZE_16B) ? 2 : 1;
	exp.BeginTable(g_TableName, (u8)elemSize);

	// Parse binary data
	std::string ascii;
	u32 bytes = 0;
	u32 count = 0;
	u32 total = 0;
	u32 offset = 0;
	bool bLine = false;
	while (bytes < fileSize)
	{
		bool bSkip = false;
		for (u32 i = 0; i < g_Skip.size(); i++)
		{
			if (bytes == g_Skip[i].From)
			{
				bytes += g_Skip[i].Size;
				bSkip = true;
			}
		}
		if (bSkip)
			continue;

		if (!bLine)
		{
			exp.BeginLine();
			bLine = true;
		}
		u32 value = ReadValue(binData, bytes, elemSize);
		exp.Add(value);
		if (g_ASCII && (elemSize == 1))
			ascii += ((value >= 32) && (value < 127)) ? (c8)value : ' ';
		bytes += elemSize;
		total += elemSize;

		if ((g_ValuePerLine > 0) && ((((count + 1) % g_ValuePerLine) == 0) || (bytes >= fileSize)))
		{
			std::string comment;
			if (g_Address != ADDR_NONE)
			{
				comment = MSX::Format((g_Address == ADDR_HEXA) ? "%08X" : "%6d", offset);
				offset = total;
			}
			if (g_ASCII && (elemSize == 1))
				comment += (comment.empty() ? "" : " | ") + ascii;
			exp.EndLine(comment);
			ascii.clear();
			bLine = false;
		}

		count++;
	}
	exp.EndTable();
	exp.AddComment(MSX::Format("Total bytes: %d", total));

	if (!exp.Export(g_OutputFile))
		return 0;
	return total;
}

//-----------------------------------------------------------------------------
// Display help information
void PrintHelp()
{
	printf("MSXbin %s - Convert a binary file for use in MSX development\n", VERSION);
	printf("Usage: msxbin <inputfile> [options]\n");
	printf("Options:\n");
	printf("  -o output     Filename of the output file (default: use input filename with .h/.asm extension)\n");
	printf("  -t name       Data table name (default: use input filename)\n");
	printf("  -8b           8-bits data size (default)\n");
	printf("  -16b          16-bits data size\n");
	printf("  -32b          32-bits data size\n");
	printf("  -dec          Decimal data format\n");
	printf("  -hex          Hexadecimal data format (default)\n");
	printf("  -bin          Binary data format\n");
	printf("  -c            C language data (default)\n");
	printf("  -asm          Assembler language data\n");
	printf("  -n X          Number of data per line (default: 16)\n");
	printf("                (0: means only one line)\n");
	printf("  -skip F S     Skip binary data from 'F' address to a 'S' size\n");
	printf("                Value can be hexadecimal (format: 0xFFFF) or decimal\n");
	printf("                Can be invoked multiple times to skip several sections\n");
	printf("  -ascii        Display ASCII code of each line (only for 8-bits data. default: false)\n");
	printf("  -ad           Display decimal address offset of the first element of each line\n");
	printf("  -ax           Display hexadecimal address offset of the first element of each line\n");
	printf("  -pt3			Extract PT3 header information and add it as comment (default: false)\n");
	printf("  -at X         Data starting address (can be decimal or hexadecimal starting with '0x')\n");
	printf("  -def			Add define before data structure (only for C language. default: false)\n");
	printf("  -size			Add size define after data structure (only for C language. default: false)\n");
	printf("  -nodeco       Don't display header decoration (default: false)\n");
	printf("  -nodate       Don't display generation date (default: false)\n");
	printf("  -copy file    Add copyright information from text file\n");
	printf("  -help         Display this help\n");
}

//const char* ARGV[] = { "", "testcases/pt3/Beg!nsum.pt3", "-n", "16", "-skip", "0", "100", "-ascii", "-ax" };
//#define DEBUG_ARGS

//-----------------------------------------------------------------------------
// MAIN LOOP 
int main(int argc, const char* argv[])
{
#ifdef DEBUG_ARGS
	argc = sizeof(ARGV) / sizeof(ARGV[0]); argv = ARGV;
#endif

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

	g_InputFile = argv[1];

	// Parse command line parameters
	for (i32 i = 2; i < argc; ++i)
	{
		// Output filename
		if (MSX::StrEqual(argv[i], "-o"))
			g_OutputFile = argv[++i];
		// Data table name
		else if (MSX::StrEqual(argv[i], "-t"))
		{
			g_TableName = ConvertToAlphaNum(argv[++i]);
			if ((g_TableName[0] >= '0') && (g_TableName[0] <= '9'))
				g_TableName = "g_" + g_TableName;
		}
		// Data size
		else if (MSX::StrEqual(argv[i], "-8b"))
			g_Size = DATA_SIZE_8B;
		else if (MSX::StrEqual(argv[i], "-16b"))
			g_Size = DATA_SIZE_16B;
		else if (MSX::StrEqual(argv[i], "-32b"))
			g_Size = DATA_SIZE_32B;
		// Data format
		else if (MSX::StrEqual(argv[i], "-dec"))
			g_Format = DATA_FORMAT_DEC;
		else if (MSX::StrEqual(argv[i], "-hex"))
			g_Format = DATA_FORMAT_HEXA;
		else if (MSX::StrEqual(argv[i], "-bin"))
			g_Format = DATA_FORMAT_BIN;
		// Starting address
		else if (MSX::StrEqual(argv[i], "-at"))
		{
			g_AddStartAddr = true;
			i++;
			sscanf(argv[i], "%i", &g_StartAddr);
		}
		// Data language
		else if (MSX::StrEqual(argv[i], "-c"))
			g_Lang = DATA_LANG_C;
		else if (MSX::StrEqual(argv[i], "-asm"))
			g_Lang = DATA_LANG_ASM;
		// Value per line
		else if (MSX::StrEqual(argv[i], "-n"))
			g_ValuePerLine = atoi(argv[++i]);
		// Display ASCII
		else if (MSX::StrEqual(argv[i], "-ascii"))
			g_ASCII = true;
		// Extract PT3 info
		else if (MSX::StrEqual(argv[i], "-pt3"))
			g_PT3 = true;
		// Add C define 
		else if (MSX::StrEqual(argv[i], "-def"))
			g_AddDefine = true;
		// Add size define 
		else if (MSX::StrEqual(argv[i], "-size"))
			g_AddSize = true;
		// Display address
		else if (MSX::StrEqual(argv[i], "-ad"))
			g_Address = ADDR_DEC;
		else if (MSX::StrEqual(argv[i], "-ax"))
			g_Address = ADDR_HEXA;
		// Skip area
		else if (MSX::StrEqual(argv[i], "-skip"))
		{
			SkipData s;
			i++;
			if ((argv[i][0] == '0') && (argv[i][1] == 'x'))	// hexadecimal
				s.From = strtol(argv[i], NULL, 16);
			else											// decimal
				s.From = atoi(argv[i]);
			i++;
			if ((argv[i][0] == '0') && (argv[i][1] == 'x'))	// hexadecimal
				s.Size = strtol(argv[i], NULL, 16);
			else											// decimal
				s.Size = atoi(argv[i]);
			g_Skip.push_back(s);
		}
		// No decoraction
		else if (MSX::StrEqual(argv[i], "-nodeco"))
		{
			g_Decoration = false;
		}
		// No date
		else if (MSX::StrEqual(argv[i], "-nodate"))
		{
			g_Date = false;
		}
		// Copyright file
		else if (MSX::StrEqual(argv[i], "-copy"))
		{
			if ((i < argc - 1) && *argv[i + 1] != '-')
			{
				g_CopyFile = argv[++i];
			}
			else
			{
				g_CopyFile = MSX::RemoveExt(g_InputFile) + ".txt";
			}
			if (!MSX::File::Exists(g_CopyFile))
			{
				printf("Error: Copyright file not found (%s)!\n", g_CopyFile.c_str());
				return 1;
			}
		}
	}

	// Validate parameters
	if (g_OutputFile.empty())
	{
		g_OutputFile = MSX::RemoveExt(g_InputFile);
		switch (g_Lang)
		{
		default:
		case DATA_LANG_C: g_OutputFile += ".h"; break;
		case DATA_LANG_ASM: g_OutputFile += ".asm"; break;
		}
	}
	if (g_TableName.empty())
	{
		g_TableName = MSX::RemovePath(g_InputFile);
		g_TableName = MSX::RemoveExt(g_TableName);
		g_TableName = "g_" + ConvertToAlphaNum(g_TableName);
	}

	return g_StartAddr + Export();
}
