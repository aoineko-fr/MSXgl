// ____________________________ 
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │   ▄ ▄  ▄▄▄ ▄▄ ▄     ▄▄         ▄▄ ▄  
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██▀█ ▀█▄  ▀█▄▀ ▄▄ ██▄█ ██ █  ▄██ ▄  ▄█▀▄
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██ █ ▄▄█▀ ██ █    ██ █ ▀█▄█ ▀▄██ ██ ▀█▄▀
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// MSX-Audio (Y8950) handler module
//
// References:
//  - 
//─────────────────────────────────────────────────────────────────────────────

//=============================================================================
// INCLUDES
//=============================================================================

#include "msx-audio.h"
#include "system.h"
#include "system_port.h"
#include "memory.h"

//=============================================================================
// DEFINES
//=============================================================================

//=============================================================================
// READ-ONLY DATA
//=============================================================================
const c8 g_MSXAudio_Ident[] = "AUDIO";

//=============================================================================
// MEMORY DATA
//=============================================================================

#if (MSXAUDIO_USE_PAUSE)
bool g_MSXAudio_DoBackup = TRUE;
u8 g_MSXAudio_RegBackup[16];
#define MSXAUDIO_DOBACKUP(do)	g_MSXAudio_DoBackup = do
#else
#define MSXAUDIO_DOBACKUP(do)
#endif

#if (MSXAUDIO_USE_CHANNEL)
u8 g_MSXAudio_ChanKey[9];   // Copy of R#B0-B8
u8 g_MSXAudio_ChanTrig[9];  // R#B0-B8 values ORed since the last read
u8 g_MSXAudio_ChanRhythm;   // Copy of R#BD
u8 g_MSXAudio_ChanRhyTrig;  // R#BD values ORed since the last read
#endif

//=============================================================================
// FUNCTIONS
//=============================================================================

//-----------------------------------------------------------------------------
// Initialize MSX-Audio module
bool MSXAudio_Initialize()
{
	bool ret = MSXAudio_Detect();
	#if (MSXAUDIO_USE_PAUSE)
	Mem_Set(0, g_MSXAudio_RegBackup, 16);
	#endif
	#if (MSXAUDIO_USE_CHANNEL)
	g_MSXAudio_ChanRhythm = 0;
	g_MSXAudio_ChanRhyTrig = 0;
	Mem_Set(0, g_MSXAudio_ChanKey, 9);
	Mem_Set(0, g_MSXAudio_ChanTrig, 9);
	#endif
	return ret;
}

//-----------------------------------------------------------------------------
// Search for MSX-Audio (YM2413) chip
bool MSXAudio_Detect()
{
	return (io_MSXAudio_Reg | 0x06) == 0x06; // can be 0x00 for Moonsound
}

//-----------------------------------------------------------------------------
// Set MSX-Audio register value
void MSXAudio_SetRegister(u8 reg, u8 value)
{
	io_MSXAudio_Reg = reg;
	io_MSXAudio_Data = value;

	#if (MSXAUDIO_USE_PAUSE)
	if (g_MSXAudio_DoBackup && ((reg & 0xF0)) == 0xB0) // MSXAUDIO_REG_CTRL_x
		g_MSXAudio_RegBackup[reg & 0x0F] = value;
	#endif

	#if (MSXAUDIO_USE_CHANNEL)
	u8 i = reg - MSXAUDIO_REG_CTRL_1;
	if (i < 9) // Key on
	{
		g_MSXAudio_ChanKey[i] = value;
		g_MSXAudio_ChanTrig[i] |= value;
	}
	else if (reg == MSXAUDIO_REG_RHYTHM)
	{
		g_MSXAudio_ChanRhythm = value;
		g_MSXAudio_ChanRhyTrig |= value;
	}
	#endif
}

//-----------------------------------------------------------------------------
// Get MSX-Audio register value (most of the registers are write-only)
u8 MSXAudio_GetRegister(u8 reg)
{
	io_MSXAudio_Reg = reg;
	return io_MSXAudio_Data;
}

//-----------------------------------------------------------------------------
// Mute MSX-Audio sound
void MSXAudio_Mute()
{
	MSXAUDIO_DOBACKUP(FALSE);
	loop (i, 9)
	{
		MSXAudio_SetRegister(MSXAUDIO_REG_CTRL_1 + i, 0); // seem to be enough
	}
	MSXAUDIO_DOBACKUP(TRUE);
}

#if (MSXAUDIO_USE_PAUSE)
//-----------------------------------------------------------------------------
// Resume MSX-Audio sound
void MSXAudio_Resume()
{
	loop (i, 9)
	{
		MSXAudio_SetRegister(MSXAUDIO_REG_CTRL_1 + i, g_MSXAudio_RegBackup[i]); // seem to be enough
	}
}
#endif

#if (MSXAUDIO_USE_CHANNEL)
//-----------------------------------------------------------------------------
// Get the current volume of a given channel
u8 MSXAudio_GetChannelVolume(u8 chan)
{
	u8 s;
	if (chan < 9) // FM channel
	{
		if ((chan >= 6) && (g_MSXAudio_ChanRhythm & 0x20)) // Used by rhythm
			return 0;
		s = g_MSXAudio_ChanKey[chan] | g_MSXAudio_ChanTrig[chan];
		g_MSXAudio_ChanTrig[chan] = 0;
		return (s & 0x20) ? 15 : 0; // R#Bx bit 5
	}
	chan -= 9;
	if (chan < 5) // Rhythm instrument
	{
		if (!(g_MSXAudio_ChanRhythm & 0x20)) // Rhythm mode
			return 0;
		u8 bit = 0x10 >> chan; // BD, SD, TOM, TCY, HH
		s = (g_MSXAudio_ChanRhythm | g_MSXAudio_ChanRhyTrig) & bit;
		g_MSXAudio_ChanRhyTrig &= ~bit;
		return s ? 15 : 0;
	}
	return (io_MSXAudio_Reg & MSXAUDIO_STATUS_PCM) ? 15 : 0; // ADPCM
}
#endif

#if (MSXAUDIO_USE_ADPCM)
//-----------------------------------------------------------------------------
// Write ADPCM data into the cartridge sample RAM
void MSXAudio_ADPCMLoad(const u8* data, u16 addr, u16 size)
{
	MSXAudio_SetRegister(MSXAUDIO_REG_FLAG_CTRL, MSXAUDIO_F_MASK_T1 | MSXAUDIO_F_MASK_T2 | MSXAUDIO_F_MASK_EOS); // Only the buffer ready flag is enabled (70h)
	MSXAudio_SetRegister(MSXAUDIO_REG_FLAG_CTRL, MSXAUDIO_F_IRQ_RESET); // Reset all flags
	MSXAudio_SetRegister(MSXAUDIO_REG_ADPCM_CTRL, MSXAUDIO_F_ADPCM_RESET);
	MSXAudio_SetRegister(MSXAUDIO_REG_ADPCM_CTRL, MSXAUDIO_F_ADPCM_REC | MSXAUDIO_F_ADPCM_MEM); // Memory write mode (60h)
	MSXAudio_SetRegister(MSXAUDIO_REG_MODE_CTRL, 0); // Memory type: 256 Kbit DRAM (4 bytes unit)
	MSXAudio_SetRegister(MSXAUDIO_REG_START_L, (u8)addr);
	MSXAudio_SetRegister(MSXAUDIO_REG_START_H, (u8)(addr >> 8));
	u16 stop = addr + size - 1;
	MSXAudio_SetRegister(MSXAUDIO_REG_STOP_L, (u8)stop);
	MSXAudio_SetRegister(MSXAUDIO_REG_STOP_H, (u8)(stop >> 8));
	u16 count = size << 2; // 16384 units (64 KB) gives 0, handled as 65536 by the do-while
	do
	{
		io_MSXAudio_Reg = MSXAUDIO_REG_FLAG_CTRL;
		io_MSXAudio_Data = MSXAUDIO_F_IRQ_RESET; // Reset the buffer ready flag
		io_MSXAudio_Reg = MSXAUDIO_REG_ADPCM_DATA;
		io_MSXAudio_Data = *data++;
		while (!(io_MSXAudio_Reg & MSXAUDIO_STATUS_BUFFER)) {} // Wait for the data to be written (status is FFh when no chip, so no infinite loop)
	} while (--count);
	MSXAudio_SetRegister(MSXAUDIO_REG_ADPCM_CTRL, MSXAUDIO_F_ADPCM_RESET); // End of memory access
	MSXAudio_SetRegister(MSXAUDIO_REG_ADPCM_CTRL, 0);
	MSXAudio_SetRegister(MSXAUDIO_REG_FLAG_CTRL, MSXAUDIO_F_IRQ_RESET); // Reset all flags
}
#endif // (MSXAUDIO_USE_ADPCM)
