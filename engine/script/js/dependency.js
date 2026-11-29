// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄▄       ▄  ▄▄    ▄▄   ▄▄▄▄           ▄▄
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██▄▀ ██ █ ▄  ██   ▄██    ██  ▄█▀▄ ▄█▀▄ ██
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██▄▀ ▀█▄█ ██ ▀█▄ ▀▄██    ██  ▀█▄▀ ▀█▄▀ ▀█▄
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// Change detection used to skip build steps whose inputs did not change (CompileSkipOld option)
//
// Dependency file (.d) format (make-style rule with a parameters header line):
//   # cmd: <generation parameters>
//   <target>: <dep1> <dep2> \
//    <dep3> ...
// A target is up to date if it exists, if the parameters are identical and if no dependency is newer.

//-- Node.js libraries
const fs = require('fs');
const path = require('path');

//-- MSXgl JS libraries
const util = require("./util.js");

//-----------------------------------------------------------------------------
// Get the dependency file of a generated file (stored in the output directory)
module.exports.getFile = function (target)
{
	return `${OutDir}${path.basename(target)}.d`;
}

//-----------------------------------------------------------------------------
// Write a dependency file
module.exports.write = function (depFile, cmd, target, deps)
{
	const list = deps.map(d => " " + d.replace(/ /g, "\\ ")).join(" \\\n");
	fs.writeFileSync(depFile, `# cmd: ${cmd}\n${target}:${list}\n`);
}

//-----------------------------------------------------------------------------
// Remove a dependency file (if any)
module.exports.remove = function (depFile)
{
	if (fs.existsSync(depFile))
		fs.unlinkSync(depFile);
}

//-----------------------------------------------------------------------------
// Check if a target is up to date with all its dependencies and generation parameters
module.exports.isUpToDate = function (target, depFile, cmd)
{
	if (!fs.existsSync(target) || !fs.existsSync(depFile))
		return false;

	// Check parameters
	const lines = fs.readFileSync(depFile, 'utf8').split(/\r?\n/);
	if (lines.shift() !== `# cmd: ${cmd}`)
	{
		util.print(`${path.basename(target)} is outdated (parameters changed)`, PrintDetail);
		return false;
	}

	// Get dependencies list (rule separator is the first ':' followed by a space or the end; drive letters like 'C:/' are skipped)
	const rule = lines.join("\n").replace(/\\\r?\n/g, " ");
	const sep = rule.search(/:(\s|$)/);
	if (sep < 0)
		return false;
	const list = rule.substring(sep + 1).trim().split(/(?<!\\)\s+/).filter(d => d.length).map(d => d.replace(/\\ /g, " "));

	// Check dependencies
	const time = fs.statSync(target).mtimeMs;
	for (const d of list)
	{
		if (!fs.existsSync(d) || (fs.statSync(d).mtimeMs > time))
		{
			util.print(`${path.basename(target)} is outdated (${d} changed)`, PrintDetail);
			return false;
		}
	}
	return true;
}
