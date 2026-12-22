#pragma once
#include "eq.h"
#include "vst.h"
#include <atomic>
#include <windows.h>

namespace lilt {
struct Plugin {
    vst::Effect effect{};
    vst::Callback host{};
    Processor processor;
    std::atomic<float> rate{48000};
    std::atomic<int> quarters[8]{};

    Levels levels() const {
        Levels values{};
        for (int i = 0; i < 8; ++i) values[i] = .25 * quarters[i].load(std::memory_order_relaxed);
        return values;
    }

    void edit(int index, double db);
    vst::Rect rect{0, 0, 470, 800};
    struct Editor* editor{};
    bool openEditor(HWND parent);
    void closeEditor();
    void idle();
};
static_assert(std::atomic<int>::is_always_lock_free && std::atomic<float>::is_always_lock_free);
} // namespace lilt
