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
#ifdef DEBUG_ARGS
	argc = sizeof(ARGV) / sizeof(ARGV[0]);
	argv = ARGV;
#endif

	// lVGM options
	g_lVGM_Frequency = LVGM_FREQ_60HZ;
	g_lVGM_AddHeader = true;
	g_lVGM_Simplify = LVGM_SIMPLIFY_NONE;
	g_lVGM_Split = 0;
	g_lVGM_Replay = true;

	// RLEp: no 0 terminator by default (use --inczero)
	static_cast<MSX::PackerRLEp*>(MSX::GetPacker(MSX::COMPRESS_RLEp))->ZeroTerminator = false;

	//-------------------------------------------------------------------------
	// Command line
	MSX::CLI cli("MSXzip", VERSION, "Binary file compressor for MSX");
	cli.SetUsage("MSXzip <inputfile> [options]");
	cli.SetWidth(15);

	cli.AddGroup("Base options:");
	cli.AddPositional("inputfile", "Input file", [](MSX::CLIArgs& a) { g_InputFile.Filename = a.Str(); });
	cli.AddOption("-o", "filename", "Filename of the output file (default: use input filename with .h/.asm/.bin extension)", [](MSX::CLIArgs& a) { g_OutputFile = a.Str(); });
	cli.AddOption("-t", "name", "Data table name (default: use input filename)", [](MSX::CLIArgs& a) { g_TableName = a.Str(); });
	cli.AddOption("-c", "", "C data format (default)", [](MSX::CLIArgs&) { g_Format = MSX::EXPORT_C; });
	cli.AddOption("-asm", "", "Assembler data format", [](MSX::CLIArgs&) { g_Format = MSX::EXPORT_Asm; });
	cli.AddOption("-bin", "", "Binary data format", [](MSX::CLIArgs&) { g_Format = MSX::EXPORT_Bin; });
	cli.AddOption("-basic", "", "MSX-BASIC data format", [](MSX::CLIArgs&) { g_Format = MSX::EXPORT_BASIC; });
	cli.AddFlag("-nodeco", "Don't display ASCII-art decoration", g_Decoration, false);
	cli.AddFlag("-nodate", "Don't display generation date", g_Date, false);
	cli.AddReturnSize();
	cli.AddHelp("-help");

	cli.AddGroup("Compressors:");
	cli.AddOption("-nocomp|-no", "", "No compression (default)", [](MSX::CLIArgs&) { g_Packer = NULL; g_lVGM = false; });
	for (const std::unique_ptr<MSX::Packer>& p : MSX::GetPackers())
	{
		MSX::Packer* packer = p.get();
		cli.AddOption(std::string("-") + packer->GetName(), "", MSX::Format("%s (unpack: %s)", packer->GetDesc(), packer->GetUnpacker()), [packer](MSX::CLIArgs&) { g_Packer = packer; g_lVGM = false; });
	}
	MSX::AddPackersOptions(cli);
	cli.AddAlias("-def", "--def"); // Legacy RLEp options
	cli.AddAlias("-incdef", "--incdef");
	cli.AddAlias("-inczero", "--inczero");

	cli.AddGroup("lVGM options:");
	cli.AddOption("-lVGM|-ayVGM", "", "VGM to lVGM convertor", [](MSX::CLIArgs&) { g_Packer = NULL; g_lVGM = true; });
	cli.AddOption("--freq|-freq", "?", "Synchronization frequency")
		.Value("50", "50 Hz", [](MSX::CLIArgs&) { g_lVGM_Frequency = LVGM_FREQ_50HZ; })
		.Value("60", "60 Hz (default)", [](MSX::CLIArgs&) { g_lVGM_Frequency = LVGM_FREQ_60HZ; });
	cli.AddFlag("--nohead", "Don't include header", g_lVGM_AddHeader, false);
	cli.AddOption("--reorder", "", "Reorder register writes", [](MSX::CLIArgs&) { g_lVGM_Simplify = LVGM_SIMPLIFY_ORDER; });
	cli.AddOption("--simplify", "", "Reorder register writes and remove duplicate", [](MSX::CLIArgs&) { g_lVGM_Simplify = LVGM_SIMPLIFY_DUPLICATE; });
	cli.AddOption("--split", "X", "Split data in X bytes chunk", [](MSX::CLIArgs& a) { g_lVGM_Split = a.UInt(); });
	cli.AddFlag("--noreplay", "Don't use replay opcode (FB)", g_lVGM_Replay, false);
	cli.AddText(std::string("\n") + MSX::CLI_INTEGER_HELP);

	if (!cli.Parse(argc, argv))
		return cli.GetExitCode();

	// Validate parameters
	if (g_Packer)
	{
		std::string err = g_Packer->CheckOptions();
		if (!err.empty())
		{
			printf("Error: %s!\n", err.c_str());
			return cli.Exit(false);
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
		return cli.Exit(false);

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
			return cli.Exit(false);
	}
	else if (g_Packer)
	{
		std::vector<u8> packed;
		if (!g_Packer->PackChecked(g_InputFile.Data, packed))
		{
			printf("Error: %s compression failed!\n", g_Packer->GetDesc());
			return cli.Exit(false);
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

	u32 size = exp->GetTotalSize();
	bool bSucceed = exp->Export(g_OutputFile);
	delete exp;

	return cli.Exit(bSucceed, size);
}
