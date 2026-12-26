// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
#pragma once

//=============================================================================
// INCLUDES
//=============================================================================

#include "core.h"
#include "compress/unpack.h"

//=============================================================================
// RLEp
//=============================================================================
#if (COMPRESS_USE_RLEP)

//-----------------------------------------------------------------------------
// RLEp Chunk Header
//-----------------------------------------------------------------------------
//	7	6	5	4	3	2	1	0
//	T1	T0	C5	C4	C3	C2	C1	C0
//	│	│	└───┴───┴───┴───┴───┴── Count-1 (0-63), or mask for type 2
//	└───┴────────────────────────── Type (0-3).
//									0: Count x default value (0 if COMPRESS_USE_RLEP_DEFAULT is FALSE).
//									1: Count x a given byte (provided after the header).
//									2: 6 bytes from 2 values V0 and V1 (provided after the header).
//									   From bit 5 to bit 0, each mask bit selects V0 (0) or V1 (1).
//									3: Count uncompressed bytes (provided after the header).
// Data start with the default value if COMPRESS_USE_RLEP_DEFAULT is TRUE, and always end
// with a 0 terminator.

// Function: RLEp_UnpackToRAM
// Unpack RLEp compressed data to memory
//
// Parameters:
//   src - Source data
//   dst - Destination data in RAM
void RLEp_UnpackToRAM(const void* src, void* dst);

// Function: RLEp_UnpackToVRAM
// Unpack RLEp compressed data to VRAM
//
// Parameters:
//   src - Source data
//   dest - Destination address in VRAM (destLow and destHigh if COMPRESS_VRAM_ADDR is VDP_VRAM_ADDR_17)
void RLEp_UnpackToVRAM(const void* src, COMPRESS_VRAM_PARAM);

#endif // (COMPRESS_USE_RLEP)
