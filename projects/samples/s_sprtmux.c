// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  Sprite Multiplexer sample
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// Sprite multiplexer module sample
//
// 12 balls and a "player" sprite moved with the arrow keys. Two scenes:
// - Row: the balls share the same horizontal lines (the VDP can only display
//   4 of them)
// - Bounce: the balls fly across the screen and bounce on the borders
//
// F1: Toggle the priority rotation
// F2: Pin/unpin the player sprite
// F3: Change scene (Row, Bounce)
// F4: Toggle the CPU profiler: the backdrop color shows which phase is running
//     (magenta: BIOS interrupt handler after the H_TIMI hook, green: SpriteMux_Prepare,
//     red: SpriteMux_Flush, yellow: game update, blue: idle)
// Arrows: Move the player sprite
// ESC: Exit
//─────────────────────────────────────────────────────────────────────────────

//=============================================================================
// INCLUDES
//=============================================================================
#include "msxgl.h"
#include "sprite_mux.h"

//=============================================================================
// DEFINES
//=============================================================================

// VRAM layout (default Graphic 2 layout)
#define VRAM_LAYOUT_TABLE		0x1800
#define VRAM_COLOR_TABLE		0x2000
#define VRAM_PATTERN_TABLE		0x0000
#define VRAM_SPRITE_PATTERN		0x3800
#define VRAM_SPRITE_ATTRIBUTE	0x1B00

// Profiler colors (backdrop)
#define PROFILE_IDLE			COLOR_DARK_BLUE
#define PROFILE_BIOS			COLOR_MAGENTA
#define PROFILE_PREPARE			COLOR_LIGHT_GREEN
#define PROFILE_FLUSH			COLOR_MEDIUM_RED
#define PROFILE_GAME			COLOR_LIGHT_YELLOW

// Color tiles of the profiler legend (patterns out of the font range, in the bottom third of the screen)
#define LEGEND_TILE				0xF0
#define LEGEND_BANK				0x1000 // Offset of the third pattern/color bank (screen rows 16-23)

// Logical sprites
#define PLAYER_ID				0
#define ROW_FIRST				1
#define ROW_NUM					12
#define ROW_Y					95

// Play area (sprite coordinates, 16x16 sprites)
#define AREA_MIN_X				0
#define AREA_MAX_X				240 // 256 - 16
#define AREA_MIN_Y				16
#define AREA_MAX_Y				128 // 144 - 16

// Scenes
enum SCENE
{
	SCENE_ROW = 0,
	SCENE_BOUNCE,
	SCENE_MAX,
};

// Sprite patterns (16x16 mode: 4 pattern indexes per shape)
#define PATTERN_BALL			0
#define PATTERN_PLAYER			4

//=============================================================================
// READ-ONLY DATA
//=============================================================================

// Fonts
#include "font/font_mgl_sample8.h"

// 16x16 ball (quadrants order: top-left, bottom-left, top-right, bottom-right)
const u8 g_SprtBall[32] =
{
	0x07, 0x1F, 0x3F, 0x7F, 0x7F, 0xFF, 0xFF, 0xFF,
	0xFF, 0xFF, 0xFF, 0x7F, 0x7F, 0x3F, 0x1F, 0x07,
	0xE0, 0xF8, 0xFC, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF,
	0xFF, 0xFF, 0xFF, 0xFE, 0xFE, 0xFC, 0xF8, 0xE0,
};

// 16x16 hollow square for the player
const u8 g_SprtPlayer[32] =
{
	0xFF, 0xFF, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0,
	0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xFF, 0xFF,
	0xFF, 0xFF, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
	0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0xFF, 0xFF,
};

// Scene names
const c8* const g_SceneName[SCENE_MAX] = { "Row   ", "Bounce" };

// Initial speed of the balls in the bounce scene
const i8 g_BallSpeed[ROW_NUM][2] =
{
	{  1,  1 }, { -2,  1 }, {  1, -2 }, { -1, -1 },
	{  2,  2 }, { -1,  2 }, {  2, -1 }, { -2, -2 },
	{  1,  2 }, { -2, -1 }, {  2,  1 }, { -1, -2 },
};

// Profiler legend tile pattern (filled square)
const u8 g_LegendTile[8] = { 0x00, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x00 };

// Ball structure
typedef struct Ball
{
	u8 X;
	u8 Y;
	i8 DX;
	i8 DY;
} Ball;

//=============================================================================
// MEMORY DATA
//=============================================================================

u8 g_VBlank = 0;
u8 g_PlayerX = 120;
u8 g_PlayerY = AREA_MAX_Y;
bool g_Pinned = TRUE;
bool g_Profiler = FALSE;
u8 g_Scene = SCENE_ROW;
u8 g_Frame = 0;
Ball g_Ball[ROW_NUM];

//=============================================================================
// FUNCTIONS
//=============================================================================

//-----------------------------------------------------------------------------
// Set the backdrop color to show the running phase (when the profiler is on)
void Profile(u8 color)
{
	if (g_Profiler)
		VDP_SetColor(0x40 | color);
}

//-----------------------------------------------------------------------------
// H_TIMI hook
void VBlankHook()
{
	g_VBlank = 1;
	Profile(PROFILE_BIOS); // The rest of the BIOS interrupt handler runs after this hook
	Poke(M_SCNCNT, 2); // XXX: experiment, keep the BIOS key scan counter from reaching 0 (no keyboard scan by the BIOS)
}

//-----------------------------------------------------------------------------
// Wait for V-Blank period
void WaitVBlank()
{
	while (g_VBlank == 0) {}
	g_VBlank = 0;
}

//-----------------------------------------------------------------------------
// Display current settings
void DisplayStatus()
{
	Print_SetPosition(12, 19);
	Print_DrawText(SpriteMux_IsRotating() ? "Yes" : "No ");
	Print_SetPosition(12, 20);
	Print_DrawText(g_Pinned ? "Yes" : "No ");
	Print_SetPosition(12, 21);
	Print_DrawText(g_SceneName[g_Scene]);
	Print_SetPosition(12, 22);
	Print_DrawText(g_Profiler ? "Yes" : "No ");
}

//-----------------------------------------------------------------------------
// Draw a line of the profiler legend: a tile with the phase color followed by its name
void DrawLegend(u8 y, u8 idx, u8 color, const c8* name)
{
	u8 tile = LEGEND_TILE + idx;
	VDP_WriteVRAM_16K(g_LegendTile, VRAM_PATTERN_TABLE + LEGEND_BANK + tile * 8, 8);
	VDP_FillVRAM_16K((color << 4) | COLOR_BLACK, VRAM_COLOR_TABLE + LEGEND_BANK + tile * 8, 8);
	VDP_Poke_16K(tile, VRAM_LAYOUT_TABLE + y * 32 + 20);
	Print_SetPosition(22, y);
	Print_DrawText(name);
}

//-----------------------------------------------------------------------------
// Initialize the balls of the current scene
void InitScene()
{
	loop(i, ROW_NUM)
	{
		Ball* ball = &g_Ball[i];
		ball->X = 32 + i * 16;
		ball->Y = ROW_Y;
		ball->DX = g_BallSpeed[i][0];
		ball->DY = g_BallSpeed[i][1];
	}
}

//-----------------------------------------------------------------------------
// Move a coordinate and bounce it between low and high limits
u8 MoveAndBounce(u8 pos, i8* speed, u8 low, u8 high)
{
	i16 next = (i16)pos + *speed;
	if (next < low)
	{
		next = low;
		*speed = -*speed;
	}
	else if (next > high)
	{
		next = high;
		*speed = -*speed;
	}
	return (u8)next;
}

//-----------------------------------------------------------------------------
// Update the balls of the current scene
void UpdateScene()
{
	loop(i, ROW_NUM)
	{
		Ball* ball = &g_Ball[i];
		if (g_Scene == SCENE_ROW)
		{
			// Make the row wave a little so balls overlap different lines
			ball->Y = ROW_Y;
			if (((g_Frame >> 3) + i) & 1)
				ball->Y += 2;
		}
		else // if (g_Scene == SCENE_BOUNCE)
		{
			ball->X = MoveAndBounce(ball->X, &ball->DX, AREA_MIN_X, AREA_MAX_X);
			ball->Y = MoveAndBounce(ball->Y, &ball->DY, AREA_MIN_Y, AREA_MAX_Y);
		}
		SpriteMux_SetPosition(ROW_FIRST + i, ball->X, ball->Y);
	}
}

//-----------------------------------------------------------------------------
// Program entry point
void main()
{
	// Setup screen
	VDP_SetMode(VDP_MODE_GRAPHIC2);
	VDP_SetColor(0x44);
	VDP_SetLayoutTable(VRAM_LAYOUT_TABLE);
	VDP_SetColorTable(VRAM_COLOR_TABLE);
	VDP_SetPatternTable(VRAM_PATTERN_TABLE);
	VDP_SetSpritePatternTable(VRAM_SPRITE_PATTERN);
	VDP_SetSpriteAttributeTable(VRAM_SPRITE_ATTRIBUTE);
	VDP_FillVRAM_16K(0, 0x0000, 0x4000); // Clear 16 KB of VRAM
	VDP_SetSpriteFlag(VDP_SPRITE_SIZE_16);

	// Setup print
	Print_SetTextFont(g_Font_MGL_Sample8, 0);
	Print_SetColor(0xF, 0x1);
	Print_SetPosition(0, 0);
	Print_DrawText("SPRITE MULTIPLEXER\n");
	Print_DrawLineH(0, 1, 32);
	Print_DrawLineH(0, 18, 32);
	Print_SetPosition(0, 19);
	Print_DrawText("F1:Rotate\n");
	Print_DrawText("F2:Pinned\n");
	Print_DrawText("F3:Scene\n");
	Print_DrawText("F4:Profiler\n");
	Print_DrawText("Arrows:Move");
	DrawLegend(20, 0, PROFILE_BIOS, "BIOS");
	DrawLegend(21, 1, PROFILE_PREPARE, "Prepare");
	DrawLegend(22, 2, PROFILE_FLUSH, "Flush");
	DrawLegend(23, 3, PROFILE_GAME, "Game");

	// Load sprite patterns
	VDP_LoadSpritePattern(g_SprtBall, PATTERN_BALL, 4);
	VDP_LoadSpritePattern(g_SprtPlayer, PATTERN_PLAYER, 4);

	// Initialize sprites
	SpriteMux_Initialize();
	SpriteMux_SetRotate(TRUE);
	SpriteMux_SetPinned(1);
	SpriteMux_Set(PLAYER_ID, g_PlayerX, g_PlayerY, PATTERN_PLAYER, COLOR_WHITE);
	InitScene();
	loop(i, ROW_NUM)
		SpriteMux_Set(ROW_FIRST + i, g_Ball[i].X, g_Ball[i].Y, PATTERN_BALL, i + 2);
	DisplayStatus();

	BIOS_SetHookCallback(H_TIMI, VBlankHook);
	VDP_EnableVBlank(TRUE);

	u8 prevRow6 = 0xFF;
	u8 prevRow7 = 0xFF;
	bool bContinue = TRUE;
	while (bContinue)
	{
		WaitVBlank();

		// Same as SpriteMux_Update(), split to profile each phase
		Profile(PROFILE_PREPARE);
		SpriteMux_Prepare();
		Profile(PROFILE_FLUSH);
		SpriteMux_Flush();

		Profile(PROFILE_GAME);
		g_Frame++;
		UpdateScene();

		// Handle user input
		u8 row6 = Keyboard_Read(6); // F1, F2, F3
		u8 row7 = Keyboard_Read(7); // F4, ESC
		if (!IS_KEY_PRESSED(prevRow6, KEY_F1) && IS_KEY_PRESSED(row6, KEY_F1))
		{
			SpriteMux_SetRotate(!SpriteMux_IsRotating());
			DisplayStatus();
		}
		if (!IS_KEY_PRESSED(prevRow6, KEY_F2) && IS_KEY_PRESSED(row6, KEY_F2))
		{
			g_Pinned = !g_Pinned;
			SpriteMux_SetPinned(g_Pinned ? 1 : 0);
			DisplayStatus();
		}
		if (!IS_KEY_PRESSED(prevRow6, KEY_F3) && IS_KEY_PRESSED(row6, KEY_F3))
		{
			g_Scene++;
			if (g_Scene >= SCENE_MAX)
				g_Scene = SCENE_ROW;
			InitScene();
			DisplayStatus();
		}
		if (!IS_KEY_PRESSED(prevRow7, KEY_F4) && IS_KEY_PRESSED(row7, KEY_F4))
		{
			g_Profiler = !g_Profiler;
			VDP_SetColor(0x40 | PROFILE_IDLE);
			DisplayStatus();
		}
		prevRow6 = row6;
		prevRow7 = row7;

		if (IS_KEY_PRESSED(row7, KEY_ESC))
			bContinue = FALSE;

		u8 row8 = Keyboard_Read(8);
		if (IS_KEY_PRESSED(row8, KEY_RIGHT) && (g_PlayerX < AREA_MAX_X))
			g_PlayerX++;
		if (IS_KEY_PRESSED(row8, KEY_LEFT) && (g_PlayerX > AREA_MIN_X))
			g_PlayerX--;
		if (IS_KEY_PRESSED(row8, KEY_DOWN) && (g_PlayerY < AREA_MAX_Y))
			g_PlayerY++;
		if (IS_KEY_PRESSED(row8, KEY_UP) && (g_PlayerY > AREA_MIN_Y))
			g_PlayerY--;
		SpriteMux_SetPosition(PLAYER_ID, g_PlayerX, g_PlayerY);

		Profile(PROFILE_IDLE);
	}

	BIOS_ClearHook(H_TIMI);
	BIOS_Exit(0);
}
