#include "vst.h"
#include "eq.h"
#include <windows.h>
#include <bit>
#include <chrono>
#include <complex>
#include <cstdio>
#include <fstream>
#include <thread>
#include <vector>

using namespace lilt;
constexpr int block = 128;
int notifications = 0;
void check(bool pass, const char* message) {
    if (!pass) {
        std::fprintf(stderr, "FAILED: %s\n", message);
        std::exit(1);
    }
}

intptr_t host(vst::Effect*, int op, int, intptr_t, void*, float) {
    if (op == vst::hostVersion) return 2400;
    if (op == vst::automate) ++notifications;
    if (op == 16) return 48000;
    if (op == 17) return block;
    if (op == 22) return 2;
    return 0;
}

struct Host {
    HMODULE library{};
    vst::Effect* e{};
    Host(const wchar_t* path) {
        library = LoadLibraryW(path);
        check(library, "LoadLibrary");
        auto main = std::bit_cast<vst::Entry>(GetProcAddress(library, "VSTPluginMain"));
        check(main, "VSTPluginMain");
        e = main(host);
        check(e && e->magic == 0x56737450 && e->replace, "effect ABI");
        call(vst::open);
        check(e->inputs >= 2 && e->outputs == 2, "stereo");
    }
    intptr_t call(int op, intptr_t value = 0, void* data = nullptr, float opt = 0) {
        return e->dispatch(e, op, 0, value, data, opt);
    }
    void prepare(int rate) {
        call(vst::sampleRate, 0, nullptr, float(rate));
        call(vst::blockSize, block);
    }
    void start() { call(vst::mains, 1); call(vst::start); }
    void stop() { call(vst::stop); call(vst::mains, 0); }
    void apply(Levels levels) {
        for (int i = 0; i < 8; ++i) e->set(e, i, float((levels[i] + 12) / 24));
    }
    void verify(Levels levels) {
        for (int i = 0; i < 8; ++i)
            check(std::abs(24 * e->get(e, i) - 12 - levels[i]) < 1e-5, "parameter readback");
    }
    ~Host() {
        call(vst::close);
        FreeLibrary(library);
    }
};

void screenshot(HWND child, int width, int height) {
    BITMAPINFO info{};
    auto& h = info.bmiHeader;
    h.biSize = sizeof(h);
    h.biWidth = width;
    h.biHeight = height;
    h.biPlanes = 1;
    h.biBitCount = 32;
    h.biSizeImage = width * height * 4;
    HDC dc = CreateCompatibleDC(nullptr);
    void* bits{};
    auto dib = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    check(dib, "DIB");
    auto old = SelectObject(dc, dib);
    SendMessage(child, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(dc), PRF_CLIENT);
    GdiFlush();
    BITMAPFILEHEADER header{};
    header.bfType = 0x4d42;
    header.bfOffBits = sizeof(header) + sizeof(h);
    header.bfSize = header.bfOffBits + h.biSizeImage;
    std::ofstream file("Lilt.bmp", std::ios::binary);
    file.write(reinterpret_cast<char*>(&header), sizeof(header));
    file.write(reinterpret_cast<char*>(&h), sizeof(h));
    file.write(static_cast<char*>(bits), h.biSizeImage);
    check(file.good(), "save editor preview");
    SelectObject(dc, old);
    DeleteObject(dib);
    DeleteDC(dc);
}

void testEditor(Host& h) {
    auto parent = CreateWindowW(L"STATIC", L"Host", WS_POPUP, 0, 0, 2000, 1500, nullptr, nullptr, nullptr, nullptr);
    check(parent, "parent");
    vst::Rect* rect{};
    check(h.call(vst::editRect, 0, &rect) && rect, "editor dimensions");
    check(h.call(vst::editOpen, 0, parent), "editor open");
    auto child = GetWindow(parent, GW_CHILD);
    check(child, "child created");
    h.call(vst::editIdle);
    screenshot(child, rect->right, rect->bottom);
    auto point = [=](int x, int y) { return MAKELPARAM(x * rect->right / 800, y * rect->bottom / 470); };
    auto click = [&](int x, int y) {
        SendMessage(child, WM_LBUTTONDOWN, MK_LBUTTON, point(x,y));
        SendMessage(child, WM_LBUTTONUP, 0, point(x,y));
    };
    click(628, 36);
    h.verify(original);
    click(724, 36);
    Levels flat{};
    flat[preamp] = warm[preamp];
    h.verify(flat);
    click(532, 36);
    h.verify(warm);
    check(notifications >= 14, "host automation");
    click(98, 250);
    SendMessage(child, WM_KEYDOWN, VK_UP, 0);
    check(std::abs(h.e->get(h.e, 0) * 24 - 12.25) < 1e-4, "keyboard step");
    SendMessage(child, WM_LBUTTONDBLCLK, 0, point(98, 250));
    check(h.e->get(h.e, 0) == .5, "double-click reset");
    h.call(vst::editClose);
    check(!IsWindow(child), "editor closed");
    check(h.call(vst::editOpen, 0, parent), "editor reopen");
    DestroyWindow(parent);
    h.call(vst::editClose);
}

std::vector<float> impulse(Host& h, int rate, Levels levels) {
    h.prepare(rate);
    h.apply(levels);
    h.start();
    std::vector<float> left(rate/4), right(left.size());
    left[0] = 1;
    for (int n = 0; n < int(left.size()); n += 113) {
        float* audio[]{left.data()+n, right.data()+n};
        h.e->replace(h.e, audio, audio, std::min(113, int(left.size())-n));
    }
    h.stop();
    for (size_t i = 0; i < left.size(); ++i)
        check(std::isfinite(left[i]) && right[i] == 0, "finite, independent stereo");
    return left;
}

double measured(const std::vector<float>& audio, int rate, double freq) {
    auto z = std::polar(1., -2 * std::numbers::pi * freq / rate);
    std::complex<double> sum{};
    for (auto i = audio.rbegin(); i != audio.rend(); ++i) sum = sum*z + double(*i);
    return 20 * std::log10(std::abs(sum));
}

void testAudio(Host& h) {
    check(h.e->parameters == 8 && h.e->delay == 0, "parameters and latency");
    h.verify(warm);
    for (int rate : {32000, 44100, 48000, 96000, 192000, 384000}) {
        auto flat = impulse(h, rate, {});
        check(flat[0] == 1 && std::all_of(flat.begin()+1, flat.end(), [](float x){ return x == 0; }), "flat unity");
        auto audio = impulse(h, rate, warm);
        check(std::abs(measured(audio, rate, 20) + 1.27) < .02, "sub bass");
        check(std::abs(measured(audio, rate, 1000) + 9.1) < .2, "mids");
        check(measured(audio, rate, 10000) < -14.5, "treble rolloff");
        double last = 0;
        for (double f = 10; f < rate/2; f *= 1.1) {
            double gain = measured(audio, rate, f);
            check(gain <= last + .00001, "monotone response");
            last = gain;
        }
    }
    auto ref = impulse(h, 48000, original);
    auto audio = impulse(h, 48000, warm);
    for (double f : {20, 40, 100, 250, 630, 1000, 1600, 4000, 8000, 10000, 16000, 20000})
        std::printf("%5.0f Hz  Original %6.2f dB  Warm %6.2f dB\n", f, measured(ref,48000,f), measured(audio,48000,f));

    h.apply({});
    h.start();
    float left[block]{}, right[block]{};
    float* samples[]{left, right};
    auto constant = [&] {
        std::fill_n(left, block, 1.f);
        h.e->replace(h.e, samples, samples, block);
    };
    constant();
    h.e->set(h.e, preamp, 0);
    constant();
    check(left[0] > .99 && left[block-1] < .95, "gain ramp");
    for (int i = 0; i < 6; ++i) constant();
    check(std::abs(left[block-1] - .25118864) < 1e-5, "preamp");
    h.stop();
    h.apply(warm);
}

void benchmark(Host& h, const wchar_t* state) {
    h.prepare(48000);
    if (state) {
        std::ifstream file(state, std::ios::binary);
        std::vector<char> data(std::istreambuf_iterator<char>{file}, {});
        check(!data.empty() && (h.e->flags & 32), "VST state file");
        h.call(vst::setChunk, data.size(), data.data());
    }
    h.start();
    float left[block]{}, right[block]{}, silence[block]{}, l[block]{}, r[block]{};
    float* in[]{left,right,silence,silence};
    float* out[]{l,r};
    check(h.e->inputs <= 4, "input count");
    for (int i = 0; i < block; ++i) left[i] = right[i] = .25f * std::sin(i*.1f);
    auto run = [&] { h.e->replace(h.e, in, out, block); };
    for (int j = 0; j < 1000; ++j) run();
    std::array<double, 5> seconds{};
    for (double& elapsed : seconds) {
        auto begin = std::chrono::steady_clock::now();
        for (int j = 0; j < 7500; ++j) run();
        elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        check(std::abs(l[12]) > .00001 && std::isfinite(r[23]), "benchmark output");
    }
    std::sort(seconds.begin(), seconds.end());
    std::printf("Median for 20 s stereo, 48 kHz, 128 frames: %.2f ms (%.3f%% core), latency %d samples\n",
        seconds[2]*1000, seconds[2]*5, h.e->delay);
    h.stop();
}

void contend(Host& h, const wchar_t* state) {
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION info[256]{};
    DWORD length = sizeof(info);
    check(GetLogicalProcessorInformation(info, &length), "CPU topology");
    for (size_t i = 0; i < length/sizeof(info[0]); ++i) {
        const auto mask = info[i].ProcessorMask;
        if (info[i].Relationship != RelationProcessorCore || std::popcount(mask) != 2) continue;
        const auto sibling = mask & (mask - 1);
        auto prior = SetThreadAffinityMask(GetCurrentThread(), mask ^ sibling);
        check(prior, "benchmark thread affinity");
        std::jthread load([sibling](std::stop_token stop) {
            check(SetThreadAffinityMask(GetCurrentThread(), sibling), "load thread affinity");
            volatile double result{};
            while (!stop.stop_requested()) {
                double x = 1;
                for (int j = 0; j < 1024; ++j) x = std::sqrt(x + 1);
                result = x;
            }
        });
        std::printf("With a busy SMT sibling: ");
        benchmark(h, state);
        load.request_stop();
        SetThreadAffinityMask(GetCurrentThread(), prior);
        return;
    }
    check(false, "load experiment needs SMT");
}

int wmain(int argc, wchar_t** argv) {
    bool load = argc > 2 && !wcscmp(argv[argc-1], L"--load");
    if (load) --argc;
    check(argc == 2 || argc == 3, "usage: check_eq plugin.dll [reference-chunk] [--load]");
    Host h(argv[1]);
    if (argc == 2) {
        testAudio(h);
        testEditor(h);
    }
    auto* state = argc == 3 ? argv[2] : nullptr;
    benchmark(h, state);
    if (load) contend(h, state);
}
