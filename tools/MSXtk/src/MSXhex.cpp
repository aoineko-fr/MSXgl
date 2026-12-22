// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄            
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██▄  ▄███ ▀█▄▀
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██ █ ▀█▄▄ ▄▀█▄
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
#include <map>

// MSXtk
#include "MSXtk.h"

//=============================================================================
// DEFINES
//=============================================================================

#define MSXHEX_VERSION	"1.2.1"
#define INVALID_ADDR	0xFFFF

// Record structure
struct Record
{
	u8  Count;
	u16 Address;
	u8  Type;
	std::vector<u8> Data;
	u8  Checksum;

	Record() : Count(0), Address(0), Type(0), Checksum(0) {}
};

// Record structure
struct Segment
{
	u16 Base;
	u32 Size; // Number of bytes written in the segment
	u16 Lower;
	u16 Higher;

	Segment() : Base(INVALID_ADDR), Size(0), Lower(0xFFFF), Higher(0) {}
};

// RawData structure
struct RawData
{
	u32 Offset;
	std::string File;
	std::vector<u8> Data;

	RawData() : Offset(0) {}
};

// IHX Record Types
enum RecordType
{
	Type_Data                   = 0,
	Type_EndOfFile              = 1,
	Type_ExtendedSegmentAddress = 2,
	Type_StartSegmentAddress    = 3,
	Type_ExtendedLinearAddress  = 4,
	Type_StartLinearAddress     = 5,
};

// IHX Record Types
enum LogType
{
	Log_None     = 0,
	Log_Verbose  = 0b00000001,
	Log_Records  = 0b00000010,
	Log_Segments = 0b00000100,
};

//=============================================================================
// VARIABLES
//=============================================================================

const char* VERSION = MSXHEX_VERSION;

// Hexadecimal character mapping
const std::map<c8, u8> g_HexaMap = {
	{ '0', 0 },
	{ '1', 1 },
	{ '2', 2 },
	{ '3', 3 },
	{ '4', 4 },
	{ '5', 5 },
	{ '6', 6 },
	{ '7', 7 },
	{ '8', 8 },
	{ '9', 9 },
	{ 'A', 10 },
	{ 'B', 11 },
	{ 'C', 12 },
	{ 'D', 13 },
	{ 'E', 14 },
	{ 'F', 15 },
	{ 'a', 10 },
	{ 'b', 11 },
	{ 'c', 12 },
	{ 'd', 13 },
	{ 'e', 14 },
	{ 'f', 15 },
};

//=============================================================================
// VARIABLES
//=============================================================================

// Configuration
std::string          g_InputFile;
std::string          g_OutputFile;
std::string          g_OutputExt;
u8                   g_Log = Log_Verbose;
bool                 g_Check = false;
bool                 g_SegStrict = false;
u32                  g_StartAddress = 0;
u32                  g_DataSize = 0;
u32                  g_BankSize = 0;
std::vector<u8>      g_BinData;
std::vector<bool>    g_BinCheck;
u8                   g_Padding = 0xFF;
std::vector<Segment> g_SegmentInfo;
std::vector<RawData> g_RawData;
std::vector<u32>     g_SegException;

//=============================================================================
// FUNCTIONS
//=============================================================================

//-----------------------------------------------------------------------------
// Read an hexadecimal value of 'digits' characters at 'pos' (moved after the value).
// Return false if the end of the data is reached or if a character is not hexadecimal.
bool GetHex(const std::vector<u8>& data, u32& pos, u32 digits, u32& value)
{
	value = 0;
	for (u32 i = 0; i < digits; i++)
	{
		if (pos >= data.size())
			return false;
		std::map<c8, u8>::const_iterator it = g_HexaMap.find((c8)data[pos++]);
		if (it == g_HexaMap.end())
			return false;
		value = (value << 4) + it->second;
	}
	return true;
}

//-----------------------------------------------------------------------------
// 
bool IsSeparator(u8 a)
{
	return (a == ' ') || (a == '\t') || (a == '\n') || (a == '\r');
}

//-----------------------------------------------------------------------------
// Split a parameters file into arguments (separated by blanks; double quotes keep the blanks in an argument)
// Return false if a quote is not closed.
bool ExtractParameters(const std::vector<u8>& data, std::vector<std::string>& params)
{
	std::string str;
	bool bQuoted = false; // Inside a quoted string
	bool bArg = false;    // An argument is started (an empty quoted string is a valid argument)
	for (u32 i = 0; i < data.size(); i++)
	{
		c8 c = (c8)data[i];
		if (c == '"')
		{
			bQuoted = !bQuoted;
			bArg = true;
		}
		else if (!bQuoted && IsSeparator(c))
		{
			if (bArg)
			{
				params.push_back(str);
				str.clear();
				bArg = false;
			}
		}
		else
		{
			str += c;
			bArg = true;
		}
	}
	if (bArg)
		params.push_back(str);
	return !bQuoted;
}

//-----------------------------------------------------------------------------
// 
bool WriteBytesAtOffset(u32 offsetStart, const std::vector<u8>& data)
{
	if (data.empty())
		return true;

	// Get file offset (computed on 64 bits to detect the overflow)
	u64 end = (u64)offsetStart + data.size(); // Offset of the last byte + 1

	// Check max size
	if ((g_DataSize != 0) && (end > g_DataSize))
	{
		printf("Error: Try to write value outside defined data length! (Max=%08Xh Destination=%08llXh)\n", g_DataSize - 1, (unsigned long long)(end - 1));
		return false;
	}
	if (end > UINT32_MAX)
	{
		printf("Error: Try to write value outside the 4 GB address space! (Destination=%08llXh)\n", (unsigned long long)(end - 1));
		return false;
	}
	u32 offsetEnd = (u32)(end - 1);

	// Resize data if needed
	if (offsetEnd + 1 > (u32)g_BinData.size())
	{
		g_BinData.resize(offsetEnd + 1, g_Padding);
		g_BinCheck.resize(offsetEnd + 1, false);
	}

	// Write data
	u32 offset = offsetStart;
	for (u32 i = 0; i < data.size(); i++)
	{
		if (g_BinCheck[offset])
		{
			printf("Error: Data overwrite at offset %08Xh!\n", offset);
			return false;
		}

		g_BinData[offset] = data[i];
		g_BinCheck[offset] = true;

		offset++;
	}

	return true;
}

//-----------------------------------------------------------------------------
// 
bool WriteBytesAtAddress(u32 addr, const std::vector<u8>& data)
{
	// Check starting address
	if (addr < g_StartAddress)
	{
		printf("Error: Try to write value below start address! (Start=%08Xh Addr=%08Xh)\n", g_StartAddress, addr);
		return false;
	}

	// Check banked data segment
	u16 segNum = (addr >> 16);
	u16 segAddr = (addr & 0xFFFF);
	if ((u16)g_SegmentInfo.size() < segNum + 1)
		g_SegmentInfo.resize(segNum + 1);

	// If no base address was provided for this segment, guess it from the first record (aligned on bank size).
	// Data beyond the bank size then continue linearly into the following segments (like the main program does from segment 0).
	if ((g_BankSize != 0) && (segNum > 0) && (g_SegmentInfo[segNum].Base == INVALID_ADDR))
	{
		g_SegmentInfo[segNum].Base = (u16)(segAddr & ~(g_BankSize - 1));
		if (g_Log & Log_Records)
			printf("Log: Segment %i base address guessed to %04Xh\n", segNum, g_SegmentInfo[segNum].Base);
	}
	if (g_SegmentInfo[segNum].Base != INVALID_ADDR)
	{
		if (segAddr < g_SegmentInfo[segNum].Base)
		{
			printf("Error: Segment %i data at address %04Xh is below segment base address %04Xh!\n", segNum, segAddr, g_SegmentInfo[segNum].Base);
			return false;
		}
		addr = g_StartAddress + (segNum * g_BankSize) + segAddr - g_SegmentInfo[segNum].Base;
	}

	// Strict segment check: data of a banked segment must not exceed the bank size
	if (g_SegStrict && (g_BankSize != 0) && (segNum > 0) && (std::find(g_SegException.begin(), g_SegException.end(), segNum) == g_SegException.end()))
	{
		u32 segEnd = (u32)segAddr + (u32)data.size() - g_SegmentInfo[segNum].Base; // Offset of the last byte + 1 from the segment base
		if (segEnd > g_BankSize)
		{
			printf("Error: Segment %i data exceed defined bank size (%i)! (Addr=%04Xh)\n", segNum, g_BankSize, segAddr + (u16)data.size() - 1);
			return false;
		}
	}

	// Update segment info
	g_SegmentInfo[segNum].Size += (u32)data.size();
	if (segAddr < g_SegmentInfo[segNum].Lower)
		g_SegmentInfo[segNum].Lower = segAddr;
	if (segAddr + data.size() - 1 > g_SegmentInfo[segNum].Higher)
		g_SegmentInfo[segNum].Higher = segAddr + (u16)data.size() - 1;
	if (g_Log & Log_Segments)
	{
		if ((g_BankSize != 0) && (g_SegmentInfo[segNum].Size > g_BankSize) && (std::find(g_SegException.begin(), g_SegException.end(), segNum) == g_SegException.end()))
			printf("Warning: Segment %i size (%u) exceed defined bank size (%i)\n", segNum, g_SegmentInfo[segNum].Size, g_BankSize);
	}

	return WriteBytesAtOffset(addr - g_StartAddress, data);
}

//-----------------------------------------------------------------------------
// Save binary file. Return false on error.
bool SaveBinary(std::string outFile)
{
	if (g_Log & Log_Verbose)
	{
		u32 size = 0;
		printf("Saving %s...\n", outFile.c_str());
		for (u16 i = 0; i < g_SegmentInfo.size(); i++)
		{
			if (g_SegmentInfo[i].Size > 0)
			{
				printf(" Seg[%04i]: Lower=%04Xh Higher=%04Xh Size=%i (Holes=%i)\n", i, g_SegmentInfo[i].Lower, g_SegmentInfo[i].Higher, g_SegmentInfo[i].Higher - g_SegmentInfo[i].Lower + 1, (i32)(g_SegmentInfo[i].Higher - g_SegmentInfo[i].Lower + 1) - (i32)g_SegmentInfo[i].Size);
				size += g_SegmentInfo[i].Higher - g_SegmentInfo[i].Lower + 1;
			}
		}
		if(g_SegmentInfo.size() > 1)
			printf(" Total size: %i\n", size);
	}

	// Pad to desired size
	if ((g_DataSize != 0) && (g_BinData.size() < g_DataSize))
		g_BinData.resize(g_DataSize, g_Padding);

	MSX::FileData file(outFile);
	file.Data.swap(g_BinData);
	bool bSaved = MSX::File::Save(file);
	file.Data.swap(g_BinData); // Data size is used for the exit code
	return bSaved;
}

//-----------------------------------------------------------------------------
// Load a raw data file to add at the given offset. Return false on error.
bool AddRawData(u32 offset, std::string inFile)
{
	if (g_Log & Log_Verbose)
		printf("Log: Add file '%s' at offset %08Xh\n", inFile.c_str(), offset);

	// Read binary file
	MSX::FileData file(inFile);
	if (!MSX::File::Load(file))
		return false;

	RawData raw;
	raw.Offset = offset;
	raw.File = inFile;
	raw.Data = file.Data;
	g_RawData.push_back(raw);
	return true;
}

//-----------------------------------------------------------------------------
// Load and parse Intel HEX file
bool ParseHex(std::string inFile)
{
	u32 baseAddr = 0x00000000, lowAddr = 0xFFFFFFFF;

	// Display header
	printf("MSXhex %s - Convert an Intel HEX file to binary\n", VERSION);
	if (g_Log & Log_Verbose)
		printf(" Start=%08Xh Size=%08Xh Bank=%08Xh Pad=%02Xh\n", g_StartAddress, g_DataSize, g_BankSize, g_Padding);

	// Read text file
	MSX::FileData file(inFile);
	if (!MSX::File::Load(file))
		return false;
	const std::vector<u8>& data = file.Data;

	// Parse data
	u32 pos = 0;
	u32 index = 0;
	while (1)
	{
		// Skip to next record
		while ((pos < data.size()) && (data[pos] != ':'))
			pos++;
		if (pos >= data.size())
		{
			printf("Error: End of file record not found!\n");
			return false;
		}
		pos++;

		// Read record
		Record rec;
		u32 count, address, type, checksum;
		bool bValid = GetHex(data, pos, 2, count) && GetHex(data, pos, 4, address) && GetHex(data, pos, 2, type);
		rec.Count = (u8)count;
		rec.Address = (u16)address;
		rec.Type = (u8)type;
		for (u32 i = 0; bValid && (i < rec.Count); i++)
		{
			u32 byte;
			bValid = GetHex(data, pos, 2, byte);
			rec.Data.push_back((u8)byte);
		}
		bValid = bValid && GetHex(data, pos, 2, checksum);
		rec.Checksum = (u8)checksum;
		if (!bValid)
		{
			printf("Error: Record[%i] is truncated or contains a non-hexadecimal character!\n", index);
			return false;
		}
		if (((rec.Type == Type_ExtendedSegmentAddress) || (rec.Type == Type_ExtendedLinearAddress)) && (rec.Data.size() < 2))
		{
			printf("Error: Record[%i] address extension must have 2 data bytes!\n", index);
			return false;
		}

		// Check checksum validation
		if (g_Check)
		{
			u8 sum = rec.Count + (rec.Address >> 8) + (rec.Address & 0xFF) + rec.Type + rec.Checksum;
			for (u8 i = 0; i < rec.Data.size(); i++)
				sum += rec.Data[i];
			if (sum != 0)
			{
				printf("Error: Record[%i] checksum error!\n", index);
				return false;
			}
		}

		// Compute record global address
		u32 addr = baseAddr + rec.Address;
		if (addr < lowAddr)
			lowAddr = addr;

		// Parse record
		switch (rec.Type)
		{
		case Type_Data:
			if (g_Log & Log_Records)
				printf("Log: Record[%i] Addr=%08Xh Size=%i\n", index, addr, rec.Count);
			if (!WriteBytesAtAddress(addr, rec.Data))
				return false;
			break;
		case Type_EndOfFile:
			if (g_Log & Log_Records)
				printf("Log: End of file\n");
			return true;
		case Type_ExtendedSegmentAddress:
			baseAddr = (rec.Data[0] << 12) + (rec.Data[1] << 4);
			if (g_Log & Log_Records)
				printf("Log: Set base Addr=%08Xh\n", baseAddr);
			break;
		case Type_StartSegmentAddress:
			break;
		case Type_ExtendedLinearAddress:
			baseAddr = (rec.Data[0] << 24) + (rec.Data[1] << 16);
			if (g_Log & Log_Records)
				printf("Log: Set base Addr=%08Xh\n", baseAddr);
			break;
		case Type_StartLinearAddress:
			break;
		};

		index++;
	}

	return false;
}

//-----------------------------------------------------------------------------
//const char* ARGV[] = { "", "../testcases/s_swsprt.ihx", "-e", "rom", "-s", "0x4000", "-l", "131072", "-b", "8192", "--segaddr", "4", "0x0000"};
//const char* ARGV[] = { "", "../testcases/s_swsprt.ihx", "-f", "../testcases/msxhex_paramst.txt"};
//#define DEBUG_ARGS

//-----------------------------------------------------------------------------
// MAIN LOOP
int main(int argc, const char* argv[])
{
#ifdef DEBUG_ARGS
	argc = sizeof(ARGV) / sizeof(ARGV[0]); argv = ARGV;
#endif

	// Raw data files (loaded after the parsing)
	std::vector<std::pair<u32, std::string>> rawFiles;

	MSX::CLI cli("MSXhex", VERSION, "Convert Intel HEX file to binary");
	cli.SetUsage("msxhex <inputfile> [options]");
	cli.SetWidth(23);

	cli.Add({
		MSX::CLIGroup("Options:"),
		MSX::CLIPositional("inputfile", "Input Intel HEX file", MSX::Bind(g_InputFile)),
		{ "-o", "<filename>",      "Output filename (default: use input filename with '.bin')", MSX::Bind(g_OutputFile) },
		{ "-e", "<ext>",           "Output filename extension (can't be use with -o)",          MSX::Bind(g_OutputExt) },
		{ "-s", "<addr>",          "Starting address (default: 0)",                             MSX::Bind(g_StartAddress) },
		{ "-l", "<length>",        "Total data length (default: 0, means autodetect)",          MSX::Bind(g_DataSize) },
		{ "-b", "<length>",        "Bank size (default: 0, means don't use)",                   MSX::Bind(g_BankSize) },
		{ "-p", "<value>",         "Pading value (default: 0xFF)",                              MSX::Bind(g_Padding) },
		{ "-r", "<offset> <file>", "Raw data 'file' to add at a given 'offset'", MSX::Call([&rawFiles](MSX::CLIArgs& a)
			{
				std::pair<u32, std::string> raw;
				a.ReadAll(raw.first, raw.second);
				rawFiles.push_back(raw);
			}) },
		{ "-f", "<file>",          "Additionnal parameters (text) file", MSX::Call([](MSX::CLIArgs& a)
			{
				MSX::FileData fd(a.Str());
				if (a.HasError())
					return;
				if (!MSX::File::Load(fd))
				{
					a.Error(MSX::Format("Invalid additionnal parameters file '%s'", fd.Filename.c_str()));
					return;
				}
				std::vector<std::string> ap; // additionnal parameters
				if (!ExtractParameters(fd.Data, ap))
				{
					a.Error(MSX::Format("Unclosed quote in parameters file '%s'", fd.Filename.c_str()));
					return;
				}
				a.Append(ap);
			}) },
		{ "--check|-check", "",    "Validate each record using checksum",                   MSX::Flag(g_Check) },
		{ "--log|-log",     "",    "Log each record",                                       MSX::Call([](MSX::CLIArgs&) { g_Log |= Log_Records; }) },
		{ "--segcheck",     "",    "Check if segment size does not exceed the bank size",   MSX::Call([](MSX::CLIArgs&) { g_Log |= Log_Segments; }) },
		{ "--segstrict",    "",    "Error if a banked segment (other than 0) exceed the bank size\nBy default, data continue into the following segments", MSX::Flag(g_SegStrict) },
		{ "--segexcept", "<num>",  "Don't report oversize for this segment (can be use more than once)", MSX::BindList(g_SegException) },
		{ "--segaddr", "<seg> <addr>", "Base address of the given segment (can be use more than once)\nIf no base address is supplied, autodetection is used\n(first record address aligned on the bank size).", MSX::Call([](MSX::CLIArgs& a)
			{
				u32 seg = a.UInt(UINT16_MAX - 1);
				u32 addr = a.UInt(UINT16_MAX);
				if (a.HasError())
					return;
				if ((u32)g_SegmentInfo.size() < seg + 1)
					g_SegmentInfo.resize(seg + 1);
				g_SegmentInfo[seg].Base = (u16)addr;
			}) },
		MSX::CLIReturnSize(),
		MSX::CLIHelp(),
		MSX::CLIIntegerHelp(),
	});

	if (!cli.Parse(argc, argv))
		return cli.GetExitCode();

	// Generate output filename
	if (g_OutputFile.empty())
	{
		g_OutputFile = MSX::RemoveExt(g_InputFile);
		if(g_OutputExt.empty())
			g_OutputFile += ".bin";
		else
			g_OutputFile += "." + g_OutputExt;
	}

	// Load raw data files
	for (u32 i = 0; i < rawFiles.size(); i++)
	{
		if (!AddRawData(rawFiles[i].first, rawFiles[i].second))
			return cli.Exit(false);
	}

	// Parse IHX file
	if (!ParseHex(g_InputFile))
		return cli.Exit(false);

	// Insert raw data
	for (u32 i = 0; i < g_RawData.size(); i++)
	{
		if (!WriteBytesAtOffset(g_RawData[i].Offset, g_RawData[i].Data))
		{
			printf("Error: Can't add raw data file '%s' (offset=%08Xh size=%u)!\n", g_RawData[i].File.c_str(), g_RawData[i].Offset, (u32)g_RawData[i].Data.size());
			return cli.Exit(false);
		}
	}

	// Save final binary file
	bool bSucceed = SaveBinary(g_OutputFile);
	return cli.Exit(bSucceed, (u32)g_BinData.size());
}
