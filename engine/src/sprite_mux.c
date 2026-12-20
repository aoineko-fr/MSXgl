// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  Sprite Multiplexer
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// Sprite multiplexer module
//─────────────────────────────────────────────────────────────────────────────
#include "sprite_mux.h"

//=============================================================================
// MEMORY DATA
//=============================================================================

// Shadow sprite attribute table (logical order)
VDP_Sprite g_SpriteMux_Table[SPRITEMUX_MAX];

// Number of logical sprites in use (upper bound)
u8 g_SpriteMux_Count;

// Does the priority order rotate every frame?
bool g_SpriteMux_Rotate;

// Number of pinned sprites
u8 g_SpriteMux_Pinned;

// Size in bytes of the pinned sprites attributes for the current frame
static u8 g_SpriteMux_PinnedSize;

// Size in bytes of the sprites in use for the current frame
static u8 g_SpriteMux_UsedSize;

// First non-pinned sprite in priority for the current frame (rotation head)
static const VDP_Sprite* g_SpriteMux_Head;

// Is the multiplexer the owner of the hardware sprite attribute table?
bool g_SpriteMux_Enabled;

//=============================================================================
// FUNCTIONS
//=============================================================================

//-----------------------------------------------------------------------------
// Initialize the sprite multiplexer
void SpriteMux_Initialize()
{
	SpriteMux_HideAll();
	g_SpriteMux_Enabled = TRUE;
	g_SpriteMux_Rotate = TRUE;
	g_SpriteMux_Pinned = 0;
	g_SpriteMux_PinnedSize = 0;
	g_SpriteMux_UsedSize = 0;
	g_SpriteMux_Head = g_SpriteMux_Table;
}

//-----------------------------------------------------------------------------
// Hide all the logical sprites
void SpriteMux_HideAll()
{
	loop(i, SPRITEMUX_MAX)
		g_SpriteMux_Table[i].Y = SPRITEMUX_HIDDEN;
	g_SpriteMux_Count = 0;
}

//-----------------------------------------------------------------------------
// Give or take back the ownership of the hardware sprite attribute table
void SpriteMux_SetEnable(bool enable)
{
	g_SpriteMux_Enabled = enable;
	if (!enable)
		VDP_HideAllSprites(); // Leave a clean table (no end-of-list marker) for code writing sprites directly to VRAM
}

//-----------------------------------------------------------------------------
// Set all the attributes of a logical sprite
void SpriteMux_Set(u8 id, u8 x, u8 y, u8 pattern, u8 color)
{
	VDP_Sprite* sprt = SpriteMux_GetSprite(id);
	sprt->Y = y;
	sprt->X = x;
	sprt->Pattern = pattern;
	sprt->Color = color;
}

//-----------------------------------------------------------------------------
// Choose the priority order of the current frame
void SpriteMux_Prepare()
{
	// Only the sprites in use are handled (all the following ones are hidden)
	u8 count = g_SpriteMux_Count;
	g_SpriteMux_UsedSize = count * 4;
	const VDP_Sprite* end = &g_SpriteMux_Table[count];

	// Pinned sprites always get the highest priorities
	u8 pinned = g_SpriteMux_Pinned;
	if (pinned > count)
		pinned = count;
	g_SpriteMux_PinnedSize = pinned * 4;
	const VDP_Sprite* base = &g_SpriteMux_Table[pinned];

	const VDP_Sprite* head = g_SpriteMux_Head;
	if (!g_SpriteMux_Rotate || (base == end))
	{
		// Logical order when the rotation is disabled (or when all the sprites are pinned)
		head = base;
	}
	else
	{
		// The number of pinned sprites and of sprites in use can change from a frame to another
		if ((head < base) || (head >= end))
			head = base;

		// Move the head to the next visible sprite.
		// Hidden sprites are skipped so the visible ones get the same share of frames whatever the gaps between their indexes
		const VDP_Sprite* start = head;
		loop(step, SPRITEMUX_ROTATE_STEP)
		{
			do
			{
				if (++head == end)
					head = base;
			}
			while ((head->Y == SPRITEMUX_HIDDEN) && (head != start));
		}
	}
	g_SpriteMux_Head = head;
}

//-----------------------------------------------------------------------------
// Upload the shadow table to VRAM in the priority order of the current frame
void SpriteMux_Flush()
{
	if (!g_SpriteMux_Enabled)
		return;

	u16 dst = g_SpriteAttributeLow;
	const u8* head = (const u8*)g_SpriteMux_Head;
	const u8* base = (const u8*)g_SpriteMux_Table + g_SpriteMux_PinnedSize;

	// 1. Pinned sprites (logical order)
	u8 size = g_SpriteMux_PinnedSize;
	if (size)
	{
		VDP_WriteVRAM((const u8*)g_SpriteMux_Table, dst, g_SpriteAttributeHigh, size);
		dst += size;
	}

	// 2. Non-pinned sprites, from the head to the last sprite in use
	size = (u8)((const u8*)g_SpriteMux_Table + g_SpriteMux_UsedSize - head);
	if (size)
	{
		VDP_WriteVRAM(head, dst, g_SpriteAttributeHigh, size);
		dst += size;
	}

	// 3. Non-pinned sprites before the head
	size = (u8)(head - base);
	if (size)
		VDP_WriteVRAM(base, dst, g_SpriteAttributeHigh, size);

	// Close the list so the VDP ignores the hardware sprites after the ones in use
	if (g_SpriteMux_UsedSize < 32 * 4)
		VDP_Poke(VDP_SPRITE_DISABLE_SM1, g_SpriteAttributeLow + g_SpriteMux_UsedSize, g_SpriteAttributeHigh);
}

//-----------------------------------------------------------------------------
// Choose the priority order of the current frame and upload the shadow table to VRAM
void SpriteMux_Update()
{
	if (!g_SpriteMux_Enabled)
		return;
	SpriteMux_Prepare();
	SpriteMux_Flush();
}
