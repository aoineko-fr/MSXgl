// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄▄  ▄  ▄▄  ▄▄             ▄▄           
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██▄▀ ▄  ██▀ ██▄  ██ █  ██▀ ██▀ ▄███ ██▄▀
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██▄▀ ██ ▀█▄ ██▄▀ ▀█▄█ ▄██  ▀█▄ ▀█▄▄ ██
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// Bitbuster 2 - Copyright (c) 2003-2004, 2022 Arjan Bakker
//─────────────────────────────────────────────────────────────────────────────
#pragma once

#include "core.h"
#include "compress/unpack.h"

// Function: Bitbuster2_UnpackToRAM
// Unpack Bitbuster 2 compressed data to a RAM buffer
//
// Paramaters:
//   source	- Address of the source data.
//   dest	- Address of unpack destination in RAM.
void Bitbuster2_UnpackToRAM(const void* source, void* dest);

// Function: Bitbuster2_UnpackToVRAM
// Unpack Bitbuster 2 compressed data directly to VRAM (first block only)
//
// Paramaters:
//   source	- Address of the source data.
//   dest	- Address of unpack destination in VRAM (destLow and destHigh if COMPRESS_VRAM_ADDR is VDP_VRAM_ADDR_17).
void Bitbuster2_UnpackToVRAM(const void* source, COMPRESS_VRAM_PARAM);