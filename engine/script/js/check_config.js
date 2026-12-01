// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄▄       ▄  ▄▄    ▄▄   ▄▄▄▄           ▄▄ 
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██▄▀ ██ █ ▄  ██   ▄██    ██  ▄█▀▄ ▄█▀▄ ██ 
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██▄▀ ▀█▄█ ██ ▀█▄ ▀▄██    ██  ▀█▄▀ ▀█▄▀ ▀█▄
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────

//-- Node.js libraries
const fs = require('fs');

//-- MSXgl JS libraries
const util = require("./util.js"); 

//***************************************************************************
// CHECK BASE PARAMETERS
//***************************************************************************

// Check project name
if (!ProjName)
{
	util.print(`Invalid project name ${ProjName}`, PrintError);
	process.exit(20);
}

// Check project modules
if (!ProjModules.length)
{
	util.print(`ProjModules not defined. Adding '${ProjName}' to build list`, PrintDetail);
	ProjModules.push(ProjName);
}

// Project segments base name
if (!ProjSegments)
{
	util.print(`ProjSegments not defined. Using '${ProjName}'`, PrintDetail);
	ProjSegments = ProjName;
}

// Project source directory
ProjSrcDir = (ProjSrcDir || "").toString().replace(/\\/g, "/");
if ((ProjSrcDir === ".") || (ProjSrcDir === "./"))
	ProjSrcDir = "";
ProjSrcDir = ProjSrcDir.replace(/^\/+/, "").replace(/\/+$/, "");
ProjSrcPath = ProjSrcDir ? `${ProjDir}${ProjSrcDir}/` : ProjDir;
if (ProjSrcDir)
{
	if (!fs.existsSync(ProjSrcPath))
	{
		util.print(`Invalid project source directory ${ProjSrcPath}`, PrintError);
		process.exit(21);
	}
	util.print(`Project source directory: ${ProjSrcPath}`, PrintDetail);
}
	
// Build library
if (!BuildLibrary && LibModules.length && !fs.existsSync(`${OutDir}msxgl.lib`))
{
	util.print(`BuildLibrary is false but ${OutDir}msxgl.lib not found!`, PrintWarning);
	util.print("BuildLibrary will be activated");
	BuildLibrary = true;
}

//***************************************************************************
// CHECK TOOLS PATH
//***************************************************************************

// Check binary tools
if (!fs.existsSync(Compiler) && !((process.platform === "win32") && fs.existsSync(`${Compiler}.exe`)))
{
	util.print(`Invalid path to C Compiler ${Compiler}`, PrintError);
	process.exit(30);
}

if (!fs.existsSync(Assembler) && !((process.platform === "win32") && fs.existsSync(`${Assembler}.exe`)))
{
	util.print(`Invalid path to Assembler ${Assembler}`, PrintError);
	process.exit(35);
}

if (!fs.existsSync(Linker) && !((process.platform === "win32") && fs.existsSync(`${Linker}.exe`)))
{
	util.print(`Invalid path to Linker ${Linker}`, PrintError);
	process.exit(40);
}

if (!fs.existsSync(Hex2Bin) && !((process.platform === "win32") && fs.existsSync(`${Hex2Bin}.exe`)))
{
	util.print(`Invalid path to Packager ${Hex2Bin}`, PrintError);
	process.exit(50);
}

// BASIC/MSX-DOS specific tools
if (Ext !== "rom")
{
	if (!fs.existsSync(DskTool))
	{
		util.print(`Invalid path to DskTool ${DskTool}!`, PrintWarning);
		util.print("Only programs in ROM format will be testable with most emulators");
	}
}

// MSX-DOS specific tools
if (Ext === "com")
{
	if (!fs.existsSync(MSXDOS))
	{
		util.print(`Invalid path to MSX-DOS system files ${MSXDOS}!`, PrintWarning);
		util.print("Program will not be testable with emulator");
	}
}

// C library
if ((Target === "LIB") && (DoMake || DoPackage || DoRun))
{
	util.print("C library projects are incompatible with Make, Package and Run steps!", PrintWarning);
	util.print("Those steps will be desactivated");
	DoMake = DoPackage = DoRun = false;
}

// Driver and static linked library
if (((Target === "RAW") || (Target === "SLL")) && DoRun)
{
	util.print(`${Target} projects can't be run directly!`, PrintWarning);
	util.print("Run step will be desactivated");
	DoRun = false;
}

//***************************************************************************
// CHECK OPTIONS COMBINATION
//***************************************************************************

// Targets that require an explicit code address
if (((Target === "RAW") || (Target === "SLL") || (Target === "BIN_USR")) && !ForceCodeAddr)
{
	util.print(`${Target} target requires ForceCodeAddr to be defined!`, PrintError);
	process.exit(60);
}

// RAM ISR in page 3
if (InstallRAMISR === "RAMISR_PAGE3")
{
	let ramAddr = ForceRamAddr ? ForceRamAddr : RamAddr;
	if (ramAddr != 0xC000)
	{
		util.print(`RAMISR_PAGE3 option only works with RAM address 0xC000! (RamAddr=0x${util.getHex(ramAddr)})`, PrintError);
		process.exit(61);
	}
}
	
// Emulator specific tools
if (DoRun)
{
	if ((!RunDevice) && !fs.existsSync(Emulator) && ( (process.platform === "win32") && !fs.existsSync(`${Emulator}.exe`)))
	{
		util.print(`Invalid path to Emulator ${Emulator}!`, PrintWarning);
		util.print("Disactivate DoRun option");
		DoRun = false; 
	}
}

//***************************************************************************
// CHECK ADDITIONNAL PARAMETERS
//***************************************************************************
if ((Ext !== "rom") && (Emul2ndCart !== ""))
{
	util.print("Second cartridge option can only be used with ROM main application!", PrintWarning);
	util.print("Disactivate Emul2ndCart option");
	Emul2ndCart = ""; 
}
