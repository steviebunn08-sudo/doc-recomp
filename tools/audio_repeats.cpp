// Stop 42 (ours, written by Claude, an AI): finds sound that repeats earlier sound in a PS2TK_AUDIO_DUMP file.
// Build: cl /O2 /EHsc tools\audio_repeats.cpp   Run: audio_repeats.exe <dump.raw> [near-threshold, default 0.97]
// A movie's AutoDMA loop replaying stale data shows as EXACT runs at a lag of 0.256 s (48 KB).
// Finds stretches of a raw 48 kHz s16 stereo dump that repeat earlier sound.
// 1) exact: 64-frame windows hashed at every position; runs of equal lag >= 20 ms are reported.
// 2) near: mono at 3 kHz, 150 ms windows every 50 ms, best normalised correlation at lags 60 ms..4 s.
#include <cstdio>
#include <cstdint>
#include <cmath>
#include <vector>
#include <unordered_map>
#include <cstdlib>
int main(int argc, char **argv)
{
    if (argc < 2) return 1;
    FILE *f = std::fopen(argv[1], "rb");
    if (!f) return 2;
    std::vector<int16_t> s;
    { int16_t buf[8192]; size_t n; while ((n = std::fread(buf, 2, 8192, f)) > 0) s.insert(s.end(), buf, buf + n); }
    std::fclose(f);
    size_t frames = s.size() / 2;
    double thr = argc > 2 ? std::atof(argv[2]) : 0.97;
    std::printf("%zu frames (%.1f s)\n", frames, frames / 48000.0);
    // exact
    const size_t W = 64;
    std::vector<uint64_t> h(frames, 0);
    for (size_t i = 0; i + W <= frames; ++i)
    {
        uint64_t x = 1469598103934665603ull; bool loud = false;
        for (size_t k = 0; k < W; ++k) { uint32_t v = (uint16_t)s[(i + k) * 2] | ((uint32_t)(uint16_t)s[(i + k) * 2 + 1] << 16); x = (x ^ v) * 1099511628211ull; if (std::abs(s[(i+k)*2]) > 300) loud = true; }
        h[i] = loud ? x : 0;
    }
    std::unordered_map<uint64_t, size_t> last; last.reserve(frames);
    long long runLag = -1; size_t runStart = 0, runLen = 0; int reported = 0;
    auto flush = [&]() { if (runLen >= 960 && reported < 200) { std::printf("EXACT at %.3f s: %.3f s long, copy of %.3f s earlier\n", runStart / 48000.0, (runLen + W) / 48000.0, runLag / 48000.0); ++reported; } };
    for (size_t i = 0; i + W <= frames; ++i)
    {
        long long lag = -1;
        if (h[i]) { auto it = last.find(h[i]); if (it != last.end() && i - it->second >= 2400) lag = (long long)(i - it->second); last[h[i]] = i; }
        if (lag >= 0 && lag == runLag && runStart + runLen == i) { ++runLen; continue; }
        flush();
        runLag = lag; runStart = i; runLen = lag >= 0 ? 1 : 0;
    }
    flush();
    std::printf("exact runs reported: %d\n", reported);
    // near
    std::vector<float> m(frames / 16);
    for (size_t i = 0; i < m.size(); ++i) { double a = 0; for (int k = 0; k < 16; ++k) a += s[(i * 16 + k) * 2] + s[(i * 16 + k) * 2 + 1]; m[i] = (float)(a / 32.0); }
    const size_t L = 450, hop = 150, minLag = 180, maxLag = 12000;
    double prevT = -10;
    for (size_t t = maxLag; t + L <= m.size(); t += hop)
    {
        double e0 = 1; for (size_t i = 0; i < L; ++i) e0 += m[t + i] * (double)m[t + i];
        if (e0 / L < 200.0 * 200.0) continue; // quiet
        double best = -1; size_t bl = 0;
        for (size_t lag = minLag; lag <= maxLag; ++lag)
        {
            double d = 0, e1 = 1; const float *a = &m[t], *b = &m[t - lag];
            for (size_t i = 0; i < L; ++i) { d += a[i] * (double)b[i]; e1 += b[i] * (double)b[i]; }
            double c = d / std::sqrt(e0 * e1);
            if (c > best) { best = c; bl = lag; }
        }
        if (best >= thr) { double ts = t / 3000.0; std::printf("NEAR at %.2f s: corr %.3f with %.3f s earlier%s\n", ts, best, bl / 3000.0, ts - prevT < 0.11 ? " (cont)" : ""); prevT = ts; }
    }
    return 0;
}
