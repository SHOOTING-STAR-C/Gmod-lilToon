// Included by registry.cpp. Start at Connect, never from a DLL constructor.
#include <charconv>
#include <stdarg.h>
#include "diagnostics.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace Diag {
namespace {
constexpr unsigned rows = 64, width = 192;
constexpr unsigned maxBytes = 4 * 1024 * 1024;
struct Session {
    HANDLE file = INVALID_HANDLE_VALUE;
    char *draws = nullptr;
    SRWLOCK logLock = SRWLOCK_INIT;
    SRWLOCK slots[rows]{};
    LONG64 sequence = 0;
    LONG faults = 0;
    ULONGLONG startTick = 0;
    unsigned bytes = 0;
    ~Session() {
        if (draws)
            UnmapViewOfFile(draws);
        if (file != INVALID_HANDLE_VALUE)
            CloseHandle(file);
    }
};
Session session;
thread_local DrawTrace *current = nullptr;

// A failed backing device must not turn a logging failure into a shader fault.
template <class F> bool mappedWrite(const F &run) {
    __try {
        run();
        return true;
    } __except (GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER
                                                             : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

HANDLE openLog(const wchar_t *dir, const wchar_t *name, bool create = true) {
    wchar_t path[MAX_PATH], previous[MAX_PATH];
    if (wcslen(dir) + wcslen(name) + _countof(L"\\previous-") > MAX_PATH)
        return INVALID_HANDLE_VALUE;
    swprintf_s(path, L"%s\\%s", dir, name);
    swprintf_s(previous, L"%s\\previous-%s", dir, name);
    // Another process may still own the file. Never truncate its evidence.
    if (!MoveFileExW(path, previous, MOVEFILE_REPLACE_EXISTING) && GetLastError() != ERROR_FILE_NOT_FOUND)
        return INVALID_HANDLE_VALUE;
    return create ? CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW,
                                FILE_ATTRIBUTE_NORMAL, nullptr)
                  : INVALID_HANDLE_VALUE;
}

void openSession() {
    wchar_t mode[8]{};
    if (GetEnvironmentVariableW(L"LILTOON_LOG", mode, _countof(mode)) >= _countof(mode))
        mode[0] = 0;
    if (!wcscmp(mode, L"0"))
        return;
    wchar_t dir[MAX_PATH];
    DWORD n = GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase), dir, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return;
    auto slash = wcsrchr(dir, L'\\');
    if (!slash)
        return;
    *slash = 0;
    constexpr wchar_t suffix[] = L"\\bin\\win64";
    size_t len = wcslen(dir);
    if (len < _countof(suffix) || _wcsicmp(dir + len - (_countof(suffix) - 1), suffix))
        return;
    dir[len - (_countof(suffix) - 1)] = 0;
    if (wcscat_s(dir, L"\\liltoon_logs") ||
        (!CreateDirectoryW(dir, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS))
        return;
    session.file = openLog(dir, L"shader.log");
    if (session.file == INVALID_HANDLE_VALUE)
        return;
    session.startTick = GetTickCount64();
    HANDLE file = openLog(dir, L"draws.log", wcscmp(mode, L"1") != 0);
    if (file == INVALID_HANDLE_VALUE)
        return;
    HANDLE map = CreateFileMappingW(file, nullptr, PAGE_READWRITE, 0, rows * width, nullptr);
    CloseHandle(file);
    if (!map)
        return;
    session.draws = static_cast<char *>(MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, rows * width));
    CloseHandle(map);
    if (session.draws && !mappedWrite([] {
            memset(session.draws, ' ', rows * width);
            for (unsigned i = 1; i <= rows; ++i)
                session.draws[i * width - 1] = '\n';
        })) {
        UnmapViewOfFile(session.draws);
        session.draws = nullptr;
    }
}

void writeLine(bool warn, const char *message) {
    if (session.file == INVALID_HANDLE_VALUE)
        return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char line[1024];
    char trace[64]{};
    if (current)
        snprintf(trace, sizeof(trace), "draw=%llu id=%x stage=%s ", current->sequence, current->id, current->phase);
    int size = snprintf(line, sizeof(line),
                        "%04u-%02u-%02u %02u:%02u:%02u.%03u tid=%lu %s%s %.850s",
                        t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds,
                        GetCurrentThreadId(), trace, warn ? "WARN" : "INFO", message);
    if (size <= 0 || size >= int(sizeof(line)) - 1)
        return;
    // Material names and binding strings are addon input, not trusted log lines.
    while (size && (line[size - 1] == '\r' || line[size - 1] == '\n'))
        --size;
    for (int i = 0; i < size; ++i)
        if (static_cast<unsigned char>(line[i]) < 32)
            line[i] = ' ';
    line[size++] = '\n';
    AcquireSRWLockExclusive(&session.logLock);
    // Reserve the final 256 KiB for failures even on maps with many materials.
    if (session.bytes + size <= (warn ? maxBytes - 16384 : maxBytes - 256 * 1024)) {
        DWORD written = 0;
        if (WriteFile(session.file, line, size, &written, nullptr) && written == DWORD(size))
            session.bytes += written;
        else
            session.bytes = maxBytes;
    }
    ReleaseSRWLockExclusive(&session.logLock);
}
} // namespace

void info(const char *format, ...) {
    if (session.file == INVALID_HANDLE_VALUE)
        return;
    char message[864];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    writeLine(false, message);
}

// Before engine interfaces are available, only use the independent file sink.
void failure(const char *format, ...) {
    char message[864];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    writeLine(true, message);
}

void warning(const char *format, ...) {
    char message[864];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    writeLine(true, message);
    ::Warning("%s", message);
}

void start() {
    static const bool started = [] {
        openSession();
        if (session.file == INVALID_HANDLE_VALUE)
            return false;
        info("session pid=%lu build=%s %s abi=%s core=%s draws=%s", GetCurrentProcessId(), __DATE__, __TIME__,
             LIL_ADDON_ABI, LIL_CORE_KEY, session.draws ? "on" : "off");
        // A local D3D9 wrapper can matter when reproducing a rendering conflict.
        // Report only a category, never the user's installation path.
        auto origin = [](const wchar_t *name) {
            HMODULE module = GetModuleHandleW(name);
            if (!module)
                return "absent";
            wchar_t path[MAX_PATH], system[MAX_PATH];
            DWORD size = GetModuleFileNameW(module, path, MAX_PATH);
            UINT count = GetSystemDirectoryW(system, MAX_PATH);
            if (!size || size >= MAX_PATH || !count || count >= MAX_PATH)
                return "unknown";
            return !_wcsnicmp(path, system, count) && path[count] == L'\\' ? "system" : "other";
        };
        info("modules d3d9=%s dxgi=%s ReShade64=%s shaderapidx9=%s", origin(L"d3d9.dll"), origin(L"dxgi.dll"),
             origin(L"ReShade64.dll"), origin(L"shaderapidx9.dll"));
        return true;
    }();
}

unsigned materialId(const void *params) {
    // Short process-local correlation key. Do not print engine addresses.
    return unsigned((reinterpret_cast<uintptr_t>(params) * 11400714819323198485ULL) >> 32);
}

int exception(const char *entry, const void *params, EXCEPTION_POINTERS *fault) {
    // Do not call the engine, allocate, or wait for a lock in the fault path.
    // Leave stack exhaustion, debugger signals and normal C++ unwinding alone.
    const auto *record = fault->ExceptionRecord;
    DWORD code = record->ExceptionCode;
    if (session.file == INVALID_HANDLE_VALUE || code == EXCEPTION_STACK_OVERFLOW ||
        code == EXCEPTION_BREAKPOINT || code == EXCEPTION_SINGLE_STEP || code == 0xe06d7363 ||
        InterlockedIncrement(&session.faults) > 16)
        return EXCEPTION_CONTINUE_SEARCH;
    MEMORY_BASIC_INFORMATION region{};
    char path[MAX_PATH]{};
    const char *module = "unknown", *access = "-";
    uintptr_t offset = 0;
    if (VirtualQuery(record->ExceptionAddress, &region, sizeof(region)) && region.Type == MEM_IMAGE) {
        DWORD size = GetModuleFileNameA(static_cast<HMODULE>(region.AllocationBase), path, MAX_PATH);
        if (size && size < MAX_PATH) {
            auto slash = strrchr(path, '\\');
            module = slash ? slash + 1 : path;
            offset = uintptr_t(record->ExceptionAddress) - uintptr_t(region.AllocationBase);
        }
    }
    char target[32]{};
    if ((code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_IN_PAGE_ERROR) && record->NumberParameters >= 2) {
        const auto operation = record->ExceptionInformation[0];
        access = operation == 0 ? "read" : operation == 1 ? "write" : "execute";
        if (record->ExceptionInformation[1] < 65536)
            snprintf(target, sizeof(target), " target=0x%llx", record->ExceptionInformation[1]);
    }
    char line[768];
    int n = snprintf(line, sizeof(line),
                     "EXCEPTION ms=%llu tid=%lu entry=%s code=0x%08lX module=%.160s+0x%llx access=%s%s "
                     "id=%x draw=%llu stage=%s\n",
                     GetTickCount64() - session.startTick, GetCurrentThreadId(), entry, code, module, offset, access, target,
                     materialId(params), current ? current->sequence : 0, current ? current->phase : "-");
    DWORD written;
    if (n > 0 && n < int(sizeof(line)))
        WriteFile(session.file, line, n, &written, nullptr);
    return EXCEPTION_CONTINUE_SEARCH;
}

// Fixed-width text in a file-backed ring. Windows retains dirty pages after a
// process exits. No per-draw WriteFile, flush, heap allocation or blocking lock.
DrawTrace::DrawTrace(const void *params, bool shadow) : id(materialId(params)), previous(current) {
    current = this;
    if (!session.draws)
        return;
    sequence = InterlockedIncrement64(&session.sequence);
    slot = unsigned(sequence - 1) % rows;
    if (!TryAcquireSRWLockExclusive(&session.slots[slot]))
        return;
    row = session.draws + slot * width;
    mappedWrite([&] {
        memset(row, ' ', width - 1);
        auto p = std::to_chars(row, row + 20, sequence).ptr;
        memcpy(p, " tid=", 5);
        p = std::to_chars(p + 5, row + 36, GetCurrentThreadId()).ptr;
        memcpy(p, " id=", 4);
        p = std::to_chars(p + 4, row + 49, id, 16).ptr;
        memcpy(p, " ms=", 4);
        std::to_chars(p + 4, row + 68, GetTickCount64() - session.startTick);
        memcpy(row + 69, shadow ? "snapshot" : "dynamic ", 8);
    });
    stage("binding");
}

static void route(char *dest, const char *pass, int logical, int index) {
    memcpy(dest, pass, 5);
    memset(dest + 5, ' ', 11);
    auto p = std::to_chars(dest + 5, dest + 10, logical).ptr;
    *p++ = '/';
    std::to_chars(p, dest + 16, index);
}

void DrawTrace::binding(const char *name, int logical, int index, int pre, int preIndex) {
    if (!row) {
        phase = "params";
        return;
    }
    mappedWrite([&] {
        static_assert(sizeof(LIL_CORE_KEY) <= 41);
        memcpy(row + 78, name, sizeof(LIL_CORE_KEY) - 1);
        route(row + 119, "main=", logical, index);
        if (preIndex)
            route(row + 136, " pre=", pre, preIndex);
    });
    stage("params");
}

void program(int logical, int index) {
    if (!current || !current->row)
        return;
    mappedWrite([&] {
        char *row = current->row;
        switch (current->phase[0]) {
        case 'o': route(row + 153, "line=", logical, index); break;
        case 'p': route(row + 136, " pre=", logical, index); break;
        default: route(row + 119, "main=", logical, index); break;
        }
    });
}

void DrawTrace::stage(const char *name) {
    phase = name;
    if (!row)
        return;
    mappedWrite([&] {
        volatile char *dest = row + 171;
        for (int i = 0; i < 20; ++i)
            dest[i] = *name ? *name++ : ' ';
    });
}

void DrawTrace::finish(bool completed) {
    if (row) {
        if (completed)
            stage("done");
        ReleaseSRWLockExclusive(&session.slots[slot]);
    }
    current = previous;
}
} // namespace Diag
