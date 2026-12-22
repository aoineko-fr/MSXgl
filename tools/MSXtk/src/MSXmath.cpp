// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │            ▄▄   ▄▄  
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ▄█▄█ ▄▀██ ██▀  ██▄ 
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██ █ ▀▄██ ▀█▄▄ ██ █
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume "Aoineko" Blanchard (aoineko@free.fr)
//  available on GitHub (https://github.com/aoineko-fr/MSXgl/tree/main/tools/MSXtk)
//  under CC-BY-SA free license (https://creativecommons.org/licenses/by-sa/2.0/)
//─────────────────────────────────────────────────────────────────────────────

// std
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <cmath>
#include <string.h>
#include <ctime>
#include <limits>
#include <cfloat>

// MSX Tool Kit
#include "MSXtk.h"

//-----------------------------------------------------------------------------
// D E F I N E S

const c8* VERSION = "1.9.1";

const f64 PI = 3.14159265358979323846;
const f64 PI_2 = 2.0 * PI;
const f64 PIdiv2 = 0.5 * PI;


// Operator functions
f64 ComputeSquare(f64 x);
f64 ComputeMap(f64 x);
f64 ComputePower(f64 x);
f64 ComputeCoTan(f64 x);
f64 ComputeHypoDX(f64 x);
f64 ComputeHypoDY(f64 x);
// Double operator function
f64 ComputeMul(f64 x, f64 y);
f64 ComputeDiv(f64 x, f64 y);

// Operator structure
struct Operation
{
	const c8* op;
	const c8* Name;
	const c8* Range;
	f64       RangeMin;
	f64       RangeMax;
	bool      IncRange;
	bool      Signed;
	f64       (*Func)(f64);
};

// Operator structure
struct OperationDouble
{
	const c8* op;
	const c8* Name;
	const c8* Desc;
	bool      Signed;
	f64(*Func)(f64, f64);
};

//-----------------------------------------------------------------------------
// G L O B A L   V A R I A B L E S

// Number of table entry
i16					Number = 128;					
// Bytes per number (default: 16-bits)
u8					Bytes = 2;
MSX::DataSize		DataSize = MSX::DATASIZE_16bits;
// Number shift for fixed-point number (X * (1 << shift))
u8					Shift = 0;
// Prefix of the data table
std::string			Prefix = "g_";
// Constants used in some formula
f64					A = 0;					
f64					B = 0;
f64					C = 0;
f64					D = 0;
f64					E = 0;
// Screen size (for 3d projection)
i16					Width = 256;					
i16					Height = 212;
// Output file format
MSX::Exporter*		Exporter = NULL;
MSX::ExportTarget	OutputFormat = MSX::EXPORT_None;
std::string         OutputFile;
// Display options
bool				bDecoration = true;
bool				bDate = true;

enum OPERATOR_SIMPLE
{
	OP_SINUS = 0,
	OP_COSINUS,
	OP_TANGENT,
	OP_COTANGENT,
	OP_ARCSIN,
	OP_ARCCOS,
	OP_ARCTAN,
	OP_SQUARE,
	OP_SQUAREROOT,
	OP_MAP,
	OP_POWER,
	OP_EXP,
	OP_LOG,
	OP_LOG10,
	OP_HYPO_DX,
	OP_HYPO_DY,
	OP_SINCOS,
};

enum OPERATOR_DOUBLE
{
	OP_MULS,
	OP_MULU,
	OP_DIVS,
	OP_DIVU,
	OP_POWS,
	OP_POWU,
};
	
// Operator list
const Operation OpTable[] =
{
	//         op       name            range         min:max        inc    sign  func
	/*  0 */ { "sin",    "Sinus",       "0:Pi*2",     0, PI_2,       false, true, sin },
	/*  1 */ { "cos",    "Cosinus",     "0:Pi*2",     0, PI_2,       false, true, cos },
	/*  2 */ { "tan",    "Tangent",     "-Pi/2:Pi/2", -PI/2, PI/2,   false, true, tan },
	/*  3 */ { "cot",    "Cotangent",   "-Pi/2:Pi/2", -PI/2, PI/2,   false, true, ComputeCoTan },
	/*  4 */ { "asin",   "ArcSinus",    "-1:1",       -1, 1,         true,  true, asin },
	/*  5 */ { "acos",   "ArcCosinus",  "-1:1",       -1, 1,         true,  true, acos },
	/*  6 */ { "atan",   "ArcTangent",  "0:N",        0, 0,          true,  true, atan },
	/*  7 */ { "sq",     "Square",      "0:1",        0, 1,          true,  true, ComputeSquare },
	/*  8 */ { "sqrt",   "SquareRoot",  "0:N",        0, 0,          false, true, sqrt },
	/*  9 */ { "map",    "Map",         "0:N",        0, 0,          false, true, ComputeMap },
	/* 10 */ { "pow",    "Power",       "0:N",        0, 0,          false, true, ComputePower },
	/* 11 */ { "exp",    "Exponential", "0:N",        0, 0,          false, true, exp },
	/* 12 */ { "log",    "Log",         "0:N",        0, 0,          false, true, log },
	/* 13 */ { "log10",  "Log10",       "0:N",        0, 0,          false, true, log10 },
	/* 14 */ { "hdx",    "HypoDX",      "0:Pi*2",     0, PI_2,       false, true, ComputeHypoDX },
	/* 15 */ { "hdy",    "HypoDY",      "0:Pi*2",     0, PI_2,       false, true, ComputeHypoDY },
	/* 16 */ { "sincos", "SinCos",      "0:Pi*2",     0, PI_2,       false, true, sin },
};

// Operator list
const OperationDouble DoubleTable[] =
{
	//         op      name         desc                       sign   func
	/*  0 */ { "muls", "MulSign",   "Signed multiplication",   true,  ComputeMul },
	/*  1 */ { "mulu", "MulUnsign", "Unsigned multiplication", false, ComputeMul },
	/*  2 */ { "divs", "DivSign",   "Signed division",         true,  ComputeDiv },
	/*  3 */ { "divu", "DivUnsign", "Unsigned division",       false, ComputeDiv },
	/*  4 */ { "pows", "PowSign",   "Signed power",            true,  pow },
	/*  5 */ { "powu", "PowUnsign", "Unsigned power",          false, pow },
};
	
//-----------------------------------------------------------------------------
// U T I L I T Y   F U N C T I O N S

// Simple operation functions
f64 ComputeCoTan(f64 x)      { return 1 / tan(x); }
f64 ComputeSquare(f64 x)     { return pow(x, 2); }
f64 ComputeMap(f64 x)        { return (x / (Number - 1)) * (B - A) + A; }
f64 ComputePower(f64 x)      { return pow(x, A); }
f64 ComputeHypoDX(f64 x)     { return (cos(x) == 0) ? DBL_MAX : sqrt(1.0 + pow(-sin(x) / cos(x), 2)); }
f64 ComputeHypoDY(f64 x)     { return (sin(x) == 0) ? DBL_MAX : sqrt(1.0 + pow(cos(x) / -sin(x), 2)); }

// Double operation functions
f64 ComputeMul(f64 x, f64 y) { return x * y; }
f64 ComputeDiv(f64 x, f64 y) { return (y == 0) ? ((x == 0) ? 0 : (x > 0) ? DBL_MAX : -DBL_MAX) : x / y; } // Division by zero gives the max value (clamped by ConverNumber)


// Print a generic table using operation pointer function
f64 Clamp(f64 x, f64 min, f64 max)
{
	if (x < min)
		return min;
	if (x > max)
		return max;
	return x;
}

// Convert number
u32 ConverNumber(f64 x, bool bSigned = false)
{
	if (std::isnan(x)) // Undefined result (ex: 0/0)
		x = 0;
	f64 multi = pow(2, Shift);
	x *= multi;
	x = round(x);
	switch (DataSize)
	{
	case MSX::DATASIZE_8bits:
		x = bSigned ? Clamp(x, INT8_MIN, INT8_MAX) : Clamp(x, 0, UINT8_MAX);
		break;
	case MSX::DATASIZE_16bits:
		x = bSigned ? Clamp(x, INT16_MIN, INT16_MAX) : Clamp(x, 0, UINT16_MAX);
		break;
	case MSX::DATASIZE_32bits:
		x = bSigned ? Clamp(x, INT32_MIN, INT32_MAX) : Clamp(x, 0, UINT32_MAX);
		break;
	default:
		break;
	}
	return (u32)(i64)x; // Two's complement bits of the clamped value (a negative double cast to u32 is undefined behavior)
}

// Print a generic table using operation pointer function
void ExportTable(OPERATOR_SIMPLE tab)
{
	const Operation* op = &OpTable[tab];

	// Initialize variables
	// Range divisor: N steps for [min:max[, N-1 steps for [min:max] so the last entry is the max value
	i32 maxNumber = Number;
	if (op->IncRange && (Number > 1))
		maxNumber--;
	i32 maxLoop = Number;
	if (tab == OP_SINCOS) // Add half the 
		maxLoop += Number / 4;
	f64 minRange = op->RangeMin;
	f64 maxRange = op->RangeMax;


	// Handle special range cases
	if (minRange == 0 && maxRange == 0)
	{
		if (MSX::StrEqual(op->Range, "0:N")) // [0:N]
		{
			minRange = 0;
			maxRange = Number;
		}
		else if (MSX::StrEqual(op->Range, "0:N-1")) // [0:N-1]
		{
			minRange = 0;
			maxRange = Number - 1;
		}
		else if (MSX::StrEqual(op->Range, "-N:N")) // [-N:N]
		{
			minRange = -Number;
			maxRange = Number;
		}
		else if (MSX::StrEqual(op->Range, "-N/2:N/2")) // [-N/2:N/2]
		{
			minRange = -Number / 2;
			maxRange = Number / 2;
		}

	}

	// Add table
	Exporter->BeginTable(MSX::Format("%s%s%d", Prefix.c_str(), op->Name, Number), DataSize, MSX::Format("%s table. Range [%s%s", op->Name, op->Range, op->IncRange ? "]" : "["));

	// Table content
	for (i32 i = 0; i < maxLoop; i++)
	{
		if ((i % 8 == 0))
			Exporter->BeginLine();

		f64 x = (f64)i * (maxRange - minRange) / (f64)maxNumber + minRange;
		x = op->Func(x);
		u32 value = ConverNumber(x, op->Signed);

		switch (DataSize)
		{
		case MSX::DATASIZE_8bits:	Exporter->AddByte(0xFF & value); break;
		case MSX::DATASIZE_16bits:	Exporter->AddWord(0xFFFF & value); break;
		case MSX::DATASIZE_32bits:	Exporter->AddDWord(value); break;
		default: break;
		}

		if ((i % 8 == 7) || (i == maxLoop - 1)) // 8th column or last
			Exporter->EndLine();
	}

	Exporter->EndTable();

	if (tab == OP_SINCOS) // Add Sin-cos accessor
	{
		Exporter->AddRaw(MSX::Format("\n// Sinus table\n#define %s%s%d\t(&%s%s%d[0])\n", Prefix.c_str(), "Sinus", Number, Prefix.c_str(), "SinCos", Number));
		Exporter->AddRaw(MSX::Format("// Cosinus table\n#define %s%s%d\t(&%s%s%d[%d])\n", Prefix.c_str(), "Cosinus", Number, Prefix.c_str(), "SinCos", Number, Number / 4));
	}
}

//
void ExportTableDouble(OPERATOR_DOUBLE tab)
{
	const OperationDouble* op = &DoubleTable[tab];

	// Add table
	Exporter->BeginTable(MSX::Format("%s%s%d", Prefix.c_str(), op->Name, Number), DataSize, MSX::Format("%s table [%dx%d]", op->Desc, Number, Number));

	for (i32 ia = 0; ia < Number; ia++)
	{
		i32 a;
		if (op->Signed)
			a = (i8)ia;
		else
			a = (u8)ia;

		Exporter->AddComment(MSX::Format("A=%d (0x%02X)", a, ia));
		for (i32 ib = 0; ib < Number; ib++)
		{
			i32 b;
			if (op->Signed)
				b = (i8)ib;
			else
				b = (u8)ib;

			if ((ib % 8 == 0))
				Exporter->BeginLine();

			f64 x;
			if (op->Signed)
				x = op->Func(f64((i8)a), f64((i8)b));
			else
				x = op->Func(f64((u8)a), f64((u8)b));
			u32 value = ConverNumber(x, op->Signed);

			switch (DataSize)
			{
			case MSX::DATASIZE_8bits:	Exporter->AddByte(0xFF & value); break;
			case MSX::DATASIZE_16bits:	Exporter->AddWord(0xFFFF & value); break;
			case MSX::DATASIZE_32bits:	Exporter->AddDWord(value); break;
			default: break;
			}

			if ((ib % 8 == 7) || (ib == Number - 1)) // 8th column or last
				Exporter->EndLine();
		}
	}

	Exporter->EndTable();
}
// 
f64 ComputeAngle(f64 x, f64 y)
{
	f64 Angle;

	if(x == 0) // Particuliar case with Atn function (Atan in C)
	{
		if(y < 0)	
			Angle = -PI/2;
		else	
			Angle = PI/2;
	}
	else // "Regular" case
	{
		Angle = atan(y / x);
		if(x < 0)
			Angle = Angle + PI;
	}

	// Get a positive result
	if(Angle < 0)
		Angle = Angle + 2 * PI;
	return Angle;
}

#define PROJ_FOCUS true

// X/Y 3d projection according to Z value
void ExportProjection(const f64* p)
{
#if (!PROJ_FOCUS)
	f64 nearScale = p[0];
	f64 farScale = p[1];
	f64 power = p[2];
#else
	f64 F = p[0];
#endif

	// Add table
#if (!PROJ_FOCUS)
	Exporter->BeginTable(MSX::Format("%s%s%d", Prefix.c_str(), "Proj", Number), DataSize, MSX::Format("3D projection table. Near: %0.3f, Far: %0.3f, Power: %0.3f", nearScale, farScale, power));
#else
	Exporter->BeginTable(MSX::Format("%s%s%d", Prefix.c_str(), "Proj", Number), DataSize, MSX::Format("3D projection table. Focal: %0.3f", F));
#endif

	f64 multi = pow(2, Shift);
	for (i32 j = 0; j < Number; j++)
	{
#if (!PROJ_FOCUS)
		f64 k0 = (f64)j / (f64)(Number - 1); // [0:1]
		k0 = pow(k0, power);
		f64 K = nearScale * (1.f - k0) + farScale * k0;
#else
		f64 K = F / (f64)(j + 1);
#endif

		Exporter->AddComment(MSX::Format("Z=%d, K=%0.3f", j, K));
		for (i32 i = 0; i < Number; i++)
		{
			if ((i % 8 == 0))
				Exporter->BeginLine();

			f64 x = ((f64)i - ((f64)Number / 2));
			x *= K;
			x += (f64)(Number / 2);
			x *= multi;
			x = round(x);

			switch (DataSize)
			{
			case MSX::DATASIZE_8bits:
				x = Clamp(x, 0, UINT8_MAX);
				Exporter->AddByte(0xFF & (u32)x);
				break;
			case MSX::DATASIZE_16bits:
				x = Clamp(x, 0, UINT16_MAX);
				Exporter->AddWord(0xFFFF & (u32)x);
				break;
			case MSX::DATASIZE_32bits:
				x = Clamp(x, 0, UINT32_MAX);
				Exporter->AddDWord((u32)x);
				break;
			default:
				break;
			}

			if ((i % 8 == 7) || (i == Number - 1)) // 8th column or last
				Exporter->EndLine();
		}
	}

	Exporter->EndTable();
}

// Legacy tables (not implemented)
//else if(MSX::StrEqual(argv[argIndex], "proj")) // X/Y 3d projection according to Z value
//{
//	// @todo Convert to generic function and add it to operation table

//	f64 yScale = cos(PI * 0.25);
//	f64 xScale = yScale * Height / Width;
//	f64 zFar = 0.01;
//	f64 zNear = 16;
//	f64 K = zFar / (zFar - zNear) + 1;
//	f64 multi = (f64)(1 << Shift);

//	// X projection table
//	printf("static const signed %s %sProjectionX%d[%d] =\n{\n", (Bytes == 1) ? "char" : "short", Prefix, Number, Number);
//	for(i32 i=0; i< Number; i++)
//	{
//		if ((i % 8 == 0))
//			printf("\t");

//		f64 z = i - (f64)Number/2;
//		f64 x = multi * xScale / (z * K);

//		if (Bytes == 1)
//			printf("0x%02X, ", 0xFF & (i32)x);
//		else
//			printf("0x%04X, ", 0xFFFF & (i32)x);

//		if ((i % 8 == 7) || (i == Number - 1)) // 8th column or last
//			printf("\n");
//	}
//	printf("};\n");

//	// Y projection table
//	printf("static const signed %s %sProjectionY%d[%d] =\n{\n", (Bytes == 1) ? "char" : "short", Prefix, Number, Number);
//	for(i32 i=0; i< Number; i++)
//	{
//		if ((i % 8 == 0))
//			printf("\t");

//		f64 z = i - (f64)Number/2;
//		f64 x = multi * yScale / (z * K);

//		if (Bytes == 1)
//			printf("0x%02X, ", 0xFF & (i32)x);
//		else
//			printf("0x%04X, ", 0xFFFF & (i32)x);

//		if ((i % 8 == 7) || (i == Number - 1)) // 8th column or last
//			printf("\n");
//	}
//	printf("};\n");
//}
//else if(MSX::StrEqual(argv[argIndex], "rot")) // Rotation table
//{
//	// @todo Convert to generic function and add it to operation table

//	f64 multi = (f64)(1 << Shift);
//	printf("static const %s %sRotation%d[%d] =\n{\n\t", (Bytes == 1) ? "char" : "short", Prefix, Number, (2 * Number - 1) * (2 * Number - 1));
//	for(i32 i = 1 - Number; i < Number; i++)
//	{
//		printf("/* x=%d */\n\t", i);
//		for(i32 j = 1 - Number; j < Number; j++)
//		{
//			f64 x = multi * ComputeAngle((f64)i, (f64)j) / PI_2;
//			x += 0.5; // for nearest approximation
//			if(Bytes == 1)
//				printf("0x%02X, ", 0xFF & (i32)x % (i32)multi);
//			else
//				printf("0x%04X, ", 0xFFFF & (i32)x % (i32)multi);
//		}
//		printf("\n\t");
//	}
//	printf("\n};\n");
//}
//else if(MSX::StrEqual(argv[argIndex], "equa")) // Equation of type y=A+B*(C+x*D)^E
//{
//	A = atof(argv[++argIndex]);
//	B = atof(argv[++argIndex]);
//	C = atof(argv[++argIndex]);
//	D = atof(argv[++argIndex]);
//	E = atof(argv[++argIndex]);
//	f64 multi = (f64)(1 << Shift);

//	printf("static const signed %s %sEqua%d[%d] =\n{\n", (Bytes == 1) ? "char" : "short", Prefix, Number, Number);
//	for(i32 i=0; i<Number; i++)
//	{
//		if ((i % 8 == 0))
//			printf("\t");

//		f64 x = multi * (A + B * pow((C + (f64)i * D), E));
//		if(Bytes == 1)
//			printf("0x%02X, ", 0xFF & (i32)x);
//		else
//			printf("0x%04X, ", 0xFFFF & (i32)x);

//		if((i % 8 == 7) && (i < Number - 1))
//			printf("\n");
//	}
//	printf("};\n");
//}
//else
//{
//	printf("\n/* Error: Unknown table type \'%s\'! */\n", argv[argIndex]);
//}

//=============================================================================
// T A B L E S   L I S T
//=============================================================================

// Table generator type
enum TABLE_KIND : u8
{
	TABLE_SIMPLE,     // ExportTable(Op)
	TABLE_DOUBLE,     // ExportTableDouble(Op)
	TABLE_PROJECTION, // ExportProjection(Args)
};

// Table available from the command line
struct MathTable
{
	const c8*  Name;   // Command line name
	const c8*  Args;   // Floating-point arguments (help)
	const c8*  Desc;   // Description (help)
	TABLE_KIND Kind;   // Generator
	i32        Op;     // Operator (OPERATOR_SIMPLE or OPERATOR_DOUBLE)
	u8         ArgNum; // Number of floating-point arguments (simple tables: A and B)
};

// Tables list
const MathTable g_MathTables[] =
{
	{ "sin",    "",      "Sinus table [0:Pi*2]",                                               TABLE_SIMPLE,     OP_SINUS,      0 },
	{ "cos",    "",      "Cosinus table [0:Pi*2]",                                             TABLE_SIMPLE,     OP_COSINUS,    0 },
	{ "sincos", "",      "Combined sinus and cosinus table [0:Pi*2]",                          TABLE_SIMPLE,     OP_SINCOS,     0 },
	{ "tan",    "",      "Tangente table [-Pi/2:Pi/2]",                                        TABLE_SIMPLE,     OP_TANGENT,    0 },
	{ "cot",    "",      "Cotangente table [-Pi/2:Pi/2]",                                      TABLE_SIMPLE,     OP_COTANGENT,  0 },
	{ "asin",   "",      "Arc-sinus table [-1:1]",                                             TABLE_SIMPLE,     OP_ARCSIN,     0 },
	{ "acos",   "",      "Arc-cosinus table [-1:1]",                                           TABLE_SIMPLE,     OP_ARCCOS,     0 },
	{ "atan",   "",      "Arc-tangente table [-num:num]",                                      TABLE_SIMPLE,     OP_ARCTAN,     0 },
	{ "sq",     "",      "Square table [0:1]",                                                 TABLE_SIMPLE,     OP_SQUARE,     0 },
	{ "sqrt",   "",      "Square-root table [0:num]",                                          TABLE_SIMPLE,     OP_SQUAREROOT, 0 },
	{ "pow",    "A",     "Power of A [0:num]",                                                 TABLE_SIMPLE,     OP_POWER,      1 },
	{ "exp",    "",      "Exponential",                                                        TABLE_SIMPLE,     OP_EXP,        0 },
	{ "log",    "",      "Natural logarithm (to the base e)",                                  TABLE_SIMPLE,     OP_LOG,        0 },
	{ "log10",  "",      "Common logarithm (to the base 10)",                                  TABLE_SIMPLE,     OP_LOG10,      0 },
	{ "hdx",    "",      "Hypotenuse length when dX=1 [0:Pi*2]",                               TABLE_SIMPLE,     OP_HYPO_DX,    0 },
	{ "hdy",    "",      "Hypotenuse length when dY=1 [0:Pi*2]",                               TABLE_SIMPLE,     OP_HYPO_DY,    0 },
#if (PROJ_FOCUS)
	{ "proj",   "F",     "3d projection table (F: focal)",                                     TABLE_PROJECTION, 0,             1 },
#else
	{ "proj",   "N F P", "3d projection table (N/F: near/far scale, P: power)",                TABLE_PROJECTION, 0,             3 },
#endif
	{ "map",    "A B",   "Map [0:num[ values to [A:B] space",                                  TABLE_SIMPLE,     OP_MAP,        2 },
	{ "muls",   "",      "Full 8-bit signed integer multiplication table (bytes should be 2)", TABLE_DOUBLE,     OP_MULS,       0 },
	{ "mulu",   "",      "Full 8-bit unsigned integer multiplication table (bytes should be 2)", TABLE_DOUBLE,   OP_MULU,       0 },
	{ "divs",   "",      "Full 8-bit signed integer division table",                           TABLE_DOUBLE,     OP_DIVS,       0 },
	{ "divu",   "",      "Full 8-bit unsigned integer division table",                         TABLE_DOUBLE,     OP_DIVU,       0 },
};

// Table to generate (with its arguments)
struct MathRequest
{
	const MathTable* Table;
	f64              Args[3];
};

// Generate a table
void ExportRequest(const MathRequest& req)
{
	switch (req.Table->Kind)
	{
	case TABLE_SIMPLE:
		if (req.Table->ArgNum >= 1)
			A = req.Args[0];
		if (req.Table->ArgNum >= 2)
			B = req.Args[1];
		ExportTable((OPERATOR_SIMPLE)req.Table->Op);
		break;
	case TABLE_DOUBLE:
		ExportTableDouble((OPERATOR_DOUBLE)req.Table->Op);
		break;
	case TABLE_PROJECTION:
		ExportProjection(req.Args);
		break;
	}
}

//const c8* ARGV[] = { "", "-num", "512", "-Bytes", "2",  "-Shift", "6","equa", "0", "1", "1", "-0.001953125", "1.5" };
//const c8* ARGV[] = { "", "-num", "16", "-Bytes", "1",  "-Shift", "0","map", "0", "100" };
//const c8* ARGV[] = { "", "-o", "../testcases/sin.h", "-Shift", "12", "sin", "cos", "tan", "sq", "sqrt", "exp" };
//const c8* ARGV[] = { "", "-num", "256", "-bytes", "2",  "-shift", "8", "hdx", "hdy" };
//const c8* ARGV[] = { "", "-o", "../testcases/mul.h", "-num", "256", "-bytes", "2",  "-shift", "0", "muls", "mulu" };
//const c8* ARGV[] = { "", "-o", "../testcases/div.h", "-num", "256", "-bytes", "2",  "-shift", "8", "divs", "divu" };
//const c8* ARGV[] = { "", "-o", "../testcases/sincos.h", "-num", "128", "-bytes", "2",  "-shift", "8", "sincos" };
//#define DEBUG_ARGS

//-----------------------------------------------------------------------------
// M A I N   L  O O P
int main(int argc, const c8* argv[])
{
#ifdef DEBUG_ARGS
	argc = numberof(ARGV);
	argv = ARGV;
#endif

	MSX::ExporterConfig conf;
	conf.Format = MSX::DATAFORMAT_Hexa;
	conf.Asm = MSX::ASMSYNTAX_Default;
	conf.Address = MSX::ADDRESS_INVALID;

	// Tables are generated after the parsing, once all the options are known
	std::vector<MathRequest> requests;

	MSX::CLI cli("MSXmath", VERSION, "Mathematics table generator");
	cli.SetUsage("MSXmath [options] [tables]");
	cli.SetWidth(16);

	cli.Add({
		MSX::CLIGroup("Options:"),
		{ "-o",      "filename", "Filename of the output file",                   MSX::Bind(OutputFile) },
		{ "-num",    "N",        "Entries Number (Precision. Default=128)",       MSX::BindRange(Number, 1, INT16_MAX) },
		{ "-shift",  "S",        "Shift value (Fixed-point position. Default=0)", MSX::Bind(Shift) },
		{ "-bytes",  "B",        "Bytes Number (Default=2)", MSX::Choice(Bytes, {
			{ "1", 1, "8 bits" },
			{ "2", 2, "16 bits" },
			{ "4", 4, "32 bits" } }) },
		{ "-prefix", "str",      "Table name prefix (0: Disable. Default=g_)",    MSX::Bind(Prefix) },
		{ "-format", "?",        "Output file format", MSX::Choice(OutputFormat, {
			{ "auto",  MSX::EXPORT_None,  "Auto-detected using output file extension (default)" },
			{ "c",     MSX::EXPORT_C,     "C header file format" },
			{ "asm",   MSX::EXPORT_Asm,   "Assembler file format" },
			{ "bin",   MSX::EXPORT_Bin,   "Raw binary data file" },
			{ "basic", MSX::EXPORT_BASIC, "MSX-BASIC file format" } }) },
		{ "-at",     "X",        "Data base address",                             MSX::Bind(conf.Address) },
		{ "-nodeco", "",         "Don't display ASCII-art decoration",            MSX::Flag(bDecoration, false) },
		{ "-nodate", "",         "Don't display generation date",                 MSX::Flag(bDate, false) },
		MSX::CLIReturnSize(),
		MSX::CLIHelp(),
		MSX::CLIGroup("Tables:"),
	});
	for (const MathTable& t : g_MathTables)
	{
		const MathTable* table = &t;
		cli.Add({ { t.Name, t.Args, t.Desc, MSX::Call([&requests, table](MSX::CLIArgs& a)
			{
				MathRequest req = { table, { 0, 0, 0 } };
				for (u8 i = 0; i < table->ArgNum; ++i)
					req.Args[i] = a.Float();
				requests.push_back(req);
			}) } });
	}
	cli.Add(MSX::GetExporterOptions(conf));
	cli.Add({ MSX::CLIIntegerHelp() });

	if (!cli.Parse(argc, argv))
		return cli.GetExitCode();

	if (Prefix == "0")
		Prefix.clear();
	switch (Bytes)
	{
	case 1: DataSize = MSX::DATASIZE_8bits; break;
	case 2: DataSize = MSX::DATASIZE_16bits; break;
	case 4: DataSize = MSX::DATASIZE_32bits; break;
	}

	if (OutputFile.empty())
	{
		printf("Error: Missing output file (use -o option)!\n");
		return cli.Exit(false);
	}
	if (OutputFormat == MSX::EXPORT_None)
		OutputFormat = MSX::GetExportTarget(OutputFile, MSX::EXPORT_None);
	if (OutputFormat == MSX::EXPORT_None)
	{
		printf("Error: Unknown output format for '%s'!\n", OutputFile.c_str());
		return cli.Exit(false);
	}

	conf.Target = OutputFormat;
	Exporter = new MSX::Exporter(conf);

	// Add header
	if (bDecoration)
		Exporter->Header.Title = {
			u8"██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█            ▄▄   ▄▄",
			u8"██  ▀  █▄  ▀██▄ ▀ ▄█  ▄█▄█ ▄▀██ ██▀  ██▄",
			u8"█  █ █  ▀▀  ▄█  █  █  ██ █ ▀▄██ ▀█▄▄ ██ █",
			u8"▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀" };
	Exporter->Header.Tool = "MSXmath";
	Exporter->Header.Version = VERSION;
	Exporter->Header.Date = bDate;
	Exporter->Header.Params.push_back(MSX::Format("Entries=%d, Bytes=%d (%i-bits), Shift=%d (Q%i.%i)", Number, Bytes, Bytes * 8, Shift, Bytes * 8 - Shift, Shift));

	// Create tables
	for (const MathRequest& req : requests)
		ExportRequest(req);

	u32 size = Exporter->GetTotalSize();
	Exporter->AddComment(MSX::Format("Size: %d bytes", size));
	bool bSucceed = Exporter->Export(OutputFile);
	delete Exporter;
	return cli.Exit(bSucceed, size);
}
