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

// MSX Tool Kit
#include "MSXtk_string.h"

namespace MSX {

/// File structure
struct FileData
{
	std::string		Filename;
	FILE*			Interface = nullptr;
	u32				Size = 0;
	std::vector<u8>	Data;

	FileData() {}
	FileData(std::string fn) : Filename(fn) {}
};

class File
{
public:

	//----------------------------------------------------------------------------
	/// Check of file exists
	static bool Exists(const std::string& filename)
	{
		FILE* file = fopen(filename.c_str(), "rb");
		if (file == nullptr)
		{
			return false;
		}
		fclose(file);
		return true;
	}

	//----------------------------------------------------------------------------
	/// Read binary file
	static bool Load(FileData& file)
	{
		file.Interface = fopen(file.Filename.c_str(), "rb");
		if (file.Interface == NULL)
		{
			printf("Error: Fail to open file %s\n", file.Filename.c_str());
			return false;
		}
		fseek(file.Interface, 0, SEEK_END);
		file.Size = ftell(file.Interface);
		file.Data.resize(file.Size);
		fseek(file.Interface, 0, SEEK_SET);
		if (fread(file.Data.data(), sizeof(u8), file.Size, file.Interface) != file.Size)
		{
			fclose(file.Interface);
			file.Data.resize(0);
			printf("Error: Fail to read file %s\n", file.Filename.c_str());
			return false;
		}
		fclose(file.Interface);
		return true;
	}

	//----------------------------------------------------------------------------
	/// Write binary file
	static bool Save(FileData& file)
	{
		// Open binary file
		file.Interface = fopen(file.Filename.c_str(), "wb");
		if (file.Interface == NULL)
		{
			printf("Error: Fail to open output file %s\n", file.Filename.c_str());
			return false;
		}
		// Write data
		if (fwrite(file.Data.data(), sizeof(u8), file.Data.size(), file.Interface) != file.Data.size())
		{
			printf("Error: Fail to write %i bytes to file %s\n", (int)file.Data.size(), file.Filename.c_str());
			fclose(file.Interface);
			return false;
		}
		fclose(file.Interface);
		return true;
	}

};

} // namespace MSX
