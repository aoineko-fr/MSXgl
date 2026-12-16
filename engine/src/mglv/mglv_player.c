// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄  ▄▄ ▄  ▄▄▄  ▄ ▄
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██  ██ █ ██   ██▀█
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ▀█▄ ▀█▀  ▀█▄█ ██ █
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// MGLV video player (format version 1.2)
//─────────────────────────────────────────────────────────────────────────────
#include "mglv_player.h"
#include "vdp.h"

//=============================================================================
// READ-ONLY DATA
//=============================================================================

#if (MGLV_HAS_HEADER)
// File ident data
const u8 g_MGLV_Ident[3] = { 'M', 'G', 'V' };
#endif

// Function prototypes
void MGLV_DefaultEventCallback(u8 event);
bool MGLV_DecodeFrame();

//=============================================================================
// MEMORY DATA
//=============================================================================

#if (MGLV_HAS_HEADER)
const MGLV_Header* g_MGLV_Header;
#endif
const u8* g_MGLV_Start;
const u8* g_MGLV_Pointer;
MGLV_EventCallback g_MGLV_EventCallback = MGLV_DefaultEventCallback;
u8 g_MGLV_Counter;
u8 g_MGLV_Timer = 5;
u8 g_MGLV_Flag = 0;			// Player flags (MGLV_FLAG_LOOP, MGLV_FLAG_READY)
#if (MGLV_USE_DOUBLE_BUFFER)
u8 g_MGLV_Page14;			// R#14 bits of the page where the next frame is decoded (hidden page)
#endif

//=============================================================================
// FUNCTIONS
//=============================================================================

//-----------------------------------------------------------------------------
// Default event callback
void MGLV_DefaultEventCallback(u8 event)
{
	event;
}

#if (MGLV_USE_DOUBLE_BUFFER)
//-----------------------------------------------------------------------------
// Display the page where the last frame has been decoded and swap the hidden page.
// Called from the interruption handler: VDP register is written without re-enabling interruptions
// (VDP_SetPage() can't be used as it re-enables them), and its backup is updated.
void MGLV_SwitchPage() __NAKED
{
__asm
	ld		a, (_g_MGLV_Page14)
	ld		b, a
	or		a, a
	ld		a, #0x1F					// R#2 value for page 0
	jr		z, mglv_show_page
	ld		a, #0x3F					// R#2 value for page 1
mglv_show_page:
	ld		(_g_VDP_REGSAV + 2), a		// R#2 backup
	out		(P_VDP_ADDR), a
	ld		a, #VDP_REG(2)
	out		(P_VDP_ADDR), a
	ld		a, #MGLV_PAGE_BIT
	xor		a, b
	ld		(_g_MGLV_Page14), a			// The previously displayed page becomes the hidden one
	ret
__endasm;
}
#endif

//-----------------------------------------------------------------------------
// Apply the palette of an end of frame command (F8/F9), if any.
// The palette is read where the decoder stopped (g_MGLV_Pointer), then skipped.
// Called from the interruption handler: VDP registers are written without re-enabling interruptions.
void MGLV_ApplyPalette() __NAKED
{
__asm
	ld		hl, (_g_MGLV_Pointer)
	ld		a, (hl)
	cp		a, #0xF8					// MGLV_CMD_END_FRAME_PAL
	jr		z, mglv_apply_pal_full
	cp		a, #0xF9					// MGLV_CMD_END_FRAME_PAL_N
	ret		nz							// No palette to apply
	inc		hl
	ld		a, (hl)						// First color index
	inc		hl
	ld		b, (hl)						// Number of colors
	jr		mglv_apply_pal_send
mglv_apply_pal_full:
	xor		a, a						// First color index
	ld		b, #16						// Number of colors
mglv_apply_pal_send:
	inc		hl							// Colors data
	out		(P_VDP_REG), a
	ld		a, #VDP_REG(16)
	out		(P_VDP_REG), a
	ld		a, b
	add		a, a
	ld		b, a						// Data size
	ld		c, #P_VDP_PAL
	otir
	ld		(_g_MGLV_Pointer), hl		// Next frame data
	ret
__endasm;
}

//-----------------------------------------------------------------------------
// Function to be called in the interruption handler
// The decoder is stopped while the ready flag is set: the movie data can be safely read here.
void MGLV_VBlankHandler()
{
	g_MGLV_Counter++;

	if (!(g_MGLV_Flag & MGLV_FLAG_READY)) // No decoded frame waiting
		return;

#if (MGLV_USE_DOUBLE_BUFFER)
	if (g_MGLV_Counter < g_MGLV_Timer) // Display time of the previous frame not reached yet
		return;
	g_MGLV_Counter = 0;
	MGLV_SwitchPage();
#endif

	MGLV_ApplyPalette(); // Palette of the frame that has just been displayed (double buffer) or decoded (single buffer)
	g_MGLV_Flag &= ~MGLV_FLAG_READY;
}

//-----------------------------------------------------------------------------
// Start movie playback.
bool MGLV_Play(const void* addr)
{
	g_MGLV_Start = (const u8*)addr;

#if (MGLV_HAS_HEADER)
	const MGLV_Header* header = (const MGLV_Header*)addr;
	g_MGLV_Header = header;

	// Check MGV signature
	for (u8 i = 0; i < sizeof(g_MGLV_Ident); ++i)
		if (header->Sign[i] != g_MGLV_Ident[i])
			return FALSE;
	// Check file format version
	if ((header->Flag & MGLV_VERSION_MASK) != MGLV_VERSION)
		return FALSE;

	if (header->Flag & MGLV_IMAGE_HEADER) // The video format is fixed: only replay data are used
	{
		g_MGLV_Start += sizeof(MGLV_Header);
		g_MGLV_Timer = header->Replay & MGLV_FRAME_SKIP_MASK;
		g_MGLV_Flag = header->Replay; // MGLV_FLAG_LOOP is the header's MGLV_LOOP bit
	}
	else
	{
		g_MGLV_Start += 4;
	}
#endif

	g_MGLV_Flag &= MGLV_FLAG_LOOP; // Keep only the loop flag
	g_MGLV_Pointer = g_MGLV_Start;
	g_MGLV_Counter = g_MGLV_Timer;

#if (MGLV_USE_DOUBLE_BUFFER)
	g_MGLV_Page14 = MGLV_PAGE_BIT; // Decode the first frame in page 1 while page 0 is displayed
	VDP_SetPage(0);
#endif

	return TRUE;
}

//-----------------------------------------------------------------------------
// Decode a frame of movie
void MGLV_Decode()
{
	if (g_MGLV_Flag & MGLV_FLAG_READY) // Previous frame not handled by MGLV_VBlankHandler yet
		return;

#if (!MGLV_USE_DOUBLE_BUFFER)
	if (g_MGLV_Counter < g_MGLV_Timer) // Display time of the previous frame not reached yet
		return;
	g_MGLV_Counter = 0;
#endif

	if (MGLV_DecodeFrame())
		g_MGLV_Flag |= MGLV_FLAG_READY;
}

//-----------------------------------------------------------------------------
// Decode one frame of movie data
//
// Registers usage in the decoding loop:
//   HL - Movie data pointer
//   DE - VRAM address of the next byte to write (A15~A0 in the current page)
//   C  - VDP data port
//
// Return:
//   A - TRUE if a frame has been decoded, FALSE if the end of the movie has been reached (without loop)
bool MGLV_DecodeFrame() __NAKED
{
__asm
	ld		de, #MGLV_FRAME_START
	call	mglv_set_vram_full
	ld		hl, (_g_MGLV_Pointer)
	ld		c, #P_VDP_DATA
	jp		mglv_decode_loop			// 11

	//.........................................................................
	// 80~FF: Copy n bytes or extended commands (A = cmd * 2)
mglv_cmd_high:
	jp		m, mglv_cmd_ext				// 11		C0~FF: Extended commands

	//.........................................................................
	// 80~BF: Copy n bytes [1:63]
	rrca								//  5		A = n
	ld		b, a						//  5
	add		a, e						//  5
	ld		e, a						//  5
	jr		nc, mglv_copy_6b_send		// 13|8
	inc		d							//  5
mglv_copy_6b_send:
	otir								// 23*n-5

	//.........................................................................
	// Main command dispatch (also used after a copy)
mglv_decode_loop:
	ld		a, (hl)						//  8
	inc		hl							//  7
	add		a, a						//  5		A = cmd * 2
	jr		c, mglv_cmd_high			// 13|8		80~FF: Copy n bytes or extended commands
	jp		m, mglv_cmd_fill			// 11		40~7F: Fill n bytes

	//.........................................................................
	// 00~3F: Skip n bytes [1:63] (A = n * 2)
mglv_cmd_skip:
	rrca								//  5		A = n
mglv_skip_8b:							// A = number of bytes to skip
	add		a, e						//  5
	ld		e, a						//  5
	jr		c, mglv_skip_carry			// 13|8
mglv_set_vram_14b:						// A = E (R#14 is unchanged)
	di									//  5
	out		(P_VDP_ADDR), a				// 12		A7~A0
	ld		a, d						//  5
	and		a, #0x3F					//  8
	or		a, #F_VDP_WRIT				//  8
	ei									//  5
	out		(P_VDP_ADDR), a				// 12		A13~A8 + write flag
	// Command dispatch after a skip
	ld		a, (hl)						//  8
	inc		hl							//  7
	add		a, a						//  5		A = cmd * 2
	jr		c, mglv_cmd_high			// 13|8		80~FF: Copy n bytes or extended commands
	jp		m, mglv_cmd_fill			// 11		40~7F: Fill n bytes
	jp		mglv_cmd_skip				// 11		00~3F: Skip n bytes (not generated by the encoder)
mglv_skip_carry:
	inc		d							//  5
	ld		a, d						//  5
	and		a, #0x3F					//  8
	jr		z, mglv_skip_16k			// 13|8		16 KB boundary crossed: R#14 must be updated
	ld		a, e						//  5
	jp		mglv_set_vram_14b			// 11
mglv_skip_16k:
	call	mglv_set_vram_full			// 18
	jp		mglv_decode_loop			// 11

	//.........................................................................
	// 40~7F: Fill n bytes [1:63] (A = (0x40 + n) * 2)
mglv_cmd_fill:
	rrca								//  5
	and		a, #0x3F					//  8		A = n
	ld		b, a						//  5
	add		a, e						//  5
	ld		e, a						//  5
	jr		nc, mglv_fill_6b_send		// 13|8
	inc		d							//  5
mglv_fill_6b_send:
	ld		a, (hl)						//  8
	inc		hl							//  7
mglv_fill_6b_loop:
	out		(P_VDP_DATA), a				// 12
	djnz	mglv_fill_6b_loop			// 14|9
	// Command dispatch after a fill
	ld		a, (hl)						//  8
	inc		hl							//  7
	add		a, a						//  5		A = cmd * 2
	jr		c, mglv_cmd_high			// 13|8		80~FF: Copy n bytes or extended commands
	jp		m, mglv_cmd_fill			// 11		40~7F: Fill n bytes
	// 00~3F: Skip n bytes [1:63] (A = n * 2; copy of the skip command)
	rrca								//  5		A = n
	add		a, e						//  5
	ld		e, a						//  5
	jr		c, mglv_skip_carry			// 13|8
	di									//  5
	out		(P_VDP_ADDR), a				// 12		A7~A0
	ld		a, d						//  5
	and		a, #0x3F					//  8
	or		a, #F_VDP_WRIT				//  8
	ei									//  5
	out		(P_VDP_ADDR), a				// 12		A13~A8 + write flag
	// Command dispatch after a skip (copy)
	ld		a, (hl)						//  8
	inc		hl							//  7
	add		a, a						//  5		A = cmd * 2
	jr		c, mglv_cmd_high			// 13|8		80~FF: Copy n bytes or extended commands
	jp		m, mglv_cmd_fill			// 11		40~7F: Fill n bytes
	jp		mglv_cmd_skip				// 11		00~3F: Skip n bytes (not generated by the encoder)

	//.........................................................................
	// C0~FF: Extended commands (A = cmd * 2)
mglv_cmd_ext:
	cp		a, #0xC0					//  8		MGLV_CMD_SKIP_8B * 2
	jr		z, mglv_cmd_skip_8b			// 13|8
	cp		a, #0xC2					//  8		MGLV_CMD_FILL_8B * 2
	jr		z, mglv_cmd_fill_8b			// 13|8
	cp		a, #0xC4					//  8		MGLV_CMD_COPY_8B * 2
	jr		z, mglv_cmd_copy_8b			// 13|8
	// Other commands: jump table (C0~DF are not valid commands)
	add		a, a						//  5		A = 0x80 + (cmd & 0x1F) * 4
	push	de							// 12
	ld		e, a						//  5
	ld		d, #0						//  8
	ld		iy, #(mglv_ext_table - 0x80)	// 16
	add		iy, de						// 17
	pop		de							// 11
	jp		(iy)						// 10

	//.........................................................................
	// E0 nn: Skip nn bytes [1:255]
mglv_cmd_skip_8b:
	ld		a, (hl)						//  8
	inc		hl							//  7
	jp		mglv_skip_8b				// 11

	//.........................................................................
	// E1 nn xx: Fill nn bytes [1:255]
mglv_cmd_fill_8b:
	ld		a, (hl)						//  8
	inc		hl							//  7
	ld		b, a						//  5
	add		a, e						//  5
	ld		e, a						//  5
	jr		nc, mglv_fill_8b_send		// 13|8
	inc		d							//  5
mglv_fill_8b_send:
	ld		a, b						//  5
	call	mglv_fill_n					// 18
	inc		hl							//  7
	jp		mglv_decode_loop			// 11

	//.........................................................................
	// E2 nn xx[]: Copy nn bytes [1:255]
mglv_cmd_copy_8b:
	ld		a, (hl)						//  8
	inc		hl							//  7
	ld		b, a						//  5
	add		a, e						//  5
	ld		e, a						//  5
	jr		nc, mglv_copy_8b_send		// 13|8
	inc		d							//  5
mglv_copy_8b_send:
	ld		a, b						//  5
	call	mglv_copy_n					// 18
	jp		mglv_decode_loop			// 11

	//.........................................................................
	// E4 nnnn: Skip nnnn bytes [1:65535]
mglv_cmd_skip_16b:
	ld		a, (hl)						//  8
	inc		hl							//  7
	add		a, e						//  5
	ld		e, a						//  5
	ld		a, (hl)						//  8
	inc		hl							//  7
	adc		a, d						//  5
	ld		d, a						//  5
	call	mglv_set_vram_full			// 18
	jp		mglv_decode_loop			// 11

	//.........................................................................
	// E5 nnnn xx: Fill nnnn bytes [1:65535]
mglv_cmd_fill_16b:
	ld		a, (hl)						//  8
	inc		hl							//  7
	ld		b, (hl)						//  8
	inc		hl							//  7
										// B:A = number of bytes; (HL) = value
	push	af							// 12
	add		a, e						//  5
	ld		e, a						//  5
	ld		a, b						//  5
	adc		a, d						//  5
	ld		d, a						//  5
	pop		af							// 11
	or		a, a						//  5
	jr		z, mglv_fill_16b_high		// 13|8
	push	bc							// 12
	call	mglv_fill_n					// 18
	pop		bc							// 11
mglv_fill_16b_high:
	ld		a, b						//  5
	or		a, a						//  5
	jr		z, mglv_fill_16b_end		// 13|8
mglv_fill_16b_loop:
	push	af							// 12
	xor		a, a						//  5
	call	mglv_fill_n					// 18
	pop		af							// 11
	dec		a							//  5
	jr		nz, mglv_fill_16b_loop		// 13|8
mglv_fill_16b_end:
	inc		hl							//  7
	jp		mglv_decode_loop			// 11

	//.........................................................................
	// E6 nnnn xx[]: Copy nnnn bytes [1:65535]
mglv_cmd_copy_16b:
	ld		a, (hl)						//  8
	inc		hl							//  7
	ld		b, (hl)						//  8
	inc		hl							//  7
										// B:A = number of bytes
	push	af							// 12
	add		a, e						//  5
	ld		e, a						//  5
	ld		a, b						//  5
	adc		a, d						//  5
	ld		d, a						//  5
	pop		af							// 11
	or		a, a						//  5
	jr		z, mglv_copy_16b_high		// 13|8
	push	bc							// 12
	call	mglv_copy_n					// 18
	pop		bc							// 11
mglv_copy_16b_high:
	ld		a, b						//  5
	or		a, a						//  5
	jp		z, mglv_decode_loop			// 11
mglv_copy_16b_loop:
	push	af							// 12
	xor		a, a						//  5
	call	mglv_copy_n					// 18
	pop		af							// 11
	dec		a							//  5
	jr		nz, mglv_copy_16b_loop		// 13|8
	jp		mglv_decode_loop			// 11

	//.........................................................................
	// F8 pppp[16]: End of frame with full color palette
	// F9 ii nn pppp[nn]: End of frame with partial color palette
	// The data pointer stays on the command: the palette is applied (and skipped) by MGLV_VBlankHandler
mglv_cmd_end_frame_pal:
	dec		hl							//  7

	//.........................................................................
	// FE: End of frame
mglv_cmd_end_frame:
	ld		(_g_MGLV_Pointer), hl		// 17
	ld		a, #TRUE					//  8
	ret									// 11

	//.........................................................................
	// FF: End of movie
mglv_cmd_end_video:
	ld		a, (_g_MGLV_Flag)
	bit		MGLV_FLAG_LOOP_BIT, a
	jr		z, mglv_end_video_stop
	ld		hl, (_g_MGLV_Start)
	ld		a, #0xFF					// MGLV_CMD_END_VIDEO
	jp		mglv_event
mglv_end_video_stop:
	dec		hl							// Stay on the end command
	ld		(_g_MGLV_Pointer), hl
	xor		a, a						// FALSE
	ret

	//.........................................................................
	// F7 xx: Trigger user event xx [00:EF] (F0~FF are reserved for system events)
mglv_cmd_event:
	ld		a, (hl)						// Event ID
	inc		hl
	jp		mglv_event

	//.........................................................................
	// FC: End of segment
mglv_cmd_end_segment:
	ld		a, #0xFC					// MGLV_CMD_END_SEGMENT

	//.........................................................................
	// Call the event callback (A = event ID)
mglv_event:
	ld		(_g_MGLV_Pointer), hl
	push	de
	ld		hl, (_g_MGLV_EventCallback)
	call	mglv_call_hl
	pop		de
	call	mglv_set_vram_full			// The callback may have changed the VRAM address
	ld		hl, (_g_MGLV_Pointer)		// The callback may have changed the data pointer
	ld		c, #P_VDP_DATA
	jp		mglv_decode_loop
mglv_call_hl:
	jp		(hl)

	//.........................................................................
	// Extended commands jump table (E0~FF)
mglv_ext_table:
	jp		mglv_cmd_skip_8b			// E0	Skip nn bytes
	.db		0
	jp		mglv_cmd_fill_8b			// E1	Fill nn bytes
	.db		0
	jp		mglv_cmd_copy_8b			// E2	Copy nn bytes
	.db		0
	jp		mglv_decode_loop			// E3	--
	.db		0
	jp		mglv_cmd_skip_16b			// E4	Skip nnnn bytes
	.db		0
	jp		mglv_cmd_fill_16b			// E5	Fill nnnn bytes
	.db		0
	jp		mglv_cmd_copy_16b			// E6	Copy nnnn bytes
	.db		0
	jp		mglv_decode_loop			// E7	--
	.db		0
	jp		mglv_decode_loop			// E8	--
	.db		0
	jp		mglv_decode_loop			// E9	--
	.db		0
	jp		mglv_decode_loop			// EA	--
	.db		0
	jp		mglv_decode_loop			// EB	--
	.db		0
	jp		mglv_decode_loop			// EC	--
	.db		0
	jp		mglv_decode_loop			// ED	--
	.db		0
	jp		mglv_decode_loop			// EE	--
	.db		0
	jp		mglv_decode_loop			// EF	--
	.db		0
	jp		mglv_decode_loop			// F0	Set Pattern table (not supported)
	.db		0
	jp		mglv_decode_loop			// F1	Set Color table (not supported)
	.db		0
	jp		mglv_decode_loop			// F2	Set Layout table (not supported)
	.db		0
	jp		mglv_decode_loop			// F3	--
	.db		0
	jp		mglv_decode_loop			// F4	--
	.db		0
	jp		mglv_decode_loop			// F5	--
	.db		0
	jp		mglv_decode_loop			// F6	--
	.db		0
	jp		mglv_cmd_event				// F7	Trigger event
	.db		0
	jp		mglv_cmd_end_frame_pal		// F8	End of frame with full color palette
	.db		0
	jp		mglv_cmd_end_frame_pal		// F9	End of frame with partial color palette
	.db		0
	jp		mglv_decode_loop			// FA	--
	.db		0
	jp		mglv_decode_loop			// FB	--
	.db		0
	jp		mglv_cmd_end_segment		// FC	End of segment
	.db		0
	jp		mglv_decode_loop			// FD	End of line (not supported)
	.db		0
	jp		mglv_cmd_end_frame			// FE	End of frame
	.db		0
	jp		mglv_cmd_end_video			// FF	End of movie
	.db		0

	//.........................................................................
	// Set the full VRAM write address (A16~A0)
	// Input: DE = VRAM address in the current page
mglv_set_vram_full:
#if (MGLV_USE_DOUBLE_BUFFER)
	ld		a, (_g_MGLV_Page14)			// 14
	ld		b, a						//  5
#endif
	ld		a, d						//  5
	rlca								//  5
	rlca								//  5
	and		a, #0x03					//  8
#if (MGLV_USE_DOUBLE_BUFFER)
	or		a, b						//  5
#endif
	di									//  5
	out		(P_VDP_ADDR), a				// 12		A16~A14
	ld		a, #VDP_REG(14)				//  8
	out		(P_VDP_ADDR), a				// 12
	ld		a, e						//  5
	out		(P_VDP_ADDR), a				// 12		A7~A0
	ld		a, d						//  5
	and		a, #0x3F					//  8
	or		a, #F_VDP_WRIT				//  8
	ei									//  5
	out		(P_VDP_ADDR), a				// 12		A13~A8 + write flag
	ret									// 11

	//.........................................................................
	// Copy n bytes to VRAM
	// Input: A = number of bytes (0 = 256), HL = source data
mglv_copy_n:
	neg									// 10		A = 256 - n
	add		a, a						//  5
	ld		c, a						//  5
	ld		a, #0						//  8
	adc		a, a						//  5
	ld		b, a						//  5		BC = (256 - n) * 2
	ld		iy, #mglv_copy_table		// 16
	add		iy, bc						// 17
	ld		c, #P_VDP_DATA				//  8
	jp		(iy)						// 10
mglv_copy_table:
	.rept 256
	outi								// 18
	.endm
	ret									// 11

	//.........................................................................
	// Fill n bytes in VRAM
	// Input: A = number of bytes (0 = 256), (HL) = value
mglv_fill_n:
	neg									// 10		A = 256 - n
	ld		c, a						//  5
	ld		b, #0						//  8
	ld		iy, #mglv_fill_table		// 16
	add		iy, bc						// 17
	add		iy, bc						// 17
	add		iy, bc						// 17		IY = table + (256 - n) * 3
	ld		c, #P_VDP_DATA				//  8
	ld		a, (hl)						//  8
	jp		(iy)						// 10
mglv_fill_table:
	.rept 256
	out		(P_VDP_DATA), a				// 12
	nop									//  5
	.endm
	ret									// 11
__endasm;
}
