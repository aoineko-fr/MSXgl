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
// Common command line parser for all MSXtk tools.
//
// The tool declares its options (names, arguments, description, allowed values)
// and the parser:
//  - reads the option arguments through CLIArgs, which reports a missing argument
//    or an invalid number as an error (never a silent fallback),
//  - rejects unknown options and unknown values,
//  - generates the help from the declarations,
//  - gives the program exit code: 0 on success and 1 on error, or the generated
//    data size with the -retsize option (see AddReturnSize).
//
// Usage:
//	MSX::CLI cli("MSXzip", VERSION, "Binary file compressor for MSX");
//	cli.SetUsage("MSXzip <inputfile> [options]");
//	cli.AddPositional("inputfile", "Input file", [&](MSX::CLIArgs& a) { g_Input = a.Str(); });
//	cli.AddOption("-o", "filename", "Output file", [&](MSX::CLIArgs& a) { g_Output = a.Str(); });
//	cli.AddOption("-format", "?", "Output format")
//		.Value("c", "C header", [&](MSX::CLIArgs&) { g_Format = MSX::EXPORT_C; })
//		.Value("asm", "Assembler", [&](MSX::CLIArgs&) { g_Format = MSX::EXPORT_Asm; });
//	cli.AddFlag("-nodate", "Don't display generation date", g_Date, false);
//	cli.AddHelp("-help");
//	if (!cli.Parse(argc, argv))
//		return cli.GetExitCode();
//	...
//	return cli.Exit(bSucceed, size);
//_____________________________________________________________________________
#pragma once

// std
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <cstdio>
#include <cstdint>

// MSX Tool Kit
#include "MSXtk_types.h"
#include "MSXtk_string.h"
#include "MSXtk_helper.h"

namespace MSX {

/// Help text describing the integer formats accepted by ParseInt
const c8* const CLI_INTEGER_HELP = "All integers can be decimal, hexadecimal (0xFF, $FF, #FF or 0FFh) or binary (0b1010 or 1010b),\nwith an optional K, M or G multiplier (ex: 8K = 8192, 1M = 1048576).";

class CLIArgs;

/// Option handler: reads the option arguments
typedef std::function<void(CLIArgs&)> CLIHandler;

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
// Option declaration
//=============================================================================

/// One allowed value of an option (or a help text line in the values list)
struct CLIValue
{
	std::vector<std::string> Names;  ///< Value names (aliases)
	std::string              Args;   ///< Following arguments (help only)
	std::string              Desc;   ///< Description (help)
	CLIHandler               Func;   ///< Handler called when the value is selected (can read following arguments)
	bool                     bText;  ///< Help text line only
};

/// One command line option
class CLIOption
{
public:
	std::vector<std::string> Names;     ///< Option names (aliases); the first one is displayed in the help
	std::string              Args;      ///< Arguments (help and error messages)
	std::string              Desc;      ///< Description (help)
	CLIHandler               Func;      ///< Handler (if the option has no value list)
	std::vector<CLIValue>    Values;    ///< Allowed values: the first argument must be one of them
	bool                     bHelp = false;

	/// Add an allowed value. 'names' can contain aliases separated by '|' (ex: "c|h").
	CLIOption& Value(const std::string& names, const std::string& desc, CLIHandler func = nullptr) { return ValueArgs(names, "", desc, func); }

	/// Add an allowed value followed by other arguments read by 'func'
	CLIOption& ValueArgs(const std::string& names, const std::string& args, const std::string& desc, CLIHandler func)
	{
		Values.push_back({ SplitNames(names), args, desc, func, false });
		return *this;
	}

	/// Add a help text line in the values list
	CLIOption& Text(const std::string& text)
	{
		Values.push_back({ {}, "", text, nullptr, true });
		return *this;
	}

	/// Find an allowed value (NULL if not found)
	const CLIValue* FindValue(const std::string& name) const
	{
		for (const CLIValue& v : Values)
			for (const std::string& n : v.Names)
				if (StrEqual(n.c_str(), name.c_str()))
					return &v;
		return NULL;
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
};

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

	/// Start a new help section
	void AddGroup(const std::string& title) { m_Items.push_back({ ITEM_Group, title, NULL }); }

	/// Add a help text (can contain several lines)
	void AddText(const std::string& text) { m_Items.push_back({ ITEM_Text, text, NULL }); }

	/// Add a positional argument (not starting with '-'), read in declaration order
	void AddPositional(const std::string& name, const std::string& desc, CLIHandler func, bool bRequired = true)
	{
		m_Options.push_back(std::unique_ptr<CLIOption>(new CLIOption));
		CLIOption* opt = m_Options.back().get();
		opt->Names = { name };
		opt->Desc = desc;
		opt->Func = func;
		m_Positionals.push_back({ opt, bRequired });
		m_Items.push_back({ ITEM_Option, "", opt });
	}

	/// Add an option. 'names' can contain aliases separated by '|' (ex: "--palcount|-palcount").
	/// 'args' describes the arguments read by 'func' (help and error messages).
	CLIOption& AddOption(const std::string& names, const std::string& args, const std::string& desc, CLIHandler func = nullptr)
	{
		m_Options.push_back(std::unique_ptr<CLIOption>(new CLIOption));
		CLIOption* opt = m_Options.back().get();
		opt->Names = CLIOption::SplitNames(names);
		opt->Args = args;
		opt->Desc = desc;
		opt->Func = func;
		m_Items.push_back({ ITEM_Option, "", opt });
		return *opt;
	}

	/// Add an option without argument that sets a boolean
	CLIOption& AddFlag(const std::string& names, const std::string& desc, bool& var, bool value = true)
	{
		return AddOption(names, "", desc, [&var, value](CLIArgs&) { var = value; });
	}

	/// Add an alias to an existing option (not displayed in the help)
	void AddAlias(const std::string& alias, const std::string& name)
	{
		CLIOption* opt = FindOption(name);
		if (opt)
			opt->Names.push_back(alias);
	}

	/// Add the help option
	void AddHelp(const std::string& names = "-help")
	{
		AddOption(names, "", "Display this help").bHelp = true;
	}

	/// Add the -retsize option (for the tools that generate data)
	void AddReturnSize()
	{
		AddFlag("-retsize", "Return the generated data size as exit code (-1 on error)\ninstead of 0 on success and 1 on error", m_bReturnSize);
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
			CLIOption* opt = FindOption(a);
			if (opt && opt->bHelp)
			{
				PrintHelp();
				m_ExitCode = 0;
				return false;
			}
		}

		if (args.empty())
		{
			printf("Error: No enough parameters!\n");
			PrintHelp();
			return Fail();
		}

		u32 posIdx = 0;
		for (u32 i = 0; i < args.size(); ++i)
		{
			CLIOption* opt = FindOption(args[i]);
			if (opt)
			{
				CLIArgs a(args, i, args[i], opt->Args);
				if (!opt->Values.empty())
				{
					std::string name = a.Str();
					if (!a.HasError())
					{
						const CLIValue* val = opt->FindValue(name);
						if (val == NULL)
							a.Error(Format("Unknown value '%s' for %s (valid values: %s)", name.c_str(), args[i].c_str(), GetValueList(*opt).c_str()));
						else if (val->Func)
						{
							if (!val->Args.empty())
								a.SetUsage(name + " " + val->Args);
							val->Func(a);
						}
					}
				}
				else if (opt->Func)
					opt->Func(a);
				if (a.HasError())
					return Fail();
				i = a.GetPos();
			}
			else if ((posIdx < m_Positionals.size()) && !args[i].empty() && (args[i][0] != '-'))
			{
				CLIOption* pos = m_Positionals[posIdx++].Opt;
				CLIArgs a(args, i - 1, pos->Names[0], "");
				pos->Func(a);
				if (a.HasError())
					return Fail();
			}
			else
			{
				printf("Error: Unknown option '%s'!\n", args[i].c_str());
				return Fail();
			}
		}

		for (u32 i = posIdx; i < m_Positionals.size(); ++i)
		{
			if (m_Positionals[i].bRequired)
			{
				printf("Error: Missing %s!\n", m_Positionals[i].Opt->Names[0].c_str());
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

	/// Display the help generated from the declarations
	void PrintHelp() const
	{
		printf("%s %s - %s\n", m_Tool.c_str(), m_Version.c_str(), m_Desc.c_str());
		if (!m_Usage.empty())
			printf("Usage: %s\n", m_Usage.c_str());
		for (const Item& it : m_Items)
		{
			switch (it.Type)
			{
			case ITEM_Group:
				printf("\n%s\n", it.Text.c_str());
				break;
			case ITEM_Text:
				printf("%s\n", it.Text.c_str());
				break;
			case ITEM_Option:
			{
				const CLIOption& opt = *it.Opt;
				PrintLine(1, m_Width, opt.Args.empty() ? opt.Names[0] : opt.Names[0] + " " + opt.Args, opt.Desc);
				for (const CLIValue& v : opt.Values)
				{
					if (v.bText)
						printf("%*s%s\n", 3, "", v.Desc.c_str());
					else
					{
						std::string name = v.Names[0];
						for (u32 i = 1; i < v.Names.size(); ++i)
							name += "|" + v.Names[i];
						if (!v.Args.empty())
							name += " " + v.Args;
						PrintLine(4, m_Width - 2, name, v.Desc);
					}
				}
				break;
			}
			}
		}
	}

private:
	enum ItemType : u8 { ITEM_Group, ITEM_Text, ITEM_Option };
	struct Item
	{
		ItemType    Type;
		std::string Text;
		CLIOption*  Opt;
	};
	struct Positional
	{
		CLIOption* Opt;
		bool       bRequired;
	};

	std::string                             m_Tool;
	std::string                             m_Version;
	std::string                             m_Desc;
	std::string                             m_Usage;
	u32                                     m_Width = 16;
	std::vector<std::unique_ptr<CLIOption>> m_Options;
	std::vector<Positional>                 m_Positionals;
	std::vector<Item>                       m_Items;
	bool                                    m_bReturnSize = false;
	i32                                     m_ExitCode = 1;

	/// Find an option from one of its names (positional arguments excluded)
	CLIOption* FindOption(const std::string& name) const
	{
		for (const std::unique_ptr<CLIOption>& opt : m_Options)
		{
			bool bPositional = false;
			for (const Positional& p : m_Positionals)
				if (p.Opt == opt.get())
					bPositional = true;
			if (bPositional)
				continue;
			for (const std::string& n : opt->Names)
				if (StrEqual(n.c_str(), name.c_str()))
					return opt.get();
		}
		return NULL;
	}

	/// List of the allowed values of an option
	static std::string GetValueList(const CLIOption& opt)
	{
		std::string list;
		for (const CLIValue& v : opt.Values)
			for (const std::string& n : v.Names)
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
