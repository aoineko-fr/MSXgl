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
// values) and the exporter renders it to the selected target:
//  - C (SDCC)
//  - Assembler (sdasz80, tniASM, asMSX, Sjasm)
//  - MSX-BASIC (DATA lines)
//  - Binary (little-endian)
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

// MSX Tool Kit
#include "MSXtk_types.h"
#include "MSXtk_string.h"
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

/// Get the export target from a file name extension (case insensitive)
inline ExportTarget GetExportTarget(const std::string& filename, ExportTarget def = EXPORT_C)
{
	size_t dot = filename.find_last_of('.');
	size_t sep = filename.find_last_of("/\\");
	if ((dot == std::string::npos) || ((sep != std::string::npos) && (dot < sep)))
		return def;
	std::string ext = ToLower(filename.substr(dot + 1));
	if ((ext == "h") || (ext == "c"))
		return EXPORT_C;
	if ((ext == "s") || (ext == "asm") || (ext == "z80"))
		return EXPORT_Asm;
	if (ext == "bas")
		return EXPORT_BASIC;
	if ((ext == "bin") || (ext == "dat") || (ext == "raw"))
		return EXPORT_Bin;
	return def;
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
	std::string  IndexName;      ///< Name of the index table (default: <file name>_Index)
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
	std::vector<OutFile> Build(const std::string& filename)
	{
		if (m_Open >= 0)
			EndTable();
		std::vector<OutFile> files;
		if (Config.Target == EXPORT_None)
			return files;

		Layout(filename);

		std::string main;
		bool mainHasData = false;
		if (Config.Target != EXPORT_Bin)
			main += RenderHeader();

		// Leading index, just before the first table (not in C where it is placed after the tables to use pointers)
		// In separate files mode, the index comes after the references to the tables
		bool indexFirst = Config.IndexTable && (Config.Target != EXPORT_C) && !Config.SeparateFiles;
		bool indexDone = false;

		for (const Item& it : m_Items)
		{
			if (it.Type != ITEM_Table)
			{
				if (Config.Target == EXPORT_Bin)
					continue;
				if (it.Type == ITEM_Raw)
					main += (it.Table & (1 << Config.Target)) ? it.Text : "";
				else
					main += (it.Type == ITEM_Comment) ? CommentLine(it.Text) : BlankLine();
				continue;
			}
			if (indexFirst && !indexDone)
			{
				main += RenderIndex();
				mainHasData = indexDone = true;
			}
			const ExporterTable& t = m_Tables[it.Table];
			std::string body = RenderTable(t);
			if (Config.SeparateFiles)
			{
				std::string file = (Config.Target != EXPORT_Bin) ? RenderHeader() + body : body;
				files.push_back({ TableFileName(filename, t), file });
				main += RenderReference(t, files.back().Name);
			}
			else
			{
				main += body;
				mainHasData = true;
			}
		}

		if (Config.IndexTable && !indexDone)
		{
			main += RenderIndex();
			mainHasData = true;
		}

		// A binary main file without index would be empty
		if ((Config.Target != EXPORT_Bin) || mainHasData)
			files.insert(files.begin(), { filename, main });

		if (Config.DefFile)
			files.push_back({ DefFileName(filename), RenderDef(filename) });

		return files;
	}

	/// Write all output files
	bool Export(const std::string& filename)
	{
		std::vector<OutFile> files = Build(filename);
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

	/// Remove path and extension of a file name
	static std::string BaseName(const std::string& filename)
	{
		size_t sep = filename.find_last_of("/\\");
		std::string name = (sep == std::string::npos) ? filename : filename.substr(sep + 1);
		size_t dot = name.find_last_of('.');
		return (dot == std::string::npos) ? name : name.substr(0, dot);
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
	u16                        m_BasicLine = 0;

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

	bool IsSdas() const { return (Config.Target == EXPORT_Asm) && (Config.Asm == ASMSYNTAX_sdasz80); }

	/// Compute offsets and addresses of every table
	void Layout(const std::string& filename)
	{
		m_IndexName = Config.IndexName.empty() ? MakeIdentifier(BaseName(filename) + "_Index") : MakeIdentifier(Config.IndexName);
		m_BasicLine = Config.BasicStart;
		m_Offset.clear();
		m_Address.clear();

		bool indexFirst = Config.IndexTable && (Config.Target != EXPORT_C);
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

	//-------------------------------------------------------------------------
	// Text primitives

	std::string BasicNumber()
	{
		u32 num = m_BasicLine;
		m_BasicLine += Config.BasicStep;
		if (num > 65529)
			printf("Warning: BASIC line number %u exceeds 65529\n", num);
		return MSX::Format("%u ", num);
	}

	std::string CommentLine(const std::string& text)
	{
		switch (Config.Target)
		{
		case EXPORT_C:     return text.empty() ? "//\n" : "// " + text + "\n";
		case EXPORT_Asm:   return text.empty() ? ";\n" : "; " + text + "\n";
		case EXPORT_BASIC: return BasicNumber() + "'" + (text.empty() ? "" : " " + text) + "\n";
		default:           return "";
		}
	}

	std::string BlankLine()
	{
		// MSX-BASIC listings can't have empty lines
		return (Config.Target == EXPORT_BASIC) ? "" : "\n";
	}

	/// Format one element according to the target language
	std::string Number(u32 v, u8 size, bool isSigned) const
	{
		u32 digits = size * 2;
		DataFormat f = Config.Format;
		bool asmOther = (Config.Target == EXPORT_Asm) && !IsSdas();
		switch (f)
		{
		case DATAFORMAT_Hexa:
		case DATAFORMAT_HexaC:
		case DATAFORMAT_HexaASM:
		case DATAFORMAT_HexaPascal:
		case DATAFORMAT_HexaBasic:
		case DATAFORMAT_HexaAnd:
		case DATAFORMAT_HexaSharp:
		case DATAFORMAT_HexaRaw:
			if (Config.Target == EXPORT_C)
				return MSX::Format("0x%0*X", digits, v);
			if (Config.Target == EXPORT_BASIC)
				return MSX::Format("&H%0*X", digits, v);
			switch (f)
			{
			case DATAFORMAT_HexaC:      return MSX::Format("0x%0*X", digits, v);
			case DATAFORMAT_HexaASM:    return MSX::Format("0%0*Xh", digits, v);
			case DATAFORMAT_HexaPascal: return MSX::Format("$%0*X", digits, v);
			case DATAFORMAT_HexaSharp:  return MSX::Format("#%0*X", digits, v);
			default:                    return MSX::Format(asmOther ? "$%0*X" : "0x%0*X", digits, v);
			}

		case DATAFORMAT_Binary:
		case DATAFORMAT_BinaryC:
		case DATAFORMAT_BinaryASM:
		{
			std::string bits;
			for (i32 i = 8 * size - 1; i >= 0; i--)
				bits += ((v >> i) & 1) ? '1' : '0';
			if (Config.Target == EXPORT_BASIC)
				return "&B" + bits;
			if ((Config.Target == EXPORT_C) || (IsSdas() && (f != DATAFORMAT_BinaryASM)))
				return "0b" + bits;
			return bits + "b";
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

	static std::string BitPattern(u32 v, u8 size)
	{
		std::string s;
		for (i32 i = 8 * size - 1; i >= 0; i--)
			s += ((v >> i) & 1) ? '#' : '.';
		return s;
	}

	std::string LineComment(const ExporterLine& l) const
	{
		std::string c;
		if (l.Bits)
			for (u32 i = 0; i < l.Values.size(); i++)
				c += (c.empty() ? "" : " ") + BitPattern(l.Values[i], l.Sizes[i]);
		if (!l.Comment.empty())
			c += (c.empty() ? "" : " | ") + l.Comment;
		return c;
	}

	std::string CType(const ExporterTable& t) const
	{
		if (!t.CType.empty())
			return t.CType;
		bool s = t.Signed || (Config.Format == DATAFORMAT_DecimalSigned);
		switch (t.ElemSize)
		{
		case 2:  return s ? "const signed short" : "const unsigned short";
		case 4:  return s ? "const signed long" : "const unsigned long";
		default: return s ? "const signed char" : "const unsigned char";
		}
	}

	/// C value: negative values of signed tables are written with a minus sign to avoid overflow warnings
	std::string CNumber(u32 v, u8 size, const ExporterTable& t) const
	{
		bool isSigned = t.Signed || (Config.Format == DATAFORMAT_DecimalSigned);
		if (isSigned && t.CType.empty())
		{
			i32 s = (size == 1) ? (i32)(i8)v : (size == 2) ? (i32)(i16)v : (i32)v;
			if ((s < 0) && (Config.Format != DATAFORMAT_DecimalSigned) && (Config.Format != DATAFORMAT_Decimal) && (Config.Format != DATAFORMAT_DecimalUnsigned) && (Config.Format != DATAFORMAT_Float))
			{
				u32 a = (u32)(-(i64)s);
				if ((size > 1) && (a == (1u << (8 * size - 1)))) // ex: -0x8000 would be an unsigned constant
					return "(-" + Number(a - 1, size, false) + " - 1)";
				return "-" + Number(a, size, false);
			}
		}
		return Number(v, size, t.Signed);
	}

	/// C extern declaration (SDCC requires the same __at as the definition)
	std::string CExtern(const ExporterTable& t, u32 addr) const
	{
		std::string s = "extern " + CType(t) + " ";
		if (addr != ADDRESS_INVALID)
			s += MSX::Format("__at(0x%04X) ", addr);
		return s + t.Name + ArraySize(t) + ";";
	}

	/// Array size for declarations (unknown for a custom C type, none for a single variable)
	static std::string ArraySize(const ExporterTable& t)
	{
		if (!t.Array)
			return "";
		return t.CType.empty() ? MSX::Format("[%u]", t.GetCount()) : "[]";
	}

	std::string AsmLabel(const std::string& name) const { return (IsSdas() && Config.CSymbol) ? "_" + name : name; }

	std::string AsmDirective(u8 size) const
	{
		if (IsSdas())
			return (size == 1) ? ".db" : ".dw"; // sdasz80 has no 32-bit directive: see AsmValues()
		return (size == 1) ? "db" : (size == 2) ? "dw" : "dd";
	}

	/// ASM statements of a data line: one directive per run of values of the same size
	/// (32-bit values are written as low and high words for sdasz80)
	std::string AsmValues(const ExporterLine& l, const ExporterTable& t) const
	{
		std::string s;
		for (u32 i = 0; i < l.Values.size(); i++)
		{
			u8 size = l.Sizes[i];
			if ((i == 0) || (size != l.Sizes[i - 1]))
				s += std::string(i ? "\n" : "") + "\t" + AsmDirective(size) + " ";
			else
				s += ", ";
			if ((size == 4) && IsSdas())
				s += Number(l.Values[i] & 0xFFFF, 2, false) + ", " + Number(l.Values[i] >> 16, 2, false);
			else
				s += Number(l.Values[i], size, t.Signed);
		}
		return s;
	}

	std::string AsmOrigin(u32 addr) const
	{
		if (IsSdas())
			return MSX::Format("\t.area _CABS (ABS)\n\t.org 0x%04X\n", addr);
		return MSX::Format("\torg $%04X\n", addr);
	}

	//-------------------------------------------------------------------------
	// Blocks

	std::string RenderHeader()
	{
		std::string s;
		const std::string sep = u8"─────────────────────────────────────────────────────────────────────────────";
		for (const std::string& l : Header.Title)
			s += CommentLine(l);
		std::string tool = Header.Tool.empty() ? "MSXtk" : Header.Tool;
		if (!Header.Version.empty())
			tool += " " + Header.Version;
		if (Header.Date)
		{
			std::time_t now = std::time(nullptr);
			char date[64];
			std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
			s += CommentLine("Data generated using " + tool + " on " + date);
		}
		else
			s += CommentLine("Data generated using " + tool);
		if (!Header.Author.empty())
			s += CommentLine(Header.Author);
		s += CommentLine(sep);
		if (!Header.CopyFile.empty())
		{
			std::ifstream file(Header.CopyFile);
			std::string line;
			while (std::getline(file, line))
			{
				if (!line.empty() && (line.back() == '\r'))
					line.pop_back();
				s += CommentLine(line);
			}
			s += CommentLine(sep);
		}
		if (!Header.Params.empty())
		{
			s += CommentLine("Generation parameters:");
			for (const std::string& p : Header.Params)
				s += CommentLine(" - " + p);
			s += CommentLine(sep);
		}
		return s;
	}

	std::string RenderTable(const ExporterTable& t)
	{
		u32 idx = (u32)(&t - m_Tables.data());
		u32 addr = m_Address[idx];
		std::string s;
		switch (Config.Target)
		{
		case EXPORT_Bin:
			return std::string(t.Data.begin(), t.Data.end());

		case EXPORT_C:
		{
			s += "\n";
			if (!t.Comment.empty())
				s += CommentLine(t.Comment);
			if (Config.TableDefine)
				s += "#ifndef D_" + t.Name + "\n\t#define D_" + t.Name + "\n#endif\nD_" + t.Name + " ";
			s += CType(t) + " ";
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
					line += (l.Values.empty() ? "// " : " // ") + c;
				s += line + "\n";
			}
			s += "};\n";
			if (Config.SizeDefine)
				s += MSX::Format("#define %s_SIZE %u\n", MakeMacro(t.Name).c_str(), t.GetSize());
			return s;
		}

		case EXPORT_Asm:
		{
			s += "\n";
			if (!t.Comment.empty())
				s += CommentLine(t.Comment);
			if (addr != ADDRESS_INVALID)
				s += AsmOrigin(addr);
			s += AsmLabel(t.Name) + ((IsSdas() && Config.CSymbol) ? "::\n" : ":\n");
			for (const ExporterLine& l : t.Lines)
			{
				if (l.Blank)
				{
					s += "\n";
					continue;
				}
				std::string line;
				if (!l.Values.empty())
					line = AsmValues(l, t);
				std::string c = LineComment(l);
				if (!c.empty())
					line += (l.Values.empty() ? "\t; " : " ; ") + c;
				s += line + "\n";
			}
			return s;
		}

		case EXPORT_BASIC:
		{
			if (!t.Comment.empty())
				s += CommentLine(t.Name + ": " + t.Comment);
			else
				s += CommentLine(t.Name);
			for (const ExporterLine& l : t.Lines)
			{
				if (l.Blank)
					continue;
				std::string c = LineComment(l);
				if (l.Values.empty())
				{
					s += CommentLine(c);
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
					if (!data.empty() && (data.size() + n.size() + 12 > Config.BasicMaxChars))
					{
						s += BasicNumber() + "DATA " + data + "\n";
						data.clear();
					}
					data += (data.empty() ? "" : ",") + n;
				}
				std::string line = BasicNumber() + "DATA " + data;
				if (!c.empty())
					line += ":'" + c;
				s += line + "\n";
			}
			return s;
		}

		default:
			return s;
		}
	}

	/// In separate files mode, what the main file contains for a table written elsewhere
	std::string RenderReference(const ExporterTable& t, const std::string& file)
	{
		switch (Config.Target)
		{
		case EXPORT_C:
			return CExtern(t, m_Address[&t - m_Tables.data()]) + " // " + BaseNameExt(file) + "\n";
		case EXPORT_Asm:
			if (IsSdas())
				return MSX::Format("\t.globl %s ; %s\n", AsmLabel(t.Name).c_str(), BaseNameExt(file).c_str());
			return CommentLine(t.Name + ": " + BaseNameExt(file));
		case EXPORT_BASIC:
			return CommentLine(MSX::Format("%s: %s (offset %u, %u bytes)", t.Name.c_str(), BaseNameExt(file).c_str(), m_Offset[&t - m_Tables.data()], t.GetSize()));
		default:
			return "";
		}
	}

	/// Index table: one {address|offset, size} entry per table
	std::string RenderIndex()
	{
		std::string s;
		switch (Config.Target)
		{
		case EXPORT_C:
			s += "\n";
			s += CIndexType();
			s += CommentLine("Index of the tables");
			s += "const MSXtk_IndexEntry ";
			if (m_IndexAddr != ADDRESS_INVALID)
				s += MSX::Format("__at(0x%04X) ", m_IndexAddr);
			s += m_IndexName + MSX::Format("[%u] =\n{\n", GetIndexCount());
			for (const ExporterTable& t : m_Tables)
				if (t.InIndex)
					s += MSX::Format("\t{ %s%s, %u },\n", t.Array ? "" : "&", t.Name.c_str(), t.GetSize());
			s += "};\n";
			return s;

		case EXPORT_Asm:
			s += "\n";
			s += CommentLine("Index of the tables: { address, size }");
			if (m_IndexAddr != ADDRESS_INVALID)
				s += AsmOrigin(m_IndexAddr);
			s += AsmLabel(m_IndexName) + ((IsSdas() && Config.CSymbol) ? "::\n" : ":\n");
			for (const ExporterTable& t : m_Tables)
				if (t.InIndex)
					s += "\t" + AsmDirective(2) + " " + AsmLabel(t.Name) + ", " + Number(t.GetSize(), 2, false) + "\n";
			return s;

		case EXPORT_BASIC:
			s += CommentLine(m_IndexName + ": index of the tables (offset, size)");
			for (u32 i = 0; i < m_Tables.size(); i++)
				if (m_Tables[i].InIndex)
					s += BasicNumber() + "DATA " + Number(IndexPos(i), 2, false) + "," + Number(m_Tables[i].GetSize(), 2, false) + ":'" + m_Tables[i].Name + "\n";
			return s;

		case EXPORT_Bin:
			for (u32 i = 0; i < m_Tables.size(); i++)
				if (m_Tables[i].InIndex)
				{
					u32 pos = IndexPos(i);
					u32 size = m_Tables[i].GetSize();
					s += (char)(pos & 0xFF);
					s += (char)((pos >> 8) & 0xFF);
					s += (char)(size & 0xFF);
					s += (char)((size >> 8) & 0xFF);
				}
			return s;

		default:
			return s;
		}
	}

	/// Index entry position: address if known, otherwise offset from the start of the data
	u32 IndexPos(u32 i) const { return (m_Address[i] != ADDRESS_INVALID) ? m_Address[i] : m_Offset[i]; }

	static std::string CIndexType()
	{
		return "#ifndef MSXTK_INDEXENTRY\n"
			"#define MSXTK_INDEXENTRY\n"
			"typedef struct { const void* Data; unsigned short Size; } MSXtk_IndexEntry;\n"
			"#endif\n";
	}

	/// Definition file content
	std::string RenderDef(const std::string& filename)
	{
		ExportTarget target = Config.Target;
		Config.Target = EXPORT_C; // comments in C syntax
		std::string base = MakeMacro(BaseName(filename));
		std::string s = RenderHeader();
		s += "#pragma once\n";
		bool externs = (target == EXPORT_C) || ((target == EXPORT_Asm) && (Config.Asm == ASMSYNTAX_sdasz80) && Config.CSymbol);
		bool offsets = (target == EXPORT_Bin) || (target == EXPORT_BASIC);
		for (u32 i = 0; i < m_Tables.size(); i++)
		{
			const ExporterTable& t = m_Tables[i];
			std::string m = MakeMacro(t.Name);
			s += "\n";
			s += CommentLine(t.Comment.empty() ? t.Name : t.Name + ": " + t.Comment);
			s += MSX::Format("#define %s_SIZE %u\n", m.c_str(), t.GetSize());
			s += MSX::Format("#define %s_COUNT %u\n", m.c_str(), t.GetCount());
			if (m_Address[i] != ADDRESS_INVALID)
				s += MSX::Format("#define %s_ADDR 0x%04X\n", m.c_str(), m_Address[i]);
			if (offsets)
				s += MSX::Format("#define %s_OFFSET %u\n", m.c_str(), m_Offset[i]);
			if (externs)
				s += CExtern(t, (target == EXPORT_C) ? m_Address[i] : ADDRESS_INVALID) + "\n";
		}
		s += "\n";
		s += MSX::Format("#define %s_TOTAL_SIZE %u\n", base.c_str(), GetTotalSize());
		if (Config.IndexTable)
		{
			s += MSX::Format("#define %s_INDEX_COUNT %u\n", base.c_str(), GetIndexCount());
			if (offsets)
				s += MSX::Format("#define %s_INDEX_OFFSET 0\n", base.c_str());
			if (externs)
			{
				s += CIndexType();
				s += "extern const MSXtk_IndexEntry ";
				if ((target == EXPORT_C) && (m_IndexAddr != ADDRESS_INVALID))
					s += MSX::Format("__at(0x%04X) ", m_IndexAddr);
				s += MSX::Format("%s[%u];\n", m_IndexName.c_str(), GetIndexCount());
			}
		}
		Config.Target = target;
		return s;
	}

	std::string TableFileName(const std::string& filename, const ExporterTable& t) const
	{
		size_t sep = filename.find_last_of("/\\");
		std::string dir = (sep == std::string::npos) ? "" : filename.substr(0, sep + 1);
		size_t dot = filename.find_last_of('.');
		std::string ext = ((dot == std::string::npos) || ((sep != std::string::npos) && (dot < sep))) ? "" : filename.substr(dot);
		return dir + t.Name + ext;
	}

	std::string DefFileName(const std::string& filename) const
	{
		size_t sep = filename.find_last_of("/\\");
		std::string dir = (sep == std::string::npos) ? "" : filename.substr(0, sep + 1);
		return dir + BaseName(filename) + "_def.h";
	}

	static std::string BaseNameExt(const std::string& filename)
	{
		size_t sep = filename.find_last_of("/\\");
		return (sep == std::string::npos) ? filename : filename.substr(sep + 1);
	}
};

} // namespace MSX
