// Shared setup for the MaaCore fuzz harnesses: everything goes through the public C API
// (include/AsstCaller.h), exactly as a GUI/CLI front end drives MaaCore.
//
// Kept across inputs on purpose: the loaded resource set and one Assistant handle. Each input appends
// tasks to that handle and AsstStop() clears the task list afterwards, so no task an input created
// survives into the next one. Nothing is ever started (no AsstStart/AsstConnect: those need an
// emulator and spawn adb).
//
// Process-global MaaCore state an input can still write, and why it does not leak into later inputs:
//  * Copilot / SSSCopilot / OperBoxData config singletons: load() → parse() starts with clear(), and
//    every set_params path reads them only after its own successful load in the same call (a failed
//    load makes set_params return false first).
//  * TaskData (the resource task table): RoguelikeConfig / RoguelikeTask::set_params call
//    Task.set_task_base(<theme>@Roguelike@..., <fixed base>) and SSSCopilotTask::set_params sets
//    <task>@SSSBuffChoose's OCR text. Those entries are read only when a task runs (ProcessTask),
//    never on the append/set_params path, and nothing here runs a task. (SwitchThemeTask's and
//    ReclamationCraftTaskPlugin's TaskData writes are in their run paths, which are unreachable.)
//  * OperBoxData keeps a pointer to the last Copilot task's formation subtask; every operbox load
//    sets it again before use.
// MaaCore's public API has no way to snapshot/restore TaskData, and AsstLoadResource per input
// (about 2 s) would make the targets useless, so these are kept and documented instead.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <limits.h>
#include <signal.h>
#include <unistd.h>

#include "AsstCaller.h"

static AsstHandle g_maa = nullptr;
static std::string g_scratch; // per-process scratch dir under $TMPDIR

static std::string maa_exe_dir()
{
    char buf[PATH_MAX] = { 0 };
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0) {
        return ".";
    }
    std::string p(buf, static_cast<size_t>(n));
    auto pos = p.rfind('/');
    return pos == std::string::npos ? std::string(".") : p.substr(0, pos);
}

// MaaCore's Logger singleton (src/MaaCore/Utils/Logger.hpp, initialize_exception_handlers) installs
// its own SIGSEGV/SIGABRT/SIGFPE/SIGILL handler the first time it is used, and that handler writes a
// crash log and calls std::_Exit(EXIT_FAILURE). In a fuzzer that replaces libFuzzer's and ASan's
// handlers, so every abort (an uncaught exception's std::terminate, a failed assert) and every SEGV
// becomes a plain "exit 1": no crash report, no saved crasher. Save the engine's handlers before the
// first MaaCore call and put them back once the Logger has been constructed. The singleton never
// re-installs (it is built once per process), so doing this once in maa_init() is enough.
static const int kCrashSignals[] = { SIGSEGV, SIGABRT, SIGFPE, SIGILL };
static struct sigaction g_engine_sa[sizeof(kCrashSignals) / sizeof(kCrashSignals[0])];

static void maa_save_crash_handlers()
{
    for (size_t i = 0; i < sizeof(kCrashSignals) / sizeof(kCrashSignals[0]); ++i) {
        sigaction(kCrashSignals[i], nullptr, &g_engine_sa[i]);
    }
}

static void maa_restore_crash_handlers()
{
    for (size_t i = 0; i < sizeof(kCrashSignals) / sizeof(kCrashSignals[0]); ++i) {
        sigaction(kCrashSignals[i], &g_engine_sa[i], nullptr);
    }
}

// The binaries live in the repo root, next to resource/ (what AsstLoadResource expects).
static void maa_init()
{
    maa_save_crash_handlers();
    const char* tmp = getenv("TMPDIR");
    std::string tmpl = std::string(tmp && *tmp ? tmp : "/tmp") + "/maa-fuzz-XXXXXX";
    char* dir = mkdtemp(tmpl.data());
    if (!dir) {
        perror("mkdtemp");
        abort();
    }
    g_scratch = dir;
    AsstSetUserDir(g_scratch.c_str());
    std::string root = maa_exe_dir();
    if (const char* r = getenv("MAA_RESOURCE_ROOT"); r && *r) {
        root = r;
    }
    if (!AsstLoadResource(root.c_str())) {
        fprintf(stderr, "AsstLoadResource(%s) failed\n", root.c_str());
        abort();
    }
    g_maa = AsstCreate();
    if (!g_maa) {
        fprintf(stderr, "AsstCreate failed\n");
        abort();
    }
    maa_restore_crash_handlers();
}

// Writes the input to <scratch>/<name> and returns that path.
static std::string maa_write_input(const char* name, const uint8_t* data, size_t size)
{
    std::string path = g_scratch + "/" + name;
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) {
        perror("fopen");
        abort();
    }
    if (size) {
        fwrite(data, 1, size, f);
    }
    fclose(f);
    return path;
}

// JSON string literal for a file path (paths here are ours: no quotes/backslashes/control chars).
static std::string maa_json_str(const std::string& s)
{
    return "\"" + s + "\"";
}
