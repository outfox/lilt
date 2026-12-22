#pragma once
#include <cstdint>
#include <cstddef>

// The parts of the VST 2.4 binary interface that Lilt and its test host use on Windows x64.
namespace vst {
struct Effect;
using Callback = intptr_t (*)(Effect*, int, int, intptr_t, void*, float);
using Render = void (*)(Effect*, float**, float**, int);
using Entry = Effect* (*)(Callback);
struct Rect { short top, left, bottom, right; };
struct Effect {
    int magic = 0x56737450;
    Callback dispatch;
    Render process;
    void (*set)(Effect*, int, float);
    float (*get)(Effect*, int);
    int programs = 1, parameters = 8, inputs = 2, outputs = 2;
    // 1 = has an editor, 16 = supports processReplacing. 32 is unset, so hosts save state as parameter values.
    int flags = 1 | 16;
    intptr_t reserved[2]{};
    int delay{}, quality[2]{};
    float ratio = 1;
    void* object{};
    void* user{};
    int id = 0x4c6c7437, version = 100;
    Render replace;
    void (*replaceDouble)(Effect*, double**, double**, int){};
    char future[56]{};
};
static_assert(sizeof(Effect) == 192 && offsetof(Effect, replace) == 120);
enum Op {
    open = 0, close = 1, programName = 5, label = 6, display = 7, name = 8,
    sampleRate = 10, blockSize = 11, mains = 12, editRect = 13, editOpen = 14,
    editClose = 15, editIdle = 19, setChunk = 24, canAutomate = 26, indexedName = 29,
    category = 35, effectName = 45, vendor = 47, product = 48, version = 49,
    apiVersion = 58, start = 71, stop = 72
};
enum Host { automate = 0, hostVersion = 1, beginEdit = 43, endEdit = 44 };
} // namespace vst
