#pragma once

// MASKINHALLEN – GULD: alltid-på-inspelning av utljudet.
// Skrivs från ljudtråden (bara stores, inga lås, inga allokeringar).
// Läses från GUI-tråden: vågform, bokmärken och utdrag till wav/MIDI.

#include <atomic>
#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace mh
{
struct GuldEvent
{
    uint64_t pos = 0;   // absolut sampelposition
    uint8_t lane = 0, note = 0, vel = 0, len16 = 1;
};

class GuldRecorder
{
public:
    static constexpr int kPeakBlock = 1024;
    static constexpr int kMaxEvents = 1 << 16;

    // Anropas från prepareToPlay (får allokera).
    void prepare (double sampleRate, int minutes)
    {
        sr = sampleRate;
        const uint64_t want = (uint64_t) (sampleRate * 60.0 * std::max (1, minutes));
        if (want != length || data.empty())
        {
            length = (want / kPeakBlock) * kPeakBlock;
            try { data.assign ((size_t) length * 2, 0); }
            catch (...) { length = (uint64_t) (sampleRate * 60.0 * 2) / kPeakBlock * kPeakBlock; data.assign ((size_t) length * 2, 0); }
            peaks.assign ((size_t) (length / kPeakBlock), 0);
            events.assign (kMaxEvents, GuldEvent {});
            written.store (0); eventCount.store (0);
            blockPeak = 0; blockFill = 0;
        }
    }

    void write (float l, float r)
    {
        if (length == 0) return;
        const uint64_t w = written.load (std::memory_order_relaxed);
        const size_t i = (size_t) (w % length) * 2;
        data[i] = toI16 (l); data[i + 1] = toI16 (r);
        blockPeak = std::max (blockPeak, std::max (std::fabs (l), std::fabs (r)));
        if (++blockFill == kPeakBlock)
        {
            peaks[(size_t) ((w / kPeakBlock) % (length / kPeakBlock))] = (uint8_t) std::min (255.0f, blockPeak * 255.0f);
            blockPeak = 0; blockFill = 0;
        }
        written.store (w + 1, std::memory_order_release);
    }

    void logEvent (int lane, int note, float vel, int len16 = 1)
    {
        const uint64_t c = eventCount.load (std::memory_order_relaxed);
        auto& e = events[(size_t) (c % kMaxEvents)];
        e.pos = written.load (std::memory_order_relaxed);
        e.lane = (uint8_t) lane; e.note = (uint8_t) std::clamp (note, 0, 127);
        e.vel = (uint8_t) std::clamp ((int) (vel * 127.0f), 1, 127); e.len16 = (uint8_t) std::clamp (len16, 1, 64);
        eventCount.store (c + 1, std::memory_order_release);
    }

    // ---- läsning (GUI-tråden)
    uint64_t totalWritten() const { return written.load (std::memory_order_acquire); }
    uint64_t capacity() const { return length; }
    double sampleRate() const { return sr; }
    uint64_t oldestAvailable() const { const auto w = totalWritten(); return w > length ? w - length : 0; }

    // topp (0..1) för blocket som innehåller absolut position pos
    float peakAt (uint64_t pos) const
    {
        if (length == 0 || pos < oldestAvailable() || pos >= totalWritten()) return 0.0f;
        return peaks[(size_t) ((pos / kPeakBlock) % (length / kPeakBlock))] / 255.0f;
    }

    // kopiera absolut [from, to) till stereo-float. Returnerar antal kopierade.
    int64_t copyOut (uint64_t from, uint64_t to, std::vector<float>& left, std::vector<float>& right) const
    {
        from = std::max (from, oldestAvailable());
        to = std::min (to, totalWritten());
        if (to <= from) return 0;
        const auto n = (size_t) (to - from);
        left.resize (n); right.resize (n);
        for (size_t k = 0; k < n; ++k)
        {
            const size_t i = (size_t) ((from + k) % length) * 2;
            left[k] = data[i] / 32767.0f; right[k] = data[i + 1] / 32767.0f;
        }
        return (int64_t) n;
    }

    // händelser i [from, to)
    std::vector<GuldEvent> eventsIn (uint64_t from, uint64_t to) const
    {
        std::vector<GuldEvent> out;
        const uint64_t c = eventCount.load (std::memory_order_acquire);
        const uint64_t first = c > (uint64_t) kMaxEvents ? c - kMaxEvents : 0;
        for (uint64_t k = first; k < c; ++k)
        {
            const auto& e = events[(size_t) (k % kMaxEvents)];
            if (e.pos >= from && e.pos < to) out.push_back (e);
        }
        return out;
    }

    std::atomic<double> bpm { 124.0 };
    std::atomic<double> ppqAtWrite { 0.0 };   // ungefärlig takt-position för senaste skrivningen

private:
    static int16_t toI16 (float v) { v = v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v); return (int16_t) std::lrint (v * 32767.0f); }
    std::vector<int16_t> data;
    std::vector<uint8_t> peaks;
    std::vector<GuldEvent> events;
    uint64_t length = 0;
    double sr = 48000.0;
    float blockPeak = 0; int blockFill = 0;
    std::atomic<uint64_t> written { 0 }, eventCount { 0 };
};
} // namespace mh
