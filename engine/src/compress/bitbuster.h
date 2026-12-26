// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄▄  ▄  ▄▄  ▄▄             ▄▄
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██▄▀ ▄  ██▀ ██▄  ██ █  ██▀ ██▀ ▄███ ██▄▀
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██▄▀ ██ ▀█▄ ██▄▀ ▀█▄█ ▄██  ▀█▄ ▀█▄▄ ██
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// Bitbuster v1.2 - (c) 2002-2003  Team Bomba
//─────────────────────────────────────────────────────────────────────────────
#pragma once

#include "core.h"
#include "compress/unpack.h"

// Function: Bitbuster_UnpackToRAM
// Unpack Bitbuster compressed data to a RAM buffer
//
// Paramaters:
//   source	- Address of the source data.
//   dest	- Address of unpack destination in RAM.
void Bitbuster_UnpackToRAM(const void* source, void* dest);

// Function: Bitbuster_UnpackToVRAM
// Unpack Bitbuster compressed data directly to VRAM
//
// Paramaters:
//   source	- Address of the source data.
//   dest	- Address of unpack destination in VRAM (destLow and destHigh if COMPRESS_VRAM_ADDR is VDP_VRAM_ADDR_17).
void Bitbuster_UnpackToVRAM(const void* source, COMPRESS_VRAM_PARAM);
