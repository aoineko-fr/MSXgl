// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
#include "rle4.h"

// Registers used by both unpackers:
//  C: Pending high nibble (bit 0 set if pending)
//  H: 4-bit value, L: 4-bit value in both nibbles, B: Count

//-----------------------------------------------------------------------------
// Unpack RLE4 compressed data to a RAM buffer
void RLE4_UnpackToRAM(const void* source, void* dest) __NAKED
{
	source;	// HL
	dest;	// DE

__asm
	ld		c, #0
rle4_ram_loop:
	ld		a, (hl)
	inc		hl
	or		a
	ret		z
	push	hl
	ld		b, a
	and		#0x0F
	ld		h, a
	ld		l, a
	add		a, a
	add		a, a
	add		a, a
	add		a, a
	or		l
	ld		l, a
	ld		a, b
	rrca
	rrca
	rrca
	rrca
	and		#0x0F
	ld		b, a
rle4_ram_nibble:
	bit		0, c
	jr		nz, rle4_ram_low
	ld		a, b
	dec		a
	jr		z, rle4_ram_high
	ld		a, l					// 2 nibbles
	ld		(de), a
	inc		de
	dec		b
	djnz	rle4_ram_nibble
	jr		rle4_ram_next
rle4_ram_high:
	ld		a, l
	and		#0xF0
	inc		a
	ld		c, a
	jr		rle4_ram_next
rle4_ram_low:
	ld		a, c
	and		#0xF0
	or		h
	ld		(de), a
	inc		de
	ld		c, #0
	djnz	rle4_ram_nibble
rle4_ram_next:
	pop		hl
	jr		rle4_ram_loop
__endasm;
}

//-----------------------------------------------------------------------------
// Unpack RLE4 compressed data to VRAM
void RLE4_UnpackToVRAM(const void* source, COMPRESS_VRAM_PARAM) __NAKED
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
	ld		c, #0
rle4_vram_loop:
	ld		a, (hl)
	inc		hl
	or		a
	jr		z, rle4_vram_end
	push	hl
	ld		b, a
	and		#0x0F
	ld		h, a
	ld		l, a
	add		a, a
	add		a, a
	add		a, a
	add		a, a
	or		l
	ld		l, a
	ld		a, b
	rrca
	rrca
	rrca
	rrca
	and		#0x0F
	ld		b, a
rle4_vram_nibble:
	bit		0, c
	jr		nz, rle4_vram_low
	ld		a, b
	dec		a
	jr		z, rle4_vram_high
	ld		a, l					// 2 nibbles
	out		(P_VDP_DATA), a
	dec		b
	djnz	rle4_vram_nibble
	jr		rle4_vram_next
rle4_vram_high:
	ld		a, l
	and		#0xF0
	inc		a
	ld		c, a
	jr		rle4_vram_next
rle4_vram_low:
	ld		a, c
	and		#0xF0
	or		h
	out		(P_VDP_DATA), a
	ld		c, #0
	djnz	rle4_vram_nibble
rle4_vram_next:
	pop		hl
	jr		rle4_vram_loop
rle4_vram_end:
	COMPRESS_EI_F
	ret
__endasm;
}
