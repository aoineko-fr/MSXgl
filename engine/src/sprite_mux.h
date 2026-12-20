// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  Sprite Multiplexer
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// Sprite multiplexer module
//
// The TMS9918 (and Sprite Mode 1 of later VDPs) can only display 4 sprites on
// the same horizontal line: the 5th one (and all the following ones) are not
// drawn on that line. The sprite with the lowest index has the highest
// priority.
//
// This module keeps a shadow copy of the sprite attribute table in RAM. The
// game writes its sprites into the shadow table (using logical indexes) and,
// once per frame, the module uploads the table to VRAM with a different
// priority order. Sprites that would be hidden by the 4-per-line limit are then
// displayed on alternate frames (flickering) instead of disappearing.
//
// Features:
// - The priority order rotates every frame, so the sprites over the 4-per-line
//   limit take turns instead of always disappearing (see <SpriteMux_SetRotate>)
// - "Pinned" sprites that are never multiplexed (ex: the player character)
// - No reordering in RAM: a rotated table is made of 2 contiguous parts of the
//   shadow table (3 with pinned sprites), so it is uploaded directly from the
//   shadow table with up to 3 VRAM writes
// - Hidden sprites are kept out of the screen (Y=213): they don't count in the
//   4-per-line limit and the rotation only stops on visible sprites, so each
//   visible sprite keeps a fair share of the frames
// - Only the logical sprites in use are handled: the number of sprites in use is
//   tracked by the API (see <SpriteMux_GetCount>), nothing to configure
//
// Note: changing the priority order also changes which sprite is drawn on top
// when two sprites overlap. Sprites that are layered on purpose (ex: a
// multi-color character made of several sprites) should be pinned.
//
// Requirements:
// - The VDP must use Sprite Mode 1 (4 bytes per sprite attribute) with its
//   sprite pattern and attribute tables configured by the application.
// - VDP_USE_SPRITE must be enabled and the "sprite_mux" module must be
//   compiled and linked (add it to the project's LibModules list).
//─────────────────────────────────────────────────────────────────────────────
#pragma once

//=============================================================================
// INCLUDES
//=============================================================================

#include "msxgl.h"

//=============================================================================
// OPTIONS VALIDATION
//=============================================================================

#if (!VDP_USE_SPRITE)
	#error The sprite multiplexer module needs VDP_USE_SPRITE to be TRUE
#endif

// SPRITEMUX_MAX
#ifndef SPRITEMUX_MAX
	#warning SPRITEMUX_MAX is not defined in "msxgl_config.h"! Default value will be used: 32
	#define SPRITEMUX_MAX				32
#endif
#if (SPRITEMUX_MAX < 1)
	#error SPRITEMUX_MAX must be greater or equal to 1
#endif
#if (SPRITEMUX_MAX > 32)
	#error SPRITEMUX_MAX must be lower or equal to 32 (number of hardware sprites)
#endif

// SPRITEMUX_ROTATE_STEP
#ifndef SPRITEMUX_ROTATE_STEP
	#warning SPRITEMUX_ROTATE_STEP is not defined in "msxgl_config.h"! Default value will be used: 1
	#define SPRITEMUX_ROTATE_STEP		1
#endif

//=============================================================================
// DEFINES
//=============================================================================

// Y coordinate used to flag a shadow sprite as not used (out of the screen, so it doesn't count in the 4-per-line limit)
#define SPRITEMUX_HIDDEN				VDP_SPRITE_HIDE

// Shadow sprite attribute table (logical order).
// Private: use the API to access it. Code writing it directly must use <SpriteMux_GetSprite> to get the sprite address (so the sprite is counted in <g_SpriteMux_Count>).
extern VDP_Sprite g_SpriteMux_Table[SPRITEMUX_MAX];

// Number of logical sprites in use: all the sprites from this index are hidden.
// Upper bound updated by the functions that can make a sprite visible; only reset by <SpriteMux_HideAll> (hiding a sprite doesn't decrease it).
extern u8 g_SpriteMux_Count;

// Does the priority order rotate every frame?
extern bool g_SpriteMux_Rotate;

// Number of pinned sprites
extern u8 g_SpriteMux_Pinned;

// Is the multiplexer the owner of the hardware sprite attribute table?
extern bool g_SpriteMux_Enabled;

//=============================================================================
// FUNCTIONS
//=============================================================================

// Function: SpriteMux_Initialize
// Initialize the sprite multiplexer: all sprites are hidden, the multiplexer is enabled, the priority order rotates and no sprite is pinned.
void SpriteMux_Initialize();

// Function: SpriteMux_SetEnable
// Give or take back the ownership of the hardware sprite attribute table.
//
// While enabled, <SpriteMux_Update> overwrites the whole attribute table every frame:
// sprites written directly to VRAM (ex: with <VDP_SetSpriteSM1>) are lost.
// When disabled, <SpriteMux_Update> does nothing and all hardware sprites are hidden,
// so code writing sprites directly to VRAM (ex: cutscenes, menus) starts from a clean table
// (the end-of-list marker written by the multiplexer after the last managed sprite would otherwise disable some of its sprites).
// The logical sprites are kept and displayed again when the multiplexer is enabled back.
//
// Parameters:
//   enable - TRUE to let the multiplexer own the attribute table
void SpriteMux_SetEnable(bool enable);

// Function: SpriteMux_IsEnabled
// Check if the multiplexer owns the hardware sprite attribute table.
//
// Return:
//   TRUE if enabled
inline bool SpriteMux_IsEnabled() { return g_SpriteMux_Enabled; }

// Function: SpriteMux_HideAll
// Hide all the logical sprites and reset the number of sprites in use (see <SpriteMux_GetCount>).
void SpriteMux_HideAll();

// Function: SpriteMux_SetRotate
// Enable or disable the rotation of the priority order.
//
// When enabled, the first non-pinned sprite in priority changes every frame (by <SPRITEMUX_ROTATE_STEP>):
// with N sprites on the same line, each one is displayed 4/N of the frames (flickering) instead of some of them never being displayed
// (with P pinned sprites on that line, each non-pinned one is displayed (4-P)/(N-P) of the frames).
// When disabled, sprites keep their logical order: priorities (and so overlaps) are stable, but sprites over the 4-per-line limit disappear.
// Hidden sprites are skipped in both cases.
//
// Parameters:
//   enable - TRUE to rotate the priority order every frame
inline void SpriteMux_SetRotate(bool enable) { g_SpriteMux_Rotate = enable; }

// Function: SpriteMux_IsRotating
// Check if the priority order rotates every frame.
//
// Return:
//   TRUE if rotating
inline bool SpriteMux_IsRotating() { return g_SpriteMux_Rotate; }

// Function: SpriteMux_SetPinned
// Set the number of pinned sprites.
// Pinned sprites are the first logical sprites [0:num-1]: they always get the highest priorities (in their logical order) and are never multiplexed.
//
// Parameters:
//   num - Number of pinned sprites (should be lower than 4 to let other sprites a chance to be displayed on the same lines)
inline void SpriteMux_SetPinned(u8 num) { g_SpriteMux_Pinned = num; }

// Function: SpriteMux_Use
// Add a logical sprite to the sprites in use (internal: called by the functions that can make a sprite visible).
//
// Parameters:
//   id - Logical sprite index [0:SPRITEMUX_MAX-1]
inline void SpriteMux_Use(u8 id) { if (id >= g_SpriteMux_Count) g_SpriteMux_Count = id + 1; }

// Function: SpriteMux_GetCount
// Get the number of logical sprites in use: the multiplexer only handles the sprites [0:count-1].
// It's the highest index used since the last <SpriteMux_HideAll> plus one, so logical indexes should be allocated from 0 without big gaps.
//
// Return:
//   Number of logical sprites in use
inline u8 SpriteMux_GetCount() { return g_SpriteMux_Count; }

// Function: SpriteMux_Set
// Set all the attributes of a logical sprite.
//
// Parameters:
//   id      - Logical sprite index [0:SPRITEMUX_MAX-1]
//   x       - X screen coordinate
//   y       - Y screen coordinate (must not be 208: in Sprite Mode 1 it's the end-of-list marker that would disable all the sprites uploaded after it)
//   pattern - Sprite pattern index (in 16x16 mode, only multiple of 4 can be used)
//   color   - Sprite color (LSB 4-bits) + optional EC flag (VDP_SPRITE_EC)
void SpriteMux_Set(u8 id, u8 x, u8 y, u8 pattern, u8 color);

// Function: SpriteMux_SetPosition
// Set the position of a logical sprite.
//
// Parameters:
//   id - Logical sprite index [0:SPRITEMUX_MAX-1]
//   x  - X screen coordinate
//   y  - Y screen coordinate (must not be 208, see <SpriteMux_Set>)
inline void SpriteMux_SetPosition(u8 id, u8 x, u8 y) { SpriteMux_Use(id); g_SpriteMux_Table[id].X = x; g_SpriteMux_Table[id].Y = y; }

// Function: SpriteMux_SetPattern
// Set the pattern of a logical sprite.
//
// Parameters:
//   id      - Logical sprite index [0:SPRITEMUX_MAX-1]
//   pattern - Sprite pattern index (in 16x16 mode, only multiple of 4 can be used)
inline void SpriteMux_SetPattern(u8 id, u8 pattern) { g_SpriteMux_Table[id].Pattern = pattern; }

// Function: SpriteMux_SetColor
// Set the color of a logical sprite.
//
// Parameters:
//   id    - Logical sprite index [0:SPRITEMUX_MAX-1]
//   color - Sprite color (LSB 4-bits) + optional EC flag (VDP_SPRITE_EC)
inline void SpriteMux_SetColor(u8 id, u8 color) { g_SpriteMux_Table[id].Color = color; }

// Function: SpriteMux_Hide
// Hide a logical sprite: it is moved out of the screen and skipped by the priority rotation.
//
// Parameters:
//   id - Logical sprite index [0:SPRITEMUX_MAX-1]
inline void SpriteMux_Hide(u8 id) { g_SpriteMux_Table[id].Y = SPRITEMUX_HIDDEN; }

// Function: SpriteMux_IsVisible
// Check if a logical sprite is used (not hidden).
//
// Parameters:
//   id - Logical sprite index [0:SPRITEMUX_MAX-1]
//
// Return:
//   FALSE if the sprite is hidden
inline bool SpriteMux_IsVisible(u8 id) { return g_SpriteMux_Table[id].Y != SPRITEMUX_HIDDEN; }

// Function: SpriteMux_GetSprite
// Get direct access to a logical sprite attributes (the sprite is added to the sprites in use).
//
// Parameters:
//   id - Logical sprite index [0:SPRITEMUX_MAX-1]
//
// Return:
//   Pointer to the sprite attributes in the shadow table
inline VDP_Sprite* SpriteMux_GetSprite(u8 id) { SpriteMux_Use(id); return &g_SpriteMux_Table[id]; }

// Function: SpriteMux_Prepare
// Choose the priority order of the current frame: advance the rotation to the next visible non-pinned sprite.
// Only a few operations: nothing is copied (see <SpriteMux_Flush>).
void SpriteMux_Prepare();

// Function: SpriteMux_Flush
// Upload the shadow table to VRAM in the priority order chosen by <SpriteMux_Prepare>:
// pinned sprites, then the non-pinned sprites from the first one in priority to the end of the table, then the remaining ones (up to 3 VRAM writes).
// All the sprites in use are uploaded every frame (hidden ones included), followed by the end-of-list marker (see <SpriteMux_GetCount>).
// Should be called during V-Blank. Does nothing while the multiplexer is disabled (see <SpriteMux_SetEnable>).
void SpriteMux_Flush();

// Function: SpriteMux_Update
// Choose the priority order of the current frame and upload the table to VRAM (<SpriteMux_Prepare> + <SpriteMux_Flush>).
// Should be called once per frame during V-Blank. Does nothing while the multiplexer is disabled (see <SpriteMux_SetEnable>).
// Can be called automatically by the game state module (see GAME_USE_SPRITEMUX option).
void SpriteMux_Update();
