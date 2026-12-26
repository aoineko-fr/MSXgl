// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄▄▄ ▄▄ ▄  ▄▄ 
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │   ▄█▀ ▀█▄▀ █ ██
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██▄▄ ██ █ ▀▄█▀
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// LZ48 decoder by Roudoudou
//  https://www.cpcwiki.eu/forum/programming/lz48-cruncherdecruncher/
//─────────────────────────────────────────────────────────────────────────────
#include "lz48.h"

#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
// 17-bit copy context: start address (high, low), then source (end destination), length, source high and destination high
u8 g_LZ48VRAMCopy[9];
#endif

#if (LZ48_MODE == LZ48_MODE_STANDARD)

//-----------------------------------------------------------------------------
// Unpack LZ48 compressed data to a RAM buffer
// "Standard" version
void LZ48_UnpackToRAM(const void* source, void* dest)
{
	source;	// HL
	dest;	// DE

__asm
//-----------------------------------------------------------------------------
// LZ48 decrunch
//
// hl  compressed data adress
// de  output adress of data
ram_decrunch:
	ldi
	ld		b, #0

ram_nextsequence:
	ld		a, (hl)
	inc		hl
	// ld		ixl, a
	ld______iyl_a
	and		#0xF0
	jr		z, ram_lzunpack // no litteral bytes
	rrca
	rrca
	rrca
	rrca

	ld		c, a
	cp		#15 // more bytes for length?
	jr		nz, ram_copyliteral

ram_getadditionallength:
	ld		a, (hl)
	inc		hl
	inc		a
	jr		nz, ram_lengthnext
	inc		b
	dec		bc
	jr		ram_getadditionallength
ram_lengthnext:
	dec		a
	add		a, c
	ld		c, a
	ld		a, b
	adc		a, #0
	ld		b, a // bc=length

ram_copyliteral:
	ldir

ram_lzunpack:
	// ld		a, lx
	ld______a_iyl
	and		#0x0F
	add		#3
	ld		c, a
	cp		#18 // more bytes for length?
	jr		nz, ram_readoffset

ram_getadditionallengthbis:
	ld		a, (hl)
	inc		hl
	inc		a
	jr		nz, ram_lengthnextbis
	inc		b
	dec		bc
	jr		ram_getadditionallengthbis
ram_lengthnextbis:
	dec		a
	add		a, c
	ld		c, a
	ld		a, b
	adc		a, #0
	ld		b, a // bc=length

ram_readoffset:
	// read encoded offset
	ld		a,(hl)
	inc		a
	ret		z // LZ48 end with zero offset
	inc		hl
	push	hl
	ld		l, a
	ld		a, e
	sub		l
	ld		l, a
	ld		a, d
	sbc		a, #0
	ld		h, a
	// source=dest-copyoffset

ram_copykey:
	ldir

	pop		hl
	jr		ram_nextsequence
//-----------------------------------------------------------------------------
__endasm;
}

#elif (LZ48_MODE == LZ48_MODE_SPEED)

//-----------------------------------------------------------------------------
// Unpack LZ48 compressed data to a RAM buffer
// "Standard" version
void LZ48_UnpackToRAM(const void* source, void* dest)
{
	source;	// HL
	dest;	// DE

__asm
//-----------------------------------------------------------------------------
// LZ48 decrunch
//
// In:	HL = compressed data address
//		DE = output data address
// Out:	HL    last address of compressed data read (you must inc once for LZ48 stream)
//		DE    last address of decrunched data write +1
//		BC    always 1
//		A     always zero
//		flags (Z,NC,P,PE)
//		HL'   address of lzunpack(if OPTIMIZE_JUMP=2)
//		E'    undetermined
//		BC'   always 0f10h
// Modif: AF, BC, DE, HL, BC', E', HL'

// DEFINE OPTIMIZE_JUMP 2

LZ48_decrunch:
	ldi
	ld		b, #0

	exx
	ld		bc, #0x0F10
//   IFNDEF OPTIMIZE_JUMP
//   ELSE
//     IF OPTIMIZE_JUMP=2
// 	ld hl,lzunpack
//     ENDIF
//   ENDIF
	exx
	jr		nextsequence

loop:
	ld		e, a
	rrca
	rrca
	rrca
	rrca

	and		b
	cp		b // more bytes for literal length?
	exx

	call	nc, getadditionallength

copyliteral:
	ld		c, a
	ldir

	exx
	ld		a, e
	and		b
lzunpack:
	cp		b // more bytes for match length?
	inc		a
	exx

	call	nc, getadditionallength

readoffset:
	ld		c, a
// read encoded offset
	sbc		a, (hl)
	sub		c
	ret		z // LZ48 end with zero offset
	inc		hl
	push	hl
// source=dest-copyoffset
	// A != 0 here
	ld		l, a
	ld		h, #0xFF
	add		hl, de
	ldir
	inc		b
	ldi
	ldi

	pop		hl

nextsequence:
	ld		a, (hl)
	inc		hl

	exx
	cp		c
	jr		nc, loop
//   IFNDEF OPTIMIZE_JUMP
	jr lzunpack // no literal bytes
//   ELSE
//     IF OPTIMIZE_JUMP=2
// 	jp (hl)
//     ELSE
//       IF OPTIMIZE_JUMP=1
// 	jp lzunpack // no literal bytes
//       ELSE
// 	jr lzunpack // no literal bytes
//       ENDIF
//     ENDIF
//   ENDIF

lengthNC:
	scf
lengthC:
	inc		c
	ret		nz

getadditionallength:
	ld		c, (hl) // get additional literal length byte
	inc		hl
	add		a, c // compute literal length total
	jr		nc, lengthNC
	inc		b
	jr		lengthC
//-----------------------------------------------------------------------------
__endasm;
}

#elif (LZ48_MODE == LZ48_MODE_SIZE)

//-----------------------------------------------------------------------------
// Unpack LZ48 compressed data to a RAM buffer
// "Standard" version
void LZ48_UnpackToRAM(const void* source, void* dest)
{
	source;	// HL
	dest;	// DE

__asm
//-----------------------------------------------------------------------------
// LZ48 decrunch
//
// In:	HL = compressed data address
// 		DE = output data address
// Out:	HL    last address of compressed data read (you must inc once for LZ48 stream)
//		DE    last address of decrunched data write +1
//		BC    always 1
//		A     always zero
//		flags (Z,NC,P,PE)
// Modif: AF, BC, DE, HL

LZ48_decrunch:
	ldi
	ld		b, #0

	jr		nextsequence

loop:
	push	af

	rrca
	rrca
	rrca
	rrca

	and		#0x0F
	cp		#0x0F // more bytes for literal length?

	call	nc, getadditionallength

copyliteral:
	ld		c, a
	ldir

	pop		af
	and		#0x0F
lzunpack:
	cp		#0x0F // more bytes for match length?
	inc		a

	call	nc, getadditionallength

readoffset:
	ld		c, a
// read encoded offset
	sbc		a, (hl)
	sub		c
	ret		z // LZ48 end with zero offset
	inc		hl
	push	hl
// source=dest-copyoffset
	// A != 0 here

	ld		l, a
	ld		h, #0xFF
	add		hl, de
	inc		bc
	inc		bc
	ldir

	pop		hl

nextsequence:
	ld		a, (hl)
	inc		hl

	cp		#0x10
	jr		nc, loop
	jr		lzunpack

lengthNC:
	scf
lengthC:
	inc		c
	ret		nz

getadditionallength:
	ld		c, (hl) // get additional literal length byte
	inc		hl
	add		a, c // compute literal length total
	jr		nc, lengthNC
	inc		b
	jr		lengthC
//-----------------------------------------------------------------------------
__endasm;
}

#endif


//-----------------------------------------------------------------------------
// Unpack LZ48 compressed data directly to VRAM ("Size" version)
void LZ48_UnpackToVRAM(const void* source, COMPRESS_VRAM_PARAM) __NAKED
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
	ld		(_g_LZ48VRAMCopy+0), a
	ld		(_g_LZ48VRAMCopy+1), de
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
	call	lz48v_decrunch
	COMPRESS_EI_F
	ret

lz48v_decrunch:
	ld		bc, #1
	ex		de, hl
	add		hl, bc
	ex		de, hl
	ld		a, c
	dec		bc
	inc		b
	ld		c, b
	ld		b, a
	ld		a, c
	ld		c, #P_VDP_DATA
lz48_vram_literal_loop:
#if (COMPRESS_VRAM_CC == 12)
	otir
#else
	outi							// 18 cc
	jp		nz, lz48_vram_literal_loop	// 11 cc
#endif
	dec		a
	jr		nz, lz48_vram_literal_loop
	ld		c, b
	jr		lz48v_nextsequence

lz48v_loop:
	push	af
	rrca
	rrca
	rrca
	rrca
	and		#0x0F
	cp		#0x0F // more bytes for literal length?
	call	nc, lz48v_getadditionallength
	ld		c, a
	ex		de, hl
	add		hl, bc
	ex		de, hl
	ld		a, c
	dec		bc
	inc		b
	ld		c, b
	ld		b, a
	ld		a, c
	ld		c, #P_VDP_DATA
lz48_vram_literal2_loop:
#if (COMPRESS_VRAM_CC == 12)
	otir
#else
	outi							// 18 cc
	jp		nz, lz48_vram_literal2_loop	// 11 cc
#endif
	dec		a
	jr		nz, lz48_vram_literal2_loop
	ld		c, b
	pop		af
	and		#0x0F
lz48v_lzunpack:
	cp		#0x0F // more bytes for match length?
	inc		a
	call	nc, lz48v_getadditionallength
	ld		c, a
	sbc		a, (hl)
	sub		c
	ret		z // LZ48 end with zero offset
	inc		hl
	push	hl
	ld		l, a
	ld		h, #0xFF
	add		hl, de
	inc		bc
	inc		bc
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	call	lz48_vram_copy17				// Z: copy done across banks
	jr		z, lz48_vram_copy_end
#endif
lz48_vram_copy_loop:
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
	jp		pe, lz48_vram_copy_loop
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	ld		de, (_g_LZ48VRAMCopy+3)
lz48_vram_copy_end:
#endif
	pop		hl

lz48v_nextsequence:
	ld		a, (hl)
	inc		hl
	cp		#0x10
	jr		nc, lz48v_loop
	jr		lz48v_lzunpack

lz48v_lengthNC:
	scf
lz48v_lengthC:
	inc		c
	ret		nz

lz48v_getadditionallength:
	ld		c, (hl) // get additional literal length byte
	inc		hl
	add		a, c // compute literal length total
	jr		nc, lz48v_lengthNC
	inc		b
	jr		lz48v_lengthC

#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
// 17-bit copy setup (HL: source, DE: destination, BC: length)
lz48_vram_copy17:
	ld		(_g_LZ48VRAMCopy+3), hl
	ld		(_g_LZ48VRAMCopy+5), bc
	// Destination high bit: start high bit, +1 if the low address wrapped
	ld		hl, (_g_LZ48VRAMCopy+1)
	ld		a, e
	sub		l
	ld		a, d
	sbc		a, h
	ld		a, (_g_LZ48VRAMCopy+0)
	adc		a, #0
	ld		(_g_LZ48VRAMCopy+8), a
	ld		c, a
	// Source high bit: destination high bit, -1 if the source is above the destination (wrapped)
	ld		hl, (_g_LZ48VRAMCopy+3)
	ld		a, e
	sub		l
	ld		a, d
	sbc		a, h
	ld		a, c
	sbc		a, #0
	ld		(_g_LZ48VRAMCopy+7), a
	add		a, a
	add		a, a
	ld		b, a
	ld		a, h
	rlca
	rlca
	and		#0x03
	or		b
	ld		b, a					// B = source 16 KB bank
	ld		hl, (_g_LZ48VRAMCopy+5)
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
	jr		nz, lz48_vram_copy17_slow
	// Same bank for the whole copy: setup the 14-bit copy (end destination in context)
	COMPRESS_DI_L
	out		(P_VDP_REG), a
	ld		a, #VDP_REG(14)
	COMPRESS_EI_L
	out		(P_VDP_REG), a
	ld		hl, (_g_LZ48VRAMCopy+5)
	add		hl, de
	ex		de, hl
	ld		bc, (_g_LZ48VRAMCopy+3)
	ld		(_g_LZ48VRAMCopy+3), de
	ld		a, h
	and		#0x3F
	ld		d, a
	ld		e, l
	ld		a, b
	and		#0x3F
	ld		h, a
	ld		l, c
	ld		bc, (_g_LZ48VRAMCopy+5)
	inc		a						// NZ
	ret

	// Copy across banks: set both 17-bit addresses for each byte
lz48_vram_copy17_slow:
	ld		hl, (_g_LZ48VRAMCopy+3)
lz48_vram_copy17_loop:
	ld		a, (_g_LZ48VRAMCopy+7)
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
	ld		a, (_g_LZ48VRAMCopy+8)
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
	jr		nz, lz48_vram_copy17_src
	ld		a, (_g_LZ48VRAMCopy+7)
	inc		a
	ld		(_g_LZ48VRAMCopy+7), a
lz48_vram_copy17_src:
	inc		de
	ld		a, d
	or		e
	jr		nz, lz48_vram_copy17_dst
	ld		a, (_g_LZ48VRAMCopy+8)
	inc		a
	ld		(_g_LZ48VRAMCopy+8), a
lz48_vram_copy17_dst:
	ld		bc, (_g_LZ48VRAMCopy+5)
	dec		bc
	ld		(_g_LZ48VRAMCopy+5), bc
	ld		a, b
	or		c
	jr		nz, lz48_vram_copy17_loop
	ret								// Z
#endif
__endasm;
}
