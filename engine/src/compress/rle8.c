// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
#include "rle8.h"

//-----------------------------------------------------------------------------
// Unpack RLE8 compressed data to a RAM buffer
void RLE8_UnpackToRAM(const void* source, void* dest) __NAKED
{
	source;	// HL
	dest;	// DE

__asm
rle8_ram_loop:
	ld		a, (hl)
	or		a
	ret		z
	ld		b, a
	inc		hl
	ld		a, (hl)
	inc		hl
rle8_ram_fill:
	ld		(de), a
	inc		de
	djnz	rle8_ram_fill
	jr		rle8_ram_loop
__endasm;
}

//-----------------------------------------------------------------------------
// Unpack RLE8 compressed data to VRAM
void RLE8_UnpackToVRAM(const void* source, COMPRESS_VRAM_PARAM) __NAKED
{
	source;	// HL
	COMPRESS_VRAM_PARAM_REF

__asm
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	pop		bc
	dec		sp
	pop		af						// A = destHigh
	push	bc
#endif
	COMPRESS_DI_F
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	add		a, a
	add		a, a
	ld		c, a
	ld		a, d
	rlca
	rlca
	and		#0x03
	or		c
	COMPRESS_DI_L
	out		(P_VDP_REG), a
	ld		a, #VDP_REG(14)
	out		(P_VDP_REG), a
#elif ((VDP_USE_VALIDATOR) && !(MSX_VERSION & MSX_1))
	xor		a
	COMPRESS_DI_L
	out		(P_VDP_REG), a
	ld		a, #VDP_REG(14)
	out		(P_VDP_REG), a
#else
	COMPRESS_DI_L
#endif
	ld		a, e
	out		(P_VDP_ADDR), a
	ld		a, d
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	and		#0x3F
#endif
	or		#F_VDP_WRIT
	COMPRESS_EI_L
	out		(P_VDP_ADDR), a
rle8_vram_loop:
	ld		a, (hl)
	or		a
	jr		z, rle8_vram_end
	ld		b, a
	inc		hl
	ld		a, (hl)
	inc		hl
	ld		c, #P_VDP_DATA
rle8_vram_fill_loop:
	out		(c), a					// 14 cc
#if (COMPRESS_VRAM_CC != 12)
	nop								//  5 cc
#endif
	djnz	rle8_vram_fill_loop			// 14 cc
	jr		rle8_vram_loop
rle8_vram_end:
	COMPRESS_EI_F
	ret
__endasm;
}
