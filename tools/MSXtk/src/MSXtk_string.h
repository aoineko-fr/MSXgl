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
#pragma once

// std
#include <string>
#include <vector>
#include <iostream>
#include <fstream>
#include <ctime>
#include <cstdarg>
#include <string.h>
#include <locale>
#include <memory>

namespace MSX {

inline std::string Format(const char* fmt, ...)
{
	char buf[1024]; // Fast path for short strings (longer ones are allocated)

	va_list args;
	va_start(args, fmt);
	const auto r = std::vsnprintf(buf, sizeof buf, fmt, args);
	va_end(args);

	if (r < 0)
		// conversion failed
		return {};

	const size_t len = r;
	if (len < sizeof buf)
		// we fit in the buffer
		return { buf, len };

#if __cplusplus >= 201703L
	// C++17: Create a string and write to its underlying array
	std::string s(len, '\0');
	va_start(args, fmt);
	std::vsnprintf(s.data(), len + 1, fmt, args);
	va_end(args);

	return s;
#else
	// C++11 or C++14: We need to allocate scratch memory
	auto vbuf = std::unique_ptr<char[]>(new char[len + 1]);
	va_start(args, fmt);
	std::vsnprintf(vbuf.get(), len + 1, fmt, args);
	va_end(args);

	return { vbuf.get(), len };
#endif
}

/// Convert string to lowercase
inline std::string ToLower(const std::string& str)
{
	std::string ret = str;
	for (int i = 0; i < (int)ret.size(); i++)
		if ((ret[i] >= 'A') && (ret[i] <= 'Z'))
			ret[i] = ret[i] - 'A' + 'a';
	return ret;
}

/// Convert string to uppercase
inline std::string ToUpper(const std::string& str)
{
	std::string ret = str;
	for (int i = 0; i < (int)ret.size(); i++)
		if ((ret[i] >= 'a') && (ret[i] <= 'z'))
			ret[i] = ret[i] - 'a' + 'A';
	return ret;
}

/// Check if 2 strings are equal
inline bool StrEqual(const c8* str1, const c8* str2, bool bCaseInsensitive = true)
{
	if (bCaseInsensitive)
	{
		//return (_stricmp(str1, str2) == 0);
		std::string out1 = str1;
		std::string out2 = str2;
		return (strcmp(ToLower(out1).c_str(), ToLower(out2).c_str()) == 0);
	}
	else
		return (strcmp(str1, str2) == 0);
}

/// Check if a string is included in a string list
inline bool StrInList(const c8* str1, std::vector<const c8*> strList, bool bCaseInsensitive = true)
{
	std::string out1 = str1;
	for (const c8* str2 : strList)
	{
		std::string out2 = str2;
		if (bCaseInsensitive)
		{
			if (strcmp(ToLower(out1).c_str(), ToLower(out2).c_str()) == 0)
				return true;
		}
		else
		{
			if (strcmp(out1.c_str(), out2.c_str()) == 0)
				return true;
		}
	}
	return false;
}

/// Check if 2 strings are equal
inline bool StdStrEqual(std::string str1, std::string str2, bool bCaseInsensitive = true)
{
	if (bCaseInsensitive)
		return (strcmp(ToLower(str1).c_str(), ToLower(str2).c_str()) == 0);
	else
		return (strcmp(str1.c_str(), str2.c_str()) == 0);
}

/// Get the position of the filename extension dot (npos if none, dots of the directories are ignored)
inline size_t FindExtDot(const std::string& str)
{
	size_t dot = str.find_last_of('.');
	size_t sep = str.find_last_of("/\\");
	if ((dot == std::string::npos) || ((sep != std::string::npos) && (dot < sep)))
		return std::string::npos;
	return dot;
}

/// Get the filename extension in lowercase, without the dot (empty if none)
inline std::string GetExt(const std::string& str)
{
	size_t dot = FindExtDot(str);
	return (dot == std::string::npos) ? "" : ToLower(str.substr(dot + 1));
}

/// Check the filename extension (case insensitive, given with or without the dot)
inline bool HaveExt(const std::string& str, const std::string& ext)
{
	return GetExt(str) == ToLower(((ext.size() > 0) && (ext[0] == '.')) ? ext.substr(1) : ext);
}

/// Remove the filename extension (if any)
inline std::string RemoveExt(const std::string& str)
{
	size_t dot = FindExtDot(str);
	return (dot == std::string::npos) ? str : str.substr(0, dot);
}

/// Remove the path (if any)
inline std::string RemovePath(const std::string& str)
{
	size_t sep = str.find_last_of("/\\");
	return (sep == std::string::npos) ? str : str.substr(sep + 1);
}

} // MSX
