#pragma once

// What the native engine tests share: CHECK and NEAR, block buffers, a thread count and test WAV files.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include <dirent.h>

#include "Check.h"

// IN input and OUT output channels of `block` frames, zeroed, and the pointer arrays process() takes
template <int IN, int OUT = IN>
struct Buffers {
    std::vector<float> in[IN], out[OUT];
    const float* ip[IN];
    float* op[OUT];

    explicit Buffers(int block) {
        for (int c = 0; c < IN; c++) in[c].assign(size_t(block), 0.0f), ip[c] = in[c].data();
        for (int c = 0; c < OUT; c++) out[c].assign(size_t(block), 0.0f), op[c] = out[c].data();
    }
};

// the process's threads, for checking an engine joins its own (Linux; 0 elsewhere)
inline int threadCount() {
    int n = 0;
    if (DIR* d = opendir("/proc/self/task")) {
        while (dirent* e = readdir(d))
            if (e->d_name[0] != '.') n++;
        closedir(d);
    }
    return n;
}

// RMS of v from sample `from`
inline double rms(const std::vector<float>& v, size_t from = 0) {
    double a = 0.0;
    for (size_t i = from; i < v.size(); i++) a += double(v[i]) * v[i];
    return v.size() > from ? std::sqrt(a / double(v.size() - from)) : 0.0;
}

inline void put16(FILE* f, uint16_t v) { std::fwrite(&v, 2, 1, f); }
inline void put32(FILE* f, uint32_t v) { std::fwrite(&v, 4, 1, f); }

// A WAV file of `frames` frames, value(i, c) each sample: PCM (tag 1) at 16 or 24 bits, or float (tag 3).
// A LIST chunk of odd size, padded, comes before the data, as some writers put one.
template <typename F>
void writeWav(const std::string& path, int frames, int rate, int chans, int bits, int tag, F value) {
    FILE* f = std::fopen(path.c_str(), "wb");
    int bpf = chans * bits / 8;
    std::fwrite("RIFF", 1, 4, f);
    put32(f, uint32_t(4 + 24 + 12 + 8 + frames * bpf));
    std::fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16);
    put16(f, uint16_t(tag));
    put16(f, uint16_t(chans));
    put32(f, uint32_t(rate));
    put32(f, uint32_t(rate * bpf));
    put16(f, uint16_t(bpf));
    put16(f, uint16_t(bits));
    std::fwrite("LIST", 1, 4, f);
    put32(f, 3);
    std::fwrite("abc\0", 1, 4, f);
    std::fwrite("data", 1, 4, f);
    put32(f, uint32_t(frames * bpf));
    for (int i = 0; i < frames; i++)
        for (int c = 0; c < chans; c++) {
            float v = value(i, c);
            if (tag == 3) {
                std::fwrite(&v, 4, 1, f);
            } else if (bits == 16) {
                put16(f, uint16_t(int16_t(std::lround(v * 32767.0f))));
            } else {
                int32_t s = int32_t(std::lround(v * 8388607.0f));
                std::fwrite(&s, 3, 1, f);
            }
        }
    std::fclose(f);
}

// mono 16-bit at `rate`, value(i) each frame
template <typename F>
void writeMonoWav(const std::string& path, int frames, F value, int rate = 48000) {
    writeWav(path, frames, rate, 1, 16, 1, [&](int i, int) { return value(i); });
}
