// SPDX-License-Identifier: GPL-2.0-or-later
// Viet Keyboard by TD adapter. The vendored UniKey files remain unmodified.
#include "ukengine.h"
#include <memory>
#include <mutex>
#include <new>

#ifdef _WIN32
#define VG_API extern "C" __declspec(dllexport)
#else
#define VG_API extern "C" __attribute__((visibility("default")))
#endif

namespace {
// UniKey's charset library has shared mutable output state. Serialize calls
// across independent sessions, including calls made through ctypes threads.
std::mutex engineMutex;
struct Session {
    UkSharedMem control{};
    UkEngine engine;
    Session(int method) {
        SetupUnikeyEngine();
        control.input.init();
        control.input.setIM(method == 1 ? UkVni : UkTelex);
        control.macStore.init();
        control.vietKey = true;
        control.charsetId = CONV_CHARSET_XUTF8;
        control.options.freeMarking = 1;
        control.options.spellCheckEnabled = 1;
        control.options.autoNonVnRestore = 1;
        engine.setCtrlInfo(&control);
        engine.setCheckKbCaseFunc([](int* shift, int* caps) {
            *shift = 0;
            *caps = 0;
        });
    }
};
}

VG_API int vg_abi_version() { return 1; }
VG_API void* vg_create(int method) {
    if (method < 0 || method > 1) return nullptr;
    std::lock_guard<std::mutex> lock(engineMutex);
    try { return new Session(method); } catch (...) { return nullptr; }
}
VG_API void vg_destroy(void* handle) {
    std::lock_guard<std::mutex> lock(engineMutex);
    delete static_cast<Session*>(handle);
}
VG_API void vg_reset(void* handle) {
    std::lock_guard<std::mutex> lock(engineMutex);
    if (handle) static_cast<Session*>(handle)->engine.reset();
}
VG_API void vg_configure(void* handle, int spellCheck, int restoreNonVn) {
    std::lock_guard<std::mutex> lock(engineMutex);
    if (!handle) return;
    auto& session = *static_cast<Session*>(handle);
    session.control.options.spellCheckEnabled = spellCheck != 0;
    session.control.options.autoNonVnRestore = restoreNonVn != 0;
    session.engine.reset();
}
// Returns 0 for pass-through, 1 for replacement, -1 for invalid arguments.
// 'backs' counts Unicode characters for XUTF8, 'size' counts UTF-8 bytes.
// key == 8 is Backspace; special/navigation keys must reset, never filter.
VG_API int vg_feed(void* handle, unsigned int key, int* backs,
                   unsigned char* output, int* size) {
    if (!handle || !backs || !output || !size || *size < 1024 ||
        (key != 8 && (key < 32 || key > 126))) return -1;
    std::lock_guard<std::mutex> lock(engineMutex);
    UkOutputType type = UkCharOutput;
    auto& engine = static_cast<Session*>(handle)->engine;
    return key == 8 ? engine.processBackspace(*backs, output, *size, type)
                    : engine.process(key, *backs, output, *size, type);
}
