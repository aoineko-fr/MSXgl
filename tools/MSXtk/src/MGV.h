// _____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█         │   ▄ ▄  ▄▄▄ ▄▄   ▄▄ ▄
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▀█▀ █▄▀ │  ██▀█ ██   ██   ██ █
// █  █ █  ▀▀  ▄█  █  █  █  █ █ │  ██ █ ▀█▄█ ██▄▄ ▀█▀
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀─────────┘
//─────────────────────────────────────────────────────────────────────────────
// by Guillaume 'Aoineko' Blanchard (aoineko@free.fr)
// available on GitHub (https://github.com/aoineko-fr/MSXgl/tree/main/tools/MSXtk)
// under CC BY-SA free license (https://creativecommons.org/licenses/by-sa/4.0/)
//_____________________________________________________________________________
// MGV video format (version 1.2). Must match engine/src/mgv/mgv_player.h
//_____________________________________________________________________________
#pragma once

// MSXtk
#include "MSXtk.h"

//=============================================================================
// DEFINES
//=============================================================================

// Flag values
#define MGV_VERSION				1 // File format version 1 (format 1.2)
#define MGV_VERSION_MASK			0b00001111
#define MGV_SEGMENT_MASK			0b00100000
#define MGV_SEGMENT_8K				0b00000000
#define MGV_SEGMENT_16K			0b00100000
#define MGV_DOUBLE_BUFFER			0b01000000 // Frames are encoded from the frame N-2 (for double buffer playback)
#define MGV_IMAGE_HEADER			0b10000000

// Image values
#define MGV_SCR_MODE_MASK			0b00000111
#define MGV_SCR_MODE_TEXT			0 // Screen 0, width 40 & 80
#define MGV_SCR_MODE_GM1			1 // Screen 1
#define MGV_SCR_MODE_GM2			2 // Screen 2 & 4
#define MGV_SCR_MODE_MC			3 // Screen 3
#define MGV_SCR_MODE_BITMAP		4 // Screen 5 ~ 8
#define MGV_SCR_MODE_YAE			5 // Screen 10 (GM7 + YJK + YAE)
#define MGV_SCR_MODE_YJK			6 // Screen 12 (GM7 + YJK)
#define MGV_SCR_MODE_7				7
#define MGV_SCR_WIDTH_MASK			0b00100000
#define MGV_SCR_WIDTH_256			0b00000000
#define MGV_SCR_WIDTH_512			0b00100000
#define MGV_SCR_BPP_MASK			0b11000000
#define MGV_SCR_BPP_1				0b00000000
#define MGV_SCR_BPP_2				0b01000000
#define MGV_SCR_BPP_4				0b10000000
#define MGV_SCR_BPP_8				0b11000000

// Replay values
#define MGV_FRAME_SKIP_MASK		0b00001111
#define MGV_LOOP					0b01000000
#define MGV_FREQ_MASK				0b10000000
#define MGV_FREQ_50HZ				0b00000000
#define MGV_FREQ_60HZ				0b10000000

// Encoding default values
#define MGV_SKIP_COUNT_MIN			1 // Minimum number of consecutive unchanged bytes to start a "skip" chunk
#define MGV_FILL_COUNT_MIN			1 // Minimum number of consecutive identical bytes to start a "fill" chunk

// MGV file header
struct MGV_Header
{
	u8 Sign[3];
	u8 Flag;
	//----------------------------------------
	u8 Image;
	u8 Replay;
	u8 Width;
	u8 Height;
};

// MGV header mode
enum MGV_HEADER_MODE: u8
{
	MGV_HEADER_NONE = 0,
	MGV_HEADER_SHORT,
	MGV_HEADER_FULL,
};

// MGV commands (format version 1.2)
enum MGV_COMAND : u8
{
	MGV_CMD_SKIP_6B		= 0x00, // 00~3F			Skip n bytes [1:63]
	MGV_CMD_FILL_6B		= 0x40, // 40~7F xx			Fill n bytes [1:63]
	MGV_CMD_COPY_6B		= 0x80, // 80~BF xx[]		Copy n bytes [1:63]
	MGV_CMD_SKIP_8B		= 0xE0, // E0 nn			Skip nn bytes [1:255]
	MGV_CMD_FILL_8B		= 0xE1, // E1 nn xx			Fill nn bytes [1:255]
	MGV_CMD_COPY_8B		= 0xE2, // E2 nn xx[]		Copy nn bytes [1:255]
	MGV_CMD_SKIP_16B		= 0xE4, // E4 nnnn			Skip nnnn bytes [1:65535]
	MGV_CMD_FILL_16B		= 0xE5, // E5 nnnn xx		Fill nnnn bytes [1:65535]
	MGV_CMD_COPY_16B		= 0xE6, // E6 nnnn xx[]		Copy nnnn bytes [1:65535]
	MGV_CMD_SET_PATTERN	= 0xF0, // F0				Set Pattern table
	MGV_CMD_SET_COLOR		= 0xF1, // F1				Set Color table
	MGV_CMD_SET_LAYOUT		= 0xF2, // F2				Set Layout table
	MGV_CMD_EVENT			= 0xF7, // F7 xx			Trigger user event xx [0:EF] (F0~FF are reserved for system events)
	MGV_CMD_END_FRAME_PAL	= 0xF8, // F8 pppp[16]		End of frame with full color palette
	MGV_CMD_END_FRAME_PAL_N = 0xF9, // F9 ii nn pppp[nn]	End of frame with nn colors of the palette from index ii [1:16]
	MGV_CMD_END_SEGMENT	= 0xFC, // FC				End of segment
	MGV_CMD_END_LINE		= 0xFD, // FD				End of line
	MGV_CMD_END_FRAME		= 0xFE, // FE				End of frame
	MGV_CMD_END_VIDEO		= 0xFF, // FF				End of movie
};

//=============================================================================
// STATIC DATA
//=============================================================================

const u8 MGV_SIGN[3] = { 'M', 'G', 'V' };
