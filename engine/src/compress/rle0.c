// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
#include "rle0.h"

//-----------------------------------------------------------------------------
// Unpack RLE0 compressed data to a RAM buffer
void RLE0_UnpackToRAM(const void* source, void* dest) __NAKED
{
	source;	// HL
	dest;	// DE

__asm
rle0_ram_loop:
	ld		a, (hl)
	inc		hl
	or		a
	ret		z
	jp		p, rle0_ram_raw
	and		#0x7F
	ld		b, a
	xor		a
rle0_ram_zero:
	ld		(de), a
	inc		de
	djnz	rle0_ram_zero
	jr		rle0_ram_loop
rle0_ram_raw:
	ld		c, a
	ld		b, #0
	ldir
	jr		rle0_ram_loop
__endasm;
}

//-----------------------------------------------------------------------------
// Unpack RLE0 compressed data to VRAM
void RLE0_UnpackToVRAM(const void* source, COMPRESS_VRAM_PARAM) __NAKED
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
rle0_vram_loop:
	ld		a, (hl)
	inc		hl
	or		a
	jr		z, rle0_vram_end
	jp		p, rle0_vram_raw
	and		#0x7F
	ld		b, a
	xor		a
	ld		c, #P_VDP_DATA
rle0_vram_fill_loop:
	out		(c), a					// 14 cc
#if (COMPRESS_VRAM_CC != 12)
	nop								//  5 cc
#endif
	djnz	rle0_vram_fill_loop			// 14 cc
	jr		rle0_vram_loop
rle0_vram_raw:
	ld		b, a
	ld		c, #P_VDP_DATA
#if (COMPRESS_VRAM_CC == 12)
	otir
#else
rle0_vram_literal_loop:
	outi							// 18 cc
	jp		nz, rle0_vram_literal_loop	// 11 cc
#endif
	jr		rle0_vram_loop
rle0_vram_end:
	COMPRESS_EI_F
	ret
__endasm;
}
