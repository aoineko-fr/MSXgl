// ____________________________
// ██▀▀█▀▀██▀▀▀▀▀▀▀█▀▀█        │  ▄▄▄       ▄  ▄▄    ▄▄   ▄▄▄▄           ▄▄
// ██  ▀  █▄  ▀██▄ ▀ ▄█ ▄▀▀ █  │  ██▄▀ ██ █ ▄  ██   ▄██    ██  ▄█▀▄ ▄█▀▄ ██
// █  █ █  ▀▀  ▄█  █  █ ▀▄█ █▄ │  ██▄▀ ▀█▄█ ██ ▀█▄ ▀▄██    ██  ▀█▄▀ ▀█▄▀ ▀█▄
// ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀────────┘
//  by Guillaume 'Aoineko' Blanchard under CC BY-SA license
//─────────────────────────────────────────────────────────────────────────────
// Normalize string options before they are used by target setup and validation

//-- MSXgl JS libraries
const util = require("./util.js");

//-- Normalize enum strings to upper case
Machine        = Machine.toUpperCase();
Target         = Target.toUpperCase();
ROMSkipBootKey = ROMSkipBootKey.toUpperCase();
if (util.isString(InstallRAMISR)) InstallRAMISR = InstallRAMISR.toUpperCase();
CustomISR      = CustomISR.toUpperCase();
DiskSize       = DiskSize.toUpperCase();
AsmOptim       = AsmOptim.toUpperCase();
Optim          = Optim.toUpperCase();
if (util.isString(CompileComplexity)) CompileComplexity = CompileComplexity.toUpperCase();
AnalyzerOutput = AnalyzerOutput.toUpperCase();
AnalyzerReport = AnalyzerReport.toUpperCase();
AnalyzerSort   = AnalyzerSort.toUpperCase();
EmulPortA      = EmulPortA.toUpperCase();
EmulPortB      = EmulPortB.toUpperCase();
RunDevice      = RunDevice.toUpperCase();
