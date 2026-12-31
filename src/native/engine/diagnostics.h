#pragma once
#include <excpt.h>

struct _EXCEPTION_POINTERS;

namespace Diag {
void start();
void info(const char *format, ...);
void failure(const char *format, ...);
void warning(const char *format, ...);
unsigned materialId(const void *params);
int exception(const char *entry, const void *params, _EXCEPTION_POINTERS *fault);

// Observe only calls through this DLL. Never replace GMod's exception filter.
template <class F> auto guard(const char *entry, const void *params, const F &run) -> decltype(run()) {
    __try {
        return run();
    } __except (exception(entry, params, GetExceptionInformation())) {
        __assume(0); // exception() always continues the search.
    }
}

// One slot per in-flight draw. No engine objects survive the call.
struct DrawTrace {
    char *row = nullptr;
    unsigned slot = 0;
    unsigned long long sequence = 0;
    unsigned id;
    const char *phase = "binding";
    DrawTrace *previous;

    DrawTrace(const void *params, bool shadow);
    DrawTrace(const DrawTrace &) = delete;
    DrawTrace &operator=(const DrawTrace &) = delete;
    void binding(const char *name, int logical, int index, int pre, int preIndex);
    void stage(const char *name);
    void finish(bool completed);
};
// /EHsc does not guarantee C++ destructors on a Windows exception. If the
// engine handles it outside this call, release the slot and restore TLS.
template <class F> void traceDraw(const void *params, bool shadow, const F &render) {
    DrawTrace trace(params, shadow);
    __try {
        render(trace);
    } __finally {
        trace.finish(!AbnormalTermination());
    }
}
void program(int logical, int slot);
} // namespace Diag
