// The disc module's interface to the program (pc/src/app): which disc the SDK's DVD functions read.
#pragma once

namespace pc {

class Disc;

// The disc the SDK's DVD functions read from (dvd.cpp). Owned by the host.
void PlatformSetDisc(Disc *disc);
Disc *PlatformDisc();

// Opens `path` through the SDK's DVDOpen/DVDReadPrio, as the game does, and reads its first
// bytes into `out`. Returns the file's length, or -1 if the SDK path fails.
long PlatformDvdSelfTest(const char *path, unsigned char *out, int outSize);

} // namespace pc
