//_____________________________________________________________________________
//   ▄ ▄  ▄▄▄ ▄▄ ▄   ▄▄▄▄           ▄▄         ▄▄ ▄ ▄  ▄▄
//  ██▀█ ▀█▄  ▀█▄▀    ██  ▄█▀▄ ▄█▀▄ ██   ██▀   ██▄▀ ▄  ██▀
//  ██ █ ▄▄█▀ ██ █    ██  ▀█▄▀ ▀█▄▀ ▀█▄ ▄██    ██ █ ██ ▀█▄
//_____________________________________________________________________________
//
// by Guillaume "Aoineko" Blanchard (aoineko@free.fr)
// available on GitHub (https://github.com/aoineko-fr/MSXtk)
// under CC-BY-SA license (https://creativecommons.org/licenses/by-sa/2.0/)
//_____________________________________________________________________________
//
// Common data exporter for all MSXtk tools.
//
// The tool describes a document (header, comments, tables made of lines of
// values) and the exporter renders it to the selected target through a Writer
// (rendering interface with one implementation per target):
//  - WriterC: C (SDCC)
//  - WriterAsm: Assembler (sdasz80, tniASM, asMSX, Sjasm)
//  - WriterBASIC: MSX-BASIC (DATA lines)
//  - WriterBin: Binary (little-endian)
//
// Options:
//  - One file per table (SeparateFiles)
//  - Index table of all the tables (IndexTable)
//  - Definition file <name>_def.h to be included in the program (DefFile)
//
// Usage:
//	MSX::ExporterConfig cfg;
//	cfg.Target = MSX::GetExportTarget("out.h");
//	MSX::Exporter exp(cfg);
//	exp.Header.Tool = "MSXmath";
//	exp.BeginTable("g_Sinus", MSX::DATASIZE_16bits, "Sinus table");
//	exp.AddValues(values, 8);
//	exp.EndTable();
//	exp.Export("out.h");
//_____________________________________________________________________________
#pragma once

// std
#include <string>
#include <vector>
#include <fstream>
#include <ctime>
#include <cctype>
#include <cstring>
#include <cstdio>
#include <memory>

// MSX Tool Kit
#include "MSXtk_types.h"
#include "MSXtk_string.h"
#include "MSXtk_command.h"
#include "MSXtk_data.h"

namespace MSX {

//=============================================================================
// Configuration
//=============================================================================

/// Output target
enum ExportTarget : u8
{
	EXPORT_C,      ///< C source/header (SDCC)
	EXPORT_Asm,    ///< Assembler source (see AsmSyntax)
	EXPORT_BASIC,  ///< MSX-BASIC listing with DATA lines
	EXPORT_Bin,    ///< Raw binary (little-endian)
	EXPORT_None,   ///< Nothing is written (size computation only)
};

/// Target masks for Exporter::AddRaw()
enum ExportTargetMask : u8
{
	EXPORT_MASK_C     = 1 << EXPORT_C,
	EXPORT_MASK_Asm   = 1 << EXPORT_Asm,
	EXPORT_MASK_BASIC = 1 << EXPORT_BASIC,
	EXPORT_MASK_Text  = EXPORT_MASK_C | EXPORT_MASK_Asm | EXPORT_MASK_BASIC,
};

/// File extension of each export target (the first one of a target is its default extension)
struct ExportExtension
{
	const c8*    Ext;    ///< Extension in lowercase, without the dot
	ExportTarget Target; ///< Export target
};
const ExportExtension g_ExportExtensions[] =
{
	{ "h",   EXPORT_C },     { "c",   EXPORT_C },     { "inc", EXPORT_C },
	{ "asm", EXPORT_Asm },   { "s",   EXPORT_Asm },   { "z80", EXPORT_Asm },
	{ "bas", EXPORT_BASIC }, { "lst", EXPORT_BASIC },
	{ "bin", EXPORT_Bin },   { "dat", EXPORT_Bin },   { "raw", EXPORT_Bin },
};

/// Get the export target from a file name extension (case insensitive)
inline ExportTarget GetExportTarget(const std::string& filename, ExportTarget def = EXPORT_C)
{
	std::string ext = GetExt(filename);
	for (const ExportExtension& e : g_ExportExtensions)
		if (ext == e.Ext)
			return e.Target;
	return def;
}

/// Get the default file extension of an export target (without the dot)
inline const c8* GetExportExtension(ExportTarget target)
{
	for (const ExportExtension& e : g_ExportExtensions)
		if (e.Target == target)
			return e.Ext;
	return "";
}

/// Number format: example and targets that can write it (other targets use their default format)
struct DataFormatInfo
{
	DataFormat Format;  ///< Number format
	const c8*  Example; ///< Example of number (help and warnings)
	u8         Targets; ///< Text targets that support the format (see ExportTargetMask)
	bool       bSdas;   ///< Supported by sdasz80 (for EXPORT_Asm)
};
const DataFormatInfo g_DataFormats[] =
{
	{ DATAFORMAT_Decimal,         "210",        EXPORT_MASK_Text, true },
	{ DATAFORMAT_DecimalSigned,   "-46",        EXPORT_MASK_Text, true },
	{ DATAFORMAT_DecimalUnsigned, "210",        EXPORT_MASK_Text, true },
	{ DATAFORMAT_Hexa,            "0xD2",       EXPORT_MASK_Text, true },
	{ DATAFORMAT_HexaC,           "0xD2",       EXPORT_MASK_C | EXPORT_MASK_Asm, true },
	{ DATAFORMAT_HexaASM,         "0D2h",       EXPORT_MASK_Asm, false },
	{ DATAFORMAT_HexaPascal,      "$D2",        EXPORT_MASK_Asm, false },
	{ DATAFORMAT_HexaBasic,       "&HD2",       EXPORT_MASK_BASIC, false },
	{ DATAFORMAT_HexaAnd,         "&D2",        EXPORT_MASK_BASIC, false },
	{ DATAFORMAT_HexaSharp,       "#D2",        EXPORT_MASK_Asm, false },
	{ DATAFORMAT_HexaRaw,         "D2",         EXPORT_MASK_BASIC, false },
	{ DATAFORMAT_Binary,          "0b11010010", EXPORT_MASK_Text, true },
	{ DATAFORMAT_BinaryC,         "0b11010010", EXPORT_MASK_C | EXPORT_MASK_Asm, true },
	{ DATAFORMAT_BinaryASM,       "11010010b",  EXPORT_MASK_Asm, false },
	{ DATAFORMAT_Float,           "1.5",        EXPORT_MASK_Text, true },
};

/// Get the information of a number format (NULL if unknown)
inline const DataFormatInfo* GetDataFormatInfo(DataFormat format)
{
	for (const DataFormatInfo& f : g_DataFormats)
		if (f.Format == format)
			return &f;
	return NULL;
}

/// Exporter configuration
struct ExporterConfig
{
	ExportTarget Target;         ///< Output target
	DataFormat   Format;         ///< Number format (adapted to the target language)
	AsmSyntax    Asm;            ///< Assembler syntax (for EXPORT_Asm)
	u32          Address;        ///< Address of the first table (ADDRESS_INVALID: none). Following tables are placed just after.
	bool         SeparateFiles;  ///< Write each table in its own file <dir>/<table>.<ext>
	bool         IndexTable;     ///< Add a table of {address|offset, size} entries for all tables
	bool         DefFile;        ///< Write a <file name>_def.h with externs and defines
	bool         CSymbol;        ///< sdasz80: prefix labels with '_' and export them as globals (callable from C)
	bool         TableDefine;    ///< C: add a D_<name> define block before each table (allows to add a directive to the table definition)
	bool         SizeDefine;     ///< C: add a <NAME>_SIZE define after each table
	u16          BasicStart;     ///< BASIC: first line number
	u16          BasicStep;      ///< BASIC: line number increment
	u16          BasicMaxChars;  ///< BASIC: maximum characters per line (a longer DATA line is split)

	ExporterConfig()
		: Target(EXPORT_C), Format(DATAFORMAT_Hexa), Asm(ASMSYNTAX_Default), Address(ADDRESS_INVALID)
		, SeparateFiles(false), IndexTable(false), DefFile(false), CSymbol(true), TableDefine(false), SizeDefine(false)
		, BasicStart(10), BasicStep(10), BasicMaxChars(240) {}
};

/// Command line options of the tables layout, shared by all the tools that use the Exporter
inline CLIEntries GetExporterOptions(ExporterConfig& cfg)
{
	return {
		CLIGroup("Tables layout:"),
		{ "-tabfiles",   "",     "Write each table in its own file (<dir>/<table>.<ext>); the main file\nkeeps the index and the declarations", Flag(cfg.SeparateFiles) },
		{ "-tabindex",   "",     "Add an index table <first table>_Index of {address or offset, size} entries for all tables\n(C: after the tables, with pointers; ASM, BASIC and binary: first, with offsets)", Flag(cfg.IndexTable) },
		{ "-tabdef",     "",     "Write a <file>_def.h file with the externs and the size, count,\naddress and offset defines of each table", Flag(cfg.DefFile) },
	};
}

/// Standard file header
struct ExporterHeader
{
	std::vector<std::string> Title;  ///< ASCII-art title lines (empty: none)
	std::string Tool;                ///< Tool name (ex: "MSXimg")
	std::string Version;             ///< Tool version
	std::string Author;              ///< Author and license line
	bool        Date;                ///< Add generation date (false: reproducible output)
	std::string CopyFile;            ///< Text file to add as copyright information (empty: none)
	std::vector<std::string> Params; ///< Generation parameters, one per line

	ExporterHeader() : Author("by Guillaume \"Aoineko\" Blanchard under CC BY-SA free license"), Date(false) {}
};

//=============================================================================
// Document model
//=============================================================================

/// One line of a table: values or comment only
struct ExporterLine
{
	std::vector<u32> Values;  ///< Values, already truncated to their size
	std::vector<u8>  Sizes;   ///< Size in bytes of each value (the table element size, except in mixed tables)
	std::string      Comment; ///< Line comment
	bool             Bits;    ///< Add a bit pattern comment (##..#...) for each value
	bool             Blank;   ///< Empty line (no values, no comment)

	ExporterLine() : Bits(false), Blank(false) {}
};

/// One table
struct ExporterTable
{
	std::string Name;      ///< Identifier (C variable, ASM label)
	std::string Comment;   ///< Comment written before the table
	u8          ElemSize;  ///< Element size in bytes (1, 2 or 4)
	bool        Signed;    ///< Signed elements (C type, decimal format)
	std::string CType;     ///< C type override (ex: "const struct MSXi_Header"); empty: deduced from ElemSize/Signed
	u32         Address;   ///< Absolute address (ADDRESS_INVALID: none)
	bool        InIndex;   ///< Include in the index table
	bool        Mixed;     ///< Values keep their own size (ex: structure with bytes and words)
	bool        Array;     ///< C: declare an array (false: a single variable, ex: a structure)
	u32         Count;     ///< Number of values
	std::vector<ExporterLine> Lines;
	std::vector<u8> Data;  ///< Table content (little-endian)

	ExporterTable() : ElemSize(1), Signed(false), Address(ADDRESS_INVALID), InIndex(true), Mixed(false), Array(true), Count(0) {}
	u32 GetSize() const { return (u32)Data.size(); }
	u32 GetCount() const { return Count; }
};

//=============================================================================
// Exporter
//=============================================================================
class Exporter
{
public:
	ExporterConfig Config;
	ExporterHeader Header;

	Exporter() {}
	Exporter(const ExporterConfig& cfg) : Config(cfg) {}
	virtual ~Exporter() {}

	//-------------------------------------------------------------------------
	// Document building
	// Building functions are virtual so that a tool can derive an exporter to record or filter the data.

	/// Add a file level comment (or a comment line if a table is open)
	virtual void AddComment(const std::string& comment = "")
	{
		if (m_Open >= 0)
		{
			ExporterLine l;
			l.Comment = comment;
			m_Tables[m_Open].Lines.push_back(l);
			return;
		}
		m_Items.push_back({ ITEM_Comment, comment, -1 });
	}

	/// Add raw text (ex: C defines) written only for the given targets (see ExportTargetMask). Must end with a new line.
	void AddRaw(const std::string& text, u8 targets = EXPORT_MASK_C)
	{
		if (m_Open >= 0)
			EndTable();
		m_Items.push_back({ ITEM_Raw, text, (i32)targets });
	}

	/// Add an empty line
	virtual void AddBlankLine()
	{
		if (m_Open >= 0)
		{
			ExporterLine l;
			l.Blank = true;
			m_Tables[m_Open].Lines.push_back(l);
			return;
		}
		m_Items.push_back({ ITEM_Blank, "", -1 });
	}

	/// Start a new table. Returns the table so that optional fields can be set (Signed, CType, Address, InIndex).
	virtual ExporterTable& BeginTable(const std::string& name, u8 elemSize = DATASIZE_8bits, const std::string& comment = "")
	{
		if (m_Open >= 0)
			EndTable();
		ExporterTable t;
		t.Name = MakeIdentifier(name);
		t.ElemSize = ((elemSize == 2) || (elemSize == 4)) ? elemSize : 1;
		t.Comment = comment;
		m_Tables.push_back(t);
		m_Open = (i32)m_Tables.size() - 1;
		m_Items.push_back({ ITEM_Table, "", m_Open });
		return m_Tables[m_Open];
	}

	/// Close the current table
	virtual void EndTable()
	{
		if (m_LineOpen)
			EndLine();
		m_Open = -1;
	}

	/// Start a line of values
	virtual void BeginLine()
	{
		if (m_LineOpen)
			EndLine();
		m_Line = ExporterLine();
		m_LineOpen = true;
	}

	/// Add one element (truncated to the table element size)
	virtual void Add(u32 value)
	{
		PushValue(value, Current().ElemSize);
	}

	/// In a mixed table, the value keeps its size.
	/// Add a value of a given size: split little-endian into several elements if wider than the table elements
	void AddSized(u32 value, u8 size)
	{
		ExporterTable& t = Current();
		if (t.Mixed)
		{
			PushValue(value, size);
			return;
		}
		u8 elem = t.ElemSize;
		if (size <= elem)
		{
			Add(value);
			return;
		}
		for (u8 i = 0; i < size; i += elem)
			Add(value >> (8 * i));
	}
	void AddByte(u8 value)   { AddSized(value, 1); }
	void AddWord(u16 value)  { AddSized(value, 2); }
	void AddDWord(u32 value) { AddSized(value, 4); }

	/// End the current line of values
	virtual void EndLine(const std::string& comment = "", bool bits = false)
	{
		if (!m_LineOpen && (m_Open < 0)) // No line nor table open: only end the text line
		{
			if (comment.empty())
				AddBlankLine();
			else
				AddComment(comment);
			return;
		}
		if (!m_LineOpen)
			BeginLine();
		m_Line.Comment = comment;
		m_Line.Bits = bits;
		Current().Lines.push_back(m_Line);
		m_LineOpen = false;
	}

	/// Add a list of elements on one line
	template<typename T> void AddLine(const std::vector<T>& values, const std::string& comment = "", bool bits = false)
	{
		BeginLine();
		for (const T& v : values)
			Add((u32)v);
		EndLine(comment, bits);
	}

	/// Add a list of elements, split in lines of 'perLine' elements (0: default for the element size)
	template<typename T> void AddValues(const T* values, u32 count, u32 perLine = 0)
	{
		if (perLine == 0)
			perLine = (Current().ElemSize == 1) ? 16 : 8;
		for (u32 i = 0; i < count; i++)
		{
			if ((i % perLine) == 0)
				BeginLine();
			Add((u32)values[i]);
			if (((i % perLine) == perLine - 1) || (i == count - 1))
				EndLine();
		}
	}
	template<typename T> void AddValues(const std::vector<T>& values, u32 perLine = 0)
	{
		AddValues(values.data(), (u32)values.size(), perLine);
	}

	/// Add 'count' times the same element (ex: padding)
	void Fill(u32 value, u32 count, u32 perLine = 0)
	{
		std::vector<u32> v(count, value);
		AddValues(v, perLine);
	}

	//-------------------------------------------------------------------------
	// Queries

	u32 GetTableNum() const { return (u32)m_Tables.size(); }
	const ExporterTable& GetTable(u32 i) const { return m_Tables[i]; }
	const std::vector<u8>& GetTableData(u32 i) const { return m_Tables[i].Data; }
	u32 GetTableSize(u32 i) const { return m_Tables[i].GetSize(); }
	/// Size of the current table
	u32 GetSize() const { return (m_Open >= 0) ? m_Tables[m_Open].GetSize() : 0; }
	/// Size of all tables (without index)
	u32 GetDataSize() const
	{
		u32 size = 0;
		for (const ExporterTable& t : m_Tables)
			size += t.GetSize();
		return size;
	}
	/// Size of the index table (0 if not enabled)
	u32 GetIndexSize() const { return Config.IndexTable ? 4 * GetIndexCount() : 0; }
	u32 GetIndexCount() const
	{
		u32 n = 0;
		for (const ExporterTable& t : m_Tables)
			if (t.InIndex)
				n++;
		return n;
	}
	/// Total generated data size (tables and index)
	u32 GetTotalSize() const { return GetDataSize() + GetIndexSize(); }

	//-------------------------------------------------------------------------
	// Output

	/// One output file
	struct OutFile
	{
		std::string Name;
		std::string Data;
	};

	/// Build all output files without writing them
	std::vector<OutFile> Build(const std::string& filename);

	/// Write all output files
	bool Export(const std::string& filename)
	{
		std::vector<OutFile> files = Build(filename);
		if (m_BuildError)
			return false;
		for (const OutFile& f : files)
		{
			FILE* file = fopen(f.Name.c_str(), "wb");
			if (file == NULL)
			{
				printf("Error: Fail to create %s\n", f.Name.c_str());
				return false;
			}
			size_t written = fwrite(f.Data.data(), 1, f.Data.size(), file);
			fclose(file);
			if (written != f.Data.size())
			{
				printf("Error: Fail to write %s\n", f.Name.c_str());
				return false;
			}
		}
		return true;
	}

	//-------------------------------------------------------------------------
	// Layout (computed by Build)

	/// Resolved address of a table (ADDRESS_INVALID: none)
	u32 GetTableAddress(u32 i) const { return m_Address[i]; }
	/// Offset of a table from the start of the data (index included)
	u32 GetTableOffset(u32 i) const { return m_Offset[i]; }
	/// Index entry position of a table: address if known, otherwise offset from the start of the data
	u32 GetIndexPos(u32 i) const { return (m_Address[i] != ADDRESS_INVALID) ? m_Address[i] : m_Offset[i]; }
	/// Address of the index table (ADDRESS_INVALID: none)
	u32 GetIndexAddress() const { return m_IndexAddr; }
	/// Name of the index table
	const std::string& GetIndexName() const { return m_IndexName; }

	//-------------------------------------------------------------------------
	// Helpers

	/// Make a valid C/ASM identifier
	static std::string MakeIdentifier(const std::string& name)
	{
		std::string id;
		for (char c : name)
			id += (isalnum((u8)c) || (c == '_')) ? c : '_';
		if (id.empty() || isdigit((u8)id[0]))
			id = "_" + id;
		return id;
	}

	/// Make a macro name (upper case identifier)
	static std::string MakeMacro(const std::string& name)
	{
		std::string id = MakeIdentifier(name);
		for (char& c : id)
			c = (char)toupper((u8)c);
		return id;
	}

private:
	enum ItemType : u8 { ITEM_Comment, ITEM_Blank, ITEM_Table, ITEM_Raw };
	struct Item
	{
		ItemType    Type;
		std::string Text;
		i32         Table;  // Table index (ITEM_Table) or target mask (ITEM_Raw)
	};

	std::vector<Item>          m_Items;
	std::vector<ExporterTable> m_Tables;
	std::vector<u32>           m_Offset;   // Offset of each table from the start of the data (index included)
	std::vector<u32>           m_Address;  // Resolved address of each table (ADDRESS_INVALID: none)
	u32                        m_IndexAddr = ADDRESS_INVALID;
	std::string                m_IndexName;
	i32                        m_Open = -1;
	ExporterLine               m_Line;
	bool                       m_LineOpen = false;
	bool                       m_BuildError = false; // Last Build() failed (the error is already displayed)

	/// Check that the index entries fit in 16 bits (display an error if not)
	bool CheckIndex(bool pointers) const
	{
		for (u32 i = 0; i < m_Tables.size(); i++)
		{
			if (!m_Tables[i].InIndex)
				continue;
			if (m_Tables[i].GetSize() > 0xFFFF)
			{
				printf("Error: Table %s is %u bytes but the index table can only store sizes up to 65535 bytes!\n", m_Tables[i].Name.c_str(), m_Tables[i].GetSize());
				return false;
			}
			if (!pointers && (GetIndexPos(i) > 0xFFFF))
			{
				printf("Error: Table %s is at %s 0x%X but the index table can only store 16-bit values!\n", m_Tables[i].Name.c_str(), (m_Address[i] != ADDRESS_INVALID) ? "address" : "offset", GetIndexPos(i));
				return false;
			}
		}
		return true;
	}

	ExporterTable& Current()
	{
		if (m_Open < 0)
			BeginTable("g_Data");
		return m_Tables[m_Open];
	}

	static u32 Mask(u8 size) { return (size >= 4) ? 0xFFFFFFFF : ((1u << (8 * size)) - 1); }

	/// Add a value of the given size to the current line
	void PushValue(u32 value, u8 size)
	{
		if (!m_LineOpen)
			BeginLine();
		ExporterTable& t = Current();
		value &= Mask(size);
		m_Line.Values.push_back(value);
		m_Line.Sizes.push_back(size);
		for (u8 i = 0; i < size; i++)
			t.Data.push_back((u8)(value >> (8 * i)));
		t.Count++;
	}

	/// Compute offsets and addresses of every table
	void Layout(const std::string& filename, bool indexFirst)
	{
		m_IndexName = MakeIdentifier((m_Tables.empty() ? GetBaseName(filename) : m_Tables.front().Name) + "_Index"); // Name of the main (first) table + suffix
		m_Offset.clear();
		m_Address.clear();

		u32 offset = indexFirst ? GetIndexSize() : 0;
		u32 addr = Config.Address;
		if (indexFirst && (addr != ADDRESS_INVALID))
			addr += GetIndexSize();
		m_IndexAddr = indexFirst ? Config.Address : ADDRESS_INVALID;
		for (const ExporterTable& t : m_Tables)
		{
			if (t.Address != ADDRESS_INVALID)
				addr = t.Address;
			m_Offset.push_back(offset);
			m_Address.push_back(addr);
			offset += t.GetSize();
			if (addr != ADDRESS_INVALID)
				addr += t.GetSize();
		}
		if (!indexFirst)
			m_IndexAddr = addr;
	}

	/// Definition file content
	std::string RenderDef(const std::string& filename) const;

	/// File of a table in separate files mode: <dir>/<table>.<ext> (extension of the main file)
	std::string TableFileName(const std::string& filename, const ExporterTable& t) const
	{
		return GetPath(filename) + t.Name + filename.substr(RemoveExt(filename).size());
	}

	/// Definition file: <dir>/<base>_def.h
	std::string DefFileName(const std::string& filename) const
	{
		return GetPath(filename) + GetBaseName(filename) + "_def.h";
	}
};

//=============================================================================
// Writers
//=============================================================================

/// Rendering interface of the exporter: one implementation per target.
/// A writer is created by Exporter::Build() for each export, and reads the
/// document and its layout through the exporter public interface.
class Writer
{
public:
	Writer(const Exporter& exp) : m_Exp(exp), m_Cfg(exp.Config) {}
	virtual ~Writer() {}

	/// Binary output: no text (header, comments and raw text are not written)
	virtual bool IsBinary() const { return false; }
	/// Is the index table (if enabled) placed before the tables
	virtual bool IsIndexFirst() const { return true; }
	/// Mask of the raw text items to write (see ExportTargetMask)
	virtual u8 GetRawMask() const = 0;
	/// Has an error been found while rendering (the error is already displayed)
	bool HasError() const { return m_Error; }

	/// Comment line
	virtual std::string Comment(const std::string& text) = 0;
	/// Empty line
	virtual std::string Blank() { return "\n"; }
	/// Table of index 'idx'
	virtual std::string Table(u32 idx) = 0;
	/// In separate files mode, what the main file contains for the table of index 'idx' written in 'file'
	virtual std::string Reference(u32 idx, const std::string& file) = 0;
	/// Index table: one {address|offset, size} entry per table
	virtual std::string Index() = 0;

	/// Standard file header
	virtual std::string Header()
	{
		const ExporterHeader& h = m_Exp.Header;
		std::string s;
		const std::string sep = u8"─────────────────────────────────────────────────────────────────────────────";
		for (const std::string& l : h.Title)
			s += Comment(l);
		std::string tool = h.Tool.empty() ? "MSXtk" : h.Tool;
		if (!h.Version.empty())
			tool += " " + h.Version;
		if (h.Date)
		{
			std::time_t now = std::time(nullptr);
			char date[64];
			std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
			s += Comment("Data generated using " + tool + " on " + date);
		}
		else
			s += Comment("Data generated using " + tool);
		if (!h.Author.empty())
			s += Comment(h.Author);
		s += Comment(sep);
		if (!h.CopyFile.empty())
		{
			std::ifstream file(h.CopyFile);
			std::string line;
			while (std::getline(file, line))
			{
				if (!line.empty() && (line.back() == '\r'))
					line.pop_back();
				s += Comment(line);
			}
			s += Comment(sep);
		}
		if (!h.Params.empty())
		{
			s += Comment("Generation parameters:");
			for (const std::string& p : h.Params)
				s += Comment(" - " + p);
			s += Comment(sep);
		}
		return s;
	}

	/// Format one element according to the data format and the target language
	std::string Number(u32 v, u8 size, bool isSigned) const
	{
		switch (m_Cfg.Format)
		{
		case DATAFORMAT_Hexa:
		case DATAFORMAT_HexaC:
		case DATAFORMAT_HexaASM:
		case DATAFORMAT_HexaPascal:
		case DATAFORMAT_HexaBasic:
		case DATAFORMAT_HexaAnd:
		case DATAFORMAT_HexaSharp:
		case DATAFORMAT_HexaRaw:
			return Hexa(v, size * 2);

		case DATAFORMAT_Binary:
		case DATAFORMAT_BinaryC:
		case DATAFORMAT_BinaryASM:
		{
			std::string bits;
			for (i32 i = 8 * size - 1; i >= 0; i--)
				bits += ((v >> i) & 1) ? '1' : '0';
			return Binary(bits);
		}

		case DATAFORMAT_DecimalSigned:
			isSigned = true;
			break;
		case DATAFORMAT_DecimalUnsigned:
			isSigned = false;
			break;
		default:
			break;
		}
		if (isSigned)
		{
			i32 s = (size == 1) ? (i32)(i8)v : (size == 2) ? (i32)(i16)v : (i32)v;
			return MSX::Format("%d", s);
		}
		return MSX::Format("%u", v);
	}

protected:
	const Exporter&       m_Exp;
	const ExporterConfig& m_Cfg;
	bool                  m_Error = false;

	/// Hexadecimal number of 'digits' digits
	virtual std::string Hexa(u32 v, u32 digits) const { return MSX::Format("0x%0*X", digits, v); }
	/// Binary number from its binary digits
	virtual std::string Binary(const std::string& bits) const { return "0b" + bits; }

	static std::string BitPattern(u32 v, u8 size)
	{
		std::string s;
		for (i32 i = 8 * size - 1; i >= 0; i--)
			s += ((v >> i) & 1) ? '#' : '.';
		return s;
	}

	/// Comment of a data line: bit patterns and/or line comment
	static std::string LineComment(const ExporterLine& l)
	{
		std::string c;
		if (l.Bits)
			for (u32 i = 0; i < l.Values.size(); i++)
				c += (c.empty() ? "" : " ") + BitPattern(l.Values[i], l.Sizes[i]);
		if (!l.Comment.empty())
			c += (c.empty() ? "" : " | ") + l.Comment;
		return c;
	}
};

//-----------------------------------------------------------------------------
/// C writer (SDCC)
class WriterC : public Writer
{
public:
	WriterC(const Exporter& exp) : Writer(exp) {}

	bool IsIndexFirst() const override { return false; } // The index is placed after the tables to use pointers
	u8 GetRawMask() const override { return EXPORT_MASK_C; }

	/// A "//" comment that ends with a backslash would continue on the next line (preprocessor line splicing): close it with "//"
	static std::string EndComment(const std::string& text)
	{
		size_t last = text.find_last_not_of(" \t");
		return ((last != std::string::npos) && (text[last] == '\\')) ? text.substr(0, last + 1) + " //" : text;
	}

	std::string Comment(const std::string& text) override { return text.empty() ? "//\n" : "// " + EndComment(text) + "\n"; }

	std::string Table(u32 idx) override
	{
		const ExporterTable& t = m_Exp.GetTable(idx);
		u32 addr = m_Exp.GetTableAddress(idx);
		std::string s = "\n";
		if (!t.Comment.empty())
			s += Comment(t.Comment);
		if (m_Cfg.TableDefine)
			s += "#ifndef D_" + t.Name + "\n\t#define D_" + t.Name + "\n#endif\nD_" + t.Name + " ";
		s += Type(t) + " ";
		if (addr != ADDRESS_INVALID)
			s += MSX::Format("__at(0x%04X) ", addr);
		s += t.Name + (t.Array ? "[]" : "") + " =\n{\n";
		for (const ExporterLine& l : t.Lines)
		{
			if (l.Blank)
			{
				s += "\n";
				continue;
			}
			std::string line = "\t";
			for (u32 i = 0; i < l.Values.size(); i++)
				line += CNumber(l.Values[i], l.Sizes[i], t) + ", ";
			if (!l.Values.empty())
				line.pop_back(); // trailing space
			std::string c = LineComment(l);
			if (!c.empty())
				line += (l.Values.empty() ? "// " : " // ") + EndComment(c);
			s += line + "\n";
		}
		s += "};\n";
		if (m_Cfg.SizeDefine)
			s += MSX::Format("#define %s_SIZE %u\n", Exporter::MakeMacro(t.Name).c_str(), t.GetSize());
		return s;
	}

	std::string Reference(u32 idx, const std::string& file) override
	{
		return Extern(m_Exp.GetTable(idx), m_Exp.GetTableAddress(idx)) + " // " + RemovePath(file) + "\n";
	}

	std::string Index() override
	{
		std::string s = "\n";
		s += IndexType();
		s += Comment("Index of the tables");
		s += "const MSXtk_IndexEntry ";
		if (m_Exp.GetIndexAddress() != ADDRESS_INVALID)
			s += MSX::Format("__at(0x%04X) ", m_Exp.GetIndexAddress());
		s += m_Exp.GetIndexName() + MSX::Format("[%u] =\n{\n", m_Exp.GetIndexCount());
		for (u32 i = 0; i < m_Exp.GetTableNum(); i++)
		{
			const ExporterTable& t = m_Exp.GetTable(i);
			if (t.InIndex)
				s += MSX::Format("\t{ %s%s, %u },\n", t.Array ? "" : "&", t.Name.c_str(), t.GetSize());
		}
		s += "};\n";
		return s;
	}

	/// C type of a table elements
	std::string Type(const ExporterTable& t) const
	{
		if (!t.CType.empty())
			return t.CType;
		bool s = t.Signed || (m_Cfg.Format == DATAFORMAT_DecimalSigned);
		switch (t.ElemSize)
		{
		case 2:  return s ? "const signed short" : "const unsigned short";
		case 4:  return s ? "const signed long" : "const unsigned long";
		default: return s ? "const signed char" : "const unsigned char";
		}
	}

	/// C extern declaration (SDCC requires the same __at as the definition)
	std::string Extern(const ExporterTable& t, u32 addr) const
	{
		std::string s = "extern " + Type(t) + " ";
		if (addr != ADDRESS_INVALID)
			s += MSX::Format("__at(0x%04X) ", addr);
		return s + t.Name + ArraySize(t) + ";";
	}

	/// Index entry type definition
	static std::string IndexType()
	{
		return "#ifndef MSXTK_INDEXENTRY\n"
			"#define MSXTK_INDEXENTRY\n"
			"typedef struct { const void* Data; unsigned short Size; } MSXtk_IndexEntry;\n"
			"#endif\n";
	}

protected:
	/// C value: negative values of signed tables are written with a minus sign to avoid overflow warnings
	std::string CNumber(u32 v, u8 size, const ExporterTable& t) const
	{
		DataFormat f = m_Cfg.Format;
		bool isSigned = t.Signed || (f == DATAFORMAT_DecimalSigned);
		if (isSigned && t.CType.empty())
		{
			i32 s = (size == 1) ? (i32)(i8)v : (size == 2) ? (i32)(i16)v : (i32)v;
			if ((s < 0) && (f != DATAFORMAT_DecimalSigned) && (f != DATAFORMAT_Decimal) && (f != DATAFORMAT_DecimalUnsigned) && (f != DATAFORMAT_Float))
			{
				u32 a = (u32)(-(i64)s);
				if ((size > 1) && (a == (1u << (8 * size - 1)))) // ex: -0x8000 would be an unsigned constant
					return "(-" + Number(a - 1, size, false) + " - 1)";
				return "-" + Number(a, size, false);
			}
		}
		return Number(v, size, t.Signed);
	}

	/// Array size for declarations (unknown for a custom C type, none for a single variable)
	static std::string ArraySize(const ExporterTable& t)
	{
		if (!t.Array)
			return "";
		return t.CType.empty() ? MSX::Format("[%u]", t.GetCount()) : "[]";
	}
};

//-----------------------------------------------------------------------------
/// Assembler writer (sdasz80, tniASM, asMSX, Sjasm)
class WriterAsm : public Writer
{
public:
	WriterAsm(const Exporter& exp) : Writer(exp) {}

	u8 GetRawMask() const override { return EXPORT_MASK_Asm; }

	std::string Comment(const std::string& text) override { return text.empty() ? ";\n" : "; " + text + "\n"; }

	std::string Table(u32 idx) override
	{
		const ExporterTable& t = m_Exp.GetTable(idx);
		u32 addr = m_Exp.GetTableAddress(idx);
		std::string s = "\n";
		if (!t.Comment.empty())
			s += Comment(t.Comment);
		if (addr != ADDRESS_INVALID)
			s += Origin(addr);
		s += LabelDef(t.Name);
		for (const ExporterLine& l : t.Lines)
		{
			if (l.Blank)
			{
				s += "\n";
				continue;
			}
			std::string line;
			if (!l.Values.empty())
				line = Values(l, t);
			std::string c = LineComment(l);
			if (!c.empty())
				line += (l.Values.empty() ? "\t; " : " ; ") + c;
			s += line + "\n";
		}
		return s;
	}

	std::string Reference(u32 idx, const std::string& file) override
	{
		const ExporterTable& t = m_Exp.GetTable(idx);
		if (IsSdas())
			return MSX::Format("\t.globl %s ; %s\n", Label(t.Name).c_str(), RemovePath(file).c_str());
		return Comment(t.Name + ": " + RemovePath(file));
	}

	std::string Index() override
	{
		std::string s = "\n";
		s += Comment("Index of the tables: { address, size }");
		if (m_Exp.GetIndexAddress() != ADDRESS_INVALID)
			s += Origin(m_Exp.GetIndexAddress());
		s += LabelDef(m_Exp.GetIndexName());
		for (u32 i = 0; i < m_Exp.GetTableNum(); i++)
		{
			const ExporterTable& t = m_Exp.GetTable(i);
			if (t.InIndex)
				s += "\t" + Directive(2) + " " + Label(t.Name) + ", " + Number(t.GetSize(), 2, false) + "\n";
		}
		return s;
	}

protected:
	bool IsSdas() const { return m_Cfg.Asm == ASMSYNTAX_sdasz80; }

	std::string Hexa(u32 v, u32 digits) const override
	{
		if (IsSdas()) // sdasz80 only supports C syntax
			return MSX::Format("0x%0*X", digits, v);
		switch (m_Cfg.Format)
		{
		case DATAFORMAT_HexaC:      return MSX::Format("0x%0*X", digits, v);
		case DATAFORMAT_HexaASM:    return MSX::Format("0%0*Xh", digits, v);
		case DATAFORMAT_HexaPascal: return MSX::Format("$%0*X", digits, v);
		case DATAFORMAT_HexaSharp:  return MSX::Format("#%0*X", digits, v);
		default:                    return MSX::Format(IsSdas() ? "0x%0*X" : "$%0*X", digits, v);
		}
	}

	std::string Binary(const std::string& bits) const override
	{
		if (IsSdas() || (m_Cfg.Format == DATAFORMAT_BinaryC)) // sdasz80 only supports C syntax
			return "0b" + bits;
		return bits + "b";
	}

	/// Label name (sdasz80 C symbols are prefixed with '_')
	std::string Label(const std::string& name) const { return (IsSdas() && m_Cfg.CSymbol) ? "_" + name : name; }

	/// Label definition (sdasz80 C symbols are global)
	std::string LabelDef(const std::string& name) const { return Label(name) + ((IsSdas() && m_Cfg.CSymbol) ? "::\n" : ":\n"); }

	std::string Directive(u8 size) const
	{
		if (IsSdas())
			return (size == 1) ? ".db" : ".dw"; // sdasz80 has no 32-bit directive: see Values()
		return (size == 1) ? "db" : (size == 2) ? "dw" : "dd";
	}

	/// ASM statements of a data line: one directive per run of values of the same size
	/// (32-bit values are written as low and high words for sdasz80)
	std::string Values(const ExporterLine& l, const ExporterTable& t) const
	{
		std::string s;
		for (u32 i = 0; i < l.Values.size(); i++)
		{
			u8 size = l.Sizes[i];
			if ((i == 0) || (size != l.Sizes[i - 1]))
				s += std::string(i ? "\n" : "") + "\t" + Directive(size) + " ";
			else
				s += ", ";
			if ((size == 4) && IsSdas())
				s += Number(l.Values[i] & 0xFFFF, 2, false) + ", " + Number(l.Values[i] >> 16, 2, false);
			else
				s += Number(l.Values[i], size, t.Signed);
		}
		return s;
	}

	std::string Origin(u32 addr) const
	{
		if (IsSdas())
			return MSX::Format("\t.area _CABS (ABS)\n\t.org 0x%04X\n", addr);
		return MSX::Format("\torg $%04X\n", addr);
	}
};

//-----------------------------------------------------------------------------
/// MSX-BASIC writer (DATA lines)
class WriterBASIC : public Writer
{
public:
	WriterBASIC(const Exporter& exp) : Writer(exp), m_Line(exp.Config.BasicStart) {}

	u8 GetRawMask() const override { return EXPORT_MASK_BASIC; }

	std::string Comment(const std::string& text) override { return LineNumber() + "'" + (text.empty() ? "" : " " + text) + "\n"; }

	std::string Blank() override { return ""; } // MSX-BASIC listings can't have empty lines

	std::string Table(u32 idx) override
	{
		const ExporterTable& t = m_Exp.GetTable(idx);
		std::string s;
		if (!t.Comment.empty())
			s += Comment(t.Name + ": " + t.Comment);
		else
			s += Comment(t.Name);
		for (const ExporterLine& l : t.Lines)
		{
			if (l.Blank)
				continue;
			std::string c = LineComment(l);
			if (l.Values.empty())
			{
				s += Comment(c);
				continue;
			}
			// Split long DATA lines
			// MSX-BASIC numbers are 16-bit: 32-bit values are written as low and high words
			std::vector<std::string> items;
			for (u32 i = 0; i < l.Values.size(); i++)
			{
				u32 v = l.Values[i];
				if (l.Sizes[i] == 4)
				{
					items.push_back(Number(v & 0xFFFF, 2, false));
					items.push_back(Number(v >> 16, 2, false));
				}
				else
					items.push_back(Number(v, l.Sizes[i], t.Signed));
			}
			std::string data;
			for (const std::string& n : items)
			{
				if (!data.empty() && (data.size() + n.size() + 12 > m_Cfg.BasicMaxChars))
				{
					s += LineNumber() + "DATA " + data + "\n";
					data.clear();
				}
				data += (data.empty() ? "" : ",") + n;
			}
			std::string line = LineNumber() + "DATA " + data;
			if (!c.empty())
				line += ":'" + c;
			s += line + "\n";
		}
		return s;
	}

	std::string Reference(u32 idx, const std::string& file) override
	{
		const ExporterTable& t = m_Exp.GetTable(idx);
		return Comment(MSX::Format("%s: %s (offset %u, %u bytes)", t.Name.c_str(), RemovePath(file).c_str(), m_Exp.GetTableOffset(idx), t.GetSize()));
	}

	std::string Index() override
	{
		std::string s = Comment(m_Exp.GetIndexName() + ": index of the tables (offset, size)");
		for (u32 i = 0; i < m_Exp.GetTableNum(); i++)
		{
			const ExporterTable& t = m_Exp.GetTable(i);
			if (t.InIndex)
				s += LineNumber() + "DATA " + Number(m_Exp.GetIndexPos(i), 2, false) + "," + Number(t.GetSize(), 2, false) + ":'" + t.Name + "\n";
		}
		return s;
	}

protected:
	u32 m_Line; ///< Next line number

	std::string Hexa(u32 v, u32 digits) const override
	{
		switch (m_Cfg.Format)
		{
		case DATAFORMAT_HexaAnd: return MSX::Format("&%0*X", digits, v);
		case DATAFORMAT_HexaRaw: return MSX::Format("%0*X", digits, v); // To be read as string (ex: READ A$:V=VAL("&H"+A$))
		default:                 return MSX::Format("&H%0*X", digits, v);
		}
	}
	std::string Binary(const std::string& bits) const override { return "&B" + bits; }

	/// Get the next line number
	std::string LineNumber()
	{
		u32 num = m_Line;
		m_Line += m_Cfg.BasicStep;
		if ((num > 65529) && !m_Error)
		{
			printf("Error: BASIC line number %u exceeds 65529! Use a smaller start line or step, or split the data.\n", num);
			m_Error = true;
		}
		return MSX::Format("%u ", num);
	}
};

//-----------------------------------------------------------------------------
/// Binary writer (little-endian)
class WriterBin : public Writer
{
public:
	WriterBin(const Exporter& exp) : Writer(exp) {}

	bool IsBinary() const override { return true; }
	u8 GetRawMask() const override { return 0; }

	std::string Header() override { return ""; }
	std::string Comment(const std::string&) override { return ""; }
	std::string Blank() override { return ""; }

	std::string Table(u32 idx) override
	{
		const std::vector<u8>& data = m_Exp.GetTableData(idx);
		return std::string(data.begin(), data.end());
	}

	std::string Reference(u32, const std::string&) override { return ""; }

	std::string Index() override
	{
		std::string s;
		for (u32 i = 0; i < m_Exp.GetTableNum(); i++)
			if (m_Exp.GetTable(i).InIndex)
			{
				u32 pos = m_Exp.GetIndexPos(i);
				u32 size = m_Exp.GetTableSize(i);
				s += (char)(pos & 0xFF);
				s += (char)((pos >> 8) & 0xFF);
				s += (char)(size & 0xFF);
				s += (char)((size >> 8) & 0xFF);
			}
		return s;
	}
};

//-----------------------------------------------------------------------------
/// Create the writer of the exporter target (NULL for EXPORT_None)
inline std::unique_ptr<Writer> CreateWriter(const Exporter& exp)
{
	switch (exp.Config.Target)
	{
	case EXPORT_C:     return std::unique_ptr<Writer>(new WriterC(exp));
	case EXPORT_Asm:   return std::unique_ptr<Writer>(new WriterAsm(exp));
	case EXPORT_BASIC: return std::unique_ptr<Writer>(new WriterBASIC(exp));
	case EXPORT_Bin:   return std::unique_ptr<Writer>(new WriterBin(exp));
	default:           return NULL;
	}
}

//=============================================================================
// Exporter output
//=============================================================================

inline std::vector<Exporter::OutFile> Exporter::Build(const std::string& filename)
{
	if (m_Open >= 0)
		EndTable();
	std::vector<OutFile> files;
	m_BuildError = false;
	std::unique_ptr<Writer> w = CreateWriter(*this);
	if (!w)
		return files;

	Layout(filename, Config.IndexTable && w->IsIndexFirst());
	if (Config.IndexTable && !CheckIndex(Config.Target == EXPORT_C)) // C index uses pointers
	{
		m_BuildError = true;
		return files;
	}

	// Number format not supported by the target: the target default format is used
	const DataFormatInfo* fmt = GetDataFormatInfo(Config.Format);
	if (!w->IsBinary() && fmt && (!(fmt->Targets & w->GetRawMask()) || ((Config.Target == EXPORT_Asm) && (Config.Asm == ASMSYNTAX_sdasz80) && !fmt->bSdas)))
		printf("Warning: Number format '%s' is not supported by this output; default format is used.\n", fmt->Example);

	std::string main = w->Header();
	bool mainHasData = false;

	// Leading index, just before the first table (in C, it is placed after the tables to use pointers)
	// In separate files mode, the index comes after the references to the tables
	bool indexFirst = Config.IndexTable && w->IsIndexFirst() && !Config.SeparateFiles;
	bool indexDone = false;

	for (const Item& it : m_Items)
	{
		if (it.Type != ITEM_Table)
		{
			if (it.Type == ITEM_Raw)
				main += (it.Table & w->GetRawMask()) ? it.Text : "";
			else
				main += (it.Type == ITEM_Comment) ? w->Comment(it.Text) : w->Blank();
			continue;
		}
		if (indexFirst && !indexDone)
		{
			main += w->Index();
			mainHasData = indexDone = true;
		}
		const ExporterTable& t = m_Tables[it.Table];
		std::string body = w->Table(it.Table);
		if (Config.SeparateFiles)
		{
			std::string file = w->Header() + body;
			files.push_back({ TableFileName(filename, t), file });
			main += w->Reference(it.Table, files.back().Name);
		}
		else
		{
			main += body;
			mainHasData = true;
		}
	}

	if (Config.IndexTable && !indexDone)
	{
		main += w->Index();
		mainHasData = true;
	}

	// A binary main file without index would be empty
	if (!w->IsBinary() || mainHasData)
		files.insert(files.begin(), { filename, main });

	if (Config.DefFile)
		files.push_back({ DefFileName(filename), RenderDef(filename) });

	if (w->HasError())
	{
		m_BuildError = true;
		files.clear();
	}
	return files;
}

inline std::string Exporter::RenderDef(const std::string& filename) const
{
	WriterC c(*this); // Definition file is in C
	ExportTarget target = Config.Target;
	std::string base = MakeMacro(GetBaseName(filename));
	std::string s = c.Header();
	s += "#pragma once\n";
	bool externs = (target == EXPORT_C) || ((target == EXPORT_Asm) && (Config.Asm == ASMSYNTAX_sdasz80) && Config.CSymbol);
	bool offsets = (target == EXPORT_Bin) || (target == EXPORT_BASIC);
	for (u32 i = 0; i < m_Tables.size(); i++)
	{
		const ExporterTable& t = m_Tables[i];
		std::string m = MakeMacro(t.Name);
		s += "\n";
		s += c.Comment(t.Comment.empty() ? t.Name : t.Name + ": " + t.Comment);
		s += MSX::Format("#define %s_SIZE %u\n", m.c_str(), t.GetSize());
		s += MSX::Format("#define %s_COUNT %u\n", m.c_str(), t.GetCount());
		if (m_Address[i] != ADDRESS_INVALID)
			s += MSX::Format("#define %s_ADDR 0x%04X\n", m.c_str(), m_Address[i]);
		s += MSX::Format("#define %s_OFFSET 0x%04X\n", m.c_str(), m_Offset[i]); // Offset in the data, for every target
		if (externs)
			s += c.Extern(t, (target == EXPORT_C) ? m_Address[i] : ADDRESS_INVALID) + "\n";
	}
	s += "\n";
	s += MSX::Format("#define %s_TOTAL_SIZE %u\n", base.c_str(), GetTotalSize());
	if (Config.IndexTable)
	{
		s += MSX::Format("#define %s_INDEX_COUNT %u\n", base.c_str(), GetIndexCount());
		if (offsets)
			s += MSX::Format("#define %s_INDEX_OFFSET 0x0000\n", base.c_str());
		if (externs)
		{
			s += WriterC::IndexType();
			s += "extern const MSXtk_IndexEntry ";
			if ((target == EXPORT_C) && (m_IndexAddr != ADDRESS_INVALID))
				s += MSX::Format("__at(0x%04X) ", m_IndexAddr);
			s += MSX::Format("%s[%u];\n", m_IndexName.c_str(), GetIndexCount());
		}
	}
	return s;
}

} // namespace MSX
