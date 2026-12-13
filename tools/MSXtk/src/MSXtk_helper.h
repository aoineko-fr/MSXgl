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
#include <stdlib.h>
#include <string>
// MSXtk
#include "MSXtk_types.h"

namespace MSX {

//-----------------------------------------------------------------------------
/// Parse an integer value. Return false if the string is not a valid integer.
/// Supported formats (with an optional '-' or '+' sign):
///  - Decimal: 123
///  - Hexadecimal: 0xFF, $FF, #FF, 0FFh
///  - Binary: 0b1010, 1010b
///  - Optional K, M or G multiplier suffix (1024, 1024², 1024³): 8K, 0x10K, 1M
inline bool ParseInt(const std::string& str, i64& value)
{
	std::string s = str;
	if (s.empty())
		return false;

	// Sign
	bool bNeg = false;
	if ((s[0] == '-') || (s[0] == '+'))
	{
		bNeg = (s[0] == '-');
		s = s.substr(1);
	}
	if (s.empty())
		return false;

	// Multiplier suffix
	i64 mul = 1;
	switch (s.back())
	{
	case 'k': case 'K': mul = 1024; break;
	case 'm': case 'M': mul = 1024 * 1024; break;
	case 'g': case 'G': mul = 1024 * 1024 * 1024; break;
	}
	if (mul != 1)
		s.pop_back();
	if (s.empty())
		return false;

	// Base
	u32 base = 10;
	if ((s.size() > 2) && (s[0] == '0') && ((s[1] == 'x') || (s[1] == 'X'))) // 0xFF
	{
		base = 16;
		s = s.substr(2);
	}
	else if ((s[0] == '$') || (s[0] == '#')) // $FF or #FF
	{
		base = 16;
		s = s.substr(1);
	}
	else if ((s.size() > 1) && ((s.back() == 'h') || (s.back() == 'H'))) // 0FFh
	{
		base = 16;
		s.pop_back();
	}
	else if ((s.size() > 2) && (s[0] == '0') && ((s[1] == 'b') || (s[1] == 'B'))) // 0b1010
	{
		base = 2;
		s = s.substr(2);
	}
	else if ((s.size() > 1) && ((s.back() == 'b') || (s.back() == 'B')) && (s.find_first_not_of("01") == s.size() - 1)) // 1010b
	{
		base = 2;
		s.pop_back();
	}
	if (s.empty())
		return false;

	// Digits
	u64 v = 0;
	for (char c : s)
	{
		u32 d;
		if ((c >= '0') && (c <= '9'))
			d = c - '0';
		else if ((c >= 'a') && (c <= 'f'))
			d = c - 'a' + 10;
		else if ((c >= 'A') && (c <= 'F'))
			d = c - 'A' + 10;
		else
			return false;
		if (d >= base)
			return false;
		v = v * base + d;
		if (v > 0xFFFFFFFFFFull) // Prevent overflow (40 bits are enough for MSX data)
			return false;
	}
	if (v > 0xFFFFFFFFFFull / (u64)mul) // The multiplied value must also fit in 40 bits
		return false;

	value = (bNeg ? -(i64)v : (i64)v) * mul;
	return true;
}

//-----------------------------------------------------------------------------
/// Parse a floating-point value (ex: 1.5, -0.25, 1e-3). Return false if the string is not a valid number.
/// Only decimal notation is accepted: no blank, no hexadecimal float, no inf or nan.
inline bool ParseFloat(const std::string& str, f64& value)
{
	if (str.empty() || (str.find_first_not_of("0123456789+-.eE") != std::string::npos))
		return false;
	c8* end = NULL;
	value = strtod(str.c_str(), &end);
	return (end != NULL) && (*end == 0);
}

} // namespace MSX
