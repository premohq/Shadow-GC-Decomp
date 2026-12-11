// Crash reports (crash.h).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <csignal>
#include <cstdio>
#include <cstring>
#include <exception>

#include "platform/crash.h"

namespace {

void PrintFrames(void *const *frames, unsigned count) {
    for (unsigned i = 0; i < count; i++) {
        HMODULE module = nullptr;
        char path[MAX_PATH] = "";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               static_cast<LPCSTR>(frames[i]), &module) &&
            GetModuleFileNameA(module, path, sizeof(path))) {
            const char *name = std::strrchr(path, '\\');
            name = name ? name + 1 : path;
            std::fprintf(stderr, "  #%-2u %s+0x%lx\n", i, name,
                         static_cast<unsigned long>(static_cast<const char *>(frames[i]) -
                                                    reinterpret_cast<const char *>(module)));
        } else {
            std::fprintf(stderr, "  #%-2u %p\n", i, frames[i]);
        }
    }
}

void PrintStack(unsigned skip) {
    void *frames[48];
    const unsigned count = RtlCaptureStackBackTrace(static_cast<DWORD>(skip + 1), 48, frames, nullptr);
    PrintFrames(frames, count);
}

void OnAbort(int) {
    std::fflush(stdout);
    std::fprintf(stderr, "[ShadowPC] abort() called from:\n");
    PrintStack(1);
    std::fflush(stderr);
    // Returning lets abort() end the process as usual.
}

// Walks the frame-pointer chain from the faulting context (the throw or fault site, not this
// handler). Frame pointers are kept in the port's code (/Oy-).
void PrintStackFrom(const CONTEXT *context) {
    ULONG_PTR low = 0, high = 0;
    GetCurrentThreadStackLimits(&low, &high);
    void *frames[48];
    unsigned count = 0;
    frames[count++] = reinterpret_cast<void *>(context->Eip);
    ULONG_PTR frame = context->Ebp;
    while (count < 48 && frame >= low && frame + 8 <= high && (frame & 3) == 0) {
        const ULONG_PTR *slot = reinterpret_cast<const ULONG_PTR *>(frame);
        if (slot[1] == 0)
            break;
        frames[count++] = reinterpret_cast<void *>(slot[1]);
        if (slot[0] <= frame)
            break;
        frame = slot[0];
    }
    PrintFrames(frames, count);
}

// A C++ exception the program did not catch (MSVC's 0xE06D7363): its type, and its message when
// it is a std::exception.
void PrintCxxException(const EXCEPTION_RECORD *record) {
    if (record->NumberParameters < 3)
        return;
    struct TypeDescriptor { const void *vftable; void *spare; char name[1]; };
    struct PMD { int mdisp, pdisp, vdisp; };
    struct CatchableType { unsigned properties; TypeDescriptor *type; PMD displacement; int size; void *copy; };
    struct CatchableTypeArray { int count; CatchableType *types[1]; };
    struct ThrowInfo { unsigned attributes; void *unwind; void *forwardCompat; CatchableTypeArray *catchable; };
    char *object = reinterpret_cast<char *>(record->ExceptionInformation[1]);
    const ThrowInfo *info = reinterpret_cast<const ThrowInfo *>(record->ExceptionInformation[2]);
    if (!object || !info || !info->catchable)
        return;
    for (int i = 0; i < info->catchable->count; i++) {
        const CatchableType *type = info->catchable->types[i];
        std::fprintf(stderr, "  %s %s\n", i == 0 ? "type" : " is a", type->type->name);
        if (std::strcmp(type->type->name, ".?AVexception@std@@") == 0)
            std::fprintf(stderr, "  what() \"%s\"\n",
                         reinterpret_cast<std::exception *>(object + type->displacement.mdisp)->what());
    }
}

LONG WINAPI OnUnhandledException(EXCEPTION_POINTERS *info) {
    std::fflush(stdout);
    const DWORD code = info->ExceptionRecord->ExceptionCode;
    std::fprintf(stderr, "[ShadowPC] crash: %s 0x%08lX\n",
                 code == 0xE06D7363 ? "uncaught C++ exception" : "exception", static_cast<unsigned long>(code));
    if (code == 0xE06D7363)
        PrintCxxException(info->ExceptionRecord);
    std::fprintf(stderr, "[ShadowPC] at:\n");
    PrintStackFrom(info->ContextRecord);
    std::fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;
}

} // namespace

void pc::InstallCrashHandler() {
    std::signal(SIGABRT, OnAbort);
    SetUnhandledExceptionFilter(OnUnhandledException);
}
