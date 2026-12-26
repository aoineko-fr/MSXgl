// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄▄  ▄  ▄▄  ▄▄             ▄▄
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██▄▀ ▄  ██▀ ██▄  ██ █  ██▀ ██▀ ▄███ ██▄▀
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██▄▀ ██ ▀█▄ ██▄▀ ▀█▄█ ▄██  ▀█▄ ▀█▄▄ ██
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// Bitbuster v1.2 - (c) 2002-2003  Team Bomba
//─────────────────────────────────────────────────────────────────────────────
#include "bitbuster.h"

#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
// 17-bit copy context: start address (high, low), then source (end destination), length, source high and destination high
u8 g_BitbusterVRAMCopy[9];
#endif

//=============================================================================
// FUNCTIONS
//=============================================================================

//-----------------------------------------------------------------------------
// Unpack Bitbuster compressed data to a RAM buffer
void Bitbuster_UnpackToRAM(const void* source, void* dest)
{
	source;	// HL
	dest;	// DE

__asm
// Macro to get a bit from the bitstream
// Carry if bit is set, nocarry if bit is clear
// Must be entered with second registerset switched in!
.macro GET_BIT_FROM_BITSTREAM ?YM
	add		a, a					// Shift out new bit
	jp		nz, YM 					// If remaining value isn't zere, we're done

	ld		a, (hl)					// Get 8 bits from bitstream
	inc		hl						// Increase source data address

	rla								// (bit 0 will be set!!!!)
YM:
.endm

// In: HL: source
//     DE: destination
depack:
	inc		hl						// Skip original file length
	inc		hl						// Which is stored in 4 bytes
	inc		hl
	inc		hl

	ld		a, #128

	exx
	ld		de, #1
	exx
	
depack_loop:
	GET_BIT_FROM_BITSTREAM			// Get compression type bit
	jp		c, output_compressed	// If set, we got lz77 compression
	ldi								// Copy byte from compressed data to destination (literal byte)
// unrolled for extra speed
	GET_BIT_FROM_BITSTREAM			// Get compression type bit
	jp		c, output_compressed	// If set, we got lz77 compression
	ldi								// Copy byte from compressed data to destination (literal byte)
	GET_BIT_FROM_BITSTREAM			// Get compression type bit
	jp		c, output_compressed	// If set, we got lz77 compression
	ldi								// Copy byte from compressed data to destination (literal byte)
	jp		depack_loop
	

// handle compressed data
output_compressed:
	ld		c, (hl)					// Get lowest 7 bits of offset, plus offset extension bit
	inc		hl						// To next byte in compressed data

output_match:
	ld		b, #0
	bit		7, c
	jr		z, output_match1		// No need to get extra bits if carry not set

	GET_BIT_FROM_BITSTREAM			// Get offset bit 10 
	rl		b
	GET_BIT_FROM_BITSTREAM			// Get offset bit 9
	rl		b
	GET_BIT_FROM_BITSTREAM			// Get offset bit 8
	rl		b
	GET_BIT_FROM_BITSTREAM			// Get offset bit 7

	jp		c, output_match1		// Since extension mark already makes bit 7 set 
	res		7, c					// Only clear it if the bit should be cleared
output_match1:
	inc		bc

// return a gamma-encoded value
// length returned in HL
	exx								// To second register set!
	ld		h, d
	ld		l, e					// Initial length to 1
	ld		b, e					// Bitcount to 1
	
// determine number of bits used to encode value
get_gamma_value_size:
	exx
	GET_BIT_FROM_BITSTREAM			// Get more bits
	exx
	jr		nc, get_gamma_value_size_end // If bit not set, bitlength of remaining is known
	inc		b						// Increase bitcount
	jp		get_gamma_value_size	// Repeat...

get_gamma_value_bits:
	exx
	GET_BIT_FROM_BITSTREAM			// Get next bit of value from bitstream
	exx
	
	adc		hl, hl					// Insert new bit in HL
get_gamma_value_size_end:
	djnz	get_gamma_value_bits	// Repeat if more bits to go

get_gamma_value_end:
	inc		hl						// Length was stored as length-2 so correct this
	exx								// Back to normal register set
	
	ret	c
// HL' = length

	push	hl						// Address compressed data on stack

	exx
	push	hl						// Match length on stack
	exx

	ld		h, d
	ld		l, e					// Destination address in HL...
	sbc		hl, bc					// Calculate source address

	pop		bc						// Match length from stack

	ldir							// Transfer data

	pop		hl						// Address compressed data back from stack

	GET_BIT_FROM_BITSTREAM			// Get compression type bit
	jp		c, output_compressed	// If set, we got lz77 compression
	ldi								// Copy byte from compressed data to destination (literal byte)
	GET_BIT_FROM_BITSTREAM			// Get compression type bit
	jp		c, output_compressed	// If set, we got lz77 compression
	ldi								// Copy byte from compressed data to destination (literal byte)

	jp		depack_loop
__endasm;
}

//-----------------------------------------------------------------------------
// Unpack Bitbuster compressed data directly to VRAM
// Based on BitBuster v1.2 VRAM Depacker v1.1 by Metalion
void Bitbuster_UnpackToVRAM(const void* source, COMPRESS_VRAM_PARAM) __NAKED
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
	ld		(_g_BitbusterVRAMCopy+0), a
	ld		(_g_BitbusterVRAMCopy+1), de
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

// Skips 4 bytes data header
	inc		hl
	inc		hl
	inc		hl
	inc		hl

// Initialization
	ld		a, #128
	exx
	ld		de, #1
	exx

// Main depack loop
v_Depack_loop:
	add		a, a
	jp		nz, nxt0
	ld		a, (hl)
	inc		hl
	rla
nxt0:
	jp		c, v_Compressed
	ld		c, #P_VDP_DATA
	outi
	inc		de
	jp		v_Depack_loop

// Compressed data
v_Compressed:
	ld		c, (hl)
	inc		hl
v_Match:
	ld		b, #0
	bit		7, c
	jr		z, v_Match1
	add		a, a
	jp		nz, nxt1
	ld		a, (hl)
	inc		hl
	rla
nxt1:
	rl		b
	add		a, a
	jp		nz, nxt2
	ld		a, (hl)
	inc		hl
	rla
nxt2:
	rl		b
	add		a, a
	jp		nz, nxt3
	ld		a, (hl)
	inc		hl
	rla
nxt3:
	rl		b
	add		a, a
	jp		nz, nxt4
	ld		a, (hl)
	inc		hl
	rla
nxt4:
	jp		c, v_Match1
	res		7, c
v_Match1:
	inc		bc
	exx
	ld		h, d
	ld		l, e
	ld		b, e
v_Gamma_size:
	exx
	add		a, a
	jp		nz, nxt5
	ld		a, (hl)
	inc		hl
	rla
nxt5:
	exx
	jp		nc, v_Gamma_size_end
	inc		b
	jp		v_Gamma_size
v_Gamma_bits:
	exx
	add		a, a
	jp		nz, nxt6
	ld		a, (hl)
	inc		hl
	rla
nxt6:
	exx
	adc		hl, hl
v_Gamma_size_end:
	djnz	v_Gamma_bits
v_Gamma_end:
	inc		hl
	exx
	jp		c, v_Depack_out
	push	hl
	exx
	push	hl
	exx
	ld		h, d
	ld		l, e
	sbc		hl, bc
	pop		bc
	push	af
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	call	bitbuster_vram_copy17				// Z: copy done across banks
	jr		z, bitbuster_vram_copy_end
#endif
bitbuster_vram_copy_loop:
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
#elif (COMPRESS_VRAM_CC <= 22)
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
	jp		pe, bitbuster_vram_copy_loop
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	ld		de, (_g_BitbusterVRAMCopy+3)
bitbuster_vram_copy_end:
#endif
	pop		af
	pop		hl
	jp		v_Depack_loop

// Depacker exit
v_Depack_out:
	COMPRESS_EI_F
	ret

#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
// 17-bit copy setup (HL: source, DE: destination, BC: length)
bitbuster_vram_copy17:
	ld		(_g_BitbusterVRAMCopy+3), hl
	ld		(_g_BitbusterVRAMCopy+5), bc
	// Destination high bit: start high bit, +1 if the low address wrapped
	ld		hl, (_g_BitbusterVRAMCopy+1)
	ld		a, e
	sub		l
	ld		a, d
	sbc		a, h
	ld		a, (_g_BitbusterVRAMCopy+0)
	adc		a, #0
	ld		(_g_BitbusterVRAMCopy+8), a
	ld		c, a
	// Source high bit: destination high bit, -1 if the source is above the destination (wrapped)
	ld		hl, (_g_BitbusterVRAMCopy+3)
	ld		a, e
	sub		l
	ld		a, d
	sbc		a, h
	ld		a, c
	sbc		a, #0
	ld		(_g_BitbusterVRAMCopy+7), a
	add		a, a
	add		a, a
	ld		b, a
	ld		a, h
	rlca
	rlca
	and		#0x03
	or		b
	ld		b, a					// B = source 16 KB bank
	ld		hl, (_g_BitbusterVRAMCopy+5)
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
	jr		nz, bitbuster_vram_copy17_slow
	// Same bank for the whole copy: setup the 14-bit copy (end destination in context)
	COMPRESS_DI_L
	out		(P_VDP_REG), a
	ld		a, #VDP_REG(14)
	COMPRESS_EI_L
	out		(P_VDP_REG), a
	ld		hl, (_g_BitbusterVRAMCopy+5)
	add		hl, de
	ex		de, hl
	ld		bc, (_g_BitbusterVRAMCopy+3)
	ld		(_g_BitbusterVRAMCopy+3), de
	ld		a, h
	and		#0x3F
	ld		d, a
	ld		e, l
	ld		a, b
	and		#0x3F
	ld		h, a
	ld		l, c
	ld		bc, (_g_BitbusterVRAMCopy+5)
	inc		a						// NZ
	ret

	// Copy across banks: set both 17-bit addresses for each byte
bitbuster_vram_copy17_slow:
	ld		hl, (_g_BitbusterVRAMCopy+3)
bitbuster_vram_copy17_loop:
	ld		a, (_g_BitbusterVRAMCopy+7)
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
	ld		a, (_g_BitbusterVRAMCopy+8)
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
	jr		nz, bitbuster_vram_copy17_src
	ld		a, (_g_BitbusterVRAMCopy+7)
	inc		a
	ld		(_g_BitbusterVRAMCopy+7), a
bitbuster_vram_copy17_src:
	inc		de
	ld		a, d
	or		e
	jr		nz, bitbuster_vram_copy17_dst
	ld		a, (_g_BitbusterVRAMCopy+8)
	inc		a
	ld		(_g_BitbusterVRAMCopy+8), a
bitbuster_vram_copy17_dst:
	ld		bc, (_g_BitbusterVRAMCopy+5)
	dec		bc
	ld		(_g_BitbusterVRAMCopy+5), bc
	ld		a, b
	or		c
	jr		nz, bitbuster_vram_copy17_loop
	ret								// Z
#endif
__endasm;
}
