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
		FILE* fp = fopen(file.Filename.c_str(), "rb");
		if (fp == NULL)
		{
			printf("Error: Fail to open file %s\n", file.Filename.c_str());
			return false;
		}
		// ftell returns -1 on error (ex: a directory on Linux) or for a file bigger than 2 GB on Windows
		long size = -1;
		if (fseek(fp, 0, SEEK_END) == 0)
			size = ftell(fp);
		if ((size < 0) || (fseek(fp, 0, SEEK_SET) != 0))
		{
			fclose(fp);
			file.Data.clear();
			printf("Error: Fail to get the size of file %s (not a file or too big)\n", file.Filename.c_str());
			return false;
		}
		file.Data.resize((size_t)size);
		if (fread(file.Data.data(), sizeof(u8), file.Data.size(), fp) != file.Data.size())
		{
			fclose(fp);
			file.Data.clear();
			printf("Error: Fail to read file %s\n", file.Filename.c_str());
			return false;
		}
		fclose(fp);
		return true;
	}

	//----------------------------------------------------------------------------
	/// Write binary file
	static bool Save(FileData& file)
	{
		// Open binary file
		FILE* fp = fopen(file.Filename.c_str(), "wb");
		if (fp == NULL)
		{
			printf("Error: Fail to open output file %s\n", file.Filename.c_str());
			return false;
		}
		// Write data
		if (fwrite(file.Data.data(), sizeof(u8), file.Data.size(), fp) != file.Data.size())
		{
			printf("Error: Fail to write %i bytes to file %s\n", (int)file.Data.size(), file.Filename.c_str());
			fclose(fp);
			return false;
		}
		// Data are flushed on close: a full disk can only be detected here
		if (fclose(fp) != 0)
		{
			printf("Error: Fail to write file %s\n", file.Filename.c_str());
			return false;
		}
		return true;
	}

};

} // namespace MSX
