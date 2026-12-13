//_____________________________________________________________________________
//   ▄ ▄  ▄▄▄ ▄▄ ▄ ▄                                                      
//  ██▀█ ▀█▄  ▀█▄▀ ▄  ▄█▄█ ▄▀██                                           
//  ██ █ ▄▄█▀ ██ █ ██ ██ █  ▀██                                           
//__________________________▀▀_________________________________________________
//
// by Guillaume "Aoineko" Blanchard (aoineko@free.fr)
// available on GitHub (https://github.com/aoineko-fr/MSXimg)
// under CC BY-SA license (https://creativecommons.org/licenses/by-sa/2.0/)

#include "color.h"
#include <cmath>
#include <cstdlib>

u32 PaletteMSX1[16] = { 0x000000, 0x000000, 0x3EB849, 0x74D07D, 0x5955E0, 0x8076F1, 0xB95E51, 0x65DBEF, 0xDB6559, 0xFF897D, 0xCCC35E, 0xDED087, 0x3AA241, 0xB766B5, 0xCCCCCC, 0xFFFFFF };
// MSX2 default palette (V9938 3-bit RGB values of engine/content/palette/pal_msx2.h, scaled to 8 bits)
u32 PaletteMSX2[16] = { 0x000000, 0x000000, 0x24DB24, 0x6DFF6D, 0x2424FF, 0x496DFF, 0xB62424, 0x49DBFF, 0xFF2424, 0xFF6D6D, 0xDBDB24, 0xDBDB92, 0x249224, 0xDB49B6, 0xB6B6B6, 0xFFFFFF };

const bool bNativeBlueScale = false;
const bool bNativeGammeCorrection = false;
// MSX monitor generally has a gamma of 2.5, while on a PC the usual colourspace is sRGB nowadays, with a gamma of 2.2.
// So, in order to get the correct colors displayed on your PC, you’ll have to apply a gamma correction of 2.2 / 2.5 = 0.88 to the palette.
// http://map.grauw.nl/articles/vdp_guide.php

// Convert RGB24 to GRB8
GRB8::GRB8(RGB24 color)
{
	i32 r, g, b;

	r = ((18 + color.R) * 7 / 255) & 0x07;
	g = ((18 + color.G) * 7 / 255) & 0x07;
	if (bNativeBlueScale)
	{
		switch (((18 + color.B) * 7 / 255) & 0x07)
		{
		case 0:
			b = 0;
			break;
		case 1:
		case 2:
			b = 1;
			break;
		case 3:
		case 4:
			b = 2;
			break;
		case 5:
		case 6:
		case 7:
			b = 3;
			break;
		}
	}
	else // use linear scale
	{
		b = ((42 + color.B) * 3 / 255) & 0x03;
	}

	RGB = u8((g << 5) + (r << 2) + b);
}

// Convert GRB16 to RGB24
GRB16::GRB16(RGB24 color)
{
	i32 r, g, b;

	r = ((4 + color.R) * 31 / 255) & 0x1F;
	g = ((4 + color.G) * 31 / 255) & 0x1F;
	b = ((4 + color.B) * 31 / 255) & 0x1F;

	RGB = u16((g << 10) + (r << 5) + b);
}

// Convert GRB8 to RGB24
RGB24::RGB24(GRB8 color)
{
	i32 r, g, b;

	g = color >> 5; // [G:3|R:3|B:2]
	r = (color >> 2) & 0x07;
	b = color & 0x03;

	R = u8(r * 255 / 7);
	G = u8(g * 255 / 7);
	B = u8(b * 255 / 3);
}
// Convert a sRGB color to CIE L*a*b* (D65 white point)
void RGBToLab(RGB24 c, f32* lab)
{
	auto Linear = [](u8 v) { f32 f = v / 255.f; return (f <= 0.04045f) ? f / 12.92f : powf((f + 0.055f) / 1.055f, 2.4f); };
	f32 r = Linear(c.R), g = Linear(c.G), b = Linear(c.B);
	f32 xyz[3] =
	{
		(0.4124f * r + 0.3576f * g + 0.1805f * b) / 0.95047f,
		(0.2126f * r + 0.7152f * g + 0.0722f * b),
		(0.0193f * r + 0.1192f * g + 0.9505f * b) / 1.08883f,
	};
	for (f32& v : xyz)
		v = (v > 0.008856f) ? cbrtf(v) : (7.787f * v + 16.f / 116.f);
	lab[0] = 116.f * xyz[1] - 16.f;
	lab[1] = 500.f * (xyz[0] - xyz[1]);
	lab[2] = 200.f * (xyz[1] - xyz[2]);
}

// Get the distance between 2 colors (only to compare distances computed with the same mode)
f32 GetColorDistance(RGB24 c1, RGB24 c2, ColorDistMode mode)
{
	i32 dr = (i32)c1.R - c2.R;
	i32 dg = (i32)c1.G - c2.G;
	i32 db = (i32)c1.B - c2.B;
	switch (mode)
	{
	case COLORDIST_Weighted:
	{
		f32 rmean = (c1.R + c2.R) / 2.f;
		return (2.f + rmean / 256.f) * dr * dr + 4.f * dg * dg + (2.f + (255.f - rmean) / 256.f) * db * db;
	}
	case COLORDIST_Lab:
	{
		f32 l1[3], l2[3];
		RGBToLab(c1, l1);
		RGBToLab(c2, l2);
		return (l1[0] - l2[0]) * (l1[0] - l2[0]) + (l1[1] - l2[1]) * (l1[1] - l2[1]) + (l1[2] - l2[2]) * (l1[2] - l2[2]);
	}
	default:
		return (f32)(abs(dr) + abs(dg) + abs(db));
	}
}
