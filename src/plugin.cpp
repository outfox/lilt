#include "plugin.h"
#include <cstdio>
#include <new>

namespace lilt {
static Plugin& instance(vst::Effect* e) { return *static_cast<Plugin*>(e->object); }

static void set(vst::Effect* e, int i, float value) {
    if (i < 0 || i >= 8 || !std::isfinite(value)) return;
    const auto q = std::lround(96 * std::clamp(value, 0.f, 1.f)) - 48;
    instance(e).quarters[i].store(q, std::memory_order_relaxed);
}

static float get(vst::Effect* e, int i) {
    if (i < 0 || i >= 8) return 0;
    return (instance(e).quarters[i].load(std::memory_order_relaxed) + 48) / 96.f;
}

void Plugin::edit(int i, double db) {
    const float old = get(&effect, i);
    set(&effect, i, static_cast<float>((db + 12) / 24));
    const float value = get(&effect, i);
    if (value != old) {
        host(&effect, vst::beginEdit, i, 0, nullptr, 0);
        host(&effect, vst::automate, i, 0, nullptr, value);
        host(&effect, vst::endEdit, i, 0, nullptr, 0);
    }
}

template<bool add>
static void render(vst::Effect* e, float** input, float** output, int frames) {
    auto& p = instance(e);
    p.processor.process(p.levels(), p.rate.load(std::memory_order_relaxed), input, output, frames, add);
}

static intptr_t dispatch(vst::Effect* e, int op, int i, intptr_t value, void* data, float opt) {
    auto& p = instance(e);
    auto* text = static_cast<char*>(data);
    constexpr const char* names[]{"40Hz", "100Hz", "250Hz", "630Hz", "1.6kHz", "4kHz", "10kHz", "Preamp"};
    switch (op) {
    case vst::open: return 1;
    case vst::close:
        p.closeEditor();
        delete &p;
        return 1;
    case vst::sampleRate:
        if (opt < 8000 || opt > 768000 || !std::isfinite(opt)) return 0;
        p.rate = opt;
        return 1;
    case vst::mains:
        p.processor.reset();
        return 1;
    case vst::blockSize: case vst::start: case vst::stop: return 1;
    case vst::editRect: *static_cast<vst::Rect**>(data) = &p.rect; return 1;
    case vst::editOpen: return p.openEditor(static_cast<HWND>(data));
    case vst::editClose: p.closeEditor(); return 1;
    case vst::editIdle: p.idle(); return 1;
    case vst::canAutomate: return i >= 0 && i < 8;
    case vst::name:
        if (i < 0 || i >= 8) return 0;
        strcpy_s(text, 8, names[i]);
        return 1;
    case vst::label: strcpy_s(text, 8, "dB"); return 1;
    case vst::display:
        if (i < 0 || i >= 8) return 0;
        std::snprintf(text, 8, "%.2f", p.levels()[i]);
        return 1;
    case vst::indexedName: if (value != 0) return 0; [[fallthrough]];
    case vst::programName: strcpy_s(text, 24, "Lilt"); return 1;
    case vst::effectName: case vst::product: strcpy_s(text, 32, "Lilt EQ"); return 1;
    case vst::vendor: strcpy_s(text, 64, "Lilt"); return 1;
    case vst::category: return 1;
    case vst::version: return e->version;
    case vst::apiVersion: return 2400;
    default: return 0;
    }
}
} // namespace lilt

extern "C" __declspec(dllexport) vst::Effect* VSTPluginMain(vst::Callback host) {
    if (!host) return nullptr;
    auto* p = new (std::nothrow) lilt::Plugin;
    if (!p) return nullptr;
    p->host = host;
    auto& e = p->effect;
    e.object = p;
    e.dispatch = lilt::dispatch;
    e.process = lilt::render<true>;
    e.replace = lilt::render<false>;
    e.set = lilt::set;
    e.get = lilt::get;
    for (int i = 0; i < 8; ++i) e.set(&e, i, static_cast<float>((lilt::warm[i] + 12) / 24));
    return &e;
}
