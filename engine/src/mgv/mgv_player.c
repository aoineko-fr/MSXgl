// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄  ▄▄ ▄  ▄▄▄  ▄ ▄
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██  ██ █ ██   ██▀█
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ▀█▄ ▀█▀  ▀█▄█ ██ █
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// MGV video player (format version 1.2)
//─────────────────────────────────────────────────────────────────────────────
#include "mgv_player.h"
#include "vdp.h"

//=============================================================================
// READ-ONLY DATA
//=============================================================================

#if (MGV_HAS_HEADER)
// File ident data
const u8 g_MGV_Ident[3] = { 'M', 'G', 'V' };
#endif

// Function prototypes
void MGV_DefaultEventCallback(u8 event);
bool MGV_DecodeFrame();

//=============================================================================
// MEMORY DATA
//=============================================================================

#if (MGV_HAS_HEADER)
const MGV_Header* g_MGV_Header;
#endif
const u8* g_MGV_Start;		// Start address of the video
const u8* g_MGV_Pointer;	// Opcode pointer
MGV_EventCallback g_MGV_EventCallback = MGV_DefaultEventCallback;
u8 g_MGV_Counter;			// Screen frame counter
u8 g_MGV_Timer = 5;			// Number of screen frames between 2 video frames
u8 g_MGV_Flag = 0;			// Player flags
#if (MGV_USE_DOUBLE_BUFFER)
u8 g_MGV_Page14;			// R#14 bits of the page where the next frame is decoded (hidden page)
#endif

//=============================================================================
// FUNCTIONS
//=============================================================================

//-----------------------------------------------------------------------------
// Default event callback
void MGV_DefaultEventCallback(u8 event)
{
	event;
}

#if (MGV_USE_DOUBLE_BUFFER)
//-----------------------------------------------------------------------------
// Display the page where the last frame has been decoded and swap the hidden page.
// Called from the interruption handler: VDP register is written without re-enabling interruptions
// (VDP_SetPage() can't be used as it re-enables them), and its backup is updated.
void MGV_SwitchPage() __NAKED
{
__asm
	ld		a, (_g_MGV_Page14)
	ld		b, a
	or		a, a
	ld		a, #0x1F					// R#2 value for page 0
	jr		z, mgv_show_page
	ld		a, #0x3F					// R#2 value for page 1
mgv_show_page:
	ld		(_g_VDP_REGSAV + 2), a		// R#2 backup
	out		(P_VDP_ADDR), a
	ld		a, #VDP_REG(2)
	out		(P_VDP_ADDR), a
	ld		a, #MGV_PAGE_BIT
	xor		a, b
	ld		(_g_MGV_Page14), a			// The previously displayed page becomes the hidden one
	ret
__endasm;
}
#endif

//-----------------------------------------------------------------------------
// Apply the palette of an end of frame command (F8/F9), if any.
// The palette is read where the decoder stopped (g_MGV_Pointer), then skipped.
// Called from the interruption handler: VDP registers are written without re-enabling interruptions.
void MGV_ApplyPalette() __NAKED
{
__asm
	ld		hl, (_g_MGV_Pointer)
	ld		a, (hl)
	cp		a, #0xF8					// MGV_CMD_END_FRAME_PAL
	jr		z, mgv_apply_pal_full
	cp		a, #0xF9					// MGV_CMD_END_FRAME_PAL_N
	ret		nz							// No palette to apply
	inc		hl
	ld		a, (hl)						// First color index
	inc		hl
	ld		b, (hl)						// Number of colors
	jr		mgv_apply_pal_send
mgv_apply_pal_full:
	xor		a, a						// First color index
	ld		b, #16						// Number of colors
mgv_apply_pal_send:
	inc		hl							// Colors data
	out		(P_VDP_REG), a
	ld		a, #VDP_REG(16)
	out		(P_VDP_REG), a
	ld		a, b
	add		a, a
	ld		b, a						// Data size
	ld		c, #P_VDP_PAL
	otir
	ld		(_g_MGV_Pointer), hl		// Next frame data
	ret
__endasm;
}

//-----------------------------------------------------------------------------
// Function to be called in the interruption handler
// The decoder is stopped while the ready flag is set: the video data can be safely read here.
void MGV_VBlankHandler()
{
	if (!(g_MGV_Flag & MGV_FLAG_PLAY))
		return;

	g_MGV_Counter++;

	if (!(g_MGV_Flag & MGV_FLAG_PENDING)) // No decoded frame waiting
		return;

#if (MGV_USE_DOUBLE_BUFFER)
	if (g_MGV_Counter < g_MGV_Timer) // Display time of the previous frame not reached yet
		return;
	g_MGV_Counter = 0;
	MGV_SwitchPage();
#endif

	MGV_ApplyPalette(); // Palette of the frame that has just been displayed (double buffer) or decoded (single buffer)
	g_MGV_Flag &= ~MGV_FLAG_PENDING;
}

//-----------------------------------------------------------------------------
// Start video playback.
bool MGV_Play(const void* addr)
{
	g_MGV_Start = (const u8*)addr;

#if (MGV_HAS_HEADER)
	const MGV_Header* header = (const MGV_Header*)addr;
	g_MGV_Header = header;

	// Check MGV signature
	for (u8 i = 0; i < sizeof(g_MGV_Ident); ++i)
		if (header->Sign[i] != g_MGV_Ident[i])
			return FALSE;
	// Check file format version
	if ((header->Flag & MGV_VERSION_MASK) != MGV_VERSION)
		return FALSE;

	if (header->Flag & MGV_IMAGE_HEADER) // The video format is fixed: only replay data are used
	{
		g_MGV_Start += sizeof(MGV_Header);
		g_MGV_Timer = header->Replay & MGV_FRAME_SKIP_MASK;
		g_MGV_Flag = header->Replay; // MGV_FLAG_LOOP is the header's MGV_LOOP bit
	}
	else
	{
		g_MGV_Start += 4;
	}
#endif

	g_MGV_Flag &= MGV_FLAG_LOOP; // Keep only the loop flag
	g_MGV_Flag |= MGV_FLAG_PLAY;
	g_MGV_Pointer = g_MGV_Start;
	g_MGV_Counter = g_MGV_Timer;

#if (MGV_USE_DOUBLE_BUFFER)
	g_MGV_Page14 = MGV_PAGE_BIT; // Decode the first frame in page 1 while page 0 is displayed
	VDP_SetPage(0);
#endif

	return TRUE;
}

//-----------------------------------------------------------------------------
// Decode a frame of video
void MGV_Decode()
{
	if (!(g_MGV_Flag & MGV_FLAG_PLAY))
		return;

	if (g_MGV_Flag & MGV_FLAG_PENDING) // Previous frame not handled by MGV_VBlankHandler yet
		return;

#if (!MGV_USE_DOUBLE_BUFFER)
	if (g_MGV_Counter < g_MGV_Timer) // Display time of the previous frame not reached yet
		return;
	g_MGV_Counter = 0;
#endif

	if (MGV_DecodeFrame())
		g_MGV_Flag |= MGV_FLAG_PENDING;
}

//-----------------------------------------------------------------------------
// Decode one frame of video data
//
// Registers usage in the decoding loop:
//   HL - Video data pointer
//   DE - VRAM address of the next byte to write (A15~A0 in the current page)
//   C  - VDP data port
//
// Return:
//   A - TRUE if a frame has been decoded, FALSE if the end of the video has been reached (without loop)
bool MGV_DecodeFrame() __NAKED
{
__asm
	ld		de, #MGV_FRAME_START
	call	mgv_set_vram_full
	ld		hl, (_g_MGV_Pointer)
	ld		c, #P_VDP_DATA
	jp		mgv_decode_loop			// 11

	//.........................................................................
	// 80~FF: Copy n bytes or extended commands (A = cmd * 2)
mgv_cmd_high:
	jp		m, mgv_cmd_ext				// 11		C0~FF: Extended commands

	//.........................................................................
	// 80~BF: Copy n bytes [1:63]
	rrca								//  5		A = n
	ld		b, a						//  5
	add		a, e						//  5
	ld		e, a						//  5
	jr		nc, mgv_copy_6b_send		// 13|8
	inc		d							//  5
mgv_copy_6b_send:
	otir								// 23*n-5

	//.........................................................................
	// Main command dispatch (also used after a copy)
mgv_decode_loop:
	ld		a, (hl)						//  8
	inc		hl							//  7
	add		a, a						//  5		A = cmd * 2
	jr		c, mgv_cmd_high			// 13|8		80~FF: Copy n bytes or extended commands
	jp		m, mgv_cmd_fill			// 11		40~7F: Fill n bytes

	//.........................................................................
	// 00~3F: Skip n bytes [1:63] (A = n * 2)
mgv_cmd_skip:
	rrca								//  5		A = n
mgv_skip_8b:							// A = number of bytes to skip
	add		a, e						//  5
	ld		e, a						//  5
	jr		c, mgv_skip_carry			// 13|8
mgv_set_vram_14b:						// A = E (R#14 is unchanged)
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
	jr		c, mgv_cmd_high			// 13|8		80~FF: Copy n bytes or extended commands
	jp		m, mgv_cmd_fill			// 11		40~7F: Fill n bytes
	jp		mgv_cmd_skip				// 11		00~3F: Skip n bytes (not generated by the encoder)
mgv_skip_carry:
	inc		d							//  5
	ld		a, d						//  5
	and		a, #0x3F					//  8
	jr		z, mgv_skip_16k			// 13|8		16 KB boundary crossed: R#14 must be updated
	ld		a, e						//  5
	jp		mgv_set_vram_14b			// 11
mgv_skip_16k:
	call	mgv_set_vram_full			// 18
	jp		mgv_decode_loop			// 11

	//.........................................................................
	// 40~7F: Fill n bytes [1:63] (A = (0x40 + n) * 2)
mgv_cmd_fill:
	rrca								//  5
	and		a, #0x3F					//  8		A = n
	ld		b, a						//  5
	add		a, e						//  5
	ld		e, a						//  5
	jr		nc, mgv_fill_6b_send		// 13|8
	inc		d							//  5
mgv_fill_6b_send:
	ld		a, (hl)						//  8
	inc		hl							//  7
mgv_fill_6b_loop:
	out		(P_VDP_DATA), a				// 12
	djnz	mgv_fill_6b_loop			// 14|9
	// Command dispatch after a fill
	ld		a, (hl)						//  8
	inc		hl							//  7
	add		a, a						//  5		A = cmd * 2
	jr		c, mgv_cmd_high			// 13|8		80~FF: Copy n bytes or extended commands
	jp		m, mgv_cmd_fill			// 11		40~7F: Fill n bytes
	// 00~3F: Skip n bytes [1:63] (A = n * 2; copy of the skip command)
	rrca								//  5		A = n
	add		a, e						//  5
	ld		e, a						//  5
	jr		c, mgv_skip_carry			// 13|8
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
	jr		c, mgv_cmd_high			// 13|8		80~FF: Copy n bytes or extended commands
	jp		m, mgv_cmd_fill			// 11		40~7F: Fill n bytes
	jp		mgv_cmd_skip				// 11		00~3F: Skip n bytes (not generated by the encoder)

	//.........................................................................
	// C0~FF: Extended commands (A = cmd * 2)
mgv_cmd_ext:
	cp		a, #0xC0					//  8		MGV_CMD_SKIP_8B * 2
	jr		z, mgv_cmd_skip_8b			// 13|8
	cp		a, #0xC2					//  8		MGV_CMD_FILL_8B * 2
	jr		z, mgv_cmd_fill_8b			// 13|8
	cp		a, #0xC4					//  8		MGV_CMD_COPY_8B * 2
	jr		z, mgv_cmd_copy_8b			// 13|8
	// Other commands: jump table (C0~DF are not valid commands)
	add		a, a						//  5		A = 0x80 + (cmd & 0x1F) * 4
	push	de							// 12
	ld		e, a						//  5
	ld		d, #0						//  8
	ld		iy, #(mgv_ext_table - 0x80)	// 16
	add		iy, de						// 17
	pop		de							// 11
	jp		(iy)						// 10

	//.........................................................................
	// E0 nn: Skip nn bytes [1:255]
mgv_cmd_skip_8b:
	ld		a, (hl)						//  8
	inc		hl							//  7
	jp		mgv_skip_8b				// 11

	//.........................................................................
	// E1 nn xx: Fill nn bytes [1:255]
mgv_cmd_fill_8b:
	ld		a, (hl)						//  8
	inc		hl							//  7
	ld		b, a						//  5
	add		a, e						//  5
	ld		e, a						//  5
	jr		nc, mgv_fill_8b_send		// 13|8
	inc		d							//  5
mgv_fill_8b_send:
	ld		a, b						//  5
	call	mgv_fill_n					// 18
	inc		hl							//  7
	jp		mgv_decode_loop			// 11

	//.........................................................................
	// E2 nn xx[]: Copy nn bytes [1:255]
mgv_cmd_copy_8b:
	ld		a, (hl)						//  8
	inc		hl							//  7
	ld		b, a						//  5
	add		a, e						//  5
	ld		e, a						//  5
	jr		nc, mgv_copy_8b_send		// 13|8
	inc		d							//  5
mgv_copy_8b_send:
	ld		a, b						//  5
	call	mgv_copy_n					// 18
	jp		mgv_decode_loop			// 11

	//.........................................................................
	// E4 nnnn: Skip nnnn bytes [1:65535]
mgv_cmd_skip_16b:
	ld		a, (hl)						//  8
	inc		hl							//  7
	add		a, e						//  5
	ld		e, a						//  5
	ld		a, (hl)						//  8
	inc		hl							//  7
	adc		a, d						//  5
	ld		d, a						//  5
	call	mgv_set_vram_full			// 18
	jp		mgv_decode_loop			// 11

	//.........................................................................
	// E5 nnnn xx: Fill nnnn bytes [1:65535]
mgv_cmd_fill_16b:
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
	jr		z, mgv_fill_16b_high		// 13|8
	push	bc							// 12
	call	mgv_fill_n					// 18
	pop		bc							// 11
mgv_fill_16b_high:
	ld		a, b						//  5
	or		a, a						//  5
	jr		z, mgv_fill_16b_end		// 13|8
mgv_fill_16b_loop:
	push	af							// 12
	xor		a, a						//  5
	call	mgv_fill_n					// 18
	pop		af							// 11
	dec		a							//  5
	jr		nz, mgv_fill_16b_loop		// 13|8
mgv_fill_16b_end:
	inc		hl							//  7
	jp		mgv_decode_loop			// 11

	//.........................................................................
	// E6 nnnn xx[]: Copy nnnn bytes [1:65535]
mgv_cmd_copy_16b:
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
	jr		z, mgv_copy_16b_high		// 13|8
	push	bc							// 12
	call	mgv_copy_n					// 18
	pop		bc							// 11
mgv_copy_16b_high:
	ld		a, b						//  5
	or		a, a						//  5
	jp		z, mgv_decode_loop			// 11
mgv_copy_16b_loop:
	push	af							// 12
	xor		a, a						//  5
	call	mgv_copy_n					// 18
	pop		af							// 11
	dec		a							//  5
	jr		nz, mgv_copy_16b_loop		// 13|8
	jp		mgv_decode_loop			// 11

	//.........................................................................
	// F8 pppp[16]: End of frame with full color palette
	// F9 ii nn pppp[nn]: End of frame with partial color palette
	// The data pointer stays on the command: the palette is applied (and skipped) by MGV_VBlankHandler
mgv_cmd_end_frame_pal:
	dec		hl							//  7

	//.........................................................................
	// FE: End of frame
mgv_cmd_end_frame:
	ld		(_g_MGV_Pointer), hl		// 17
	ld		a, #TRUE					//  8
	ret									// 11

	//.........................................................................
	// FF: End of video
mgv_cmd_end_video:
	ld		a, (_g_MGV_Flag)
	bit		MGV_FLAG_LOOP_BIT, a
	jr		z, mgv_end_video_stop
	ld		hl, (_g_MGV_Start)
	ld		a, #0xFF					// MGV_CMD_END_VIDEO
	jp		mgv_event
mgv_end_video_stop:
	res		MGV_FLAG_PLAY_BIT, a		// Stop playback
	ld		(_g_MGV_Flag), a
	dec		hl							// Stay on the end command
	ld		(_g_MGV_Pointer), hl
	xor		a, a						// FALSE
	ret

	//.........................................................................
	// F7 xx: Trigger user event xx [00:EF] (F0~FF are reserved for system events)
mgv_cmd_event:
	ld		a, (hl)						// Event ID
	inc		hl
	jp		mgv_event

	//.........................................................................
	// FC: End of segment
mgv_cmd_end_segment:
	ld		a, #0xFC					// MGV_CMD_END_SEGMENT

	//.........................................................................
	// Call the event callback (A = event ID)
mgv_event:
	ld		(_g_MGV_Pointer), hl
	push	de
	ld		hl, (_g_MGV_EventCallback)
	call	mgv_call_hl
	pop		de
	call	mgv_set_vram_full			// The callback may have changed the VRAM address
	ld		hl, (_g_MGV_Pointer)		// The callback may have changed the data pointer
	ld		c, #P_VDP_DATA
	jp		mgv_decode_loop
mgv_call_hl:
	jp		(hl)

	//.........................................................................
	// Extended commands jump table (E0~FF)
mgv_ext_table:
	jp		mgv_cmd_skip_8b			// E0	Skip nn bytes
	.db		0
	jp		mgv_cmd_fill_8b			// E1	Fill nn bytes
	.db		0
	jp		mgv_cmd_copy_8b			// E2	Copy nn bytes
	.db		0
	jp		mgv_decode_loop			// E3	--
	.db		0
	jp		mgv_cmd_skip_16b			// E4	Skip nnnn bytes
	.db		0
	jp		mgv_cmd_fill_16b			// E5	Fill nnnn bytes
	.db		0
	jp		mgv_cmd_copy_16b			// E6	Copy nnnn bytes
	.db		0
	jp		mgv_decode_loop			// E7	--
	.db		0
	jp		mgv_decode_loop			// E8	--
	.db		0
	jp		mgv_decode_loop			// E9	--
	.db		0
	jp		mgv_decode_loop			// EA	--
	.db		0
	jp		mgv_decode_loop			// EB	--
	.db		0
	jp		mgv_decode_loop			// EC	--
	.db		0
	jp		mgv_decode_loop			// ED	--
	.db		0
	jp		mgv_decode_loop			// EE	--
	.db		0
	jp		mgv_decode_loop			// EF	--
	.db		0
	jp		mgv_decode_loop			// F0	Set Pattern table (not supported)
	.db		0
	jp		mgv_decode_loop			// F1	Set Color table (not supported)
	.db		0
	jp		mgv_decode_loop			// F2	Set Layout table (not supported)
	.db		0
	jp		mgv_decode_loop			// F3	--
	.db		0
	jp		mgv_decode_loop			// F4	--
	.db		0
	jp		mgv_decode_loop			// F5	--
	.db		0
	jp		mgv_decode_loop			// F6	--
	.db		0
	jp		mgv_cmd_event				// F7	Trigger event
	.db		0
	jp		mgv_cmd_end_frame_pal		// F8	End of frame with full color palette
	.db		0
	jp		mgv_cmd_end_frame_pal		// F9	End of frame with partial color palette
	.db		0
	jp		mgv_decode_loop			// FA	--
	.db		0
	jp		mgv_decode_loop			// FB	--
	.db		0
	jp		mgv_cmd_end_segment		// FC	End of segment
	.db		0
	jp		mgv_decode_loop			// FD	End of line (not supported)
	.db		0
	jp		mgv_cmd_end_frame			// FE	End of frame
	.db		0
	jp		mgv_cmd_end_video			// FF	End of video
	.db		0

	//.........................................................................
	// Set the full VRAM write address (A16~A0)
	// Input: DE = VRAM address in the current page
mgv_set_vram_full:
#if (MGV_USE_DOUBLE_BUFFER)
	ld		a, (_g_MGV_Page14)			// 14
	ld		b, a						//  5
#endif
	ld		a, d						//  5
	rlca								//  5
	rlca								//  5
	and		a, #0x03					//  8
#if (MGV_USE_DOUBLE_BUFFER)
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
mgv_copy_n:
	neg									// 10		A = 256 - n
	add		a, a						//  5
	ld		c, a						//  5
	ld		a, #0						//  8
	adc		a, a						//  5
	ld		b, a						//  5		BC = (256 - n) * 2
	ld		iy, #mgv_copy_table		// 16
	add		iy, bc						// 17
	ld		c, #P_VDP_DATA				//  8
	jp		(iy)						// 10
mgv_copy_table:
	.rept 256
	outi								// 18
	.endm
	ret									// 11

	//.........................................................................
	// Fill n bytes in VRAM
	// Input: A = number of bytes (0 = 256), (HL) = value
mgv_fill_n:
	neg									// 10		A = 256 - n
	ld		c, a						//  5
	ld		b, #0						//  8
	ld		iy, #mgv_fill_table		// 16
	add		iy, bc						// 17
	add		iy, bc						// 17
	add		iy, bc						// 17		IY = table + (256 - n) * 3
	ld		c, #P_VDP_DATA				//  8
	ld		a, (hl)						//  8
	jp		(iy)						// 10
mgv_fill_table:
	.rept 256
	out		(P_VDP_DATA), a				// 12
	nop									//  5
	.endm
	ret									// 11
__endasm;
}
