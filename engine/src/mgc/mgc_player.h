// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │   ▄▄▄                ▄▄      
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ▀█▄  ▄▀██ ▄█▄█ ██▀▄ ██  ▄███
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ▄▄█▀ ▀▄██ ██ █ ██▀  ▀█▄ ▀█▄▄
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘                 ▀▀
//  Program template
//─────────────────────────────────────────────────────────────────────────────
#pragma once

//=============================================================================
// INCLUDES
//=============================================================================
#include "msxgl.h"

//=============================================================================
// DEFINES
//=============================================================================

// Options
#define MGC_MUSIC_PLAYER_NONE		0
#define MGC_MUSIC_PLAYER_LVGM		1
#define MGC_MUSIC_PLAYER_VGM		2
#define MGC_MUSIC_PLAYER_AKG		3
#define MGC_MUSIC_PLAYER_AGM		4
#define MGC_MUSIC_PLAYER_AKY		5
#define MGC_MUSIC_PLAYER_AKY_DARKY	6
#define MGC_MUSIC_PLAYER_AKY_6CH	7
#define MGC_MUSIC_PLAYER_AKY_9CH	8
#define MGC_MUSIC_PLAYER_AKY_12CH	9
#define MGC_MUSIC_PLAYER_NDP		10
#define MGC_MUSIC_PLAYER_PT3		11
#define MGC_MUSIC_PLAYER_TRILO		12
#define MGC_MUSIC_PLAYER_WYZ		13
#define MGC_MUSIC_PLAYER_WYZ2		14

#define MGC_SFX_PLAYER_NONE			0 // No SFX support
#define MGC_SFX_PLAYER_AYFX			1 // ayFX player
#define MGC_SFX_PLAYER_SAME			2 // Same as music player

// Configuration
#define MGC_USE_TILE				TRUE
#define MGC_USE_SPRITE				TRUE
#define MGC_USE_EVENT				TRUE
#define MGC_DATA_BANK				2
#define MGC_DATA_ADDR				(MGC_DATA_BANK << 14)
#define MGC_TASK_MAX				10
#define MGC_MUSIC_PLAYER			MGC_MUSIC_PLAYER_AKY_6CH
#define MGC_SFX_PLAYER				MGC_SFX_PLAYER_SAME

// MGC data compressors
#define MGC_COMPRESS_NONE			0
#define MGC_COMPRESS_RLEp			1
#define MGC_COMPRESS_PLETTER		2
#define MGC_COMPRESS_BITBUSTER		3

// MGC header option flags
#define MGC_OPTION_SEG				0x80 // Segment size (0=8 KB, 1=16 KB)
#define MGC_OPTION_SEG_8K			0x00
#define MGC_OPTION_SEG_16K			0x80
#define MGC_OPTION_FREQ				0x40 // Target frequency (0=60 Hz, 1=50 Hz)
#define MGC_OPTION_FREQ_60HZ		0x00
#define MGC_OPTION_FREQ_50HZ		0x40
#define MGC_OPTION_SKIP				0x20 // Skip is allowed (0=no, 1=yes)
#define MGC_OPTION_LOOP				0x10 // Looping cinematic (0=no, 1=yes)
#define MGC_OPTION_VDP_MASK			0x07 // Target VPD
#define MGC_OPTION_VDP_TMS9918		0x00
#define MGC_OPTION_VDP_V9938		0x01
#define MGC_OPTION_VDP_V9958		0x02
#define MGC_OPTION_VDP_V9968		0x03
#define MGC_OPTION_VDP_V9990		0x04				

// MGC header structure
typedef struct MGC_Header
{
	c8		  Signature[3];
	u8		  Version;
	u8		  Option;
	u8		  AssetNumber;
} MGC_Header;

// MGC asset localisation flags
#define MGC_ASSET_LOC_MASK			0xC0 // Asset location mask (0=Embedded, 1=Absolute, 2=VRAM, 3=Callback)
#define MGC_ASSET_LOC_EMBEDDED		0x00 // Embedded in MGC file
#define MGC_ASSET_LOC_ABSOLUTE		0x40 // Absolute address
#define MGC_ASSET_LOC_VRAM			0x80 // VRAM address
#define MGC_ASSET_LOC_CALLBACK		0xC0 // Callback function
// MGC asset compression flag
#define MGC_ASSET_COMPRESS			0x20 // Asset compression flag
// MGC asset type flags
#define MGC_ASSET_TYPE_MASK			0x0F
#define MGC_ASSET_TYPE_TILE_PAT		0x00 // Tiles pattern
#define MGC_ASSET_TYPE_TILE_COL		0x01 // Tiles color
#define MGC_ASSET_TYPE_TILE_LAY		0x02 // Tiles layout
#define MGC_ASSET_TYPE_SPRT_PAT		0x03 // Sprite pattern
#define MGC_ASSET_TYPE_BMP			0x04 // Bitmap
#define MGC_ASSET_TYPE_PALETTE		0x05 // Movie
#define MGC_ASSET_TYPE_MUSIC		0x08 // Music
#define MGC_ASSET_TYPE_SFX			0x09 // SFX
#define MGC_ASSET_TYPE_MOVIE		0x0A // Movie
#define MGC_ASSET_TYPE_TEXT			0x0C // Plain text
#define MGC_ASSET_TYPE_LOC			0x0D // Localized text

// MGC delta number format
// #define MGC_DELTA(x)				((x) * 16)
// #define MGC_ASSET_SIZE(x, y)		(((u16)(y) << 8) | (u16)(x))

// MGC asset structure
typedef struct MGC_Asset
{
	u8        Flags;
	u8        Segment;
	const u8* Address;
	u16       Size;
} MGC_Asset;

#define MGC_TASK_INVALID			0xFF

enum MGC_TASK
{
	MGC_TASK_SPRITE_MOVE, // Move sprite
	MGC_TASK_PRINT_SEQ, // Print a string character per character
	MGC_TASK_MOVIE_PLAY, // Play a movie
};

// MGC_TASK_SPRITE_MOVE data structure
typedef struct MGC_TaskData_SpriteMove
{
	u8        Sprite;
	u16       X;
	u16       Y;
	i8        DX;
	i8        DY;
} MGC_TaskData_SpriteMove;

// MGC_TASK_PRINT_SEQ data structure
typedef struct MGC_TaskData_PrintSeq
{
	const c8* Text;
	u8        Wait;
} MGC_TaskData_PrintSeq;

// MGC_TASK_MOVIE_PLAY data structure
typedef struct MGC_TaskData_MoviePlay
{
	u16         Segment;
} MGC_TaskData_MoviePlay;

// MGC task structure
typedef struct MGC_Task
{
	u8        Id;
	u8        Timer;
	union
	{
		MGC_TaskData_SpriteMove SpriteMoveData; // 6 bytes
		MGC_TaskData_PrintSeq   PrintSeqData; // 3 bytes
		MGC_TaskData_MoviePlay  MoviePlay; // 2 bytes
	};
	
} MGC_Task;

// MGC system event
enum MGC_EVENT
{
	MGC_EVENT_SYSTEM = 0x80,
	MGC_EVENT_END = 0xFF,
};

// 	MGC opcodes
// SCREEN
#define MGC_OP_SCR_DISABLE			0x00 // -					Disable screen display
#define MGC_OP_SCR_ENABLE			0x01 // -					Enable screen display
#define MGC_OP_SCR_MODE				0x02 // mm					Set screen mode and flags
#define MGC_OP_SCR_CLEAR			0x03 // -					Clear screen (VRAM set to 0)
#define MGC_OP_SCR_COLOR			0x04 // cc					Set screen color

// TILES
#define MGC_OP_TILE_PATTERN			0x10 // aa ii				Load tile pattern from asset aa to Pattern Table at index ii
#define MGC_OP_TILE_PAT_BANK		0x11 // aa ii bb			Load tile pattern from asset aa to Pattern Table at index ii in banks bb
#define MGC_OP_TILE_COLOR			0x12 // aa ii				Load tile color from asset aa to Color Table at index ii
#define MGC_OP_TILE_COLOR_BANK		0x13 // aa ii bb			Load tile color from asset aa to Color Table at index ii in banks bb
#define MGC_OP_TILE_DRAW			0x14 // aa xx yy			Draw tile layout from asset aa at position (xx, yy)
#define MGC_OP_TILE_SET				0x15 // xx yy ii			Put tile ii at position (xx, yy)
#define MGC_OP_TILE_FILL			0x16 // xx yy ww hh ii		Fill tile ii from position (xx, yy) of size (ww, hh)
#define MGC_OP_TILE_CLEAR			0x17 // ii					Fill the whole layout table with the given tile index

// SPRITES
#define MGC_OP_SPRITE_FLAG			0x20 // ff					Set sprite flags
#define MGC_OP_SPRITE_DISABLE		0x21 // -					Disable sprites
#define MGC_OP_SPRITE_ENABLE		0x22 // -					Enable sprites
#define MGC_OP_SPRITE_LOAD			0x23 // aa pp				Load sprite pattern from asset aa to Sprite Pattern Table at index ii
#define MGC_OP_SPRITE_SET			0x24 // ii xx yy pp cc		Set sprite SM1
#define MGC_OP_SPRITE_SET2			0x25 // ii xx yy pp cc		Set sprite SM2
#define MGC_OP_SPRITE_POS			0x26 // ii xx yy			Set sprite position
#define MGC_OP_SPRITE_PAT			0x27 // ii pp				Set sprite pattern
#define MGC_OP_SPRITE_COL			0x28 // ii cc				Set sprite color
#define MGC_OP_SPRITE_HIDE			0x29 // ii					Hide sprite
#define MGC_OP_SPRITE_HIDE_ALL		0x2A // ii					Hide all sprites from the given index
#define MGC_OP_SPRITE_MOVE			0x2E // tt ii xx yy
#define MGC_OP_SPRITE_MOVE_GRP		0x2F // nn tt ii xx yy

// PRINT
#define MGC_OP_PRINT_LOAD			0x30 // aa ii				Load a font (Size.L of asset gize the type of font; 0=tile, 1=bitmap, 2=vram)
#define MGC_OP_PRINT_COLOR			0x31 // fb					Set text color [fg:4|bg:4]
#define MGC_OP_PRINT_FRAME			0x32 // xx yy ww hh			Set text frame (disabled if xx == 0)
#define MGC_OP_PRINT_CLEAR			0x33 // nn					Clear the text frame
#define MGC_OP_PRINT_POS			0x34 // xx yy				Set text cursor position
#define MGC_OP_PRINT_TEXT			0x35 // aa					Print text at the current cursor position
#define MGC_OP_PRINT_LOC			0x36 // ii					Print localized text at the current cursor position
#define MGC_OP_PRINT_TXT_SEQ		0x3E // aa tt				Print text character per character
#define MGC_OP_PRINT_LOC_SEQ		0x3F // ii tt				Print localized text character per character

// BITMAP							4

// PALETTE							5
#define MGC_OP_PAL_SET_FULL			0x50 // aa					Set a full palette (15 or 16 colors according to VDP_USE_PALETTE16)
#define MGC_OP_PAL_SET_PART			0x51 // aa					Set a partial palette (color number and start index are in asset 'size' parameter)
#define MGC_OP_PAL_FADE_BLACK		0x5E // tt
#define MGC_OP_PAL_FADE_WHITE		0x5F // tt

// PAWN								6

// AUDIO							8
#define MGC_OP_MUSIC_PLAY			0x80 // aa					Play the given music
#define MGC_OP_MUSIC_STOP			0x81 // -					Stop current music
#define MGC_OP_SFX_INIT				0x84 // aa					Initialize SFX bank
#define MGC_OP_SFX_PLAY				0x85 // ii					Play the given SFX
#define MGC_OP_SFX_STOP				0x86 // -					Stop current SFX
#define MGC_OP_AUDIO_FADE_IN		0x8E // tt					Fade in sound
#define MGC_OP_AUDIO_FADE_OUT		0x8F // tt					Fade out sound

// MOVIE							10
#define MGC_OP_MOVIE_PLAY			0xA0 // aa					Play the given movie
#define MGC_OP_MOVIE_STOP			0xA1 // -					Stop current movie

// WAIT (4-bit)
#define MGC_OP_WAIT4				0xE0 // -					Wait n+1 cycles (1~16)

// SYSTEM
#define MGC_OP_WAIT8				0xF0 // nn					Wait nn+1 frames (1~256)
#define MGC_OP_WAIT16				0xF1 // nnnn				Wait nnnn+1 frames (1~65536)
#define MGC_OP_WAIT_TASK			0xF2 // nn					Wait for completion of a given tasks id
#define MGC_OP_WAIT_ALL_TASK		0xF3 // -					Wait for all tasks completion
#define MGC_OP_WAIT_EVENT			0xF4 // ee					Wait for a given event
#define MGC_OP_F5					0xF5
#define MGC_OP_F6					0xF6
#define MGC_OP_F7					0xF7
#define MGC_OP_EVENT				0xF8 // ee					Trigger an event
#define MGC_OP_CALL					0xF9 // aaaa				Call a sub-routine
#define MGC_OP_START				0xFA // aaaa				Start parallel task
#define MGC_OP_RETURN				0xFB // -					Return from a sub-routine 
#define MGC_OP_FC					0xFC
#define MGC_OP_FD					0xFD
#define MGC_OP_SEG_END				0xFE // -					End of segment
#define MGC_OP_END					0xFF // -					End of cinamtic

// MGC file structure
#define MGC_DATA(name, nun)			const struct MGC_CineData { MGC_Header Header; const MGC_Asset Assets[nun]; const u8 Data[]; } name

// 
#define MGC_WAIT_4B(x)				(MGC_OP_WAIT4 + ((x) & 0x0F))

// Functions prototype
typedef bool (*MGC_EventCB)(u8); // Trigger or wait for an event
typedef const void* (*MGC_DataCB)(u8); // Request an asset address


//=============================================================================
// READ-ONLY DATA
//=============================================================================

//=============================================================================
// VARIABLES
//=============================================================================

extern u16 g_MGC_Wait;
extern const MGC_Header* g_MGC_Header;
extern const MGC_Asset* g_MGC_Assets;
extern const u8* g_MGC_Pointer;
extern const u8* g_MGC_Return;
extern MGC_EventCB g_MGC_EventCB;
extern MGC_Task g_MGC_Task[MGC_TASK_MAX];

#if (MGC_MUSIC_PLAYER != MGC_MUSIC_PLAYER_NONE)
extern u8 g_MGC_MusicSeg;
#endif

//=============================================================================
// FUNCTIONS
//=============================================================================

// Group: Core

//-----------------------------------------------------------------------------
// Initialize cinematic for playback 
bool MGC_Initialize(const u8* data);

//-----------------------------------------------------------------------------
// Set event callback
inline void MGC_SetEventCallback(MGC_EventCB cb) { g_MGC_EventCB = cb; }

//-----------------------------------------------------------------------------
// Is the cinematic looping
inline bool MGC_IsLooping() { return (g_MGC_Header->Option & MGC_OPTION_LOOP) == MGC_OPTION_LOOP; }

//-----------------------------------------------------------------------------
// Is the cinematic skipable
inline bool MGC_IsSkipable() { return (g_MGC_Header->Option & MGC_OPTION_SKIP) == MGC_OPTION_SKIP; }

//-----------------------------------------------------------------------------
// Update a cinematic frame
void MGC_Update();

//-----------------------------------------------------------------------------
// Handle v-blank interruption
void MGC_InterruptHandler();

// Group: Asset

//-----------------------------------------------------------------------------
// Get asset flag
inline u8 MGC_GetAssetFlag(u8 asset) { return g_MGC_Assets[asset].Flags; }

//-----------------------------------------------------------------------------
// Is asset compressed?
inline bool MGC_IsAssetCompressed(u8 asset) { return g_MGC_Assets[asset].Flags & MGC_ASSET_COMPRESS; }

//-----------------------------------------------------------------------------
// Get asset segment
inline u8 MGC_GetAssetSegment(u8 asset) { return g_MGC_Assets[asset].Segment; }

//-----------------------------------------------------------------------------
// Get asset address according to its localisation flag
const void* MGC_GetAssetAddress(u8 asset);

//-----------------------------------------------------------------------------
// Get asset size
inline u16 MGC_GetAssetSize(u8 asset) { return g_MGC_Assets[asset].Size; }

