// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
#include "rleb.h"

// Registers used by both unpackers:
//  C: Bits accumulator (starts with a sentinel bit), B: Count, IYL: Current bit value (0x00 or 0xFF)

//-----------------------------------------------------------------------------
// Unpack RLEb compressed data to a RAM buffer
void RLEb_UnpackToRAM(const void* source, void* dest) __NAKED
{
	source;	// HL
	dest;	// DE

__asm
	ld		c, #1
	xor		a
	ld______iyl_a
rleb_ram_loop:
	ld		a, (hl)
	inc		hl
	or		a
	jr		nz, rleb_ram_run
	or		(hl)
	ret		z						// 0,0 = end
	jr		rleb_ram_toggle			// Empty run
rleb_ram_run:
	ld		b, a
rleb_ram_bit:
	ld		a, c
	dec		a
	jr		nz, rleb_ram_single
	ld		a, b
	cp		#8
	jr		c, rleb_ram_single
	ld______a_iyl					// 8 bits on a byte boundary
	ld		(de), a
	inc		de
	ld		a, b
	sub		#8
	ld		b, a
	jr		z, rleb_ram_toggle
	jr		rleb_ram_bit
rleb_ram_single:
	ld______a_iyl
	rlca
	rl		c
	jr		nc, rleb_ram_next
	ld		a, c
	ld		(de), a
	inc		de
	ld		c, #1
rleb_ram_next:
	djnz	rleb_ram_bit
rleb_ram_toggle:
	ld______a_iyl
	cpl
	ld______iyl_a
	jr		rleb_ram_loop
__endasm;
}

//-----------------------------------------------------------------------------
// Unpack RLEb compressed data to VRAM
void RLEb_UnpackToVRAM(const void* source, COMPRESS_VRAM_PARAM) __NAKED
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
	ld		c, #1
	xor		a
	ld______iyl_a
rleb_vram_loop:
	ld		a, (hl)
	inc		hl
	or		a
	jr		nz, rleb_vram_run
	or		(hl)
	jr		z, rleb_vram_end		// 0,0 = end
	jr		rleb_vram_toggle		// Empty run
rleb_vram_run:
	ld		b, a
rleb_vram_bit:
	ld		a, c
	dec		a
	jr		nz, rleb_vram_single
	ld		a, b
	cp		#8
	jr		c, rleb_vram_single
	ld______a_iyl					// 8 bits on a byte boundary
	out		(P_VDP_DATA), a
	ld		a, b
	sub		#8
	ld		b, a
	jr		z, rleb_vram_toggle
	jr		rleb_vram_bit
rleb_vram_single:
	ld______a_iyl
	rlca
	rl		c
	jr		nc, rleb_vram_next
	ld		a, c
	out		(P_VDP_DATA), a
	ld		c, #1
rleb_vram_next:
	djnz	rleb_vram_bit
rleb_vram_toggle:
	ld______a_iyl
	cpl
	ld______iyl_a
	jr		rleb_vram_loop
rleb_vram_end:
	COMPRESS_EI_F
	ret
__endasm;
}
