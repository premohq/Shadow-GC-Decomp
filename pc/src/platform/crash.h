// Crash reports: on abort() or an unhandled exception, flush what the program has printed and
// print the stack as module+offset lines (llvm-symbolizer --obj=ShadowPC.exe --relative-address
// turns them into source lines with the .pdb).
#pragma once

namespace pc {

void InstallCrashHandler();

} // namespace pc
