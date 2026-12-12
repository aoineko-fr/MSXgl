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

// Export the binary file. Return false on error.
bool Export(u32& total)
{
	// Read binary file
	FILE* file = fopen(g_InputFile.c_str(), "rb");
	if (file == NULL)
	{
		printf("Error: Fail to open file %s\n", g_InputFile.c_str());
		return false;
	}
	fseek(file, 0, SEEK_END);
	u32 fileSize = ftell(file);
	std::vector<u8> binData(fileSize);
	fseek(file, 0, SEEK_SET);
	if (fread(binData.data(), sizeof(u8), fileSize, file) != fileSize)
	{
		fclose(file);
		printf("Error: Fail to read file %s\n", g_InputFile.c_str());
		return false;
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
	total = 0;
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

	return exp.Export(g_OutputFile);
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

	bool bCopyDefault = false;

	MSX::CLI cli("MSXbin", VERSION, "Convert a binary file for use in MSX development");
	cli.SetUsage("msxbin <inputfile> [options]");
	cli.SetWidth(14);

	cli.AddGroup("Options:");
	cli.AddPositional("inputfile", "Input binary file", [](MSX::CLIArgs& a) { g_InputFile = a.Str(); });
	cli.AddOption("-o", "output", "Filename of the output file (default: use input filename with .h/.asm extension)", [](MSX::CLIArgs& a) { g_OutputFile = a.Str(); });
	cli.AddOption("-t", "name", "Data table name (default: use input filename)", [](MSX::CLIArgs& a)
		{
			g_TableName = ConvertToAlphaNum(a.Str());
			if ((g_TableName[0] >= '0') && (g_TableName[0] <= '9'))
				g_TableName = "g_" + g_TableName;
		});
	cli.AddOption("-8b", "", "8-bits data size (default)", [](MSX::CLIArgs&) { g_Size = DATA_SIZE_8B; });
	cli.AddOption("-16b", "", "16-bits data size", [](MSX::CLIArgs&) { g_Size = DATA_SIZE_16B; });
	cli.AddOption("-32b", "", "32-bits data size", [](MSX::CLIArgs&) { g_Size = DATA_SIZE_32B; });
	cli.AddOption("-dec", "", "Decimal data format", [](MSX::CLIArgs&) { g_Format = DATA_FORMAT_DEC; });
	cli.AddOption("-hex", "", "Hexadecimal data format (default)", [](MSX::CLIArgs&) { g_Format = DATA_FORMAT_HEXA; });
	cli.AddOption("-bin", "", "Binary data format", [](MSX::CLIArgs&) { g_Format = DATA_FORMAT_BIN; });
	cli.AddOption("-c", "", "C language data (default)", [](MSX::CLIArgs&) { g_Lang = DATA_LANG_C; });
	cli.AddOption("-asm", "", "Assembler language data", [](MSX::CLIArgs&) { g_Lang = DATA_LANG_ASM; });
	cli.AddOption("-n", "X", "Number of data per line (default: 16)\n(0: means only one line)", [](MSX::CLIArgs& a) { g_ValuePerLine = (i32)a.UInt(INT32_MAX); });
	cli.AddOption("-skip", "F S", "Skip binary data from 'F' address to a 'S' size\nCan be invoked multiple times to skip several sections", [](MSX::CLIArgs& a)
		{
			SkipData s;
			s.From = a.UInt();
			s.Size = a.UInt();
			g_Skip.push_back(s);
		});
	cli.AddFlag("-ascii", "Display ASCII code of each line (only for 8-bits data. default: false)", g_ASCII);
	cli.AddOption("-ad", "", "Display decimal address offset of the first element of each line", [](MSX::CLIArgs&) { g_Address = ADDR_DEC; });
	cli.AddOption("-ax", "", "Display hexadecimal address offset of the first element of each line", [](MSX::CLIArgs&) { g_Address = ADDR_HEXA; });
	cli.AddFlag("-pt3", "Extract PT3 header information and add it as comment (default: false)", g_PT3);
	cli.AddOption("-at", "X", "Data starting address", [](MSX::CLIArgs& a) { g_AddStartAddr = true; g_StartAddr = a.UInt(); });
	cli.AddFlag("-def", "Add define before data structure (only for C language. default: false)", g_AddDefine);
	cli.AddFlag("-size", "Add size define after data structure (only for C language. default: false)", g_AddSize);
	cli.AddFlag("-nodeco", "Don't display header decoration (default: false)", g_Decoration, false);
	cli.AddFlag("-nodate", "Don't display generation date (default: false)", g_Date, false);
	cli.AddOption("-copy", "[file]", "Add copyright information from text file\n(default: use input filename with .txt extension)", [&bCopyDefault](MSX::CLIArgs& a)
		{
			if (a.HasValue())
				g_CopyFile = a.Str();
			else
				bCopyDefault = true;
		});
	cli.AddReturnSize();
	cli.AddHelp("-help");
	cli.AddText(std::string("\n") + MSX::CLI_INTEGER_HELP);

	if (!cli.Parse(argc, argv))
		return cli.GetExitCode();

	// Validate parameters
	if (bCopyDefault)
		g_CopyFile = MSX::RemoveExt(g_InputFile) + ".txt";
	if (!g_CopyFile.empty() && !MSX::File::Exists(g_CopyFile))
	{
		printf("Error: Copyright file not found (%s)!\n", g_CopyFile.c_str());
		return cli.Exit(false);
	}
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

	u32 total = 0;
	bool bSucceed = Export(total);
	return cli.Exit(bSucceed, total);
}
