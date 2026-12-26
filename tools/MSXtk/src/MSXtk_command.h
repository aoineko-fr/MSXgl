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
// Common command line parser for all MSXtk tools (data driven).
//
// The tool describes its command line with a table of entries (help groups and
// texts, positional arguments, options). Each option is bound to an action that
// says what to do with its arguments:
//  - Bind(var...)          read one argument per variable (type deduced from the
//                          variable; integers are checked against the type range)
//  - BindRange(var, a, b)  read an integer in the [a:b] range
//  - BindList(vector)      read one argument and add it to the list
//  - Set(var, value)       set a variable to a constant (no argument)
//  - Flag(bool, value)     set a boolean (no argument)
//  - Choice(var, values)   the argument must be one of the values; set the variable
//  - ChoiceCall(values, f) the argument must be one of the values; call f(value)
//  - ChoiceTable(table, f) same with values from a data table; call f(table row)
//  - Call(f)               special cases: f reads its own arguments
// Actions can be chained with '+' (ex: Bind(color) + Flag(bUseColor)).
//
// The parser reads the arguments through CLIArgs, reports any missing argument,
// invalid number, unknown option or unknown value as an error (never a silent
// fallback), generates the help from the table, and gives the program exit code:
// 0 on success and 1 on error, or the generated data size with -retsize.
//
// Usage:
//	MSX::CLI cli("MSXzip", VERSION, "Binary file compressor for MSX");
//	cli.SetUsage("MSXzip <inputfile> [options]");
//	cli.Add({
//		MSX::CLIGroup("Options:"),
//		MSX::CLIPositional("inputfile", "Input file", MSX::Bind(g_Input)),
//		{ "-o",      "filename", "Output file",                   MSX::Bind(g_Output) },
//		{ "-format", "?",        "Output format",                 MSX::Choice(g_Format, {
//			{ "c",   MSX::EXPORT_C,   "C header" },
//			{ "asm", MSX::EXPORT_Asm, "Assembler" } }) },
//		{ "-nodate", "",         "Don't display generation date", MSX::Flag(g_Date, false) },
//		MSX::CLIReturnSize(),
//		MSX::CLIHelp(),
//	});
//	if (!cli.Parse(argc, argv))
//		return cli.GetExitCode();
//	...
//	return cli.Exit(bSucceed, size);
//_____________________________________________________________________________
#pragma once

// std
#include <string>
#include <vector>
#include <functional>
#include <limits>
#include <type_traits>
#include <cstdio>
#include <cstdint>
#include <cassert>

// MSX Tool Kit
#include "MSXtk_types.h"
#include "MSXtk_string.h"
#include "MSXtk_helper.h"

namespace MSX {

/// Help text describing the integer formats accepted by ParseInt
const c8* const CLI_INTEGER_HELP = "All integers can be decimal, hexadecimal (0xFF, $FF, #FF or 0FFh) or binary (0b1010 or 1010b),\nwith an optional K, M or G multiplier (ex: 8K = 8192, 1M = 1048576).";

//=============================================================================
// Option arguments
//=============================================================================

/// Access to the arguments of the option being parsed.
/// Each getter reads the next argument. A missing or invalid argument sets an error
/// (only the first one is displayed) and returns a default value.
class CLIArgs
{
public:
	CLIArgs(std::vector<std::string>& args, u32 pos, const std::string& option, const std::string& usage)
		: m_Args(args), m_Pos(pos), m_Option(option), m_Usage(usage) {}

	/// Name of the option as typed on the command line
	const std::string& GetOption() const { return m_Option; }

	/// Index of the last read argument
	u32 GetPos() const { return m_Pos; }

	/// Check if there is a next argument
	bool HasNext() const { return m_Pos + 1 < m_Args.size(); }

	/// Check if there is a next argument that is not an option (doesn't start with '-'). Used for optional and variable count arguments.
	bool HasValue() const { return HasNext() && !m_Args[m_Pos + 1].empty() && (m_Args[m_Pos + 1][0] != '-'); }

	/// Get the next argument without reading it (empty if none)
	std::string Peek() const { return HasNext() ? m_Args[m_Pos + 1] : std::string(); }

	/// Read the next argument as a string
	std::string Str()
	{
		if (!HasNext())
		{
			Error(m_Usage.empty() ? Format("Missing argument for %s", m_Option.c_str()) : Format("Missing argument for %s (usage: %s %s)", m_Option.c_str(), m_Option.c_str(), m_Usage.c_str()));
			return "";
		}
		return m_Args[++m_Pos];
	}

	/// Read the next argument as an integer in the [min:max] range (see ParseInt)
	i64 Int(i64 min, i64 max)
	{
		std::string str = Str();
		if (m_bError)
			return 0;
		i64 value;
		if (!ParseInt(str, value))
		{
			Error(Format("Invalid integer '%s' for %s", str.c_str(), m_Option.c_str()));
			return 0;
		}
		if ((value < min) || (value > max))
		{
			Error(Format("Value %lld out of range for %s (must be between %lld and %lld)", (long long)value, m_Option.c_str(), (long long)min, (long long)max));
			return 0;
		}
		return value;
	}

	/// Read the next argument as a 32-bit signed integer
	i32 Int() { return (i32)Int(INT32_MIN, INT32_MAX); }

	/// Read the next argument as a 32-bit unsigned integer (a negative value is an error)
	u32 UInt() { return (u32)Int(0, UINT32_MAX); }

	/// Read the next argument as an unsigned integer up to 'max'
	u32 UInt(u32 max) { return (u32)Int(0, max); }

	/// Read the next argument as a floating-point number
	f64 Float()
	{
		std::string str = Str();
		if (m_bError)
			return 0;
		f64 value;
		if (!ParseFloat(str, value))
		{
			Error(Format("Invalid number '%s' for %s", str.c_str(), m_Option.c_str()));
			return 0;
		}
		return value;
	}

	/// Read the next argument as a character: a single character, or its code as an integer (ex: & or 0x26)
	c8 Char()
	{
		std::string str = Peek();
		if (str.size() == 1)
			return Str()[0];
		return (c8)Int(0, 255);
	}

	//-------------------------------------------------------------------------
	// Typed read: the argument format is deduced from the variable type

	/// Read an integer in the range of the variable type
	template<typename T>
	typename std::enable_if<std::is_integral<T>::value>::type Read(T& var)
	{
		static_assert(sizeof(T) <= 4, "64-bit integers are not supported");
		var = (T)Int((i64)std::numeric_limits<T>::min(), (i64)std::numeric_limits<T>::max());
	}
	/// Read a character (see Char)
	void Read(c8& var) { var = Char(); }
	/// Read a floating-point number
	void Read(f32& var) { var = (f32)Float(); }
	/// Read a floating-point number
	void Read(f64& var) { var = Float(); }
	/// Read a string
	void Read(std::string& var) { var = Str(); }

	/// Read one argument per variable
	void ReadAll() {}
	template<typename T, typename... R>
	void ReadAll(T& var, R&... others)
	{
		Read(var);
		ReadAll(others...);
	}

	//-------------------------------------------------------------------------

	/// Add arguments at the end of the command line (ex: parameters file)
	void Append(const std::vector<std::string>& args) { m_Args.insert(m_Args.end(), args.begin(), args.end()); }

	/// Report an error (only the first one is displayed)
	void Error(const std::string& msg)
	{
		if (m_bError)
			return;
		m_bError = true;
		printf("Error: %s!\n", msg.c_str());
	}

	/// Check if an error occurred
	bool HasError() const { return m_bError; }

	/// Set the arguments description displayed in the error messages
	void SetUsage(const std::string& usage) { m_Usage = usage; }

private:
	std::vector<std::string>& m_Args;
	u32                       m_Pos;
	std::string               m_Option;
	std::string               m_Usage;
	bool                      m_bError = false;
};

//=============================================================================
// Option values
//=============================================================================

/// One allowed value of an option (or a help text line in the values list if Names is empty)
struct CLIValue
{
	std::string Names;  ///< Value names; aliases separated by '|' (ex: "c|h"); '~' prefix for a hidden alias (ex: "hexa|~hex")
	i64         Value;  ///< Value given to the action
	std::string Desc;   ///< Description (help)
	std::string Args;   ///< Following arguments, read by the action (help and error messages)

	/// Check if the value matches a name
	bool Match(const std::string& name) const
	{
		size_t start = 0;
		while (!Names.empty())
		{
			size_t sep = Names.find('|', start);
			if (Names[start] == '~')
				start++;
			if (StrEqual(Names.substr(start, sep - start).c_str(), name.c_str()))
				return true;
			if (sep == std::string::npos)
				break;
			start = sep + 1;
		}
		return false;
	}

	/// Value names displayed in the help (without hidden aliases)
	std::string Shown() const
	{
		std::string shown;
		size_t start = 0;
		while (true)
		{
			size_t sep = Names.find('|', start);
			if (Names[start] != '~')
				shown += (shown.empty() ? "" : "|") + Names.substr(start, sep - start);
			if (sep == std::string::npos)
				break;
			start = sep + 1;
		}
		return shown;
	}
};

/// List of allowed values
typedef std::vector<CLIValue> CLIValues;

/// Help text line in a values list
inline CLIValue CLIValueText(const std::string& text) { return { "", 0, text, "" }; }

//=============================================================================
// Option actions
//=============================================================================

/// Handler that reads the option arguments
typedef std::function<void(CLIArgs&)> CLIHandler;

/// Handler called with the selected value
typedef std::function<void(const CLIValue&, CLIArgs&)> CLIValueHandler;

/// What to do with an option arguments
struct CLIAction
{
	CLIValues       Values;   ///< Allowed values: the first argument must be one of them (optional)
	CLIValueHandler OnValue;  ///< Called with the selected value
	CLIHandler      Func;     ///< Called after the value (if any): reads the other arguments
};

/// Chain two actions (the second one is called after the first one)
inline CLIAction operator+(const CLIAction& first, const CLIAction& second)
{
	CLIAction act = first;
	if (!second.Values.empty())
	{
		act.Values = second.Values;
		act.OnValue = second.OnValue;
	}
	if (first.Func && second.Func)
	{
		CLIHandler f1 = first.Func, f2 = second.Func;
		act.Func = [f1, f2](CLIArgs& a) { f1(a); if (!a.HasError()) f2(a); };
	}
	else if (second.Func)
		act.Func = second.Func;
	return act;
}

/// Call a handler that reads its own arguments (special cases)
inline CLIAction Call(CLIHandler func)
{
	CLIAction act;
	act.Func = func;
	return act;
}

/// Read one argument per variable (the format is deduced from each variable type; see CLIArgs::Read)
template<typename... T>
CLIAction Bind(T&... vars)
{
	return Call([&vars...](CLIArgs& a) { a.ReadAll(vars...); });
}

/// Read an integer in the [min:max] range
template<typename T>
CLIAction BindRange(T& var, i64 min, i64 max)
{
	return Call([&var, min, max](CLIArgs& a) { var = (T)a.Int(min, max); });
}

/// Read one argument and add it to a list
template<typename T>
CLIAction BindList(std::vector<T>& list)
{
	return Call([&list](CLIArgs& a)
	{
		T var;
		a.Read(var);
		if (!a.HasError())
			list.push_back(var);
	});
}

/// Set a variable to a constant value (no argument)
template<typename T, typename V>
CLIAction Set(T& var, V value)
{
	T val = (T)value;
	return Call([&var, val](CLIArgs&) { var = val; });
}

/// Set a boolean (no argument)
inline CLIAction Flag(bool& var, bool value = true) { return Set(var, value); }

/// The argument must be one of the values: call 'func' with the selected value
inline CLIAction ChoiceCall(const CLIValues& values, CLIValueHandler func)
{
	CLIAction act;
	act.Values = values;
	act.OnValue = func;
	return act;
}

/// The argument must be one of the values: set the variable to the selected value
template<typename T>
CLIAction Choice(T& var, const CLIValues& values)
{
	return ChoiceCall(values, [&var](const CLIValue& v, CLIArgs&) { var = (T)v.Value; });
}

/// The argument must be one of the rows of a data table: call 'func' with the selected row.
/// Each row must have 'Names' (aliases separated by '|'; NULL for a help text line) and 'Desc' fields.
template<typename T, size_t N, typename F>
CLIAction ChoiceTable(const T (&table)[N], F func)
{
	CLIValues values;
	for (size_t i = 0; i < N; ++i)
		values.push_back(table[i].Names ? CLIValue{ table[i].Names, (i64)i, table[i].Desc, "" } : CLIValueText(table[i].Desc));
	const T* rows = table;
	return ChoiceCall(values, [rows, func](const CLIValue& v, CLIArgs& a) { func(rows[v.Value], a); });
}

//=============================================================================
// Command line entries
//=============================================================================

/// Entry type
enum CLIEntryType : u8
{
	CLI_ENTRY_Option,     ///< Option (names starting with '-' or not)
	CLI_ENTRY_Positional, ///< Positional argument (not starting with '-'), read in declaration order
	CLI_ENTRY_Group,      ///< Help section title
	CLI_ENTRY_Text,       ///< Help text (can contain several lines)
	CLI_ENTRY_Alias,      ///< Hidden alias of an existing option
	CLI_ENTRY_Help,       ///< Display the help
	CLI_ENTRY_ReturnSize, ///< -retsize option
};

/// One entry of the command line table
struct CLIEntry
{
	CLIEntryType Type;
	std::string  Names;     ///< Option names; aliases separated by '|' (ex: "--palcount|-palcount"). The first one is displayed in the help.
	std::string  Args;      ///< Arguments (help and error messages)
	std::string  Desc;      ///< Description (help; '\n' for continuation lines)
	CLIAction    Action;    ///< What to do with the arguments
	bool         bRequired; ///< Positional argument is required

	/// Option
	CLIEntry(const std::string& names, const std::string& args, const std::string& desc, const CLIAction& action = CLIAction())
		: Type(CLI_ENTRY_Option), Names(names), Args(args), Desc(desc), Action(action), bRequired(false) {}

	/// Other entry types
	CLIEntry(CLIEntryType type, const std::string& names, const std::string& desc, const CLIAction& action = CLIAction(), bool required = false)
		: Type(type), Names(names), Desc(desc), Action(action), bRequired(required) {}
};

/// Table of entries
typedef std::vector<CLIEntry> CLIEntries;

/// Help section title
inline CLIEntry CLIGroup(const std::string& title) { return CLIEntry(CLI_ENTRY_Group, "", title); }

/// Help text (can contain several lines)
inline CLIEntry CLIText(const std::string& text) { return CLIEntry(CLI_ENTRY_Text, "", text); }

/// Help text describing the integer formats
inline CLIEntry CLIIntegerHelp() { return CLIText(std::string("\n") + CLI_INTEGER_HELP); }

/// Positional argument (not starting with '-'), read in declaration order
inline CLIEntry CLIPositional(const std::string& name, const std::string& desc, const CLIAction& action, bool required = true) { return CLIEntry(CLI_ENTRY_Positional, name, desc, action, required); }

/// Hidden alias of an option declared before (ex: legacy name)
inline CLIEntry CLIAlias(const std::string& alias, const std::string& name) { return CLIEntry(CLI_ENTRY_Alias, alias, name); }

/// Help option
inline CLIEntry CLIHelp(const std::string& names = "-help|-h|--help|/?") { return CLIEntry(CLI_ENTRY_Help, names, "Display this help"); }

/// -retsize option (for the tools that generate data)
inline CLIEntry CLIReturnSize() { return CLIEntry(CLI_ENTRY_ReturnSize, "-retsize", "Return the generated data size as exit code (-1 on error)\ninstead of 0 on success and 1 on error"); }

//=============================================================================
// Command line parser
//=============================================================================
class CLI
{
public:
	CLI(const std::string& tool, const std::string& version, const std::string& desc)
		: m_Tool(tool), m_Version(version), m_Desc(desc) {}

	//-------------------------------------------------------------------------
	// Declaration

	/// Set the usage line of the help
	void SetUsage(const std::string& usage) { m_Usage = usage; }

	/// Set the width of the option column in the help
	void SetWidth(u32 width) { m_Width = width; }

	/// Add a table of entries
	void Add(const CLIEntries& entries)
	{
		for (const CLIEntry& e : entries)
		{
			if (e.Type == CLI_ENTRY_Alias)
			{
				i32 idx = FindOption(e.Desc);
				if (idx >= 0)
					m_Entries[idx].Names.push_back(e.Names);
				continue;
			}
			Entry entry;
			entry.Type = e.Type;
			entry.Names = SplitNames(e.Names);
			if ((e.Type != CLI_ENTRY_Group) && (e.Type != CLI_ENTRY_Text) && (e.Type != CLI_ENTRY_Positional))
				for (const std::string& n : entry.Names)
					assert(FindOption(n) < 0); // Option names are not case sensitive: two options must not differ only by the case
			entry.Args = e.Args;
			entry.Desc = e.Desc;
			entry.Action = e.Action;
			entry.bRequired = e.bRequired;
			if (e.Type == CLI_ENTRY_ReturnSize)
				entry.Action = Flag(m_bReturnSize);
			m_Entries.push_back(entry);
		}
	}

	//-------------------------------------------------------------------------
	// Parsing

	/// Parse the command line. Return false if the program must exit (help displayed or error): see GetExitCode().
	bool Parse(i32 argc, const c8* const argv[])
	{
		std::vector<std::string> args;
		for (i32 i = 1; i < argc; ++i)
			args.push_back(argv[i]);

		// Help option has priority
		for (const std::string& a : args)
		{
			i32 idx = FindOption(a);
			if ((idx >= 0) && (m_Entries[idx].Type == CLI_ENTRY_Help))
			{
				PrintHelp();
				m_ExitCode = 0;
				return false;
			}
			if ((idx >= 0) && (m_Entries[idx].Type == CLI_ENTRY_ReturnSize)) // Read first, so that a parsing error already uses the -retsize exit code
				m_bReturnSize = true;
		}

		if (args.empty())
		{
			printf("Error: Not enough parameters!\n");
			PrintHelp();
			return Fail();
		}

		// Positional arguments in declaration order
		std::vector<const Entry*> positionals;
		for (const Entry& e : m_Entries)
			if (e.Type == CLI_ENTRY_Positional)
				positionals.push_back(&e);

		u32 posIdx = 0;
		for (u32 i = 0; i < args.size(); ++i)
		{
			i32 idx = FindOption(args[i]);
			if (idx >= 0)
			{
				const Entry& opt = m_Entries[idx];
				CLIArgs a(args, i, args[i], opt.Args);
				Execute(opt.Action, a);
				if (a.HasError())
					return Fail();
				i = a.GetPos();
			}
			else if ((posIdx < positionals.size()) && !args[i].empty() && (args[i][0] != '-'))
			{
				const Entry& pos = *positionals[posIdx++];
				CLIArgs a(args, i - 1, pos.Names[0], "");
				Execute(pos.Action, a);
				if (a.HasError())
					return Fail();
			}
			else if (!args[i].empty() && (args[i][0] != '-')) // Ignored, like the legacy parsers did
				printf("Warning: Unexpected argument '%s' ignored!\n", args[i].c_str());
			else
				printf("Warning: Unknown option '%s' ignored!\n", args[i].c_str());
		}

		for (u32 i = posIdx; i < positionals.size(); ++i)
		{
			if (positionals[i]->bRequired)
			{
				printf("Error: Missing %s!\n", positionals[i]->Names[0].c_str());
				return Fail();
			}
		}
		return true;
	}

	/// Exit code to return when Parse() failed
	i32 GetExitCode() const { return m_ExitCode; }

	/// Program exit code: 0 on success and 1 on error, or the data size with -retsize (-1 on error)
	i32 Exit(bool bSuccess, u32 size = 0) const
	{
		if (m_bReturnSize)
			return bSuccess ? (i32)size : -1;
		return bSuccess ? 0 : 1;
	}

	//-------------------------------------------------------------------------
	// Help

	/// Display the help generated from the entries
	void PrintHelp() const
	{
		printf("%s %s - %s\n", m_Tool.c_str(), m_Version.c_str(), m_Desc.c_str());
		if (!m_Usage.empty())
			printf("Usage: %s\n", m_Usage.c_str());
		for (const Entry& e : m_Entries)
		{
			switch (e.Type)
			{
			case CLI_ENTRY_Group:
				printf("\n%s\n", e.Desc.c_str());
				break;
			case CLI_ENTRY_Text:
				printf("%s\n", e.Desc.c_str());
				break;
			default:
				PrintLine(1, m_Width, e.Args.empty() ? e.Names[0] : e.Names[0] + " " + e.Args, e.Desc);
				for (const CLIValue& v : e.Action.Values)
				{
					if (v.Names.empty())
						printf("%*s%s\n", 3, "", v.Desc.c_str());
					else
						PrintLine(4, m_Width - 2, v.Args.empty() ? v.Shown() : v.Shown() + " " + v.Args, v.Desc);
				}
				break;
			}
		}
	}

private:
	/// Parsed entry
	struct Entry
	{
		CLIEntryType             Type;
		std::vector<std::string> Names;
		std::string              Args;
		std::string              Desc;
		CLIAction                Action;
		bool                     bRequired;
	};

	std::string        m_Tool;
	std::string        m_Version;
	std::string        m_Desc;
	std::string        m_Usage;
	u32                m_Width = 16;
	std::vector<Entry> m_Entries;
	bool               m_bReturnSize = false;
	i32                m_ExitCode = 1;

	/// Execute an option action: select the value (if any), then call the handler
	static void Execute(const CLIAction& act, CLIArgs& a)
	{
		if (!act.Values.empty())
		{
			std::string name = a.Str();
			if (a.HasError())
				return;
			const CLIValue* val = NULL;
			for (const CLIValue& v : act.Values)
				if (v.Match(name))
				{
					val = &v;
					break;
				}
			if (val == NULL)
			{
				a.Error(Format("Unknown value '%s' for %s (valid values: %s)", name.c_str(), a.GetOption().c_str(), GetValueList(act.Values).c_str()));
				return;
			}
			if (!val->Args.empty())
				a.SetUsage(name + " " + val->Args);
			if (act.OnValue)
				act.OnValue(*val, a);
			if (a.HasError())
				return;
		}
		if (act.Func)
			act.Func(a);
	}

	/// Find an option from one of its names (positional arguments, groups and texts excluded). Return -1 if not found.
	i32 FindOption(const std::string& name) const
	{
		for (u32 i = 0; i < m_Entries.size(); ++i)
		{
			const Entry& e = m_Entries[i];
			if ((e.Type == CLI_ENTRY_Positional) || (e.Type == CLI_ENTRY_Group) || (e.Type == CLI_ENTRY_Text))
				continue;
			for (const std::string& n : e.Names)
				if (StrEqual(n.c_str(), name.c_str()))
					return (i32)i;
		}
		return -1;
	}

	/// Split a name list ("a|b|c")
	static std::vector<std::string> SplitNames(const std::string& names)
	{
		std::vector<std::string> list;
		size_t start = 0;
		while (true)
		{
			size_t sep = names.find('|', start);
			list.push_back(names.substr(start, sep - start));
			if (sep == std::string::npos)
				break;
			start = sep + 1;
		}
		return list;
	}

	/// List of the allowed values
	static std::string GetValueList(const CLIValues& values)
	{
		std::string list;
		for (const CLIValue& v : values)
			for (const std::string& n : SplitNames(v.Shown()))
				if (!n.empty())
					list += (list.empty() ? "" : ", ") + n;
		return list;
	}

	/// Exit code for an error
	bool Fail()
	{
		m_ExitCode = Exit(false);
		return false;
	}

	/// Display a help line: 'left' padded to 'width' then the description (continuation lines are aligned on the description)
	static void PrintLine(u32 indent, u32 width, const std::string& left, const std::string& desc)
	{
		std::string line(indent, ' ');
		line += left;
		line += (left.size() < width) ? std::string(width - left.size(), ' ') : " ";
		size_t start = 0;
		while (true)
		{
			size_t end = desc.find('\n', start);
			line += desc.substr(start, end - start);
			printf("%s\n", line.c_str());
			if (end == std::string::npos)
				break;
			start = end + 1;
			line = std::string(indent + width + 1, ' ');
		}
	}
};

} // namespace MSX
