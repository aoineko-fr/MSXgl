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

const char* VERSION = "1.6.1";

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
MSX::ExporterConfig		g_ExportCfg; // Tables layout options (see MSX::GetExporterOptions)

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

	cli.Add({
		MSX::CLIGroup("Base options:"),
		MSX::CLIPositional("inputfile", "Input file", MSX::Bind(g_InputFile.Filename)),
		{ "-o",      "filename", "Filename of the output file (default: use input filename with .h/.asm/.bin extension)", MSX::Bind(g_OutputFile) },
		{ "-t",      "name",     "Data table name (default: use input filename)", MSX::Bind(g_TableName) },
		{ "-c",      "",         "C data format (default)",            MSX::Set(g_Format, MSX::EXPORT_C) },
		{ "-asm",    "",         "Assembler data format",              MSX::Set(g_Format, MSX::EXPORT_Asm) },
		{ "-bin",    "",         "Binary data format",                 MSX::Set(g_Format, MSX::EXPORT_Bin) },
		{ "-basic",  "",         "MSX-BASIC data format",              MSX::Set(g_Format, MSX::EXPORT_BASIC) },
		{ "-nodeco", "",         "Don't display ASCII-art decoration", MSX::Flag(g_Decoration, false) },
		{ "-nodate", "",         "Don't display generation date",      MSX::Flag(g_Date, false) },
		MSX::CLIReturnSize(),
		MSX::CLIHelp(),

		MSX::CLIGroup("Compressors:"),
		{ "-nocomp|-no", "", "No compression (default)", MSX::Set(g_Packer, (MSX::Packer*)NULL) + MSX::Flag(g_lVGM, false) },
	});
	for (const std::unique_ptr<MSX::Packer>& p : MSX::GetPackers())
		cli.Add({ { std::string("-") + p->GetName(), "", MSX::Format("%s (unpack: %s)", p->GetDesc(), p->GetUnpacker()), MSX::Set(g_Packer, p.get()) + MSX::Flag(g_lVGM, false) } });
	cli.Add(MSX::GetPackersOptions());
	cli.Add({
		MSX::CLIAlias("-def", "--def"), // Legacy RLEp options
		MSX::CLIAlias("-incdef", "--incdef"),
		MSX::CLIAlias("-inczero", "--inczero"),

		MSX::CLIGroup("lVGM options:"),
		{ "-lVGM|-ayVGM", "",  "VGM to lVGM convertor", MSX::Set(g_Packer, (MSX::Packer*)NULL) + MSX::Flag(g_lVGM, true) },
		{ "--freq|-freq", "?", "Synchronization frequency", MSX::Choice(g_lVGM_Frequency, {
			{ "50", LVGM_FREQ_50HZ, "50 Hz" },
			{ "60", LVGM_FREQ_60HZ, "60 Hz (default)" } }) },
		{ "--nohead",     "",  "Don't include header",                         MSX::Flag(g_lVGM_AddHeader, false) },
		// Disabled until Simplify() is restored in lVGM.cpp
		// { "--reorder",    "",  "Reorder register writes",                      MSX::Set(g_lVGM_Simplify, LVGM_SIMPLIFY_ORDER) },
		// { "--simplify",   "",  "Reorder register writes and remove duplicate", MSX::Set(g_lVGM_Simplify, LVGM_SIMPLIFY_DUPLICATE) },
		{ "--split",      "X", "Split data in X bytes chunk",                  MSX::Bind(g_lVGM_Split) },
		{ "--noreplay",   "",  "Don't use replay opcode (FB)",                 MSX::Flag(g_lVGM_Replay, false) },
	});
	cli.Add(MSX::GetExporterOptions(g_ExportCfg));
	cli.Add({ MSX::CLIIntegerHelp() });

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
		g_TableName = MSX::RemovePath(MSX::RemoveExt(g_InputFile.Filename));
	g_TableName = MSX::Exporter::MakeIdentifier(g_TableName); // Name from -t or from the input file

	if (g_OutputFile.empty())
	{
		g_OutputFile = MSX::RemoveExt(g_InputFile.Filename);
		g_OutputFile += std::string(".") + MSX::GetExportExtension((g_Format == MSX::EXPORT_None) ? MSX::EXPORT_C : g_Format);
	}
	if (g_Format == MSX::EXPORT_None)
	{
		g_Format = MSX::GetExportTarget(g_OutputFile, MSX::EXPORT_None);
		if (g_Format == MSX::EXPORT_None) // Unknown extension: C format (compatibility with the previous versions)
		{
			printf("Warning: Unknown output file extension (%s)! C format is used (use -c, -asm, -bin or -basic to choose the format).\n", g_OutputFile.c_str());
			g_Format = MSX::EXPORT_C;
		}
	}

	// Load input data
	if (!MSX::File::Load(g_InputFile))
		return cli.Exit(false);

	MSX::ExporterConfig cfg = g_ExportCfg;
	cfg.Target = g_Format;
	MSX::Exporter exporter(cfg);
	MSX::Exporter* exp = &exporter;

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

	return cli.Exit(bSucceed, size);
}
