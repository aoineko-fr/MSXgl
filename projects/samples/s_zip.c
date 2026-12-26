// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │   ▄▄▄                ▄▄      
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ▀█▄  ▄▀██ ▄█▄█ ██▀▄ ██  ▄███
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ▄▄█▀ ▀▄██ ██ █ ██▀  ▀█▄ ▀█▄▄
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘                 ▀▀
//  Data un-compressor sample
//─────────────────────────────────────────────────────────────────────────────

//=============================================================================
// INCLUDES
//=============================================================================
#include "msxgl.h"
#include "dos.h"
#include "compress/bitbuster.h"
#include "compress/bitbuster2.h"
#include "compress/lz48.h"
#include "compress/pletter.h"
#include "compress/rlep.h"
#include "compress/rle0.h"
#include "compress/rle4.h"
#include "compress/rle8.h"
#include "compress/zx0.h"

//=============================================================================
// DEFINES
//=============================================================================

// Layout
#define IMAGE_X						(128-8)
#define IMAGE_Y						24
#define IMAGE_W						128
#define IMAGE_H						128
#define MENU_X						(8+4)
#define MENU_Y						(24+8+4)

#define UNPACK_VRAM					0x8000 // Page 1

// Unpacker signatures
typedef void (*UnpackToRAM)(const void*, void*);
typedef void (*UnpackToVRAM)(const void*, COMPRESS_VRAM_PARAM);

// Compress data table
struct Entry
{
	const c8*    Name;
	const u8*    File;
	UnpackToRAM  ToRAM;
	UnpackToVRAM ToVRAM;
};

//=============================================================================
// READ-ONLY DATA
//=============================================================================

// Fonts
#include "font/font_mgl_sample6.h"

// Animation characters
const u8 g_ChrAnim[] = { '|', '\\', '-', '/' };

// Compressor name
const struct Entry g_Compressors[] =
{
	{ "Raw",        "DATA10  BIN", NULL,                   NULL },
	{ "Bitbuster",  "DATA10  PCK", Bitbuster_UnpackToRAM,  Bitbuster_UnpackToVRAM },
	{ "Bitbuster2", "DATA10  BB2", Bitbuster2_UnpackToRAM, Bitbuster2_UnpackToVRAM },
	{ "LZ48",       "DATA10  Z48", LZ48_UnpackToRAM,       LZ48_UnpackToVRAM },
	{ "Pletter",    "DATA10  PL5", Pletter_UnpackToRAM,    Pletter_UnpackToVRAM },
	{ "RLEp",       "DATA10  RLE", RLEp_UnpackToRAM,       RLEp_UnpackToVRAM },
	{ "RLE0",       "DATA10  RL0", RLE0_UnpackToRAM,       RLE0_UnpackToVRAM },
	{ "RLE4",       "DATA10  RL4", RLE4_UnpackToRAM,       RLE4_UnpackToVRAM },
	{ "RLE8",       "DATA10  RL8", RLE8_UnpackToRAM,       RLE8_UnpackToVRAM },
	{ "ZX0",        "DATA10  ZX0", ZX0_UnpackToRAM,        ZX0_UnpackToVRAM },
};

//=============================================================================
// VARIABLES
//=============================================================================

bool g_ToVRAM = TRUE;
u8 g_UnpackBuffer[8*1024];
u8 g_LoadBuffer[8*1024+128];

//=============================================================================
// FUNCTIONS
//=============================================================================

//-----------------------------------------------------------------------------
// Load packed data from disk
u16 Load(const c8* filename, u8* buffer)
{
	FCB file;
	u8 record[128]; // On stack (page 3) to not be affected by MSX-DOS 1 page 1 issue (see DOS_SetTransferAddr)

	// Open File
	Mem_Set(0, &file, sizeof(FCB));
	Mem_Copy(filename, &file.Name, 11);
	DOS_Open(&file);
	
	// Read file and copy content into VRAM
	for (u16 i = 0; i < file.Size; i += 128)
	{
		DOS_SetTransferAddr(record);
		DOS_SequentialRead(&file);
		Mem_Copy(record, buffer, 128);
		buffer += 128;
	}
	DOS_Close(&file);
	return file.Size;
}

//-----------------------------------------------------------------------------
// Unpack data and display result on screen
void Unpack(u8 id)
{
	VDP_SetSpriteUniColor(0, COLOR_LIGHT_RED);

	// Clean
	VDP_CommandHMMV(IMAGE_X, IMAGE_Y, IMAGE_W, IMAGE_H, 0x11);

	// Load and unpack
	const struct Entry* entry = &g_Compressors[id];
	u16 size = Load(entry->File, entry->ToRAM ? g_LoadBuffer : g_UnpackBuffer);
	u16 time = 0;
	u16 ratio = 0;
	if (entry->ToRAM)
	{
		ratio = 100 - (size / 82);
		time = g_JIFFY;
		if (g_ToVRAM)
			entry->ToVRAM(g_LoadBuffer, UNPACK_VRAM, 0);
		else
			entry->ToRAM(g_LoadBuffer, g_UnpackBuffer);
		time = g_JIFFY - time;
	}
	else if (g_ToVRAM) // Raw data
		VDP_WriteVRAM(g_UnpackBuffer, UNPACK_VRAM, 0, sizeof(g_UnpackBuffer));

	// Draw
	if (g_ToVRAM)
	{
		// Unpacked data is linear in page 1 (2 image lines per screen line)
		for (u8 y = 0; y < IMAGE_H; ++y)
			VDP_CommandHMMM((y & 1) * 128, 256 + (y / 2), IMAGE_X, IMAGE_Y + y, IMAGE_W, 1);
	}
	else
	{
		u8* src = g_UnpackBuffer;
		u16 dest = g_ScreenLayoutLow + (IMAGE_X/2) + (IMAGE_Y*128);
		for (u8 y = 0; y < IMAGE_H; ++y)
		{
			VDP_WriteVRAM(src, dest, 0, IMAGE_W/2);
			src += IMAGE_W/2;
			dest += 256/2;
		}
	}

	VDP_CommandHMMV(0, 128 + 8, 128-16, 16, 0x44);
	Print_SetPosition(0, 128+8);
	Print_DrawText("Time:");
	Print_DrawInt(time);
	Print_SetPosition(0, (u8)(128+16));
	Print_DrawText("Ratio:");
	Print_DrawInt(ratio);
	Print_DrawText("%");

	VDP_SetSpriteUniColor(0, COLOR_WHITE);
}

//-----------------------------------------------------------------------------
//
void UpdateDestination()
{
	Print_SetPosition(0, (u8)(128+0));
	Print_DrawText(g_ToVRAM ? "Dest:VRAM" : "Dest:RAM.");
	Print_SetPosition(0, (u8)(212-8));
	Print_DrawText("\x82:Select \x81\x80:Dest \x83:Load");
}

//-----------------------------------------------------------------------------
//
void DisplayPage()
{
	VDP_CommandHMMV(0, 0, 256, 212, 0x44);
	VDP_CommandHMMV(IMAGE_X, IMAGE_Y, IMAGE_W, IMAGE_H, 0x11);

	Print_SetPosition(0, 0);
	Print_DrawText("\x1\x2\x3\x4\x5\x6 COMPRESS SAMPLE");
	Draw_LineH(0, 255, 8+4, 0x0F, 0);
	
	Print_SetPosition(0, 24);
	Print_DrawText("Compressors:");

	for (u8 i = 0; i < numberof(g_Compressors); ++i)
	{
		Print_SetPosition(MENU_X, MENU_Y + (i * 8));
		Print_DrawText(g_Compressors[i].Name);
	}

	Draw_Box(IMAGE_X - 2, IMAGE_Y - 2, (u8)(IMAGE_X + IMAGE_W + 1), (u8)(IMAGE_Y + IMAGE_H + 1), 0x0F, 0);

	Draw_LineH(0, 255, (u8)(212-8-4), 0x0F, 0);

	UpdateDestination();
}

//-----------------------------------------------------------------------------
// Program entry point
void main()
{
	// Init VDP
	VDP_SetMode(VDP_MODE_SCREEN5);
	VDP_SetColor(0x4);

	// Init font
	Print_SetBitmapFont(g_Font_MGL_Sample6);
	
	// Init sprite
	VDP_SetSpriteFlag(VDP_SPRITE_SIZE_8 + VDP_SPRITE_SCALE_1);
	VDP_LoadSpritePattern(g_Font_MGL_Sample6 + 4, 0, g_Font_MGL_Sample6[3] - g_Font_MGL_Sample6[2]);
	VDP_SetSpriteExUniColor(0, 2, MENU_Y - 1, '\x80', COLOR_WHITE);
	VDP_DisableSpritesFrom(1);

	DisplayPage();
	
	u8 compId = 0;
	u8 count = 0;
	u8 prevRow8 = 0xFF;
	while (!Keyboard_IsKeyPressed(KEY_ESC))
	{
		Halt();
		
		VDP_SetSpritePositionY(0, (MENU_Y - 1) + compId * 8);
		
		Print_SetPosition(256-8, 0);
		Print_DrawChar(g_ChrAnim[count++ & 0x03]);

		// Handle input
		u8 row8 = Keyboard_Read(8);
		if (IS_KEY_PRESSED(row8, KEY_UP) && !IS_KEY_PRESSED(prevRow8, KEY_UP))
		{
			if (compId == 0)
				compId = numberof(g_Compressors) - 1;
			else
				compId--;
		}
		else if (IS_KEY_PRESSED(row8, KEY_DOWN) && !IS_KEY_PRESSED(prevRow8, KEY_DOWN))
		{
			if (compId == numberof(g_Compressors) - 1)
				compId = 0;
			else
				compId++;
		}
		if ((IS_KEY_PRESSED(row8, KEY_LEFT) && !IS_KEY_PRESSED(prevRow8, KEY_LEFT)) || (IS_KEY_PRESSED(row8, KEY_RIGHT) && !IS_KEY_PRESSED(prevRow8, KEY_RIGHT)))
		{
			g_ToVRAM = !g_ToVRAM;
			UpdateDestination();

		}
		if (IS_KEY_PRESSED(row8, KEY_SPACE) && !IS_KEY_PRESSED(prevRow8, KEY_SPACE))
		{
			Unpack(compId);
		}

		prevRow8 = row8;	
	}

	BIOS_Exit(0);
}