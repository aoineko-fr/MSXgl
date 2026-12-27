// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │   ▄▄▄                ▄▄      
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ▀█▄  ▄▀██ ▄█▄█ ██▀▄ ██  ▄███
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ▄▄█▀ ▀▄██ ██ █ ██▀  ▀█▄ ▀█▄▄
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘                 ▀▀
//  Program template
//─────────────────────────────────────────────────────────────────────────────

//=============================================================================
// INCLUDES
//=============================================================================
#include "msxgl.h"
#include "mgc_player.h"
#include "memory.h"
#include "debug.h"
#include "localize.h"
#include "compress/pletter.h"
#include "arkos/aky_6ch_player.h"
#include "mgv/mgv_player.h"

//=============================================================================
// DEFINES
//=============================================================================

// Functions
typedef bool (*MGC_UpdateFunc)(u8); // Callback default signature

// Update functions template
bool MGC_UpdateScreen(u8 op);
bool MGC_UpdateTile(u8 op);
bool MGC_UpdateSprite(u8 op);
bool MGC_UpdatePrint(u8 op);
bool MGC_UpdateBitmap(u8 op);
bool MGC_UpdatePalette(u8 op);
bool MGC_UpdatePawn(u8 op);
bool MGC_UpdateAudio(u8 op);
bool MGC_UpdateMovie(u8 op);
bool MGC_UpdateWait(u8 op);
bool MGC_UpdateSystem(u8 op);
bool MGC_UpdateDummy(u8 op);

// Helper functions template
bool MGC_RegisterTask();
void MGC_LoadtileBank(u8 asset, u16 destLow, u8 destHigh, u8 bank);
u8 MGC_GetFreeTask();
bool MGC_HasPendingTask(u8 id);
u8 MGC_GetPendingTaskNumber();

void MovieEventCallback(u8 cmd);

//=============================================================================
// READ-ONLY DATA
//=============================================================================

// MGC file signature
const c8 g_MGC_Signature[3] = { 'M', 'G', 'C' };

// MGC update callback table
const MGC_UpdateFunc g_MGC_UpdateCB[16] =
{
	MGC_UpdateScreen,  // 0x - SCREEN
	MGC_UpdateTile,    // 1x - TILE
	MGC_UpdateSprite,  // 2x - SPRITE
	MGC_UpdatePrint,   // 3x - PRINT
	MGC_UpdateBitmap,  // 4x - BITMAP
	MGC_UpdatePalette, // 5x - PALETTE
	MGC_UpdatePawn,    // 6x - PAWN
	MGC_UpdateDummy,   // 7x - 
	MGC_UpdateAudio,   // 8x - AUDIO
	MGC_UpdateDummy,   // 9x - 
	MGC_UpdateMovie,   // Ax - MOVIE
	MGC_UpdateDummy,   // Bx - 
	MGC_UpdateDummy,   // Cx - 
	MGC_UpdateDummy,   // Dx - 
	MGC_UpdateWait,    // Ex - WAIT
	MGC_UpdateSystem,  // Fx - SYSTEM 
};

//=============================================================================
// VARIABLES
//=============================================================================

u16 g_MGC_Wait;
const MGC_Header* g_MGC_Header = NULL;
const MGC_Asset* g_MGC_Assets = NULL;
const u8* g_MGC_Pointer = NULL;
const u8* g_MGC_Return = NULL;
MGC_EventCB g_MGC_EventCB = NULL;
MGC_Task g_MGC_Task[MGC_TASK_MAX];
MGC_Task* g_MGC_CurTask = NULL;

#if (MGC_MUSIC_PLAYER != MGC_MUSIC_PLAYER_NONE)
u8 g_MGC_MusicSeg = 0xFF;
#endif

//=============================================================================
// FUNCTIONS
//=============================================================================

//-----------------------------------------------------------------------------
// Initialize cinematic for playback 
bool MGC_Initialize(const u8* data)
{
	// Check signature
	const u8* ptr = data;
	loop (i, 3)
	{
		if (*ptr++ != g_MGC_Signature[i])
			return FALSE;
	}

	// Initialize replayer
	g_MGC_Header = (const MGC_Header*)data;
	g_MGC_Assets = (const MGC_Asset*)(data + (u16)sizeof(MGC_Header));
	g_MGC_Pointer = data + sizeof(MGC_Header) + g_MGC_Header->AssetNumber * sizeof(MGC_Asset);
	g_MGC_Wait = 0;
	Mem_Set(0, g_MGC_Task, sizeof(MGC_Task) * MGC_TASK_MAX);

	// Initialize movie replayer
	MGV_Initialize(MovieEventCallback);

	return TRUE;
}

//-----------------------------------------------------------------------------
// Handle v-blank interruption
void MGC_InterruptHandler()
{
#if (MGC_MUSIC_PLAYER != MGC_MUSIC_PLAYER_NONE)
	if (g_MGC_MusicSeg != 0xFF)
	{
		u16 seg = GET_BANK_SEGMENT(MGC_DATA_BANK);
		SET_BANK_SEGMENT(MGC_DATA_BANK, g_MGC_MusicSeg);
	
	#if (MGC_MUSIC_PLAYER == MGC_MUSIC_PLAYER_AKY_6CH)
		AKY6ch_Update();
	#endif
	
		SET_BANK_SEGMENT(MGC_DATA_BANK, seg);
	}
#endif

	MGV_VBlankHandler();
}

//-----------------------------------------------------------------------------
// Get asset address according to its localisation flag
const void* MGC_GetAssetAddress(u8 asset)
{
	switch (g_MGC_Assets[asset].Flags & MGC_ASSET_LOC_MASK)
	{
	case MGC_ASSET_LOC_EMBEDDED: // Embedded in MGC file
		return (const void*)((u16)g_MGC_Assets[asset].Address + (u16)(g_MGC_Header));

	case MGC_ASSET_LOC_ABSOLUTE: // Absolute address
	case MGC_ASSET_LOC_VRAM: // VRAM address
		return g_MGC_Assets[asset].Address;

	case MGC_ASSET_LOC_CALLBACK: // Callback function
		//return g_MGC_Assets[asset].Address;
		break;
	}
	return 0x0000;
}

//-----------------------------------------------------------------------------
// Load data to tile bank(s) in VRAM 
void MGC_LoadtileBank(u8 asset, u16 destLow, u8 destHigh, u8 bank)
{
	SET_BANK_SEGMENT(MGC_DATA_BANK, MGC_GetAssetSegment(asset));
	const void* src = MGC_GetAssetAddress(asset);

	if (MGC_IsAssetCompressed(asset))
	{
		if (bank & 0b001)
			Pletter_UnpackToVRAM(src, COMPRESS_VRAM_ARG(destLow, destHigh));
		if (bank & 0b010)
			Pletter_UnpackToVRAM(src, COMPRESS_VRAM_ARG(destLow + 0x0800, destHigh));
		if (bank & 0b100)
			Pletter_UnpackToVRAM(src, COMPRESS_VRAM_ARG(destLow + 0x1000, destHigh));
	}
	else
	{
		u16 size = MGC_GetAssetSize(asset);
		if (bank & 0b001)
			VDP_WriteVRAM((const void*)src, destLow, destHigh, size);
		if (bank & 0b010)
			VDP_WriteVRAM((const void*)src, destLow + 0x0800, destHigh, size);
		if (bank & 0b100)
			VDP_WriteVRAM((const void*)src, destLow + 0x1000, destHigh, size);
	}
}

//-----------------------------------------------------------------------------
// Return the first free task index
u8 MGC_GetFreeTask()
{
	loop (i, MGC_TASK_MAX)
		if (g_MGC_Task[i].Timer == 0)
			return i;
	return MGC_TASK_INVALID;
}

//-----------------------------------------------------------------------------
// Check if a given type of task is pending
bool MGC_HasPendingTask(u8 id)
{
	loop (i, MGC_TASK_MAX)
		if ((g_MGC_Task[i].Timer > 0) && (g_MGC_Task[i].Id == id))
			return TRUE;
	return FALSE;
}

//-----------------------------------------------------------------------------
// Get the number of pending task
u8 MGC_GetPendingTaskNumber()
{
	u8 ret = 0;
	loop (i, MGC_TASK_MAX)
		if (g_MGC_Task[i].Timer > 0)
			ret++;
	return ret;
}

//-----------------------------------------------------------------------------
// Default event callback
void MovieEventCallback(u8 cmd)
{
	switch(cmd)
	{
		case MGV_CMD_END_VIDEO:
		{
			break;			
		}

		case MGV_CMD_END_SEGMENT:
		{
			SET_BANK_SEGMENT(MGC_DATA_BANK, ++g_MGC_CurTask->MoviePlay.Segment);
			MGV_Jump((const u8*)MGC_DATA_ADDR);
			break;
		}
	}
}

//-----------------------------------------------------------------------------
// Update pending tasks
bool MGC_UpdateTask()
{
	bool bContinue = TRUE;
	loop (i, MGC_TASK_MAX)
	{
		g_MGC_CurTask = &g_MGC_Task[i]; 
		if (g_MGC_CurTask->Timer != 0)
		{
			g_MGC_CurTask->Timer--;

			switch (g_MGC_CurTask->Id)
			{
				case MGC_TASK_SPRITE_MOVE:
				{
					g_MGC_CurTask->SpriteMoveData.X += g_MGC_CurTask->SpriteMoveData.DX; 
					g_MGC_CurTask->SpriteMoveData.Y += g_MGC_CurTask->SpriteMoveData.DY;
					VDP_SetSpritePosition(g_MGC_CurTask->SpriteMoveData.Sprite, (u8)(g_MGC_CurTask->SpriteMoveData.X >> 4), (u8)(g_MGC_CurTask->SpriteMoveData.Y >> 4));
					break;
				}

				case MGC_TASK_PRINT_SEQ:
				{
					c8 chr = *g_MGC_CurTask->PrintSeqData.Text;
					if ((g_MGC_CurTask->Timer == 0) && ( chr != 0))
					{
						if (chr == '\n')
							Print_Return();
						else if (chr == '\f')
							g_MGC_CurTask->Timer = *++g_MGC_CurTask->PrintSeqData.Text;
#if (PRINT_SKIP_SPACE)
						else if (chr == ' ')
							Print_Space();
#endif
						else
							Print_DrawChar(chr);
						g_MGC_CurTask->Timer += g_MGC_CurTask->PrintSeqData.Wait;
						g_MGC_CurTask->PrintSeqData.Text++;
					}
					break;
				}

				case MGC_TASK_MOVIE_PLAY:
				{
					MGV_Decode();
					g_MGC_CurTask->Timer = MGV_IsPlaying() ? 1 : 0;
					break;
				}
			}
		}
	}
	return bContinue;
}

//-----------------------------------------------------------------------------
// 0 - Screen operators handler
bool MGC_UpdateScreen(u8 op)
{
	switch (op)
	{
	case MGC_OP_SCR_DISABLE:
		VDP_EnableDisplay(FALSE);
		break;

	case MGC_OP_SCR_ENABLE:
		VDP_EnableDisplay(TRUE);
		break;

	case MGC_OP_SCR_MODE:
		VDP_SetMode(*++g_MGC_Pointer);
		break;

	case MGC_OP_SCR_CLEAR:
		VDP_ClearVRAM();
		break;

	case MGC_OP_SCR_COLOR:
		VDP_SetColor(*++g_MGC_Pointer);
		break;
	}
	g_MGC_Pointer++;
	return TRUE;
}

//-----------------------------------------------------------------------------
// 1 - Tile operators handler
bool MGC_UpdateTile(u8 op)
{
	switch (op)
	{
		case MGC_OP_TILE_PATTERN: // aa ii				Load tile pattern from asset aa to Pattern Table at index ii
		{
			u8 asset = *++g_MGC_Pointer;
			u8 index = *++g_MGC_Pointer;
			MGC_LoadtileBank(asset, g_ScreenPatternLow + (index * 8), g_ScreenPatternHigh, 1);
			break;
		}

		case MGC_OP_TILE_PAT_BANK: // aa ii bb			Load tile pattern from asset aa to Pattern Table at index ii in banks bb
		{
			u8 asset = *++g_MGC_Pointer;
			u8 index = *++g_MGC_Pointer;
			u8 bank = *++g_MGC_Pointer;
			MGC_LoadtileBank(asset, g_ScreenPatternLow + (index * 8), g_ScreenPatternHigh, bank);
			break;
		}

		case MGC_OP_TILE_COLOR: // aa ii				Load tile color from asset aa to Color Table at index ii
		{
			u8 asset = *++g_MGC_Pointer;
			u8 index = *++g_MGC_Pointer;
			MGC_LoadtileBank(asset, g_ScreenColorLow + (index * 8), g_ScreenColorHigh, 1);
			break;
		}

		case MGC_OP_TILE_COLOR_BANK: // aa ii bb			Load tile color from asset aa to Color Table at index ii in banks bb
		{
			u8 asset = *++g_MGC_Pointer;
			u8 index = *++g_MGC_Pointer;
			u8 bank = *++g_MGC_Pointer;
			MGC_LoadtileBank(asset, g_ScreenColorLow + (index * 8), g_ScreenColorHigh, bank);
			break;
		}

		case MGC_OP_TILE_DRAW: // aa xx yy				Draw tile layout from asset aa at position (xx, yy)
		{
			u8 asset = *++g_MGC_Pointer;
			u8 x = *++g_MGC_Pointer;
			u8 y = *++g_MGC_Pointer;
			u8 w = MGC_GetAssetSize(asset) & 0xFF;
			u8 h = MGC_GetAssetSize(asset) >> 8;
			SET_BANK_SEGMENT(MGC_DATA_BANK, MGC_GetAssetSegment(asset));
			const u8* src = MGC_GetAssetAddress(asset);
			u16 dest = g_ScreenLayoutLow + (y * 32) + x;
			loop (j, h)
			{
				VDP_WriteVRAM(src, dest, g_ScreenLayoutHigh, w);
				src += w;
				dest += 32;
			}
			break;
		}

		case MGC_OP_TILE_SET: // xx yy tt			Put tile tt at position (xx, yy)
			break;

		case MGC_OP_TILE_FILL: // xx yy ww hh tt		Fill tile tt from position (xx, yy) of size (ww, hh)
		{
			u8 x = *++g_MGC_Pointer;
			u8 y = *++g_MGC_Pointer;
			u8 w = *++g_MGC_Pointer;
			u8 h = *++g_MGC_Pointer;
			u8 v = *++g_MGC_Pointer;
			u16 dest = g_ScreenLayoutLow + (y * 32) + x;
			loop (j, h)
			{
				VDP_FillVRAM(v, dest, g_ScreenLayoutHigh, w);
				dest += 32;
			}
			break;
		}

		case MGC_OP_TILE_CLEAR: // ii					Fill the whole layout table with the given tile index
			VDP_FillVRAM(*++g_MGC_Pointer, g_ScreenLayoutLow, g_ScreenLayoutHigh, 32 * 24);
			break;
	}
	g_MGC_Pointer++;
	return TRUE;
}

//-----------------------------------------------------------------------------
// 2 - Sprite operators handler
bool MGC_UpdateSprite(u8 op)
{
	switch (op)
	{
	case MGC_OP_SPRITE_FLAG:		// ff					Set sprite flags
		VDP_SetSpriteFlag(*++g_MGC_Pointer);
		break;

	case MGC_OP_SPRITE_DISABLE:		// -					Disable sprites
		VDP_EnableSprite(FALSE);
		break;

	case MGC_OP_SPRITE_ENABLE:		// -					Enable sprites
		VDP_EnableSprite(TRUE);
		break;

	case MGC_OP_SPRITE_LOAD:		// aa pp				Load sprite pattern from asset aa to Sprite Pattern Table at index ii
	{
		u8 asset = *++g_MGC_Pointer;
		u8 pat   = *++g_MGC_Pointer;
		SET_BANK_SEGMENT(MGC_DATA_BANK, MGC_GetAssetSegment(asset));
		if (MGC_IsAssetCompressed(asset))
			Pletter_UnpackToVRAM(MGC_GetAssetAddress(asset), COMPRESS_VRAM_ARG(g_SpritePatternLow + (pat * 8), g_SpritePatternHigh));
		else
			VDP_WriteVRAM(MGC_GetAssetAddress(asset), g_SpritePatternLow + (pat * 8), g_SpritePatternHigh, MGC_GetAssetSize(asset));
			// VDP_WriteVRAM_16K(MGC_GetAssetAddress(asset), g_SpritePatternLow + (pat * 8), MGC_GetAssetSize(asset));
		break;
	}

	case MGC_OP_SPRITE_SET:			// ii xx yy pp cc		Set sprite SM1
	{
		u8 id    = *++g_MGC_Pointer;
		u8 x     = *++g_MGC_Pointer;
		u8 y     = *++g_MGC_Pointer;
		u8 shape = *++g_MGC_Pointer;
		u8 color = *++g_MGC_Pointer;		
		VDP_SetSpriteSM1(id, x, y, shape, color);
		break;
	}

	case MGC_OP_SPRITE_SET2:		// ii xx yy pp cc		Set sprite SM2
	{
		u8 id    = *++g_MGC_Pointer;
		u8 x     = *++g_MGC_Pointer;
		u8 y     = *++g_MGC_Pointer;
		u8 shape = *++g_MGC_Pointer;
		u8 color = *++g_MGC_Pointer;		
		VDP_SetSpriteExUniColor(id, x, y, shape, color);
		break;
	}

	case MGC_OP_SPRITE_POS:			// ii xx yy				Set sprite position
	{
		u8 id = *++g_MGC_Pointer;
		u8 x  = *++g_MGC_Pointer;
		u8 y  = *++g_MGC_Pointer;
		VDP_SetSpritePosition(id, x, y);
		break;
	}

	case MGC_OP_SPRITE_PAT:			// ii pp				Set sprite pattern
	{
		u8 id  = *++g_MGC_Pointer;
		u8 pat = *++g_MGC_Pointer;
		VDP_SetSpritePattern(id, pat);
		break;
	}

	case MGC_OP_SPRITE_COL:			// ii cc				Set sprite color
	{
		u8 id  = *++g_MGC_Pointer;
		u8 col = *++g_MGC_Pointer;
		VDP_SetSpriteColorSM1(id, col);
		break;
	}

	case MGC_OP_SPRITE_HIDE:		// ii					Hide sprite
		VDP_HideSprite(*++g_MGC_Pointer);
		break;

	case MGC_OP_SPRITE_HIDE_ALL:	// ii					Hide all sprites from the given index
		VDP_DisableSpritesFrom(*++g_MGC_Pointer);
		break;

	case MGC_OP_SPRITE_MOVE:		// tt ii xx yy			
	{
		u8 task = MGC_GetFreeTask();
		DEBUG_ASSERT(task == MGC_TASK_INVALID);
		g_MGC_Task[task].Id = MGC_TASK_SPRITE_MOVE;
		g_MGC_Task[task].Timer = *++g_MGC_Pointer;
		u8 sprt = *++g_MGC_Pointer;
		g_MGC_Task[task].SpriteMoveData.Sprite = sprt; 
		g_MGC_Task[task].SpriteMoveData.X = VDP_GetSpritePositionX(sprt) << 4;
		g_MGC_Task[task].SpriteMoveData.Y = VDP_GetSpritePositionY(sprt) << 4;
		g_MGC_Task[task].SpriteMoveData.DX = (i8)*++g_MGC_Pointer; 
		g_MGC_Task[task].SpriteMoveData.DY = (i8)*++g_MGC_Pointer;
		break;
	}	

	case MGC_OP_SPRITE_MOVE_GRP:	// nn tt ii xx yy
	{
		u8 n = *++g_MGC_Pointer;
		u8 t = *++g_MGC_Pointer;
		u8 s = *++g_MGC_Pointer;
		i8 dx = *++g_MGC_Pointer;
		i8 dy = *++g_MGC_Pointer;
		loop (i, n)
		{
			u8 task = MGC_GetFreeTask();
			DEBUG_ASSERT(task == MGC_TASK_INVALID);
			g_MGC_Task[task].Id = MGC_TASK_SPRITE_MOVE;
			g_MGC_Task[task].Timer = t;
			g_MGC_Task[task].SpriteMoveData.Sprite = s; 
			g_MGC_Task[task].SpriteMoveData.X = VDP_GetSpritePositionX(s) << 4;
			g_MGC_Task[task].SpriteMoveData.Y = VDP_GetSpritePositionY(s) << 4;
			g_MGC_Task[task].SpriteMoveData.DX = dx; 
			g_MGC_Task[task].SpriteMoveData.DY = dy;
			s++;
		}
		break;
	}
	}
	g_MGC_Pointer++;
	return TRUE;
}

//-----------------------------------------------------------------------------
// 3 - Print operators handler
bool MGC_UpdatePrint(u8 op)
{
	switch (op)
	{
		case MGC_OP_PRINT_LOAD: // aa ii				Load a font (Size.L of asset gize the type of font; 0=tile, 1=bitmap, 2=vram)
		{
			u8 asset = *++g_MGC_Pointer;
			u8 offset = *++g_MGC_Pointer;
			SET_BANK_SEGMENT(MGC_DATA_BANK, MGC_GetAssetSegment(asset));
			Print_SetTextFont(MGC_GetAssetAddress(asset), offset);
			break;
		}
	
		case MGC_OP_PRINT_COLOR: // cc					Set text color [fg:4|bg:4]
		{
			u8 col = *++g_MGC_Pointer;
			Print_SetColor(col >> 4, col & 0x0F);
			break;
		}

		case MGC_OP_PRINT_FRAME: // xx yy ww hh			Set text frame (disabled if xx == 0)
		{
			u8 x = *++g_MGC_Pointer;
			u8 y = *++g_MGC_Pointer;
			u8 w = *++g_MGC_Pointer;
			u8 h = *++g_MGC_Pointer;
			Print_SetFrame(x, y, w, h);
			break;
		}

		case MGC_OP_PRINT_CLEAR: // vv					Clear the text frame
			Print_ClearFrame(*++g_MGC_Pointer);
			break;

		case MGC_OP_PRINT_POS: // xx yy				Set text cursor position
		{
			u8 x = *++g_MGC_Pointer;
			u8 y = *++g_MGC_Pointer;
			Print_SetPosition(x, y);
			break;
		}

		case MGC_OP_PRINT_TEXT: // aa					Print text at the current cursor position
		{
			u8 asset = *++g_MGC_Pointer;
			SET_BANK_SEGMENT(MGC_DATA_BANK, MGC_GetAssetSegment(asset));
			Print_DrawText(MGC_GetAssetAddress(asset));
			break;
		}

		case MGC_OP_PRINT_LOC: // ii					Print localized text at the current cursor position
		{
			Print_DrawText(Loc_GetText(*++g_MGC_Pointer));
			break;
		}

		case MGC_OP_PRINT_TXT_SEQ: // aa tt				Print text character per character
		{
			u8 task = MGC_GetFreeTask();
			DEBUG_ASSERT(task == MGC_TASK_INVALID);
			g_MGC_Task[task].Id = MGC_TASK_PRINT_SEQ;
			g_MGC_Task[task].Timer = 1;
			g_MGC_Task[task].PrintSeqData.Text = MGC_GetAssetAddress(*++g_MGC_Pointer);
			g_MGC_Task[task].PrintSeqData.Wait = *++g_MGC_Pointer;
			break;
		}

		case MGC_OP_PRINT_LOC_SEQ: // ii tt				Print localized text character per character
		{
			u8 task = MGC_GetFreeTask();
			DEBUG_ASSERT(task == MGC_TASK_INVALID);
			g_MGC_Task[task].Id = MGC_TASK_PRINT_SEQ;
			g_MGC_Task[task].Timer = 1;
			g_MGC_Task[task].PrintSeqData.Text = Loc_GetText(*++g_MGC_Pointer);
			g_MGC_Task[task].PrintSeqData.Wait = *++g_MGC_Pointer;
			break;
		}
	}
	g_MGC_Pointer++;
	return TRUE;
}

//-----------------------------------------------------------------------------
// 4 - Bitmap operators handler
bool MGC_UpdateBitmap(u8 op)
{
	op;
	g_MGC_Pointer++;
	return TRUE;
}

//-----------------------------------------------------------------------------
// 5 - Palette operators handler
bool MGC_UpdatePalette(u8 op)
{
	switch (op)
	{

		case MGC_OP_PAL_SET_FULL: // aa					Set a full palette (15 or 16 colors according to VDP_USE_PALETTE16)
		{
			u8 asset = *++g_MGC_Pointer;
			SET_BANK_SEGMENT(MGC_DATA_BANK, MGC_GetAssetSegment(asset));
			VDP_SetPalette((const u8*)MGC_GetAssetAddress(asset));
			break;
		}

		case MGC_OP_PAL_SET_PART: // aa					Set a partial palette (color number and start index are in asset 'size' parameter)
		{
			break;
		}

		case MGC_OP_PAL_FADE_BLACK: // tt
		{
			break;
		}

		case MGC_OP_PAL_FADE_WHITE: // tt
		{
			break;
		}
	}

	g_MGC_Pointer++;
	return TRUE;
}

//-----------------------------------------------------------------------------
// 6 - Pawn operators handler
bool MGC_UpdatePawn(u8 op)
{
	op;
	g_MGC_Pointer++;
	return TRUE;
}

//-----------------------------------------------------------------------------
// 8 - Audio operators handler
bool MGC_UpdateAudio(u8 op)
{
	switch (op)
	{
		case MGC_OP_MUSIC_PLAY:			// aa					Play the given music
		{
			u8 asset = *++g_MGC_Pointer;
#if (MGC_MUSIC_PLAYER != MGC_MUSIC_PLAYER_NONE)
			SET_BANK_SEGMENT(MGC_DATA_BANK, MGC_GetAssetSegment(asset));
	#if (MGC_MUSIC_PLAYER == MGC_MUSIC_PLAYER_AKY_6CH)
			AKY6ch_Play(MGC_GetAssetAddress(asset));
	#endif
			g_MGC_MusicSeg = (u8)MGC_GetAssetSegment(asset); // Enable interrupt
#endif
			break;
		}

		case MGC_OP_MUSIC_STOP:			// -					Stop current music
#if (MGC_MUSIC_PLAYER != MGC_MUSIC_PLAYER_NONE)
			g_MGC_MusicSeg = 0xFF; // Disable interrupt
#endif
			break;

		case MGC_OP_SFX_INIT:			// aa					Initialize SFX bank
			break;
		case MGC_OP_SFX_PLAY:			// ii					Play the given SFX
			break;
		case MGC_OP_SFX_STOP:			// -					Stop current SFX
			break;
		case MGC_OP_AUDIO_FADE_IN:		// tt					Fade in sound
			break;
		case MGC_OP_AUDIO_FADE_OUT:		// tt					Fade out sound
			break;
	}
	g_MGC_Pointer++;
	return TRUE;
}

//-----------------------------------------------------------------------------
// A - Movie operators handler
bool MGC_UpdateMovie(u8 op)
{
	switch (op)
	{
		case MGC_OP_MOVIE_PLAY:			// aa					Play the given movie
		{
			u8 asset = *++g_MGC_Pointer;
			u8 task = MGC_GetFreeTask();
			DEBUG_ASSERT(task == MGC_TASK_INVALID);
			g_MGC_Task[task].Id = MGC_TASK_MOVIE_PLAY;
			g_MGC_Task[task].Timer = 1;
			g_MGC_Task[task].MoviePlay.Segment = MGC_GetAssetSegment(asset);
			SET_BANK_SEGMENT(MGC_DATA_BANK, MGC_GetAssetSegment(asset));
			MGV_SetFrameDuration(5);
			MGV_Play(MGC_GetAssetAddress(asset));
			MGV_SetLoop(FALSE);
			break;
		}

		case MGC_OP_MOVIE_STOP:			// -					Stop current movie
		{
			MGV_Stop();
			break;
		}
	}
	g_MGC_Pointer++;
	return TRUE;
}

//-----------------------------------------------------------------------------
// E - Wait operators handler
bool MGC_UpdateWait(u8 op)
{
	g_MGC_Wait = (op & 0x0F);
	g_MGC_Pointer++;
	return FALSE;
}

//-----------------------------------------------------------------------------
// F - System operators handler
bool MGC_UpdateSystem(u8 op)
{
	switch (op)
	{
		case MGC_OP_WAIT8:
			g_MGC_Wait += *++g_MGC_Pointer;
			g_MGC_Pointer++;
			return FALSE;

		case MGC_OP_WAIT16:
			g_MGC_Wait += *++g_MGC_Pointer;
			g_MGC_Wait += (*++g_MGC_Pointer << 8);
			g_MGC_Pointer++;
			return FALSE;

		case MGC_OP_WAIT_TASK:
			if (MGC_HasPendingTask(*(g_MGC_Pointer + 1)))
				return FALSE;
			g_MGC_Pointer++;
			break;

		case MGC_OP_WAIT_ALL_TASK:
			if (MGC_GetPendingTaskNumber())
				return FALSE;
			break;

		case MGC_OP_WAIT_EVENT:
			break;

		case MGC_OP_EVENT:
		{
			g_MGC_Pointer++;
			if (g_MGC_EventCB)
				g_MGC_EventCB(*g_MGC_Pointer);
			break;
		}
		
		case MGC_OP_CALL: // aaaa				Call a sub-routine
		{
			g_MGC_Return = g_MGC_Pointer + 3;
			g_MGC_Pointer = (const u8*)(*((const u16*)(g_MGC_Pointer + 1)));
			return TRUE;
		}

		case MGC_OP_START:				// aaaa				Start parallel task
			break;

		case MGC_OP_RETURN:				// -				Return from a sub-routine 
			g_MGC_Pointer = g_MGC_Return;
			g_MGC_Return = NULL;
			return TRUE;

		case MGC_OP_SEG_END:
			break;
		
		case MGC_OP_END:
			if (MGC_IsLooping())
			{
				g_MGC_Pointer = (const u8*)g_MGC_Header + sizeof(MGC_Header) + g_MGC_Header->AssetNumber * sizeof(MGC_Asset);
				g_MGC_Wait = 0;
			}
			return FALSE;
	}
	g_MGC_Pointer++;
	return TRUE;
}

//-----------------------------------------------------------------------------
// Dummy operators handler
bool MGC_UpdateDummy(u8 op)
{
	op;
	g_MGC_Pointer++;
	return TRUE;
}

//-----------------------------------------------------------------------------
// Update a cinematic frame
void MGC_Update()
{
	// Task handling
	if (!MGC_UpdateTask())
		return;

	// Wait timer handling
	if (g_MGC_Wait > 0)
	{
		g_MGC_Wait--;
		return;
	}

	// Parse data
	while (1)
	{
		u8 op = *g_MGC_Pointer;
		if (!g_MGC_UpdateCB[op >> 4](op))
			return;
	}
}