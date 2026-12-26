// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄▄  ▄  ▄▄  ▄▄             ▄▄
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██▄▀ ▄  ██▀ ██▄  ██ █  ██▀ ██▀ ▄███ ██▄▀
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██▄▀ ██ ▀█▄ ██▄▀ ▀█▄█ ▄██  ▀█▄ ▀█▄▄ ██
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// Bitbuster 2
//	Copyright (c) 2003-2004, 2022 Arjan Bakker
//	
//	Permission is hereby granted, free of charge, to any person obtaining a copy of 
//	this software and associated documentation files (the "Software"), to deal in 
//	the Software without restriction, including without limitation the rights to 
//	use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of 
//	the Software, and to permit persons to whom the Software is furnished to do so, 
//	subject to the following conditions:
//	
//	The above copyright notice and this permission notice shall be included in all 
//	copies or substantial portions of the Software.
//	
//	THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR 
//	IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS 
//	FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR 
//	COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER 
//	IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN 
//	CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
//─────────────────────────────────────────────────────────────────────────────
#include "bitbuster2.h"

#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
// 17-bit copy context: start address (high, low), then source (end destination), length, source high and destination high
u8 g_Bitbuster2VRAMCopy[9];
#endif

// File bitbuster
//
//	The bitbuster module gives you depack support for data packed
//	using the bitbuster algorithm.
//
// FUNCTION NAMES:
//	The functions <depack> and <depack_block> are MODULE local, which means you
//	have to add the prefix "bitbuster." to its name. This is to prevent possible
//	name clashes with functions from other libraries you might be using. 
//	However, if you define <MAKE_BITBUSTER_GLOBAL> then these functions will be
//	available without the "bitbuster." prefix as well.
//
// COPYRIGHT & CREDITS:
//	This module has been released by Arjan Bakker under the MIT License;
//	please see the top of the source file(s) for the full copyright statement.
	
// #define MAKE_BITBUSTER_GLOBAL
//	Defining this will make all public functions that are normally only
//	available with the "bitbuster." prefix to also be available without
//	this prefix. See the introduction of <bitbuster> for more information.
 
#define BITBUSTER_OPTIMIZE_SPEED
//	Defining this will optimize the bitbuster depacker for speed, at the cost of
//	bigger code.

//-----------------------------------------------------------------------------
// Unpack Bitbuster 2 compressed data to a RAM buffer
void Bitbuster2_UnpackToRAM(const void* source, void* dest)
{
	source;	// HL
	dest;	// DE

__asm
	xor		a // Start decompressing new data 

#ifdef BITBUSTER_OPTIMIZE_SPEED
// use macro's for getbit routines when optimizing bitbuster depacker for speed 
// (inlined code, no overhead by calls)

	// macro to get a bit from the bitstream
	// carry if bit is set, nocarry if bit is clear
	.macro	GET_BIT_FROM_BITSTREAM ?done
		add		a, a			// shift out new bit
		jp		nz, done		// if remaining value isn't zere, we're done

		ld		a, (hl)			// get 8 bits from bitstream
		inc		hl				// increase source data address

		rla						// (bit 0 will be set!!!!)
	done: 
	.endm

#endif // ifdef BITBUSTER_OPTIMIZE_SPEED


#ifndef	BITBUSTER_OPTIMIZE_SPEED
// use calls for getbit code when not optimizing	for speed


	// macro to get a bit from the bitstream
	// carry if bit is set, nocarry if bit is clear
	.macro	GET_BIT_FROM_BITSTREAM
		call	get_bit_from_bitstream
	.endm


	// get a bit from the bitstream
	// carry if bit is set, nocarry if bit is clear
	get_bit_from_bitstream:
		add		a, a		// shift out new bit
		ret		nz		// if remaining value isn't zere, we're done
		
		ld 		a, (hl)	// get 8 bits from bitstream
		inc 	hl		// increase source data address

		rla // (bit 0 will be set!!!!)
		ret

#endif // ifndef BITBUSTER_OPTIMIZE_SPEED

// FUNCTION	depack
//	Depack a blob of data that was packed with Bitbuster.
//
// ENTRY:
//	HL - Address of packed data
//	DE - Address to depack to
// A - Start decompressing new data (0) or continue decompressing (<>0)
//
// EXIT:
//	HL - Size of depacked data
//	A - Number of blocks left to decompress
//	FZ - Last block has been decompressed
//	FNZ- Last block hasn't been decompressed
//
// MODIFIES:
//	#AF, BC, DE, HL#
//
depack::
	or		a
	jr		nz, depack_next_block	// continue depacking a block if more blocks left

	ld		a, (hl)					// get the number of blocks

	inc		hl						// move to size of first block

depack_next_block:
	inc		hl
	inc		hl						// move over block size

	push	af						// push number of blocks
	push	de						// push destination address to be able to calculate decompressed size later on

	call	depack_block			// decompress the block

	ex		de, hl					// DE -> pointer to next block, HL -> pointer to first byte after decompressed data
	pop		bc						// pop the original destination address
	or		a						// clear carry
	sbc		hl, bc					// calculate length of decompressed data
	ld		b, h
	ld		c, l					// put it in BC
	ex		de, hl					// HL -> pointer to next block

	pop		af						// pop number of blocks
	dec		a						// one less to decompress
	ret


// FUNCTION	depack_block
//	Depack data that was packed with Bitbuster.
//	Decompresses the RAW data, i.e. the data that is stored after the block count and block size!
//
// ENTRY:
//	HL - Address of packed data
//	DE - Address to depack to
//
// EXIT:
//	HL - Address of first byte after compressed data
//	DE - Address of first byte after decompressed data
//
// MODIFIES:
//	#AF, BC, BC', DE, DE', HL, HL'#
//
depack_block::

	ld		a, #128

depack_loop:
	GET_BIT_FROM_BITSTREAM				// get compression type bit
	jp		c, output_compressed		// if set, we got lz77 compression
	ldi									// copy byte from compressed data to destination (literal byte)

#ifdef BITBUSTER_OPTIMIZE_SPEED
	GET_BIT_FROM_BITSTREAM			// get compression type bit
	jp		c, output_compressed	// if set, we got lz77 compression
	ldi								// copy byte from compressed data to destination (literal byte)
	GET_BIT_FROM_BITSTREAM			// get compression type bit
	jp		c, output_compressed	// if set, we got lz77 compression
	ldi								// copy byte from compressed data to destination (literal byte)
#endif

	jp		depack_loop


//handle compressed data
output_compressed:
// calculate length value
	ld		bc, #1
get_gamma_value:
	GET_BIT_FROM_BITSTREAM 			// get more bits
	jr 		nc, get_gamma_value_end
	GET_BIT_FROM_BITSTREAM 			// get next bit of value from bitstream
	rl		c
	rl		b
	jp 		nc, get_gamma_value 	// repeat unless overflow occurred (=end of block marker)
	ret

get_gamma_value_end:
	// ld 		iyh, b
	.db 0xFD, 0x60
	// ld 		iyl, c
	.db 0xFD, 0x69

	ld		c, (hl)					// get lowest 7 bits of offset, plus offset extension bit
	inc		hl						// to next byte in compressed data
	
	ld		b, #0
	bit		7, c
	jr		z, output_match1		// no need to get extra bits if carry not set
	
	GET_BIT_FROM_BITSTREAM			// get offset bit 10 
	rl		b
	GET_BIT_FROM_BITSTREAM			// get offset bit 9
	rl		b
	GET_BIT_FROM_BITSTREAM			// get offset bit 8
	rl		b
	GET_BIT_FROM_BITSTREAM			// get offset bit 7

	jp		c, output_match2		// since extension mark already makes bit 7 set
	res		7, c					// only clear it if the bit should be cleared
output_match1:
	scf
output_match2:
	push	hl						// address compressed data on stack

	ld		h, d
	ld		l, e					// destination address in HL...
	sbc		hl, bc					// calculate source address, keep the required CF in mind! (length was stored length-2)

	// ld 		b, iyh
	.db 0xFD, 0x44
	// ld 		c, iyl
	.db 0xFD, 0x4D 

	ldir							// transfer data
	ldi								// transfer last byte (length was stored length-2)

	pop		hl						// address compressed data back from stack

#ifdef BITBUSTER_OPTIMIZE_SPEED
	GET_BIT_FROM_BITSTREAM			// get compression type bit
	jp		c, output_compressed	// if set, we got lz77 compression
	ldi								// copy byte from compressed data to destination (literal byte)
	GET_BIT_FROM_BITSTREAM			// get compression type bit
	jp		c, output_compressed	// if set, we got lz77 compression
	ldi								// copy byte from compressed data to destination (literal byte)
#endif

	jp	depack_loop
__endasm;
}

//-----------------------------------------------------------------------------
// Unpack Bitbuster 2 compressed data directly to VRAM (first block only)
void Bitbuster2_UnpackToVRAM(const void* source, COMPRESS_VRAM_PARAM) __NAKED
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
	ld		(_g_Bitbuster2VRAMCopy+0), a
	ld		(_g_Bitbuster2VRAMCopy+1), de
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

	inc		hl						// skip number of blocks and block size
	inc		hl
	inc		hl
	ld		a, #128

v_depack_loop:
	GET_BIT_FROM_BITSTREAM
	jp		c, v_output_compressed
	ld		c, #P_VDP_DATA
	outi
	inc		de
	jp		v_depack_loop

v_output_compressed:
	ld		bc, #1
v_get_gamma_value:
	GET_BIT_FROM_BITSTREAM
	jr 		nc, v_get_gamma_value_end
	GET_BIT_FROM_BITSTREAM
	rl		c
	rl		b
	jp 		nc, v_get_gamma_value	// end of block marker on overflow
	COMPRESS_EI_F
	ret

v_get_gamma_value_end:
	// ld 		iyh, b
	.db 0xFD, 0x60
	// ld 		iyl, c
	.db 0xFD, 0x69

	ld		c, (hl)
	inc		hl
	ld		b, #0
	bit		7, c
	jr		z, v_output_match1
	GET_BIT_FROM_BITSTREAM
	rl		b
	GET_BIT_FROM_BITSTREAM
	rl		b
	GET_BIT_FROM_BITSTREAM
	rl		b
	GET_BIT_FROM_BITSTREAM
	jp		c, v_output_match2
	res		7, c
v_output_match1:
	scf
v_output_match2:
	push	hl
	ld		h, d
	ld		l, e
	sbc		hl, bc
	// ld 		b, iyh
	.db 0xFD, 0x44
	// ld 		c, iyl
	.db 0xFD, 0x4D 
	inc		bc
	push	af
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	call	bitbuster2_vram_copy17				// Z: copy done across banks
	jr		z, bitbuster2_vram_copy_end
#endif
bitbuster2_vram_copy_loop:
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
	jp		pe, bitbuster2_vram_copy_loop
#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
	ld		de, (_g_Bitbuster2VRAMCopy+3)
bitbuster2_vram_copy_end:
#endif
	pop		af
	pop		hl
	jp		v_depack_loop

#if (COMPRESS_VRAM_ADDR == VDP_VRAM_ADDR_17)
// 17-bit copy setup (HL: source, DE: destination, BC: length)
bitbuster2_vram_copy17:
	ld		(_g_Bitbuster2VRAMCopy+3), hl
	ld		(_g_Bitbuster2VRAMCopy+5), bc
	// Destination high bit: start high bit, +1 if the low address wrapped
	ld		hl, (_g_Bitbuster2VRAMCopy+1)
	ld		a, e
	sub		l
	ld		a, d
	sbc		a, h
	ld		a, (_g_Bitbuster2VRAMCopy+0)
	adc		a, #0
	ld		(_g_Bitbuster2VRAMCopy+8), a
	ld		c, a
	// Source high bit: destination high bit, -1 if the source is above the destination (wrapped)
	ld		hl, (_g_Bitbuster2VRAMCopy+3)
	ld		a, e
	sub		l
	ld		a, d
	sbc		a, h
	ld		a, c
	sbc		a, #0
	ld		(_g_Bitbuster2VRAMCopy+7), a
	add		a, a
	add		a, a
	ld		b, a
	ld		a, h
	rlca
	rlca
	and		#0x03
	or		b
	ld		b, a					// B = source 16 KB bank
	ld		hl, (_g_Bitbuster2VRAMCopy+5)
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
	jr		nz, bitbuster2_vram_copy17_slow
	// Same bank for the whole copy: setup the 14-bit copy (end destination in context)
	COMPRESS_DI_L
	out		(P_VDP_REG), a
	ld		a, #VDP_REG(14)
	COMPRESS_EI_L
	out		(P_VDP_REG), a
	ld		hl, (_g_Bitbuster2VRAMCopy+5)
	add		hl, de
	ex		de, hl
	ld		bc, (_g_Bitbuster2VRAMCopy+3)
	ld		(_g_Bitbuster2VRAMCopy+3), de
	ld		a, h
	and		#0x3F
	ld		d, a
	ld		e, l
	ld		a, b
	and		#0x3F
	ld		h, a
	ld		l, c
	ld		bc, (_g_Bitbuster2VRAMCopy+5)
	inc		a						// NZ
	ret

	// Copy across banks: set both 17-bit addresses for each byte
bitbuster2_vram_copy17_slow:
	ld		hl, (_g_Bitbuster2VRAMCopy+3)
bitbuster2_vram_copy17_loop:
	ld		a, (_g_Bitbuster2VRAMCopy+7)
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
	ld		a, (_g_Bitbuster2VRAMCopy+8)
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
	jr		nz, bitbuster2_vram_copy17_src
	ld		a, (_g_Bitbuster2VRAMCopy+7)
	inc		a
	ld		(_g_Bitbuster2VRAMCopy+7), a
bitbuster2_vram_copy17_src:
	inc		de
	ld		a, d
	or		e
	jr		nz, bitbuster2_vram_copy17_dst
	ld		a, (_g_Bitbuster2VRAMCopy+8)
	inc		a
	ld		(_g_Bitbuster2VRAMCopy+8), a
bitbuster2_vram_copy17_dst:
	ld		bc, (_g_Bitbuster2VRAMCopy+5)
	dec		bc
	ld		(_g_Bitbuster2VRAMCopy+5), bc
	ld		a, b
	or		c
	jr		nz, bitbuster2_vram_copy17_loop
	ret								// Z
#endif
__endasm;
}
