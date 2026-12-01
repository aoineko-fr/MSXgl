// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄▄       ▄  ▄▄    ▄▄   ▄▄▄▄           ▄▄ 
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██▄▀ ██ █ ▄  ██   ▄██    ██  ▄█▀▄ ▄█▀▄ ██ 
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██▄▀ ▀█▄█ ██ ▀█▄ ▀▄██    ██  ▀█▄▀ ▀█▄▀ ▀█▄
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────

//-- Node.js libraries
const fs = require('fs');
const path = require('path');
const cp = require('child_process');

//-- MSXgl JS libraries
const util = require("./util.js"); 
const deps = require("./dependency.js"); 

// %~1 - expands %1 //oving any surrounding quotes (")
// %~f1 - expands %1 to a fully qualified path name
// %~d1 - expands %1 to a drive letter only
// %~p1 - expands %1 to a path only
// %~n1 - expands %1 to a file name only
// %~x1 - expands %1 to a file extension only
// %~s1 - expanded path contains short names only
// %~a1 - expands %1 to file attributes
// %~t1 - expands %1 to date/time of file
// %~z1 - expands %1 to size of file

// Get the list of files included by an assembler source (recursive '.include "file"' parsing)
function getAsmDependencies(file, incDirs, list = [])
{
	if (list.includes(file))
		return list;
	list.push(file);
	const reg = /^\s*\.include\s+"([^"]+)"/gmi;
	const data = fs.readFileSync(file, 'utf8');
	let res;
	while ((res = reg.exec(data)) !== null)
	{
		// Search included file in source directory, then in include directories (not found: kept to force compilation)
		const found = [ path.dirname(file) + "/", ...incDirs ].map(d => d + res[1]).find(f => fs.existsSync(f));
		if (found)
			getAsmDependencies(found, incDirs, list);
		else
			list.push(res[1]);
	}
	return list;
}

// Wait for all asynch task for completion
module.exports.compile = function (file, size, seg)
{
	let filePath = path.parse(file).dir + "/"; // %~d1%~p1
	let fileName = path.parse(file).name; // %~n1
	let fileExt = path.parse(file).ext; // %~x1
	let depFile = `${OutDir}${fileName}.d`; // Dependencies file (see deps.js)

	//*************************************************************************
	//* COMPILE C SOURCE
	//*************************************************************************
	if (fileExt == ".c")
	{
		let AddOpt = CompileOpt;
		// if (Verbose)			AddOpt += " --verbose";
		if (Optim === "SPEED")	AddOpt += " --opt-code-speed";
		if (Optim === "SIZE")	AddOpt += " --opt-code-size";
		if (size !== undefined)	AddOpt += ` --code-size ${size}`;
		if (seg !== undefined)	AddOpt += ` --codeseg ${seg}`;
		if (Debug)				AddOpt += " --debug";
		if (AllowUndocumented)	AddOpt += " --allow-undocumented-instructions";
		if (AppSignature)		AddOpt += " -DAPPSIGN";
		let MaxAllocs = 3000;
		switch (CompileComplexity)
		{
			case "FAST":		MaxAllocs = 2000; break;
			case "DEFAULT":		MaxAllocs = 3000; break;
			case "OPTIMIZED":	MaxAllocs = 50000; break;
			case "ULTRA":		MaxAllocs = 200000; break;
			case "INSANE":		MaxAllocs = 10000000; break;
			default:			MaxAllocs = CompileComplexity; break;
		}
		if(MaxAllocs != 3000) // skip default value 
			AddOpt += ` --max-allocs-per-node ${MaxAllocs}`;
		// set AddOpt=!AddOpt! --constseg RODATA

		let ProjSrcInc = (ProjSrcDir && (ProjSrcPath !== ProjDir)) ? `-I"${ProjSrcPath}" ` : "";
		let DepParam = `-mz80 -DTARGET=TARGET_${Target} -DROM_SIZE=${ROMSize} -DMSX_VERSION=MSX_${Machine} -I"${ProjDir}" ${ProjSrcInc}-I"${LibDir}src" -I"${LibDir}content" -I"${ToolsDir}" ${AddOpt} "${file}"`;
		let SDCCParam = `-c ${DepParam} -o "${OutDir}"`;

		// Add file to Compile database
		if (GenCompileDB)
			CompileDB.push({directory: `${ProjDir}`, command: `"${Compiler}" ${SDCCParam}`, file: `${file}`, output: `${OutDir}${fileName}.rel` });

		// Skip file if compiled data is newer than the source and all its dependencies (and compile options didn't change)
		if (CompileSkipOld && deps.isUpToDate(`${OutDir}${fileName}.rel`, depFile, SDCCParam))
		{
			util.print(`Skip compiling ${fileName}${fileExt}`, PrintWarning);
			return;
		}

		util.print(`Compiling ${file} using SDCC C compiler...`, PrintHighlight);
		let err = util.execSync(`"${Compiler}" ${SDCCParam}`);
		if(err)
		{
			util.print(`Compile error! Code: ${err}`, PrintError);
			process.exit(310);
		}

		// Generate dependencies list
		deps.remove(depFile);
		if (CompileSkipOld)
		{
			try { fs.writeFileSync(depFile, `# cmd: ${SDCCParam}\n` + cp.execSync(`"${Compiler}" -M ${DepParam}`, { encoding: 'utf8', stdio: [ 'ignore', 'pipe', 'ignore' ] })); }
			catch (error) { util.print(`Can't generate dependencies file ${depFile}`, PrintWarning); }
		}

		util.print(`Success`, PrintSuccess);
	}
	//*************************************************************************
	//* COMPILE ASSEMBLER SOURCE
	//*************************************************************************
	else if ((fileExt == ".s") || (fileExt == ".asm"))
	{
		let ProjSrcInc = (ProjSrcDir && (ProjSrcPath !== ProjDir)) ? `-I"${ProjSrcPath}" ` : "";
		let ASMParam = `-o -l -s -I"${ProjDir}" ${ProjSrcInc}-I"${OutDir}" -I"${LibDir}src" "${file}"`;

		// Add file to Compile database
		if (GenCompileDB)
			CompileDB.push({directory: `${ProjDir}`, command: `"${Assembler}" ${ASMParam}`, file: `${file}`, output: `${OutDir}${fileName}.rel` });

		// Skip file if compiled data is newer than the source and all its included files (and compile options didn't change)
		if (CompileSkipOld && deps.isUpToDate(`${OutDir}${fileName}.rel`, depFile, ASMParam))
		{
			util.print(`Skip compiling ${fileName}${fileExt}`, PrintWarning);
			return;
		}

		util.print(`Compiling ${file} using SDASZ80 ASM compiler...`, PrintHighlight);

		let err = util.execSync(`"${Assembler}" ${ASMParam}`);
		if(err)
		{
			util.print(`Compile error! Code: ${err}`, PrintError);
			process.exit(320);
		}

		// Move symbols files to output directory
		fs.renameSync(`${filePath}${fileName}.rel`, `${OutDir}${fileName}.rel`)
		fs.renameSync(`${filePath}${fileName}.lst`, `${OutDir}${fileName}.lst`)
		fs.renameSync(`${filePath}${fileName}.sym`, `${OutDir}${fileName}.sym`)

		// Generate dependencies list
		deps.remove(depFile);
		if (CompileSkipOld)
			deps.write(depFile, ASMParam, `${fileName}.rel`, getAsmDependencies(file, [ ProjDir, OutDir, `${LibDir}src/` ]));

		util.print(`Success`, PrintSuccess);
	}
	else
	{
		util.print(`Invalid file format '${fileExt}'!`, PrintError);
		process.exit(300);
	}
}