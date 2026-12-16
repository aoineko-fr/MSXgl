// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄  ▄▄ ▄  ▄▄▄  ▄ ▄
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██  ██ █ ██   ██▀█
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ▀█▄ ▀█▀  ▀█▄█ ██ █
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// MGV video player (specification format v1.2)
//─────────────────────────────────────────────────────────────────────────────
#pragma once

#include "msxgl.h"

//-----------------------------------------------------------------------------
// CHECK OPTIONS
//-----------------------------------------------------------------------------

// MGLV_HAS_HEADER
#ifndef MGLV_HAS_HEADER
	#warning MGLV_HAS_HEADER is not defined in "msxgl_config.h"! Default value will be used: TRUE
	#define MGLV_HAS_HEADER			TRUE
#endif

// MGLV_USE_DOUBLE_BUFFER
#ifndef MGLV_USE_DOUBLE_BUFFER
	#warning MGLV_USE_DOUBLE_BUFFER is not defined in "msxgl_config.h"! Default value will be used: FALSE
	#define MGLV_USE_DOUBLE_BUFFER	FALSE
#endif

// MGLV_FORMAT_WIDTH
#ifndef MGLV_FORMAT_WIDTH
	#warning MGLV_FORMAT_WIDTH is not defined in "msxgl_config.h"! Default value will be used: 256
	#define MGLV_FORMAT_WIDTH		256
#endif
#if ((MGLV_FORMAT_WIDTH != 256) && (MGLV_FORMAT_WIDTH != 512))
	#error MGLV_FORMAT_WIDTH must be 256 or 512 (the movie width must match the screen width)
#endif

// MGLV_FORMAT_BPP
#ifndef MGLV_FORMAT_BPP
	#warning MGLV_FORMAT_BPP is not defined in "msxgl_config.h"! Default value will be used: 4
	#define MGLV_FORMAT_BPP			4
#endif
#if ((MGLV_FORMAT_BPP != 1) && (MGLV_FORMAT_BPP != 2) && (MGLV_FORMAT_BPP != 4) && (MGLV_FORMAT_BPP != 8))
	#error MGLV_FORMAT_BPP must be 1, 2, 4 or 8
#endif

// MGLV_FORMAT_POS_Y
#ifndef MGLV_FORMAT_POS_Y
	#warning MGLV_FORMAT_POS_Y is not defined in "msxgl_config.h"! Default value will be used: 0
	#define MGLV_FORMAT_POS_Y		0
#endif

#if ((MGLV_USE_DOUBLE_BUFFER) && (MGLV_FORMAT_WIDTH * MGLV_FORMAT_BPP != 1024) && (MGLV_FORMAT_WIDTH * MGLV_FORMAT_BPP != 2048))
	#error MGLV_USE_DOUBLE_BUFFER needs 128 or 256 bytes lines (Screen 5 to 8 bitmap modes)
#endif

//=============================================================================
// DEFINES
//=============================================================================

// Flag values
#define MGLV_VERSION_MASK			0b00001111
#define MGLV_VERSION				1 // File version ID
#define MGLV_SEGMENT_MASK			0b00100000
#define MGLV_SEGMENT_8K				0b00000000
#define MGLV_SEGMENT_16K			0b00100000
#define MGLV_DOUBLE_BUFFER			0b01000000 // Frames are encoded from the frame N-2 (for double buffer playback)
#define MGLV_IMAGE_HEADER			0b10000000

// Image values
#define MGLV_SCR_MODE_MASK			0b00000111
#define MGLV_SCR_MODE_TEXT			0 // Screen 0, width 40 & 80
#define MGLV_SCR_MODE_GM1			1 // Screen 1
#define MGLV_SCR_MODE_GM2			2 // Screen 2 & 4
#define MGLV_SCR_MODE_MC			3 // Screen 3
#define MGLV_SCR_MODE_BITMAP		4 // Screen 5 ~ 8
#define MGLV_SCR_MODE_YAE			5 // Screen 10 (GM7 + YJK + YAE)
#define MGLV_SCR_MODE_YJK			6 // Screen 12 (GM7 + YJK)
#define MGLV_SCR_MODE_7				7
#define MGLV_SCR_WIDTH_MASK			0b00100000
#define MGLV_SCR_WIDTH_256			0b00000000
#define MGLV_SCR_WIDTH_512			0b00100000
#define MGLV_SCR_BPP_MASK			0b11000000
#define MGLV_SCR_BPP_1				0b00000000
#define MGLV_SCR_BPP_2				0b01000000
#define MGLV_SCR_BPP_4				0b10000000
#define MGLV_SCR_BPP_8				0b11000000

// Replay values
#define MGLV_FRAME_SKIP_MASK		0b00001111
#define MGLV_LOOP					0b01000000
#define MGLV_FREQ_MASK				0b10000000
#define MGLV_FREQ_50HZ				0b00000000
#define MGLV_FREQ_60HZ				0b10000000

// Video format values
#define MGLV_LINE_SIZE				(MGLV_FORMAT_WIDTH * MGLV_FORMAT_BPP / 8)	// Size of a line in bytes
#define MGLV_FRAME_START			(MGLV_FORMAT_POS_Y * MGLV_LINE_SIZE)		// VRAM address of the movie's first byte (in a page)
#define MGLV_PAGE_BIT				(MGLV_LINE_SIZE / 64)						// R#14 bit of the page 1 (0x02 for 32 KB pages, 0x04 for 64 KB pages)

// Player flags (g_MGLV_Flag)
#define MGLV_FLAG_READY_BIT			0
#define MGLV_FLAG_READY				(1 << MGLV_FLAG_READY_BIT) // A decoded frame is waiting for the interruption handler (page switch in double buffer and palette)
#define MGLV_FLAG_LOOP_BIT			6
#define MGLV_FLAG_LOOP				(1 << MGLV_FLAG_LOOP_BIT) // Loop at the end of the movie (same bit as the header's MGLV_LOOP)

// MGLV file header
typedef struct MGLV_Header
{
	u8 Sign[3];
	u8 Flag;
	//---------------------------------------- optional
	u8 Image;
	u8 Replay;
	u8 Width;
	u8 Height;
} MGLV_Header;

// Offset		Size	Desc.		Value
// --------------------------------------------------------
// 0x0000		3		Signature	"MGV"
// ........................................................
// 0x0003		1		Flag		7  6  5  4  3  2  1  0
// 									│  │  │     └──┴──┴──┴── File format version (0-15; 1 for format 1.2)
// 									│  │  └───────────────── Segment size (0: 8 KB, 1: 16 KB)
// 									│  └──────────────────── Double buffer (frames encoded from frame N-2)
// 									└─────────────────────── Include video format data (4 bytes)
// ........................................................
// (0x0004)		1		Image		7  6  5  4  3  2  1  0
// 									│  │  │        └──┴──┴── Screen mode (0-7)
// 									│  │  └───────────────── Screen width (0: 256 px, 1: 512 px)
// 									└──┴──────────────────── Bit per pixel (0: 1-bit, 1: 2-bit, 2: 4-bit, 3: 8-bit)
// ........................................................
// (0x0005)		1		Replay		7  6  5  4  3  2  1  0
// 									│  │        └──┴──┴──┴── Frame skip (0-15)
// 									│  └──────────────────── Loop (0: No, 1: Yes)
// 									└─────────────────────── Frequency (0: 50 Hz, 1: 60 Hz)
// ........................................................
// (0x0006)		1		Width		0-255 (0 means 256; x2 for 512 px screen width)
// ........................................................
// (0x0007)		1		Height		1-212 (max 192 on MSX1 and 212 on MSX2)

// MGLV header mode
enum MGLV_HEADER_MODE
{
	MGLV_HEADER_NONE = 0,
	MGLV_HEADER_SHORT,
	MGLV_HEADER_FULL,
};

// MGLV commands (format version 1.2)
enum MGLV_COMAND
{
	MGLV_CMD_SKIP_6B		= 0x00, // 00~3F			Skip n bytes [1:63]
	MGLV_CMD_FILL_6B		= 0x40, // 40~7F xx			Fill n bytes [1:63]
	MGLV_CMD_COPY_6B		= 0x80, // 80~BF xx[]		Copy n bytes [1:63]
	MGLV_CMD_SKIP_8B		= 0xE0, // E0 nn			Skip nn bytes [1:255]
	MGLV_CMD_FILL_8B		= 0xE1, // E1 nn xx			Fill nn bytes [1:255]
	MGLV_CMD_COPY_8B		= 0xE2, // E2 nn xx[]		Copy nn bytes [1:255]
	MGLV_CMD_SKIP_16B		= 0xE4, // E4 nnnn			Skip nnnn bytes [1:65535]
	MGLV_CMD_FILL_16B		= 0xE5, // E5 nnnn xx		Fill nnnn bytes [1:65535]
	MGLV_CMD_COPY_16B		= 0xE6, // E6 nnnn xx[]		Copy nnnn bytes [1:65535]
	MGLV_CMD_SET_PATTERN	= 0xF0, // F0				Set Pattern table (not supported)
	MGLV_CMD_SET_COLOR		= 0xF1, // F1				Set Color table (not supported)
	MGLV_CMD_SET_LAYOUT		= 0xF2, // F2				Set Layout table (not supported)
	MGLV_CMD_EVENT			= 0xF7, // F7 xx			Trigger user event xx [0:EF] (event)
	MGLV_CMD_END_FRAME_PAL	= 0xF8, // F8 pppp[16]		End of frame with full color palette
	MGLV_CMD_END_FRAME_PAL_N = 0xF9, // F9 ii nn pppp[nn]	End of frame with nn colors of the palette from index ii [1:16]
	MGLV_CMD_END_SEGMENT	= 0xFC, // FC				End of segment (event)
	MGLV_CMD_END_LINE		= 0xFD, // FD				End of line (not supported)
	MGLV_CMD_END_FRAME		= 0xFE, // FE				End of frame
	MGLV_CMD_END_VIDEO		= 0xFF, // FF				End of movie (event if looping)
};

// Event callback
// Parameter: event ID
//   - 00~EF: user event (F7 xx command; e.g. a subtitle string ID)
//   - F0~FF: reserved for system events (MGLV_CMD_END_SEGMENT, MGLV_CMD_END_VIDEO)
typedef void (*MGLV_EventCallback)(u8 event);

//=============================================================================
// VARIABLES
//=============================================================================

// Extern data
#if (MGLV_HAS_HEADER)
extern const MGLV_Header* g_MGLV_Header;
#endif
extern const u8* g_MGLV_Start;
extern const u8* g_MGLV_Pointer;
extern MGLV_EventCallback g_MGLV_EventCallback;
extern u8 g_MGLV_Counter;
extern u8 g_MGLV_Timer;
extern u8 g_MGLV_Flag;
#if (MGLV_USE_DOUBLE_BUFFER)
extern u8 g_MGLV_Page14;
#endif

//=============================================================================
// FUNCTIONS
//=============================================================================

// Function: MGLV_Initialize
// Initialize the movie player.
//
// Parameters:
//   cb - Event callback function
inline void MGLV_Initialize(MGLV_EventCallback cb) { g_MGLV_EventCallback = cb; }

// Function: MGLV_SetFrameDuration
// Set frame duration in number of screen refresh.
// Note: Overwritten by MGLV_Play() if the movie has a full header.
//
// Parameters:
//   timer - Duration of a frame
inline void MGLV_SetFrameDuration(u8 timer) { g_MGLV_Timer = timer; }

// Function: MGLV_SetLoop
// Set looping flag.
// Note: Overwritten by MGLV_Play() if the movie has a full header.
//
// Parameters:
//   loop - TRUE if movie should loop when reaching the end
inline void MGLV_SetLoop(bool loop) { if (loop) g_MGLV_Flag |= MGLV_FLAG_LOOP; else g_MGLV_Flag &= ~MGLV_FLAG_LOOP; }

// Function: MGLV_IsLooping
// Get looping flag.
//
// Return:
//   TRUE if the loop flag is set
inline bool MGLV_IsLooping() { return (g_MGLV_Flag & MGLV_FLAG_LOOP) != 0; }

// Function: MGLV_Play
// Start movie playback.
// The video format is set by the MGLV_FORMAT_xxx defines (the format data of the movie header are ignored).
//
// Parameters:
//   addr - Address of the movie data
//
// Returns:
//   TRUE if initialization is successful; FALSE if the header signature or the file format version is wrong (only checked with MGLV_HAS_HEADER)
bool MGLV_Play(const void* addr);

// Function: MGLV_VBlankHandler
// Function to be called in the interruption handler.
// The palette of an end of frame command is applied here, read from the movie data
// (in double buffer mode, with the display page switch).
// The movie data segment must stay mapped while this function is called.
void MGLV_VBlankHandler();

// Function: MGLV_Decode
// Decode a frame of movie (if needed).
// In single buffer mode, the frame is decoded when its display time is reached.
// In double buffer mode, the next frame is decoded in the hidden page as soon as possible.
void MGLV_Decode();

#if (MGLV_HAS_HEADER)

// Function: MGLV_GetHeaderType
// Get the initialized movie's header type.
// Note: MGLV_Play() function must be called first.
//
// Return:
//   Header type MGLV_HEADER_FULL or MGLV_HEADER_SHORT.
inline enum MGLV_HEADER_MODE MGLV_GetHeaderType()
{
	return (g_MGLV_Header->Flag & MGLV_IMAGE_HEADER) ? MGLV_HEADER_FULL : MGLV_HEADER_SHORT;
}

// Function: MGLV_GetVersion
// Get the initialized movie's format version.
// Note: MGLV_Play() function must be called first.
//
// Return:
//   Format version (0-15).
inline u8 MGLV_GetVersion() { return g_MGLV_Header->Flag & MGLV_VERSION_MASK; }

// Function: MGLV_GetSegmentSize
// Get the initialized movie's segment size.
// Note: MGLV_Play() function must be called first.
//
// Return:
//   Segment size in kilo-bytes.
inline u8 MGLV_GetSegmentSize() { return (g_MGLV_Header->Flag & MGLV_SEGMENT_16K) ? 16 : 8; }

// Function: MGLV_IsDoubleBuffer
// Check if the initialized movie is encoded for double buffer playback.
// Note: MGLV_Play() function must be called first.
//
// Return:
//   TRUE if frames are encoded from frame N-2.
inline bool MGLV_IsDoubleBuffer() { return (g_MGLV_Header->Flag & MGLV_DOUBLE_BUFFER) != 0; }

#endif // (MGLV_HAS_HEADER)
