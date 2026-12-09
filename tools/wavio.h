#pragma once
#include <cstdio>
#include <cstring>
#include <vector>
#include <cstdint>
static bool readWav(const char* path, std::vector<float>& L, std::vector<float>& R, int& sr) {
    FILE* f = fopen(path, "rb"); if (!f) return false; char id[4]; uint32_t sz; fread(id, 1, 4, f); fread(&sz, 4, 1, f); fread(id, 1, 4, f);
    int ch = 2, bits = 16, fmt = 1; while (fread(id, 1, 4, f) == 4) { fread(&sz, 4, 1, f);
        if (!memcmp(id, "fmt ", 4)) { uint16_t a, c; uint32_t s, br; uint16_t ba, b; fread(&a, 2, 1, f); fread(&c, 2, 1, f); fread(&s, 4, 1, f); fread(&br, 4, 1, f); fread(&ba, 2, 1, f); fread(&b, 2, 1, f); fmt = a; ch = c; sr = s; bits = b; fseek(f, sz - 16, SEEK_CUR); }
        else if (!memcmp(id, "data", 4)) { size_t n = sz / (bits / 8) / ch; L.resize(n); R.resize(n); for (size_t i = 0; i < n; i++) for (int c = 0; c < ch; c++) { float v = 0; if (bits == 16) { int16_t s; fread(&s, 2, 1, f); v = s / 32768.f; } else if (bits == 24) { uint8_t b3[3]; fread(b3, 1, 3, f); int32_t s = (b3[0] << 8 | b3[1] << 16 | b3[2] << 24) >> 8; v = s / 8388608.f; } else if (bits == 32 && fmt == 3) fread(&v, 4, 1, f); if (c == 0) L[i] = v; else if (c == 1) R[i] = v; } if (ch == 1) R = L; break; }
        else fseek(f, sz, SEEK_CUR); }
    fclose(f); return true; }
static void writeWav(const char* path, const std::vector<float>& L, const std::vector<float>& R, int sr) {
    FILE* f = fopen(path, "wb"); uint32_t n = L.size(), data = n * 4, sz = 36 + data; uint16_t a = 1, c = 2, ba = 4, b = 16; uint32_t s = sr, br = sr * 4, fs = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&sz, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fs, 4, 1, f); fwrite(&a, 2, 1, f); fwrite(&c, 2, 1, f); fwrite(&s, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&b, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
    for (uint32_t i = 0; i < n; i++) { int16_t l = int16_t(wise::clampf(L[i], -1, 1) * 32767), r = int16_t(wise::clampf(R[i], -1, 1) * 32767); fwrite(&l, 2, 1, f); fwrite(&r, 2, 1, f); } fclose(f); }
