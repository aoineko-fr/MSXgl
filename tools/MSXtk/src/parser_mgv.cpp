//_____________________________________________________________________________
//   ▄ ▄  ▄▄▄ ▄▄ ▄ ▄
//  ██▀█ ▀█▄  ▀█▄▀ ▄  ▄█▄█ ▄▀██
//  ██ █ ▄▄█▀ ██ █ ██ ██ █  ▀██
//__________________________▀▀_________________________________________________
//
// by Guillaume "Aoineko" Blanchard (aoineko@free.fr)
// available on GitHub (https://github.com/aoineko-fr/MSXimg)
// under CC BY-SA license (https://creativecommons.org/licenses/by-sa/2.0/)
//
// MGV video encoder (format version 1.2)
//
// A palette common to all the frames is generated (custom and partial palette) and set by the end of the first frame (applied when this frame is displayed).
// Each frame is encoded by dynamic programming to minimize its decoding time on MSX,
// according to a cost model of the player's decoding loop (engine/src/mgv/mgv_player.c).
// When a frame can be decoded within the time budget, the encoding trades decoding time
// for data size (Lagrangian relaxation) while staying within the budget.
// Frames that exceed the budget are kept with their fastest encoding.

// std
#include <algorithm>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <deque>
#include <thread>
#include <atomic>
#include <cmath>
#include <unordered_map>

// MSXi
#include "parser.h"
#include "MGV.h"

//#############################################################################
//
// COST MODEL
//
//#############################################################################

// Z80 frequency divided by the number of lines per frame (228 T-states per line)
#define MGV_LINE_CYCLES			228
#define MGV_LINES_50HZ				313
#define MGV_LINES_60HZ				262

// Lagrangian multiplier range (T-states per byte)
#define MGV_LAMBDA_MIN				0.001 // Only used to choose the smallest encoding between equally fast ones
#define MGV_LAMBDA_MAX				4096.0
#define MGV_LAMBDA_STEPS			8

// Encoder command types
enum MGV_TYPE : u8
{
	MGV_TYPE_COPY_6B = 0,	// 80~BF xx[]
	MGV_TYPE_COPY_8B,		// E2 nn xx[]
	MGV_TYPE_COPY_16B,		// E6 nnnn xx[]
	MGV_TYPE_FILL_6B,		// 40~7F xx
	MGV_TYPE_FILL_8B,		// E1 nn xx
	MGV_TYPE_FILL_16B,		// E5 nnnn xx
	MGV_TYPE_SKIP_6B,		// 00~3F
	MGV_TYPE_SKIP_8B,		// E0 nn
	MGV_TYPE_SKIP_16B,		// E4 nnnn
	MGV_TYPE_SKIP_END,		// Skip until the end of the frame (no command: the end of frame is enough)
	//----------------------------------------
	MGV_TYPE_MAX,
};

// Run constraint of a command type
enum MGV_RUN : u8
{
	MGV_RUN_NONE = 0,		// Any data (copy)
	MGV_RUN_UNCHANGED,		// Bytes identical to the previous frame (skip)
	MGV_RUN_IDENTICAL,		// Identical consecutive bytes (fill)
};

// Command type information
struct MGVTypeInfo
{
	const c8* Name;
	u8        Header;		// Header size in bytes
	bool      Payload;		// One data byte per counted byte (copy)
	u8        Run;			// Run constraint
	u32       Max;			// Maximum count
	bool      Window;		// Encoded with a sliding window (linear cost)
};

const MGVTypeInfo g_MGVTypeInfo[MGV_TYPE_MAX] =
{
	{ "COPY_6B",	1, true,  MGV_RUN_NONE,      63,    true  },
	{ "COPY_8B",	2, true,  MGV_RUN_NONE,      255,   true  },
	{ "COPY_16B",	3, true,  MGV_RUN_NONE,      65535, true  },
	{ "FILL_6B",	2, false, MGV_RUN_IDENTICAL, 63,    true  },
	{ "FILL_8B",	3, false, MGV_RUN_IDENTICAL, 255,   true  },
	{ "FILL_16B",	4, false, MGV_RUN_IDENTICAL, 65535, false },
	{ "SKIP_6B",	1, false, MGV_RUN_UNCHANGED, 63,    true  },
	{ "SKIP_8B",	2, false, MGV_RUN_UNCHANGED, 255,   true  },
	{ "SKIP_16B",	3, false, MGV_RUN_UNCHANGED, 65535, true  },
	{ "SKIP_END",	0, false, MGV_RUN_UNCHANGED, 65535, false },
};

//-----------------------------------------------------------------------------
// Decoding time model of the MGV player (engine/src/mgv/mgv_player.c)
//
// All values are Z80 T-states on MSX (one wait state is added to each M1 cycle).
// They count the full command processing: from the command read in the dispatch loop
// to the jump back to the dispatch loop. Any change in the player's timing must be reported here.
struct MGVCostModel
{
	double SetVRAM; // mgv_set_vram_full (ret included, call excluded)

	MGVCostModel(bool doubleBuffer) : SetVRAM(126 + (doubleBuffer ? 19 : 0)) {}

	// Copy nnnn bytes body (mgv_copy_16b; from 'push af' to the dispatch loop)
	static double Copy16Body(u32 k)
	{
		u32 lo = k & 0xFF, hi = k >> 8;
		return 53 + (lo ? 149 + 18.0 * lo : 13) + 21 + (hi ? 4772.0 * hi + 6 : 0);
	}

	// Fill nnnn bytes body (mgv_fill_16b; from 'push af' to the dispatch loop)
	static double Fill16Body(u32 k)
	{
		u32 lo = k & 0xFF, hi = k >> 8;
		return 53 + (lo ? 176 + 17.0 * lo : 13) + (hi ? 31 + 4543.0 * hi : 41);
	}

	// Exact decoding time of a command
	// Skip commands cost depends on the VRAM address low byte; the expected value is used (carry probability = k / 256).
	double Time(MGV_TYPE type, u32 k) const
	{
		switch (type)
		{
		case MGV_TYPE_COPY_6B:		return 72 + 23.0 * k;
		case MGV_TYPE_COPY_8B:		return 274 + 18.0 * k;
		case MGV_TYPE_COPY_16B:	return 217 + Copy16Body(k);
		case MGV_TYPE_FILL_6B:		return 90 + 26.0 * k;
		case MGV_TYPE_FILL_8B:		return 292 + 17.0 * k;
		case MGV_TYPE_FILL_16B:	return 217 + Fill16Body(k);
		case MGV_TYPE_SKIP_6B:		return 117 + 47.0 * k / 256;
		case MGV_TYPE_SKIP_8B:		return 164 + 47.0 * k / 256;
		case MGV_TYPE_SKIP_16B:	return 266 + SetVRAM;
		default:					return 0;
		}
	}

	// Linear approximation (A + B * k) used by the sliding window encoder
	void Linear(MGV_TYPE type, double& a, double& b) const
	{
		switch (type)
		{
		case MGV_TYPE_COPY_6B:		a = 72;  b = 23; break;
		case MGV_TYPE_COPY_8B:		a = 274; b = 18; break;
		case MGV_TYPE_COPY_16B:	a = 217 + 53 + 149 + 21 + 6; b = 18 + (4772.0 - 18 * 256) / 256; break; // 256 bytes loop overhead spread on each byte
		case MGV_TYPE_FILL_6B:		a = 90;  b = 26; break;
		case MGV_TYPE_FILL_8B:		a = 292; b = 17; break;
		case MGV_TYPE_SKIP_6B:		a = 117; b = 47.0 / 256; break;
		case MGV_TYPE_SKIP_8B:		a = 164; b = 47.0 / 256; break;
		case MGV_TYPE_SKIP_16B:	a = 266 + SetVRAM; b = 0; break;
		default:					a = 0; b = 0; break;
		}
	}

	// Constant cost of a frame: MGV_Decode() wrapper, MGV_DecodeFrame() setup and end of frame command
	double FrameBase() const { return 100 + 65 + SetVRAM + 223; }

	// Additional cost of an end of frame with palette command (the palette is read and written to the VDP by the interruption handler)
	static double EndFramePalette() { return 7; }

	// Data size of a command
	static u32 Size(MGV_TYPE type, u32 k)
	{
		const MGVTypeInfo& info = g_MGVTypeInfo[type];
		return info.Header + (info.Payload ? k : 0);
	}

	// Fastest copy command type for a given number of bytes
	MGV_TYPE BestCopy(u32 k) const
	{
		MGV_TYPE best = MGV_TYPE_COPY_16B;
		if ((k <= 255) && (Time(MGV_TYPE_COPY_8B, k) <= Time(best, k)))
			best = MGV_TYPE_COPY_8B;
		if ((k <= 63) && (Time(MGV_TYPE_COPY_6B, k) <= Time(best, k)))
			best = MGV_TYPE_COPY_6B;
		return best;
	}
};

//#############################################################################
//
// FRAME ENCODER
//
//#############################################################################

// Encoded command
struct MGVCommand
{
	MGV_TYPE Type;
	u32       Offset;	// Offset in the frame data
	u32       Count;	// Number of bytes
};

// Encoded frame
struct MGVFrame
{
	std::vector<MGVCommand> Commands;
	double Time;		// Decoding time (T-states)
	u32    Size;		// Data size (bytes, end of frame included)

	MGVFrame() : Time(0), Size(0) {}
};

//-----------------------------------------------------------------------------
// Frame encoder
class MGVEncoder
{
public:
	MGVEncoder(const ConfigMGV& cfg, const MGVCostModel& model) : Config(cfg), Model(model) {}

	// Encode a frame from the frame currently in VRAM (empty if unknown)
	MGVFrame Encode(const std::vector<u8>& cur, const std::vector<u8>& prev, double budget) const
	{
		const u32 n = (u32)cur.size();

		// Unchanged bytes runs
		std::vector<u32> unchanged(n + 1, 0);
		if (prev.size() == cur.size())
			for (i32 i = (i32)n - 1; i >= 0; i--)
				unchanged[i] = (cur[i] == prev[i]) ? unchanged[i + 1] + 1 : 0;

		// Identical bytes runs
		std::vector<u32> identical(n + 1, 0);
		for (i32 i = (i32)n - 1; i >= 0; i--)
			identical[i] = ((i + 1 < (i32)n) && (cur[i] == cur[i + 1])) ? identical[i + 1] + 1 : 1;

		// Fastest encoding
		MGVFrame best = Solve(cur, unchanged, identical, MGV_LAMBDA_MIN);
		if (best.Time > budget) // Frame exceeds the time budget: nothing more can be done
			return best;

		// Smallest encoding
		MGVFrame frame = Solve(cur, unchanged, identical, MGV_LAMBDA_MAX);
		if (frame.Time <= budget)
			return frame;

		// Smallest encoding within the time budget
		double lo = MGV_LAMBDA_MIN, hi = MGV_LAMBDA_MAX;
		for (u32 step = 0; step < MGV_LAMBDA_STEPS; step++)
		{
			double mid = std::sqrt(lo * hi);
			frame = Solve(cur, unchanged, identical, mid);
			if (frame.Time <= budget)
			{
				if (frame.Size < best.Size)
					best = frame;
				lo = mid;
			}
			else
				hi = mid;
		}
		return best;
	}

private:
	const ConfigMGV&    Config;
	const MGVCostModel& Model;

	// Sliding window minimum for commands with a linear cost
	struct Window
	{
		MGV_TYPE       Type;
		double          A, B;	// Cost: A + B * count
		u32             KMin, KMax;
		u8              Run;
		std::deque<u32> Queue;	// Candidate end positions (front: lowest position)
	};

	// Find the encoding minimizing Time + lambda * Size by dynamic programming
	// cost[i] = best cost to encode bytes [i:n)
	MGVFrame Solve(const std::vector<u8>& cur, const std::vector<u32>& unchanged, const std::vector<u32>& identical, double lambda) const
	{
		const u32 n = (u32)cur.size();
		std::vector<double> cost(n + 1);
		std::vector<MGV_TYPE> type(n + 1, MGV_TYPE_COPY_6B);
		std::vector<u32> count(n + 1, 0);
		cost[n] = 0;

		u32 minSkip = std::max<u32>(1, Config.minSkip);
		u32 minFill = std::max<u32>(1, Config.minFill);

		std::vector<Window> windows;
		for (u8 t = 0; t < MGV_TYPE_MAX; t++)
		{
			const MGVTypeInfo& info = g_MGVTypeInfo[t];
			if (!info.Window)
				continue;
			Window w;
			w.Type = (MGV_TYPE)t;
			Model.Linear(w.Type, w.A, w.B);
			w.A += lambda * info.Header;
			w.B += info.Payload ? lambda : 0;
			w.KMin = (info.Run == MGV_RUN_UNCHANGED) ? minSkip : (info.Run == MGV_RUN_IDENTICAL) ? minFill : 1;
			w.KMax = info.Max;
			w.Run = info.Run;
			if (w.KMin <= w.KMax)
				windows.push_back(w);
		}

		for (i32 pos = (i32)n - 1; pos >= 0; pos--)
		{
			u32 i = (u32)pos;
			double bestCost = 1e300;
			MGV_TYPE bestType = MGV_TYPE_COPY_6B;
			u32 bestCount = 1;

			// Skip until the end of the frame (free)
			if (unchanged[i] && (i + unchanged[i] == n))
			{
				bestCost = cost[n];
				bestType = MGV_TYPE_SKIP_END;
				bestCount = n - i;
			}

			// Commands with a linear cost
			for (Window& w : windows)
			{
				// Add the new candidate end position (i + KMin) and remove the dominated ones
				u32 j = i + w.KMin;
				if (j <= n)
				{
					double g = cost[j] + w.B * j;
					while (!w.Queue.empty() && (cost[w.Queue.front()] + w.B * w.Queue.front() >= g))
						w.Queue.pop_front();
					w.Queue.push_front(j);
				}

				// Remove end positions out of the window
				u32 limit = (w.Run == MGV_RUN_UNCHANGED) ? unchanged[i] : (w.Run == MGV_RUN_IDENTICAL) ? identical[i] : n - i;
				u32 upper = i + std::min(w.KMax, limit);
				while (!w.Queue.empty() && (w.Queue.back() > upper))
					w.Queue.pop_back();

				if (!w.Queue.empty())
				{
					u32 e = w.Queue.back();
					double c = w.A + cost[e] + w.B * (e - i);
					if (c < bestCost)
					{
						bestCost = c;
						bestType = w.Type;
						bestCount = e - i;
					}
				}
			}

			// Fill nnnn bytes (whole run only)
			if ((identical[i] >= 256) && (identical[i] >= minFill))
			{
				u32 k = std::min<u32>(identical[i], 65535);
				double c = Model.Time(MGV_TYPE_FILL_16B, k) + lambda * MGVCostModel::Size(MGV_TYPE_FILL_16B, k) + cost[i + k];
				if (c < bestCost)
				{
					bestCost = c;
					bestType = MGV_TYPE_FILL_16B;
					bestCount = k;
				}
			}

			cost[i] = bestCost;
			type[i] = bestType;
			count[i] = bestCount;
		}

		// Build the command list
		MGVFrame frame;
		frame.Time = Model.FrameBase();
		frame.Size = 1; // End of frame
		for (u32 i = 0; i < n; i += count[i])
		{
			if (type[i] == MGV_TYPE_SKIP_END)
				break;
			MGVCommand cmd = { type[i], i, count[i] };
			frame.Commands.push_back(cmd);
			frame.Time += Model.Time(cmd.Type, cmd.Count);
			frame.Size += MGVCostModel::Size(cmd.Type, cmd.Count);
		}
		return frame;
	}
};

//#############################################################################
//
// SEGMENTED DATA WRITER
//
//#############################################################################

// Write commands in segments: a command never crosses a segment boundary.
// The last byte of a segment is always kept for the end of segment command.
class MGVWriter
{
public:
	MGVWriter(ExporterImg* exp, u32 segSize, u32 headerSize, const MGVCostModel& model)
		: Exp(exp), SegSize(segSize), Remain(segSize - headerSize), SegIdx(0), Model(model) {}

	// Write a command (copies are split if needed)
	void Write(MGVCommand cmd, const std::vector<u8>& data)
	{
		while (true)
		{
			u32 size = MGVCostModel::Size(cmd.Type, cmd.Count);
			if (size + 1 <= Remain)
			{
				Emit(cmd, data);
				return;
			}

			// Split copy commands: write as many bytes as possible in the current segment
			if (g_MGVTypeInfo[cmd.Type].Payload)
			{
				u32 avail = Remain - 1;
				MGVCommand part = { MGV_TYPE_COPY_6B, cmd.Offset, 0 };
				const MGV_TYPE types[] = { MGV_TYPE_COPY_16B, MGV_TYPE_COPY_8B, MGV_TYPE_COPY_6B };
				for (MGV_TYPE t : types)
				{
					const MGVTypeInfo& info = g_MGVTypeInfo[t];
					if (avail <= info.Header)
						continue;
					u32 k = std::min(std::min(cmd.Count, info.Max), avail - info.Header);
					if (k > part.Count)
					{
						part.Type = t;
						part.Count = k;
					}
				}
				if (part.Count)
				{
					Emit(part, data);
					cmd.Offset += part.Count;
					cmd.Count -= part.Count;
					if (cmd.Count == 0) // A shorter header made the whole copy fit
						return;
					cmd.Type = Model.BestCopy(cmd.Count);
				}
			}
			EndSegment();
		}
	}

	// Write a single byte command (end of frame, end of video)
	void WriteEvent(u8 value, const c8* name)
	{
		if (Remain < 2)
			EndSegment();
		Exp->Write1ByteLine(value, name);
		Remain--;
	}

	// Write a command that can't be split (end of frame with palette)
	void WriteBlock(const std::vector<u8>& bytes, const std::string& name)
	{
		if ((u32)bytes.size() + 1 > Remain)
			EndSegment();
		Exp->WriteBytesList(bytes, name);
		Remain -= (u32)bytes.size();
	}

private:
	ExporterImg* Exp;
	u32 SegSize;
	u32 Remain;
	u32 SegIdx;
	const MGVCostModel& Model;

	// Write end of segment command and pad the segment
	void EndSegment()
	{
		Exp->Write1ByteLine(MGV_CMD_END_SEGMENT, "END_SEGMENT");
		Remain--;
		if (Remain)
			Exp->WriteBytesList(std::vector<u8>(Remain, 0xFF), MSX::Format("Padding (%i)", Remain));
		SegIdx++;
		Remain = SegSize;
		Exp->WriteCommentLine(MSX::Format("Segment +%i (%i)", SegIdx, Exp->GetTotalBytes()));
	}

	// Write command data
	void Emit(const MGVCommand& cmd, const std::vector<u8>& data)
	{
		u32 k = cmd.Count;
		u8 val = data[cmd.Offset];
		std::string name = MSX::Format("%s (%i)", g_MGVTypeInfo[cmd.Type].Name, k);
		switch (cmd.Type)
		{
		case MGV_TYPE_COPY_6B:		Exp->Write1ByteLine((u8)(MGV_CMD_COPY_6B + k), name); break;
		case MGV_TYPE_COPY_8B:		Exp->Write2BytesLine(MGV_CMD_COPY_8B, (u8)k, name); break;
		case MGV_TYPE_COPY_16B:	Exp->Write1ByteLine(MGV_CMD_COPY_16B, name); Exp->Write1WordLine((u16)k); break;
		case MGV_TYPE_FILL_6B:		Exp->Write2BytesLine((u8)(MGV_CMD_FILL_6B + k), val, name); break;
		case MGV_TYPE_FILL_8B:		Exp->Write1ByteLine(MGV_CMD_FILL_8B, name); Exp->Write2BytesLine((u8)k, val); break;
		case MGV_TYPE_FILL_16B:	Exp->Write1ByteLine(MGV_CMD_FILL_16B, name); Exp->Write1WordLine((u16)k); Exp->Write1ByteLine(val); break;
		case MGV_TYPE_SKIP_6B:		Exp->Write1ByteLine((u8)(MGV_CMD_SKIP_6B + k), name); break;
		case MGV_TYPE_SKIP_8B:		Exp->Write2BytesLine(MGV_CMD_SKIP_8B, (u8)k, name); break;
		case MGV_TYPE_SKIP_16B:	Exp->Write1ByteLine(MGV_CMD_SKIP_16B, name); Exp->Write1WordLine((u16)k); break;
		default: break;
		}
		if (g_MGVTypeInfo[cmd.Type].Payload)
			Exp->WriteBytesList(std::vector<u8>(data.begin() + cmd.Offset, data.begin() + cmd.Offset + k));
		Remain -= MGVCostModel::Size(cmd.Type, k);
	}
};

//#############################################################################
//
// EXPORT MGV
//
//#############################################################################

//-----------------------------------------------------------------------------
// Run a function on all the items, in parallel
template<typename F>
void MGVParallelFor(u32 num, F func)
{
	std::atomic<u32> next(0);
	auto worker = [&]()
	{
		for (u32 i = next++; i < num; i = next++)
			func(i);
	};
	u32 threadNum = std::max<u32>(1, std::thread::hardware_concurrency());
	std::vector<std::thread> threads;
	for (u32 t = 0; t < threadNum; t++)
		threads.emplace_back(worker);
	for (std::thread& t : threads)
		t.join();
}

//-----------------------------------------------------------------------------
// Generate the palette common to all the frames (custom or partial palette in CustomPalette)
// The palette is generated from the histogram of the colors of all the frames (at the palette precision).
bool BuildMGVPalette(ExportParameters* param, const std::vector<std::string>& files)
{
	const u32 PALETTE_SOURCE_MAX = 1 << 20; // Maximum number of pixels of the palette source image

	// Colors histogram of each frame
	std::vector<std::unordered_map<u32, u64>> hists(files.size());
	std::atomic<bool> bError(false);
	MGVParallelFor((u32)files.size(), [&](u32 f)
	{
		FIBITMAP* dib = GetPreparedImage(files[f], param);
		if (dib == NULL)
		{
			bError = true;
			return;
		}
		i32 imageX = FreeImage_GetWidth(dib);
		i32 imageY = FreeImage_GetHeight(dib);
		std::vector<u32> pixels((size_t)imageX * imageY);
		FreeImage_ConvertToRawBits((BYTE*)pixels.data(), dib, imageX * 4, 32, FI_RGBA_RED_MASK, FI_RGBA_GREEN_MASK, FI_RGBA_BLUE_MASK, TRUE);
		FreeImage_Unload(dib);

		// Whole image (default) or only the exported area
		i32 minX = 0, minY = 0, maxX = imageX, maxY = imageY;
		if (param->bPalCrop)
		{
			minX = std::min(param->posX, imageX);
			minY = std::min(param->posY, imageY);
			maxX = std::min(param->posX + param->sizeX, imageX);
			maxY = std::min(param->posY + param->sizeY, imageY);
		}
		for (i32 y = minY; y < maxY; y++)
			for (i32 x = minX; x < maxX; x++)
				hists[f][ReducePaletteColor(pixels[x + y * imageX] & 0x00FFFFFF, param)]++;
	});
	if (bError)
		return false;

	// Merge the histograms
	std::unordered_map<u32, u64> hist;
	u64 total = 0;
	for (const auto& h : hists)
		for (const auto& c : h)
		{
			hist[c.first] += c.second;
			total += c.second;
		}
	std::vector<std::pair<u32, u64>> colors(hist.begin(), hist.end());
	std::sort(colors.begin(), colors.end()); // Deterministic order

	// Build the palette source image: each color appears proportionally to its use
	std::vector<u32> pixels;
	f64 scale = std::min(1.0, (f64)PALETTE_SOURCE_MAX / (f64)total);
	for (const auto& c : colors)
	{
		u64 num = std::max<u64>(1, (u64)std::llround((f64)c.second * scale));
		pixels.insert(pixels.end(), (size_t)num, c.first);
	}

	// 256 pixels wide image (FreeImage quantizers crash with very wide images); the last line is completed by repeating the first pixels
	const i32 width = 256;
	i32 height = (i32)((pixels.size() + width - 1) / width);
	for (size_t i = 0; pixels.size() < (size_t)width * height; i++)
		pixels.push_back(pixels[i]);
	FIBITMAP* dib = FreeImage_ConvertFromRawBits((BYTE*)pixels.data(), width, height, width * 4, 32, FI_RGBA_RED_MASK, FI_RGBA_GREEN_MASK, FI_RGBA_BLUE_MASK, FALSE);
	if (dib == NULL)
	{
		printf("Error: Fail to create the palette source image!\n");
		return false;
	}

	// Same palette generation than a single image
	bool bReduceColor = !param->pal24;
	u32 transRGB = 0x00FFFFFF & (bReduceColor ? ColorRGB(param->transColor, param) : param->transColor);
	bool bOk = PreparePalette(dib, param, transRGB, bReduceColor, 0, 0, width, height);
	FreeImage_Unload(dib);
	return bOk;
}

//-----------------------------------------------------------------------------
// Image field of the header (screen mode, width and bits per pixel) from the conversion parameters (0: unsupported format)
u8 GetMGVImageFormat(const ExportParameters& param)
{
	u8 format;
	switch (param.bpc)
	{
	case 1: format = MGV_SCR_BPP_1; break;
	case 2: format = MGV_SCR_BPP_2; break;
	case 4: format = MGV_SCR_BPP_4; break;
	case 8: format = MGV_SCR_BPP_8; break;
	default: return 0;
	}
	if ((param.colorMode == COLORMODE_YJK) || (param.colorMode == COLORMODE_YUV))
		format |= MGV_SCR_MODE_YJK;
	else if ((param.colorMode == COLORMODE_YJKP) || (param.colorMode == COLORMODE_YUVP))
		format |= MGV_SCR_MODE_YAE;
	else
		format |= MGV_SCR_MODE_BITMAP;
	if (param.sizeX > 256)
		format |= MGV_SCR_WIDTH_512;
	return format;
}

//-----------------------------------------------------------------------------
// Convert multiple images into MGV video data
bool ExportMGV(ExportParameters* param, ExporterImg* exp)
{
	const ConfigMGV& cfg = param->mgvConfig;

	// Individual image exporter parameters
	ExportParameters imgParam = *param;
	imgParam.mode = MODE_Bitmap;

	//.........................................................................
	// List all images
	std::vector<std::string> files;
	for (u32 i = 0; i < 10000; i++)
	{
		std::string filename = MSX::Format("%s/%04d.png", param->inFile.c_str(), i);
		if (MSX::File::Exists(filename))
			files.push_back(filename);
		else if (!files.empty()) // Reached last file
			break;
	}
	if (files.empty())
	{
		printf("Error: No image found in %s (files must be named 0000.png, 0001.png, etc.)!\n", param->inFile.c_str());
		return false;
	}

	//.........................................................................
	// Generate the palette common to all the frames
	bool bPalette = IsPaletteColorMode(param->colorMode) && !param->pal24;
	if (bPalette && ((imgParam.palType == PALETTE_Custom) || (imgParam.palType == PALETTE_Partial)))
	{
		printf("Generating palette from %i images...\n", (i32)files.size());
		if (!BuildMGVPalette(&imgParam, files))
			return false;
		imgParam.palType = PALETTE_Input; // Frames are converted with the generated palette (in CustomPalette)
		imgParam.palInCount = 0;
	}

	// End of frame with palette command, used for the first frame (V9938 format: [0|R:3|0|B:3] [0:5|G:3])
	std::vector<u8> palCmd;
	if (bPalette)
	{
		if ((param->palOffset == 0) && (param->palOutCount == 16))
			palCmd.push_back(MGV_CMD_END_FRAME_PAL);
		else
		{
			palCmd.push_back(MGV_CMD_END_FRAME_PAL_N);
			palCmd.push_back((u8)param->palOffset);
			palCmd.push_back((u8)param->palOutCount);
		}
		const u32* pal = GetPalette(&imgParam);
		for (i32 i = param->palOffset; i < param->palOffset + param->palOutCount; i++)
		{
			RGB24 color(pal[i]);
			palCmd.push_back((u8)(((color.R >> 5) << 4) | (color.B >> 5)));
			palCmd.push_back((u8)(color.G >> 5));
		}
	}

	//.........................................................................
	// Convert all images
	std::vector<std::vector<u8>> images;
	for (const std::string& filename : files)
	{
		printf("Converting %s...\n", filename.c_str());
		imgParam.inFile = filename;
		ExporterImg curImg(MSX::EXPORT_None, &imgParam); // convert image to binary (nothing is written)
		if (!ExportBitmap(&imgParam, &curImg))
			return false;
		images.push_back(curImg.GetData());

		// The first conversion gives the video size (-size or whole image)
		if (images.size() == 1)
		{
			if (GetMGVImageFormat(imgParam) == 0)
			{
				printf("Error: MGV supports 1, 2, 4 or 8 bits per pixel (current is %i)! Use -bpc option.\n", imgParam.bpc);
				return false;
			}
			if ((imgParam.sizeX != 256) && (imgParam.sizeX != 512))
			{
				printf("Error: MGV video width must be the screen width, 256 or 512 pixels (current is %i)! Use -size option.\n", imgParam.sizeX);
				return false;
			}
			if (imgParam.sizeY > 212)
			{
				printf("Error: MGV video height must be 212 lines or less (current is %i)! Use -size option.\n", imgParam.sizeY);
				return false;
			}
		}
	}

	//.........................................................................
	// Encode all frames (in parallel)
	MGVCostModel model(cfg.isDoubleBuffer);
	MGVEncoder encoder(cfg, model);
	double frameCycles = (double)MGV_LINE_CYCLES * ((cfg.freq == 60) ? MGV_LINES_60HZ : MGV_LINES_50HZ);
	double budget = frameCycles * std::max<u8>(1, cfg.frameSkip) * cfg.load / 100;
	u32 refDist = cfg.isDoubleBuffer ? 2 : 1; // Distance of the frame currently in VRAM

	double palTime = palCmd.empty() ? 0 : MGVCostModel::EndFramePalette();

	printf("Encoding %i frames...\n", (i32)images.size());
	std::vector<MGVFrame> frames(images.size());
	const std::vector<u8> none;
	MGVParallelFor((u32)images.size(), [&](u32 f)
	{
		frames[f] = encoder.Encode(images[f], (f >= refDist) ? images[f - refDist] : none, budget - ((f == 0) ? palTime : 0));
	});

	//.........................................................................
	// Write header
	exp->WriteTableBegin(TABLE_U8, param->tabName, "MGV commands buffer");

	MGV_Header head;
	memcpy(&head.Sign, "MGV", 3);
	head.Flag = MGV_VERSION;
	if (cfg.segmentSize == 16)
		head.Flag |= MGV_SEGMENT_16K;
	if (cfg.isDoubleBuffer)
		head.Flag |= MGV_DOUBLE_BUFFER;
	head.Image = GetMGVImageFormat(imgParam);
	head.Replay = cfg.frameSkip & MGV_FRAME_SKIP_MASK;
	if (cfg.isLooping)
		head.Replay |= MGV_LOOP;
	if (cfg.freq == 60)
		head.Replay |= MGV_FREQ_60HZ;
	head.Width = (u8)((head.Image & MGV_SCR_WIDTH_512) ? imgParam.sizeX / 2 : imgParam.sizeX); // 0 means 256
	head.Height = (u8)imgParam.sizeY;

	u32 headerSize = 0;
	switch (cfg.headerMode)
	{
	case MGV_HEADER_NONE:
		break;
	case MGV_HEADER_SHORT:
		exp->WriteBytesList(std::vector<u8>(MGV_SIGN, MGV_SIGN + sizeof(MGV_SIGN)), "Signature");
		exp->Write1ByteLine(head.Flag, "Flag");
		headerSize = 4;
		break;
	case MGV_HEADER_FULL:
		exp->WriteBytesList(std::vector<u8>(MGV_SIGN, MGV_SIGN + sizeof(MGV_SIGN)), "Signature");
		exp->Write1ByteLine(head.Flag | MGV_IMAGE_HEADER, "Flag");
		exp->Write1ByteLine(head.Image, "Image");
		exp->Write1ByteLine(head.Replay, "Replay");
		exp->Write1ByteLine(head.Width, "Width");
		exp->Write1ByteLine(head.Height, "Height");
		headerSize = sizeof(MGV_Header);
		break;
	};

	//.........................................................................
	// Write frames
	MGVWriter writer(exp, cfg.segmentSize * 1024, headerSize, model);
	for (u32 f = 0; f < (u32)frames.size(); f++)
	{
		exp->WriteCommentLine(MSX::Format("Image %i", f));
		for (const MGVCommand& cmd : frames[f].Commands)
			writer.Write(cmd, images[f]);
		if ((f == 0) && !palCmd.empty())
			writer.WriteBlock(palCmd, (palCmd[0] == MGV_CMD_END_FRAME_PAL) ? "END_FRAME_PAL" : MSX::Format("END_FRAME_PAL_N (%i-%i)", param->palOffset, param->palOffset + param->palOutCount - 1));
		else
			writer.WriteEvent(MGV_CMD_END_FRAME, "END_FRAME");
	}
	writer.WriteEvent(MGV_CMD_END_VIDEO, "END_VIDEO");
	exp->WriteTableEnd();

	bool bSaved = exp->Export();
	return bSaved;
}
