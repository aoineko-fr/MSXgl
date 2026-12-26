// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄▄  ▄▄       ▄▄  ▄▄
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██▄▀ ██  ▄███ ██▀ ██▀ ▄███ ██▄▀
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██   ▀█▄ ▀█▄▄ ▀█▄ ▀█▄ ▀█▄▄ ██
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// Pletter v0.5c - XL2S Entertainment 2008
// Copyright (c) 2002-2003 Team Bomba under MIT License
//─────────────────────────────────────────────────────────────────────────────
#include "pletter.h"

#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
// 17-bit copy context: start address (high, low), then source (end destination), length, source high and destination high
u8 g_PletterVRAMCopy[9];
#endif

//=============================================================================
// OPTIONS VALIDATION
//=============================================================================

// PLETTER_LENGTHINDATA
#ifndef PLETTER_LENGTHINDATA
	#warning PLETTER_LENGTHINDATA is not defined in "msxgl_config.h"! Default value will be used: TRUE
	#define PLETTER_LENGTHINDATA	FALSE
#endif

//=============================================================================
// FUNCTIONS
//=============================================================================

//-----------------------------------------------------------------------------
// Unpack Pletter compressed data to a RAM buffer
// call unpack with hl pointing to some pletter5 data, and de pointing to the destination.
// changes all registers
// Set PLETTER_LENGTHINDATA to TRUE when the original size is written in the pletter data
void Pletter_UnpackToRAM(const void* source, void* dest) __NAKED
{
	source;	// HL
	dest;	// DE

__asm
	push	ix
	call	unpack
	pop		ix
	ret

unpack:
#if (PLETTER_LENGTHINDATA)
	inc		hl
	inc		hl
#endif

	ld		a, (hl)
	inc		hl
	exx
	ld		de, #0
	add		a, a
	inc		a
	rl		e
	add		a, a
	rl		e
	add		a, a
	rl		e
	rl		e
	ld		hl, #modes
	add		hl, de
	ld		e, (hl)
	ld______ixl_e
	inc		hl
	ld		e, (hl)
	ld______ixh_e
	ld		e, #1
	exx
	ld		iy, #loop
literal:
	ldi
loop:
	add		a, a
	call	z, getbit
	jr		nc, literal
	exx
	ld		h, d
	ld		l, e
getlen:
	add		a
	call	z, getbitexx
	jr		nc, getlen_lenok
getlen_lus:
	add		a
	call	z, getbitexx

	adc		hl, hl
	ret		c
	add		a
	call	z, getbitexx

	jr		nc, getlen_lenok
	add		a
	call	z, getbitexx

	adc 	hl, hl
	ret		c
	add		a
	call	z, getbitexx

	jp		c, getlen_lus
getlen_lenok:
	inc		hl
	exx
	ld		c, (hl)
	inc		hl
	ld		b, #0
	bit		7, c
	jp		z, offsok
	jp		(ix)

mode6:
	add		a
	call	z, getbit
	rl		b
mode5:
	add		a
	call	z, getbit
	rl		b
mode4:
	add		a
	call	z, getbit
	rl		b
mode3:
	add		a
	call	z, getbit
	rl		b
mode2:
	add		a
	call	z, getbit

	rl		b
	add		a
	call	z, getbit

	jr		nc, offsok
	or		a
	inc		b
	res		7, c
offsok:
	inc		bc
	push	hl
	exx
	push	hl
	exx
	ld		l, e
	ld		h, d
	sbc		hl, bc
	pop		bc
	ldir
	pop		hl
	jp		(iy)

getbit:
	ld		a, (hl)
	inc		hl
	rla
	ret

getbitexx:
	exx
	ld		a, (hl)
	inc		hl
	exx
	rla
	ret

modes:
	.dw		offsok
	.dw		mode2
	.dw		mode3
	.dw		mode4
	.dw		mode5
	.dw		mode6

__endasm;
}

//-----------------------------------------------------------------------------
// Unpack Pletter compressed data directly to VRAM
// Based on Pletter v0.5b VRAM Depacker v1.1 by Metalion
void Pletter_UnpackToVRAM(const void* source, COMPRESS_VRAM_PARAM) __NAKED
{
	source;	// HL
	COMPRESS_VRAM_PARAM_REF // DE (+ stack)

__asm
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	pop		bc
	dec		sp
	pop		af
	push	bc
#endif
	COMPRESS_DI_F
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	ld		(_g_PletterVRAMCopy+0), a
	ld		(_g_PletterVRAMCopy+1), de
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
	push	ix
	call	v_unpack
	pop		ix
	COMPRESS_EI_F
	ret

v_unpack:
#if (PLETTER_LENGTHINDATA)
	inc		hl
	inc		hl
#endif
	ld		a, (hl)
	inc		hl
	exx
	ld		de, #0
	add		a, a
	inc		a
	rl		e
	add		a, a
	rl		e
	add		a, a
	rl		e
	rl		e
	ld		hl, #v_modes
	add		hl, de
	ld		e, (hl)
	ld______ixl_e
	inc		hl
	ld		e, (hl)
	ld______ixh_e
	ld		e, #1
	exx
	ld		iy, #v_loop

// Main depack loop
v_literal:
	ld		c, #P_VDP_DATA
	outi
	inc		de
v_loop:
	add		a, a
	call	z, getbit
	jr		nc, v_literal

// Compressed data
	exx
	ld		h, d
	ld		l, e
v_getlen:
	add		a, a
	call	z, getbitexx
	jr		nc, v_lenok
v_lus:
	add		a, a
	call	z, getbitexx
	adc		hl, hl
	ret		c
	add		a, a
	call	z, getbitexx
	jr		nc, v_lenok
	add		a, a
	call	z, getbitexx
	adc		hl, hl
	ret		c
	add		a, a
	call	z, getbitexx
	jp		c, v_lus
v_lenok:
	inc		hl
	exx
	ld		c, (hl)
	inc		hl
	ld		b, #0
	bit		7, c
	jp		z, v_offsok
	jp		(ix)

v_mode7:
	add		a, a
	call	z, getbit
	rl		b
v_mode6:
	add		a, a
	call	z, getbit
	rl		b
v_mode5:
	add		a, a
	call	z, getbit
	rl		b
v_mode4:
	add		a, a
	call	z, getbit
	rl		b
v_mode3:
	add		a, a
	call	z, getbit
	rl		b
v_mode2:
	add		a, a
	call	z, getbit
	rl		b
	add		a, a
	call	z, getbit
	jr		nc, v_offsok
	or		a
	inc		b
	res		7, c
v_offsok:
	inc		bc
	push	hl
	exx
	push	hl
	exx
	ld		l, e
	ld		h, d
	sbc		hl, bc
	pop		bc
	push	af
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	call	pletter_vram_copy17				// Z: copy done across banks
	jr		z, pletter_vram_copy_end
#endif
pletter_vram_copy_loop:
	ld		a, l
	COMPRESS_DI_L
#if (COMPRESS_VRAM_CC == 12)
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~
	ld		a, h					//  5 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~ 17
	in		a, (P_VDP_DATA)			// 12 cc ~~~~~~~~~~ 12
	ex		af, af' ;'				//  5 cc
	ld		a, e					//  5 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~ 22
	ld		a, d					//  5 cc
	or		#F_VDP_WRIT				//  8 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~ 25
	ex		af, af' ;'				//  5 cc
	COMPRESS_EI_L
	out		(P_VDP_DATA), a			// 12 cc ~~~~~~~~~~ 17/22
#elif (COMPRESS_VRAM_CC == 17)
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~
	ld		a, h					//  5 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~ 17
	nop								//  5 cc
	in		a, (P_VDP_DATA)			// 12 cc ~~~~~~~~~~ 17
	ex		af, af' ;'				//  5 cc
	ld		a, e					//  5 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~ 22
	ld		a, d					//  5 cc
	or		#F_VDP_WRIT				//  8 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~ 25
	ex		af, af' ;'				//  5 cc
	COMPRESS_EI_L
	out		(P_VDP_DATA), a			// 12 cc ~~~~~~~~~~ 17/22
#elif (COMPRESS_VRAM_CC == 22)
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~
	ld		a, h					//  5 cc
	nop								//  5 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~ 22
	nop								//  5 cc
	nop								//  5 cc
	in		a, (P_VDP_DATA)			// 12 cc ~~~~~~~~~~ 22
	ex		af, af' ;'				//  5 cc
	ld		a, e					//  5 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~ 22
	ld		a, d					//  5 cc
	or		#F_VDP_WRIT				//  8 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~ 25
	ex		af, af' ;'				//  5 cc
	nop								//  5 cc
	COMPRESS_EI_L
	out		(P_VDP_DATA), a			// 12 cc ~~~~~~~~~~ 22/27
#else // 30 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~
	ld		a, h					//  5 cc
	nop								//  5 cc
	or		#0						//  8 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~ 30
	nop								//  5 cc
	nop								//  5 cc
	or		#0						//  8 cc
	in		a, (P_VDP_DATA)			// 12 cc ~~~~~~~~~~ 30
	ex		af, af' ;'				//  5 cc
	ld		a, e					//  5 cc
	or		#0						//  8 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~ 30
	ld		a, d					//  5 cc
	nop								//  5 cc
	or		#F_VDP_WRIT				//  8 cc
	out		(P_VDP_ADDR), a			// 12 cc ~~~~~~~~~~ 30
	ex		af, af' ;'				//  5 cc
	nop								//  5 cc
	or		#0						//  8 cc
	COMPRESS_EI_L
	out		(P_VDP_DATA), a			// 12 cc ~~~~~~~~~~ 30/35
#endif
	inc		de
	cpi
	jp		pe, pletter_vram_copy_loop
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	ld		de, (_g_PletterVRAMCopy+3)
pletter_vram_copy_end:
#endif
	pop		af
	pop		hl
	jp		(iy)

v_modes:
	.dw		v_offsok
	.dw		v_mode2
	.dw		v_mode3
	.dw		v_mode4
	.dw		v_mode5
	.dw		v_mode6
	.dw		v_mode7


#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
// 17-bit copy setup (HL: source, DE: destination, BC: length)
pletter_vram_copy17:
	ld		(_g_PletterVRAMCopy+3), hl
	ld		(_g_PletterVRAMCopy+5), bc
	// Destination high bit: start high bit, +1 if the low address wrapped
	ld		hl, (_g_PletterVRAMCopy+1)
	ld		a, e
	sub		l
	ld		a, d
	sbc		a, h
	ld		a, (_g_PletterVRAMCopy+0)
	adc		a, #0
	ld		(_g_PletterVRAMCopy+8), a
	ld		c, a
	// Source high bit: destination high bit, -1 if the source is above the destination (wrapped)
	ld		hl, (_g_PletterVRAMCopy+3)
	ld		a, e
	sub		l
	ld		a, d
	sbc		a, h
	ld		a, c
	sbc		a, #0
	ld		(_g_PletterVRAMCopy+7), a
	add		a, a
	add		a, a
	ld		b, a
	ld		a, h
	rlca
	rlca
	and		#0x03
	or		b
	ld		b, a					// B = source 16 KB bank
	ld		hl, (_g_PletterVRAMCopy+5)
	dec		hl
	add		hl, de
	ld		a, c
	adc		a, #0
	add		a, a
	add		a, a
	ld		c, a
	ld		a, h
	rlca
	rlca
	and		#0x03
	or		c						// A = last destination byte 16 KB bank
	cp		b
	jr		nz, pletter_vram_copy17_slow
	// Same bank for the whole copy: setup the 14-bit copy (end destination in context)
	COMPRESS_DI_L
	out		(P_VDP_REG), a
	ld		a, #VDP_REG(14)
	COMPRESS_EI_L
	out		(P_VDP_REG), a
	ld		hl, (_g_PletterVRAMCopy+5)
	add		hl, de
	ex		de, hl
	ld		bc, (_g_PletterVRAMCopy+3)
	ld		(_g_PletterVRAMCopy+3), de
	ld		a, h
	and		#0x3F
	ld		d, a
	ld		e, l
	ld		a, b
	and		#0x3F
	ld		h, a
	ld		l, c
	ld		bc, (_g_PletterVRAMCopy+5)
	inc		a						// NZ
	ret

	// Copy across banks: set both 17-bit addresses for each byte
pletter_vram_copy17_slow:
	ld		hl, (_g_PletterVRAMCopy+3)
pletter_vram_copy17_loop:
	ld		a, (_g_PletterVRAMCopy+7)
	add		a, a
	add		a, a
	ld		b, a
	ld		a, h
	rlca
	rlca
	and		#0x03
	or		b
	COMPRESS_DI_L
	out		(P_VDP_REG), a
	ld		a, #VDP_REG(14)
	out		(P_VDP_REG), a
	ld		a, l
	out		(P_VDP_ADDR), a
	ld		a, h
	and		#0x3F
	out		(P_VDP_ADDR), a
	nop
	nop
	or		#0
	in		a, (P_VDP_DATA)
	ld		c, a
	ld		a, (_g_PletterVRAMCopy+8)
	add		a, a
	add		a, a
	ld		b, a
	ld		a, d
	rlca
	rlca
	and		#0x03
	or		b
	out		(P_VDP_REG), a
	ld		a, #VDP_REG(14)
	out		(P_VDP_REG), a
	ld		a, e
	out		(P_VDP_ADDR), a
	ld		a, d
	and		#0x3F
	or		#F_VDP_WRIT
	out		(P_VDP_ADDR), a
	ld		a, c
	nop
	or		#0
	COMPRESS_EI_L
	out		(P_VDP_DATA), a
	inc		hl
	ld		a, h
	or		l
	jr		nz, pletter_vram_copy17_src
	ld		a, (_g_PletterVRAMCopy+7)
	inc		a
	ld		(_g_PletterVRAMCopy+7), a
pletter_vram_copy17_src:
	inc		de
	ld		a, d
	or		e
	jr		nz, pletter_vram_copy17_dst
	ld		a, (_g_PletterVRAMCopy+8)
	inc		a
	ld		(_g_PletterVRAMCopy+8), a
pletter_vram_copy17_dst:
	ld		bc, (_g_PletterVRAMCopy+5)
	dec		bc
	ld		(_g_PletterVRAMCopy+5), bc
	ld		a, b
	or		c
	jr		nz, pletter_vram_copy17_loop
	ret								// Z
#endif
__endasm;
}
