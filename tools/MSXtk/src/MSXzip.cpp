// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │       ▄        
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ▀▀██ ▄  ██▀▄  
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██▄▄ ██ ██▀   
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘          ▀▀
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
#include "lVGM.h"

//=============================================================================
// DEFINES
//=============================================================================

const char* VERSION = "1.5.0";

//=============================================================================
// VARIABLES
//=============================================================================

MSX::FileData			g_InputFile;
std::string				g_OutputFile;
std::string				g_TableName;
MSX::ExportTarget		g_Format = MSX::EXPORT_None; // None: deduced from the output file extension (C by default)
MSX::Packer*			g_Packer = NULL; // Generic compressor (NULL: none)
bool					g_lVGM = false; // VGM to lVGM convertor
bool					g_Decoration = true;
bool					g_Date = true;

// Named value
const std::map<const c8*, u32> g_NamedValue = {
	{ "1K",   1024 * 1 },
	{ "2K",   1024 * 2 },
	{ "4K",   1024 * 4 },
	{ "8K",   1024 * 8 },
	{ "16K",  1024 * 16 },
	{ "24K",  1024 * 24 },
	{ "32K",  1024 * 32 },
	{ "48K",  1024 * 48 },
	{ "64K",  1024 * 64 },
	{ "128K", 1024 * 128 },
	{ "256K", 1024 * 256 },
	{ "512K", 1024 * 512 },
	{ "1M",   1024 * 1024 * 1 },
	{ "2M",   1024 * 1024 * 2 },
	{ "4M",   1024 * 1024 * 4 },
};

//=============================================================================
// FUNCTIONS
//=============================================================================

//-----------------------------------------------------------------------------
// 
u32 GetValue(std::string name)
{
	// Named value
	for (auto it : g_NamedValue)
		if (MSX::StrEqual(name.c_str(), it.first))
			return it.second;

	// Hexadecimal
	if ((name[0] == '0') && (name[1] == 'x'))
		return strtol(name.c_str(), NULL, 16);

	// Decimal
	return atoi(name.c_str());
}

//-----------------------------------------------------------------------------
/// Display help information
void PrintHelp()
{
	printf("MSXzip %s - Binary file compressor for MSX\n", VERSION);
	printf("Usage: cmsxzip <inputfile> [options]\n");
	printf("Base options:\n");
	printf(" -o filename    Filename of the output file (default: use input filename with .h/.asm/.bin extension)\n");
	printf(" -t name        Data table name (default: use input filename)\n");
	printf(" -c             C data format (default)\n");
	printf(" -asm           Assembler data format\n");
	printf(" -bin           Binary data format\n");
	printf(" -basic         MSX-BASIC data format\n");
	printf(" -nodeco        Don't display ASCII-art decoration\n");
	printf(" -nodate        Don't display generation date\n");
	printf(" -help          Display this help\n");
	printf("Compressors:\n");
	printf(" -nocomp        No compression (default)\n");
	for (const std::unique_ptr<MSX::Packer>& p : MSX::GetPackers())
		printf(" -%-13s %s (unpack: %s)\n", p->GetName(), p->GetDesc(), p->GetUnpacker());
	MSX::PrintPackersHelp(15);
	printf("lVGM options:\n");
	printf(" -lVGM          VGM to lVGM convertor\n");
	printf(" --freq 50|60   Synchronization frequency (default: 60 Hz)\n");
	printf(" --nohead       Don't include header\n");
	printf(" --reorder      Reorder register writes\n");
	printf(" --simplify     Reorder register writes and remove duplicate\n");
	printf(" --split X      Split data in X bytes chunk\n");
	printf(" --noreplay     Don't use replay opcode (FB)\n");
	printf("\n");
	printf(" All integers can be decimal or hexadecimal starting with '0x'.\n");
	printf(" One of the following named values can also be used:\n  ");
	for (auto it = g_NamedValue.begin(); it != g_NamedValue.end(); ++it)
	{
		printf("%s", it->first);
		if (std::next(it) != g_NamedValue.end())
			printf(", ");
	}
	printf("\n");
}

//=============================================================================
// MAIN
//=============================================================================

//const char* ARGV[] = { "", "../testcases/ma_xevious_01.vgm", "-c", "-lVGM", "--split", "16K" };
//const char* ARGV[] = { "", "../testcases/ma_proyakyu_10.vgm", "-c", "-lVGM", "--split", "16K" };

//const char* ARGV[] = { "", "../testcases/psg_metalgear_05.vgm", "-c", "-lVGM" };
//const char* ARGV[] = { "", "../testcases/psg_goemon07.vgm", "-c", "-lVGM" };
//const char* ARGV[] = { "", "../testcases/psg_honotori_09.vgm", "-c", "-lVGM" };
//const char* ARGV[] = { "", "../testcases/mm_ff_03.vgm", "-c", "-lVGM", "-freq", "60" };
//const char* ARGV[] = { "", "../testcases/mm_undeadline_03.vgm", "-c", "-lVGM", "--simplify" };
//const char* ARGV[] = { "", "../testcases/mm_psycho_03.vgm", "-c", "-lVGM" };
//const char* ARGV[] = { "", "../testcases/mm_laydock2_01.vgm", "-c", "-lVGM", "--split", "16K" };
//const char* ARGV[] = { "", "../testcases/mm_greatestdriver_01.vgm", "-c", "-lVGM", "--split", "16K" };
//const char* ARGV[] = { "", "../testcases/mm_feedback_03.vgm", "-c", "-lVGM" };
//const char* ARGV[] = { "", "../testcases/mm_f1spirit3d_01.vgm", "-c", "-lVGM" };
//const char* ARGV[] = { "", "../testcases/mm_deva_08.vgm", "-c", "-lVGM" };
//const char* ARGV[] = { "", "../testcases/mm_columns_03.vgm", "-c", "-lVGM" };
//const char* ARGV[] = { "", "../testcases/scc_f1spirit_01.vgm", "-c", "-lVGM" };
//const char* ARGV[] = { "", "../testcases/scc_nemesis2_03.vgm", "-c", "-lVGM", "--split", "16K" };
//const char* ARGV[] = { "", "../testcases/ma_xevious_01.vgm", "-c", "-lVGM", "--freq", "50" };
//const char* ARGV[] = { "", "../testcases/lvl5.dat.dts", "-c", "-rlep", "--def", "0", "--inczero" };
//const char* ARGV[] = { "", "../testcases/Song00.vgm", "-c", "-lVGM", "--freq", "50" };
//#define DEBUG_ARGS

//-----------------------------------------------------------------------------
// MAIN LOOP 
int main(int argc, const char* argv[])
{
	// RLEp: no 0 terminator by default (use --inczero)
	static_cast<MSX::PackerRLEp*>(MSX::GetPacker(MSX::COMPRESS_RLEp))->ZeroTerminator = false;

#ifdef DEBUG_ARGS
	argc = sizeof(ARGV) / sizeof(ARGV[0]);
	argv = ARGV;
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

	g_InputFile.Filename = argv[1];

	// lVGM options
	g_lVGM_Frequency = LVGM_FREQ_60HZ;
	g_lVGM_AddHeader = true;
	g_lVGM_Simplify = LVGM_SIMPLIFY_NONE;
	g_lVGM_Split = 0;
	g_lVGM_Replay = true;

	// Parse command line parameters
	for (i32 i = 2; i < argc; ++i)
	{
		//.....................................................................
		// Output filename
		if (MSX::StrEqual(argv[i], "-o"))
			g_OutputFile = argv[++i];
		// Table name
		else if (MSX::StrEqual(argv[i], "-t"))
			g_TableName = argv[++i];		
		// Data format
		else if (MSX::StrEqual(argv[i], "-c"))
			g_Format = MSX::EXPORT_C;
		else if (MSX::StrEqual(argv[i], "-asm"))
			g_Format = MSX::EXPORT_Asm;
		else if (MSX::StrEqual(argv[i], "-bin"))
			g_Format = MSX::EXPORT_Bin;
		else if (MSX::StrEqual(argv[i], "-basic"))
			g_Format = MSX::EXPORT_BASIC;
		// Display option
		else if (MSX::StrEqual(argv[i], "-nodeco"))
			g_Decoration = false;
		else if (MSX::StrEqual(argv[i], "-nodate"))
			g_Date = false;
		// Compressor
		else if (MSX::StrEqual(argv[i], "-nocomp") || MSX::StrEqual(argv[i], "-no"))
		{
			g_Packer = NULL;
			g_lVGM = false;
		}
		else if ((argv[i][0] == '-') && MSX::FindPacker(argv[i] + 1))
		{
			g_Packer = MSX::FindPacker(argv[i] + 1);
			g_lVGM = false;
		}
		else if (MSX::StrEqual(argv[i], "-lVGM") || MSX::StrEqual(argv[i], "-ayVGM"))
		{
			g_Packer = NULL;
			g_lVGM = true;
		}
		//.....................................................................
		// Generic compressors options
		else if (MSX::ParsePackerOption(argc, argv, i))
		{
		}
		else if (MSX::StrInList(argv[i], { "-def", "-incdef", "-inczero" })) // Legacy RLEp options
		{
			std::vector<const c8*> args(argv, argv + argc);
			std::string opt = std::string("-") + argv[i];
			args[i] = opt.c_str();
			MSX::ParsePackerOption(argc, args.data(), i);
		}
		//.....................................................................
		// lVGM options
		else if (MSX::StrEqual(argv[i], "--freq") || MSX::StrEqual(argv[i], "-freq"))
		{
			i++;
			if (MSX::StrEqual(argv[i], "50"))
				g_lVGM_Frequency = LVGM_FREQ_50HZ;
			else if (MSX::StrEqual(argv[i], "60"))
				g_lVGM_Frequency = LVGM_FREQ_60HZ;
		}
		else if (MSX::StrEqual(argv[i], "--nohead"))
		{
			g_lVGM_AddHeader = false;
		}
		else if (MSX::StrEqual(argv[i], "--reorder"))
		{
			g_lVGM_Simplify = LVGM_SIMPLIFY_ORDER;
		}
		else if (MSX::StrEqual(argv[i], "--simplify"))
		{
			g_lVGM_Simplify = LVGM_SIMPLIFY_DUPLICATE;
		}
		else if (MSX::StrEqual(argv[i], "--split"))
		{
			i++;
			g_lVGM_Split = GetValue(argv[i]);
		}
		else if (MSX::StrEqual(argv[i], "--noreplay"))
		{
			g_lVGM_Replay = false;
		}
	}

	// Validate parameters
	if (g_Packer)
	{
		std::string err = g_Packer->CheckOptions();
		if (!err.empty())
		{
			printf("Error: %s!\n", err.c_str());
			return 1;
		}
	}
	if (g_TableName.empty())
	{
		g_TableName = MSX::File::RemovePath(MSX::File::RemoveExt(g_InputFile.Filename));
		for(u32 i = 0; i < g_TableName.size(); i++)
			if(!(((g_TableName[i] >= 'a') && (g_TableName[i] <= 'z')) || ((g_TableName[i] >= 'A') && (g_TableName[i] <= 'Z')) || ((g_TableName[i] >= '0') && (g_TableName[i] <= '9'))))
				g_TableName[i] = '_';
	}

	if (g_OutputFile.empty())
	{
		g_OutputFile = MSX::File::RemoveExt(g_InputFile.Filename);
		switch (g_Format)
		{
		default:
		case MSX::EXPORT_C:     g_OutputFile += ".h";   break;
		case MSX::EXPORT_Asm:   g_OutputFile += ".asm"; break;
		case MSX::EXPORT_BASIC: g_OutputFile += ".bas"; break;
		case MSX::EXPORT_Bin:   g_OutputFile += ".bin"; break;
		}
	}
	if (g_Format == MSX::EXPORT_None)
		g_Format = MSX::GetExportTarget(g_OutputFile, MSX::EXPORT_C);

	// Load input data
	if (!MSX::File::Load(g_InputFile))
		return 1;

	MSX::ExporterConfig cfg;
	cfg.Target = g_Format;
	MSX::Exporter* exp = new MSX::Exporter(cfg);

	// Header
	if (g_Decoration)
		exp->Header.Title = {
			u8"██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█      ▄",
			u8"██  ▀  █▄  ▀██▄ ▀ ▄█ ▀▀██ ▄  ██▀▄",
			u8"█  █ █  ▀▀  ▄█  █  █ ██▄▄ ██ ██▀",
			u8"▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀         ▀▀" };
	exp->Header.Tool = "MSXzip";
	exp->Header.Version = VERSION;
	exp->Header.Date = g_Date;
	exp->Header.Params.push_back(MSX::Format("Source file: %s (%d bytes)", g_InputFile.Filename.c_str(), (i32)g_InputFile.Data.size()));

	if (g_lVGM)
	{
		exp->Header.Params.push_back("Compressor: lVGM");
		if(!ExportlVGM(g_TableName, exp, g_InputFile.Data))
			return 1;
	}
	else if (g_Packer)
	{
		std::vector<u8> packed;
		if (!g_Packer->PackChecked(g_InputFile.Data, packed))
		{
			printf("Error: %s compression failed!\n", g_Packer->GetDesc());
			return 1;
		}
		exp->Header.Params.push_back(MSX::Format("Compressor: %s", g_Packer->GetDesc()));
		exp->Header.Params.push_back(MSX::Format("Unpacker: %s", g_Packer->GetUnpacker()));
		g_Packer->GetInfo(exp->Header.Params);
		exp->Header.Params.push_back(MSX::Format("Compressed size: %i bytes (%i%%)", (i32)packed.size(), g_InputFile.Data.empty() ? 0 : (i32)(packed.size() * 100 / g_InputFile.Data.size())));
		exp->BeginTable(g_TableName);
		exp->AddValues(packed);
		exp->EndTable();
	}
	else
	{
		exp->Header.Params.push_back("Compressor: None");
		exp->BeginTable(g_TableName);
		exp->AddValues(g_InputFile.Data);
		exp->EndTable();
	}

	exp->AddComment(MSX::Format("Total size: %i bytes", exp->GetTotalSize()));

	if (!exp->Export(g_OutputFile))
		return 1;

	delete exp;

	return 0;
}
