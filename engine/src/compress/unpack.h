// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// Common options of the unpackers
//
// With 17-bit address, consecutive writes rely on the V9938 address auto-increment
// across 16 KB boundaries (not done in TEXT, MULTICOLOR and GRAPHIC 1-3 modes).
//─────────────────────────────────────────────────────────────────────────────
#ifndef COMPRESS_UNPACK_H
#define COMPRESS_UNPACK_H

#include "core.h"
#include "asm.h"
#include "system_port.h"
#include "vdp.h"

//=============================================================================
// OPTIONS VALIDATION
//=============================================================================

// COMPRESS_VRAM_ADDR
#ifndef COMPRESS_VRAM_ADDR
	#warning COMPRESS_VRAM_ADDR is not defined in "msxgl_config.h"! Default value will be used: VDP_VRAM_ADDR_14
	#define COMPRESS_VRAM_ADDR		VDP_VRAM_ADDR_14
#endif

// COMPRESS_DI_MODE
#ifndef COMPRESS_DI_MODE
	#if defined(PLETTER_DI_MODE)
		#define COMPRESS_DI_MODE	PLETTER_DI_MODE
	#else
		#warning COMPRESS_DI_MODE is not defined in "msxgl_config.h"! Default value will be used: COMPRESS_DI_LOOP
		#define COMPRESS_DI_MODE	COMPRESS_DI_LOOP
	#endif
#endif

// COMPRESS_WRITE_MODE
#ifndef COMPRESS_WRITE_MODE
	#if defined(PLETTER_WRITE_MODE)
		#define COMPRESS_WRITE_MODE	PLETTER_WRITE_MODE
	#elif defined(BITBUSTER_WRITE_MODE)
		#define COMPRESS_WRITE_MODE	BITBUSTER_WRITE_MODE
	#else
		#warning COMPRESS_WRITE_MODE is not defined in "msxgl_config.h"! Default value will be used: COMPRESS_WRITE_SAFE
		#define COMPRESS_WRITE_MODE	COMPRESS_WRITE_SAFE
	#endif
#endif

//=============================================================================
// DEFINES
//=============================================================================

// Disable interruption (F: whole function, L: VRAM address setup)
#if (COMPRESS_DI_MODE == COMPRESS_DI_FULL)
	#define COMPRESS_DI_F			di
	#define COMPRESS_EI_F			ei
	#define COMPRESS_DI_L
	#define COMPRESS_EI_L
#elif (COMPRESS_DI_MODE == COMPRESS_DI_LOOP)
	#define COMPRESS_DI_F
	#define COMPRESS_EI_F
	#define COMPRESS_DI_L			di
	#define COMPRESS_EI_L			ei
#else
	#define COMPRESS_DI_F
	#define COMPRESS_EI_F
	#define COMPRESS_DI_L
	#define COMPRESS_EI_L
#endif

// Minimal t-states between 2 VRAM accesses of a VRAM to VRAM copy (Pletter handles all modes, Bitbuster 12, 22 or 30, the other unpackers 12 or 30)
#if (COMPRESS_WRITE_MODE == COMPRESS_WRITE_AUTO)
	#define COMPRESS_VRAM_CC		((VDP_SAFE_ACCESS == VDP_ACCESS_29CC) ? 30 : (VDP_SAFE_ACCESS == VDP_ACCESS_20CC) ? 22 : (VDP_SAFE_ACCESS == VDP_ACCESS_15CC) ? 17 : 12)
#elif (COMPRESS_WRITE_MODE == COMPRESS_WRITE_NODISPLAY)
	#define COMPRESS_VRAM_CC		22
#elif (COMPRESS_WRITE_MODE == COMPRESS_WRITE_MINIMAL)
	#define COMPRESS_VRAM_CC		17
#elif (COMPRESS_WRITE_MODE == COMPRESS_WRITE_QUICK)
	#define COMPRESS_VRAM_CC		12
#else
	#define COMPRESS_VRAM_CC		30
#endif

// VRAM destination parameter(s)
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_14)
	#define COMPRESS_VRAM_PARAM		u16 dest
	#define COMPRESS_VRAM_PARAM_REF	dest;
	#define COMPRESS_VRAM_ARG(low, high)	low
#else
	#define COMPRESS_VRAM_PARAM		u16 destLow, u8 destHigh
	#define COMPRESS_VRAM_PARAM_REF	destLow; destHigh;
	#define COMPRESS_VRAM_ARG(low, high)	low, high
#endif

#endif // COMPRESS_UNPACK_H

