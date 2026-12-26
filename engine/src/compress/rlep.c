// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
#include "core.h"
#include "rlep.h"

//=============================================================================
// RLEp
//=============================================================================
#if (COMPRESS_USE_RLEP)


//-----------------------------------------------------------------------------
/// Unpack RLEp compressed data to memory
void RLEp_UnpackToRAM(const void* src, void* dst) __NAKED
{
	src;	// HL
	dst;	// DE

__asm
#if (COMPRESS_USE_RLEP_DEFAULT)
	ld		a, (hl)
	inc		hl
#else
	xor		a
#endif
	ex		af, af' ;'				// A' = default value

rlep_ram_loop:
	ld		a, (hl)
	or		a						// Z = terminator
	jr		z, rlep_ram_end
	inc		hl
	ld		b, a
	and		#0x3F
	inc		a
	ld		c, a					// C = count
	bit		7, b
	jr		nz, rlep_ram_t23
	bit		6, b
	jr		nz, rlep_ram_t1

	// Type 0: default value
	ex		af, af' ;'
	ld		b, c
rlep_ram_t0_loop:
	ld		(de), a
	inc		de
	djnz	rlep_ram_t0_loop
	ex		af, af' ;'
	jr		rlep_ram_loop

	// Type 1: given value
rlep_ram_t1:
	ld		a, (hl)
	inc		hl
	ld		b, c
rlep_ram_t1_loop:
	ld		(de), a
	inc		de
	djnz	rlep_ram_t1_loop
	jr		rlep_ram_loop

rlep_ram_t23:
	bit		6, b
	jr		nz, rlep_ram_t3

	// Type 2: 6 bytes from 2 values
	ld		a, b
	add		a, a
	add		a, a
	ld		c, a					// C = mask (bit 5 in bit 7)
	ld		b, #6
rlep_ram_t2_loop:
	ld		a, (hl)
	sla		c
	jr		nc, rlep_ram_t2_write
	inc		hl
	ld		a, (hl)
	dec		hl
rlep_ram_t2_write:
	ld		(de), a
	inc		de
	djnz	rlep_ram_t2_loop
	inc		hl
	inc		hl
	jr		rlep_ram_loop

	// Type 3: uncompressed data
rlep_ram_t3:
	ld		b, #0
	ldir
	jr		rlep_ram_loop

rlep_ram_end:
	ret
__endasm;
}

//-----------------------------------------------------------------------------
/// Unpack RLEp compressed data to VRAM
void RLEp_UnpackToVRAM(const void* src, COMPRESS_VRAM_PARAM) __NAKED
{
	src;	// HL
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
#if (COMPRESS_USE_RLEP_DEFAULT)
	ld		a, (hl)
	inc		hl
#else
	xor		a
#endif
	ex		af, af' ;'				// A' = default value

rlep_vram_loop:
	ld		a, (hl)
	or		a						// Z = terminator
	jr		z, rlep_vram_end
	inc		hl
	ld		b, a
	and		#0x3F
	inc		a
	ld		c, a					// C = count
	bit		7, b
	jr		nz, rlep_vram_t23
	bit		6, b
	jr		nz, rlep_vram_t1

	// Type 0: default value
	ld		b, c
	ex		af, af' ;'
	ld		c, #P_VDP_DATA
rlep_vram_fill_loop:
	out		(c), a					// 14 cc
#if (COMPRESS_VRAM_CC != 12)
	nop								//  5 cc
#endif
	djnz	rlep_vram_fill_loop			// 14 cc
	ex		af, af' ;'
	jr		rlep_vram_loop

	// Type 1: given value
rlep_vram_t1:
	ld		b, c
	ld		a, (hl)
	inc		hl
	ld		c, #P_VDP_DATA
rlep_vram_fill2_loop:
	out		(c), a					// 14 cc
#if (COMPRESS_VRAM_CC != 12)
	nop								//  5 cc
#endif
	djnz	rlep_vram_fill2_loop			// 14 cc
	jr		rlep_vram_loop

rlep_vram_t23:
	bit		6, b
	jr		nz, rlep_vram_t3

	// Type 2: 6 bytes from 2 values
	ld		a, b
	add		a, a
	add		a, a
	ld		c, a					// C = mask (bit 5 in bit 7)
	ld		b, #6
rlep_vram_t2_loop:
	ld		a, (hl)
	sla		c
	jr		nc, rlep_vram_t2_write
	inc		hl
	ld		a, (hl)
	dec		hl
rlep_vram_t2_write:
	out		(P_VDP_DATA), a
	djnz	rlep_vram_t2_loop
	inc		hl
	inc		hl
	jr		rlep_vram_loop

	// Type 3: uncompressed data
rlep_vram_t3:
	ld		b, c
	ld		c, #P_VDP_DATA
#if (COMPRESS_VRAM_CC == 12)
	otir
#else
rlep_vram_literal_loop:
	outi							// 18 cc
	jp		nz, rlep_vram_literal_loop	// 11 cc
#endif
	jr		rlep_vram_loop

rlep_vram_end:
	COMPRESS_EI_F
	ret
__endasm;
}

#endif // (COMPRESS_USE_RLEP)
