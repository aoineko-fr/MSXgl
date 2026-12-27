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

// MGV_HAS_HEADER
#ifndef MGV_HAS_HEADER
	#warning MGV_HAS_HEADER is not defined in "msxgl_config.h"! Default value will be used: TRUE
	#define MGV_HAS_HEADER			TRUE
#endif

// MGV_USE_DOUBLE_BUFFER
#ifndef MGV_USE_DOUBLE_BUFFER
	#warning MGV_USE_DOUBLE_BUFFER is not defined in "msxgl_config.h"! Default value will be used: FALSE
	#define MGV_USE_DOUBLE_BUFFER	FALSE
#endif

// MGV_FORMAT_WIDTH
#ifndef MGV_FORMAT_WIDTH
	#warning MGV_FORMAT_WIDTH is not defined in "msxgl_config.h"! Default value will be used: 256
	#define MGV_FORMAT_WIDTH		256
#endif
#if ((MGV_FORMAT_WIDTH != 256) && (MGV_FORMAT_WIDTH != 512))
	#error MGV_FORMAT_WIDTH must be 256 or 512 (the video width must match the screen width)
#endif

// MGV_FORMAT_BPP
#ifndef MGV_FORMAT_BPP
	#warning MGV_FORMAT_BPP is not defined in "msxgl_config.h"! Default value will be used: 4
	#define MGV_FORMAT_BPP			4
#endif
#if ((MGV_FORMAT_BPP != 1) && (MGV_FORMAT_BPP != 2) && (MGV_FORMAT_BPP != 4) && (MGV_FORMAT_BPP != 8))
	#error MGV_FORMAT_BPP must be 1, 2, 4 or 8
#endif

// MGV_FORMAT_POS_Y
#ifndef MGV_FORMAT_POS_Y
	#warning MGV_FORMAT_POS_Y is not defined in "msxgl_config.h"! Default value will be used: 0
	#define MGV_FORMAT_POS_Y		0
#endif

#if ((MGV_USE_DOUBLE_BUFFER) && (MGV_FORMAT_WIDTH * MGV_FORMAT_BPP != 1024) && (MGV_FORMAT_WIDTH * MGV_FORMAT_BPP != 2048))
	#error MGV_USE_DOUBLE_BUFFER needs 128 or 256 bytes lines (Screen 5 to 8 bitmap modes)
#endif

//=============================================================================
// DEFINES
//=============================================================================

// Flag values
#define MGV_VERSION_MASK			0b00001111
#define MGV_VERSION					1 // File version ID
#define MGV_SEGMENT_MASK			0b00100000
#define MGV_SEGMENT_8K				0b00000000
#define MGV_SEGMENT_16K				0b00100000
#define MGV_DOUBLE_BUFFER			0b01000000 // Frames are encoded from the frame N-2 (for double buffer playback)
#define MGV_IMAGE_HEADER			0b10000000

// Image values
#define MGV_SCR_MODE_MASK			0b00000111
#define MGV_SCR_MODE_TEXT			0 // Screen 0, width 40 & 80
#define MGV_SCR_MODE_GM1			1 // Screen 1
#define MGV_SCR_MODE_GM2			2 // Screen 2 & 4
#define MGV_SCR_MODE_MC				3 // Screen 3
#define MGV_SCR_MODE_BITMAP			4 // Screen 5 ~ 8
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
#define MGV_FRAME_SKIP_MASK			0b00001111
#define MGV_LOOP					0b01000000
#define MGV_FREQ_MASK				0b10000000
#define MGV_FREQ_50HZ				0b00000000
#define MGV_FREQ_60HZ				0b10000000

// Video format values
#define MGV_LINE_SIZE				(MGV_FORMAT_WIDTH * MGV_FORMAT_BPP / 8)	// Size of a line in bytes
#define MGV_FRAME_START				(MGV_FORMAT_POS_Y * MGV_LINE_SIZE)		// VRAM address of the video's first byte (in a page)
#define MGV_PAGE_BIT				(MGV_LINE_SIZE / 64)					// R#14 bit of the page 1 (0x02 for 32 KB pages, 0x04 for 64 KB pages)

// Player flags (g_MGV_Flag)
#define MGV_FLAG_PLAY_BIT			0
#define MGV_FLAG_PLAY				(1 << MGV_FLAG_PLAY_BIT) // Is the video currently playing?
#define MGV_FLAG_PENDING_BIT		1
#define MGV_FLAG_PENDING			(1 << MGV_FLAG_PENDING_BIT) // A decoded frame is waiting for the interruption handler (page switch in double buffer and palette)
#define MGV_FLAG_LOOP_BIT			6
#define MGV_FLAG_LOOP				(1 << MGV_FLAG_LOOP_BIT) // Does video should loop or not (same bit as the header's MGV_LOOP)

// MGV file header
//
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
typedef struct MGV_Header
{
	u8 Sign[3];
	u8 Flag;
	//---------------------------------------- optional
	u8 Image;
	u8 Replay;
	u8 Width;
	u8 Height;
} MGV_Header;

// MGV header mode
enum MGV_HEADER_MODE
{
	MGV_HEADER_NONE = 0,
	MGV_HEADER_SHORT,
	MGV_HEADER_FULL,
};

// MGV commands (format version 1.2)
enum MGV_COMAND
{
	MGV_CMD_SKIP_6B			= 0x00, // 00~3F			Skip n bytes [1:63]
	MGV_CMD_FILL_6B			= 0x40, // 40~7F xx			Fill n bytes [1:63]
	MGV_CMD_COPY_6B			= 0x80, // 80~BF xx[]		Copy n bytes [1:63]
	MGV_CMD_SKIP_8B			= 0xE0, // E0 nn			Skip nn bytes [1:255]
	MGV_CMD_FILL_8B			= 0xE1, // E1 nn xx			Fill nn bytes [1:255]
	MGV_CMD_COPY_8B			= 0xE2, // E2 nn xx[]		Copy nn bytes [1:255]
	MGV_CMD_SKIP_16B		= 0xE4, // E4 nnnn			Skip nnnn bytes [1:65535]
	MGV_CMD_FILL_16B		= 0xE5, // E5 nnnn xx		Fill nnnn bytes [1:65535]
	MGV_CMD_COPY_16B		= 0xE6, // E6 nnnn xx[]		Copy nnnn bytes [1:65535]
	MGV_CMD_SET_PATTERN		= 0xF0, // F0				Set Pattern table (not supported)
	MGV_CMD_SET_COLOR		= 0xF1, // F1				Set Color table (not supported)
	MGV_CMD_SET_LAYOUT		= 0xF2, // F2				Set Layout table (not supported)
	MGV_CMD_EVENT			= 0xF7, // F7 xx			Trigger user event xx [0:EF] (event)
	MGV_CMD_END_FRAME_PAL	= 0xF8, // F8 pppp[16]		End of frame with full color palette
	MGV_CMD_END_FRAME_PAL_N = 0xF9, // F9 ii nn pppp[nn]	End of frame with nn colors of the palette from index ii [1:16]
	MGV_CMD_END_SEGMENT		= 0xFC, // FC				End of segment (event)
	MGV_CMD_END_LINE		= 0xFD, // FD				End of line (not supported)
	MGV_CMD_END_FRAME		= 0xFE, // FE				End of frame
	MGV_CMD_END_VIDEO		= 0xFF, // FF				End of video (event if looping)
};

// Event callback
// Parameter: event ID
//   - 00~EF: user event (F7 xx command; e.g. a subtitle string ID)
//   - F0~FF: reserved for system events (MGV_CMD_END_SEGMENT, MGV_CMD_END_VIDEO)
typedef void (*MGV_EventCallback)(u8 event);

//=============================================================================
// VARIABLES
//=============================================================================

// Extern data
#if (MGV_HAS_HEADER)
extern const MGV_Header* g_MGV_Header;
#endif
extern const u8* g_MGV_Start;
extern const u8* g_MGV_Pointer;
extern MGV_EventCallback g_MGV_EventCallback;
extern u8 g_MGV_Counter;
extern u8 g_MGV_Timer;
extern u8 g_MGV_Flag;
#if (MGV_USE_DOUBLE_BUFFER)
extern u8 g_MGV_Page14;
#endif

//=============================================================================
// FUNCTIONS
//=============================================================================

// Function: MGV_Initialize
// Initialize the video player.
//
// Parameters:
//   cb - Event callback function
inline void MGV_Initialize(MGV_EventCallback cb) { g_MGV_EventCallback = cb; }

// Function: MGV_Play
// Start video playback.
// The video format is set by the MGV_FORMAT_xxx defines (the format data of the video header are ignored).
//
// Parameters:
//   addr - Address of the video data
//
// Returns:
//   TRUE if initialization is successful; FALSE if the header signature or the file format version is wrong (only checked with MGV_HAS_HEADER)
bool MGV_Play(const void* addr);

// Function: MGV_IsPlaying
// Stop video playback.
//
// Return:
//   FALSE if the video is not playing
inline bool MGV_IsPlaying() { return g_MGV_Flag & MGV_FLAG_PLAY; }

// Function: MGV_Stop
// Stop video playback.
inline void MGV_Stop() { g_MGV_Flag &= ~MGV_FLAG_PLAY; }

// Function: MGV_Reset
// Reset video playback.
//
// Note: To be called from the event callback
inline void MGV_Reset() { g_MGV_Pointer = g_MGV_Start; }

// Function: MGV_Jump
// Jump playback pointer to a given address (must point to a valid opcode). Used for segment switching.
//
// Note: To be called from the event callback
inline void MGV_Jump(const u8* addr) { g_MGV_Pointer = addr; }

// Function: MGV_VBlankHandler
// Function to be called in the interruption handler.
// The palette of an end of frame command is applied here, read from the video data
// (in double buffer mode, with the display page switch).
// The video data segment must stay mapped while this function is called.
void MGV_VBlankHandler();

// Function: MGV_Decode
// Decode a frame of video (if needed).
// In single buffer mode, the frame is decoded when its display time is reached.
// In double buffer mode, the next frame is decoded in the hidden page as soon as possible.
void MGV_Decode();

// Function: MGV_SetFrameDuration
// Set frame duration in number of screen refresh.
// Note: Overwritten by MGV_Play() if the video has a full header.
//
// Parameters:
//   timer - Duration of a frame
inline void MGV_SetFrameDuration(u8 timer) { g_MGV_Timer = timer; }

// Function: MGV_SetLoop
// Set looping flag.
// Note: Overwritten by MGV_Play() if the video has a full header.
//
// Parameters:
//   loop - TRUE if video should loop when reaching the end
inline void MGV_SetLoop(bool loop) { if (loop) g_MGV_Flag |= MGV_FLAG_LOOP; else g_MGV_Flag &= ~MGV_FLAG_LOOP; }

// Function: MGV_IsLooping
// Get looping flag.
//
// Return:
//   FALSE if the loop flag is not set
inline bool MGV_IsLooping() { return g_MGV_Flag & MGV_FLAG_LOOP; }

#if (MGV_HAS_HEADER)

// Function: MGV_GetHeaderType
// Get the initialized video's header type.
// Note: MGV_Play() function must be called first.
//
// Return:
//   Header type MGV_HEADER_FULL or MGV_HEADER_SHORT.
inline enum MGV_HEADER_MODE MGV_GetHeaderType()
{
	return (g_MGV_Header->Flag & MGV_IMAGE_HEADER) ? MGV_HEADER_FULL : MGV_HEADER_SHORT;
}

// Function: MGV_GetVersion
// Get the initialized video's format version.
// Note: MGV_Play() function must be called first.
//
// Return:
//   Format version (0-15).
inline u8 MGV_GetVersion() { return g_MGV_Header->Flag & MGV_VERSION_MASK; }

// Function: MGV_GetSegmentSize
// Get the initialized video's segment size.
// Note: MGV_Play() function must be called first.
//
// Return:
//   Segment size in kilo-bytes.
inline u8 MGV_GetSegmentSize() { return (g_MGV_Header->Flag & MGV_SEGMENT_16K) ? 16 : 8; }

// Function: MGV_IsDoubleBuffer
// Check if the initialized video is encoded for double buffer playback.
// Note: MGV_Play() function must be called first.
//
// Return:
//   TRUE if frames are encoded from frame N-2.
inline bool MGV_IsDoubleBuffer() { return (g_MGV_Header->Flag & MGV_DOUBLE_BUFFER) != 0; }

#endif // (MGV_HAS_HEADER)
