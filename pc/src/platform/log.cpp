// The log behind PC_NOT_PORTED (pc/include/port/prelude.h): the first call of each routine whose
// PowerPC assembly has not been rewritten in C yet. pc/STATUS.md lists those routines.
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <set>
#include <string>

extern "C" void pc_not_ported(const char *function, const char *file) {
    static std::mutex lock;
    static std::set<std::string> seen;
    std::lock_guard<std::mutex> guard(lock);
    if (!seen.insert(function).second)
        return;
    std::fprintf(stderr, "[ShadowPC] not ported yet: %s (%s)\n", function, file);
}

// A fatal error in the C++ runtime support (runtime.cpp), which has no stdio of its own.
extern "C" void pc_runtime_fatal(const char *message) {
    std::fprintf(stderr, "[ShadowPC] fatal: %s\n", message);
    std::fflush(stderr);
    std::abort();
}
