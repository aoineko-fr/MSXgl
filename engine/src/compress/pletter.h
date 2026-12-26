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
#pragma once

#include "core.h"
#include "compress/unpack.h"

// Function: Pletter_UnpackToRAM
// Unpack Pletter compressed data to a RAM buffer
//
// Paramaters:
//   source	- Address of the source data.
//   dest	- Address of unpack destination in RAM.
void Pletter_UnpackToRAM(const void* source, void* dest);

// Function: Pletter_UnpackToVRAM
// Unpack Pletter compressed data directly to VRAM
//
// Paramaters:
//   source	- Address of the source data.
//   dest	- Address of unpack destination in VRAM (destLow and destHigh if COMPRESS_VRAM_ADDR is VDP_VRAM_ADDR_17).
void Pletter_UnpackToVRAM(const void* source, COMPRESS_VRAM_PARAM);
