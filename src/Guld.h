#pragma once

// MASKINHALLEN – GULD: alltid-på-inspelning av utljudet.
// Skrivs från ljudtråden (bara stores, inga lås, inga allokeringar).
// Läses från GUI-tråden: vågform, bokmärken och utdrag till wav/MIDI.

#include <atomic>
#include <memory>
#include <mutex>
#include <cstring>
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

struct GuldTempo { uint64_t pos=0; double bpm=124; };

class GuldRecorder
{
public:
    static constexpr int kPeakBlock = 1024;
    static constexpr int kMaxEvents = 1 << 16;
    static constexpr int kMaxTempo=4096;

    // Anropas från prepareToPlay (får allokera).
    void prepare (double sampleRate, int minutes)
    {
        const std::lock_guard<std::mutex> storageGuard(storageMutex);
        sr = sampleRate;
        const uint64_t want = (uint64_t) (sampleRate * 60.0 * std::max (1, minutes));
        if (want != length || !data)
        {
            length = (want / kPeakBlock) * kPeakBlock;
            try { data.reset(new std::atomic<uint64_t>[length]{}); }
            catch (...) { length = (uint64_t) (sampleRate * 60.0 * 2) / kPeakBlock * kPeakBlock; data.reset(new std::atomic<uint64_t>[length]{}); }
            peaks.reset(new std::atomic<uint8_t>[length/kPeakBlock]{});
            events.reset(new AtomicEvent[kMaxEvents]{});
            written.store (0); eventCount.store (0);tempoCount.store(0);lastTempo=0;
            blockPeak = 0; blockFill = 0;
        }
    }

    void write (float l, float r)
    {
        if (length == 0) return;
        const uint64_t w = written.load (std::memory_order_relaxed);
        const size_t i=(size_t)(w%length);
        uint32_t a,b; std::memcpy(&a,&l,4);std::memcpy(&b,&r,4);
        data[i].store((uint64_t(a)<<32)|b,std::memory_order_relaxed);
        blockPeak = std::max (blockPeak, std::max (std::fabs (l), std::fabs (r)));
        if (++blockFill == kPeakBlock)
        {
            peaks[(size_t)((w/kPeakBlock)%(length/kPeakBlock))].store((uint8_t)std::min(255.0f,blockPeak*255.0f),std::memory_order_relaxed);
            blockPeak = 0; blockFill = 0;
        }
        written.store (w + 1, std::memory_order_release);
    }

    void logEvent (int lane, int note, float vel, int len16 = 1,int sampleOffset=0)
    {
        const uint64_t c = eventCount.load (std::memory_order_relaxed);
        auto& e = events[(size_t) (c % kMaxEvents)];
        e.seq.store(c*2+1);
        e.pos.store(written.load(std::memory_order_relaxed)+std::max(0,sampleOffset));
        e.bits.store(uint32_t(lane)|(uint32_t(std::clamp(note,0,127))<<8)|(uint32_t(std::clamp((int)(vel*127),1,127))<<16)|(uint32_t(std::clamp(len16,1,64))<<24));
        e.seq.store(c*2+2);
        eventCount.store (c + 1, std::memory_order_release);
    }

    void logTempo(double value)
    {
        if(!std::isfinite(value)||value<1||std::abs(value-lastTempo)<.001)return;
        lastTempo=value;auto c=tempoCount.load(std::memory_order_relaxed);auto& e=tempo[c%kMaxTempo];
        e.seq.store(c*2+1);e.pos.store(written.load(std::memory_order_relaxed));
        uint64_t bits=0;std::memcpy(&bits,&value,8);e.bits.store(bits);e.seq.store(c*2+2);tempoCount.store(c+1,std::memory_order_release);
    }
    std::vector<GuldTempo> tempoIn(uint64_t from,uint64_t to)const
    {
        auto n=tempoCount.load(std::memory_order_acquire);std::vector<GuldTempo> out{{from,bpm.load()}};
        for(uint64_t i=n>kMaxTempo?n-kMaxTempo:0;i<n;++i){
            const auto& e=tempo[i%kMaxTempo];if(e.seq.load()!=i*2+2)continue;
            auto p=e.pos.load();auto bits=e.bits.load();if(e.seq.load()!=i*2+2)continue;double value;std::memcpy(&value,&bits,8);
            if(p<=from)out[0].bpm=value;else if(p<to)out.push_back({p,value});
        }
        return out;
    }

    // ---- läsning (GUI-tråden)
    uint64_t totalWritten() const { return written.load (std::memory_order_acquire); }
    uint64_t capacity() const { return length; }
    double sampleRate() const { return sr; }
    uint64_t oldestAvailable() const { const auto w = totalWritten(); return w > length ? w - length : 0; }

    // topp (0..1) för blocket som innehåller absolut position pos
    float peakAt(uint64_t pos)const{
        const std::lock_guard<std::mutex> guard(storageMutex);
        return peakUnlocked(pos);
    }
    std::vector<float> peakEnvelope(uint64_t start,uint64_t extent,int width)const{
        const std::lock_guard<std::mutex> guard(storageMutex);
        std::vector<float> result((size_t)std::max(0,width),0.f);
        if(width<=0||extent==0)return result;
        for(int x=0;x<width;++x){
            uint64_t a=start+uint64_t(double(x)/width*extent),b=start+uint64_t(double(x+1)/width*extent);
            float peak=peakUnlocked(a);for(uint64_t p=a+kPeakBlock;p<b;p+=kPeakBlock)peak=std::max(peak,peakUnlocked(p));
            result[(size_t)x]=peak;
        }
        return result;
    }
private:
    float peakUnlocked (uint64_t pos) const
    {
        if (length == 0 || pos < oldestAvailable() || pos >= totalWritten()) return 0.0f;
        return peaks[(size_t)((pos/kPeakBlock)%(length/kPeakBlock))].load(std::memory_order_relaxed) / 255.0f;
    }

public:
    // kopiera absolut [from, to) till stereo-float. Returnerar antal kopierade.
    int64_t copyOut (uint64_t from, uint64_t to, std::vector<float>& left, std::vector<float>& right) const
    {
        const std::lock_guard<std::mutex> guard(storageMutex);
        from = std::max (from, oldestAvailable());
        to = std::min (to, totalWritten());
        if (to <= from) return 0;
        const auto n = (size_t) (to - from);
        left.resize (n); right.resize (n);
        for (size_t k = 0; k < n; ++k)
        {
            const uint64_t v=data[(from+k)%length].load(std::memory_order_relaxed);
            const uint32_t a=uint32_t(v>>32), b=uint32_t(v);
            std::memcpy(&left[k],&a,4); std::memcpy(&right[k],&b,4);
        }
        if(from<oldestAvailable()){left.clear();right.clear();return 0;}
        return (int64_t)n;
    }

    // händelser i [from, to)
    std::vector<GuldEvent> eventsIn (uint64_t from, uint64_t to) const
    {
        const std::lock_guard<std::mutex> guard(storageMutex);
        std::vector<GuldEvent> out;
        const uint64_t c = eventCount.load (std::memory_order_acquire);
        const uint64_t first = c > (uint64_t) kMaxEvents ? c - kMaxEvents : 0;
        for (uint64_t k = first; k < c; ++k)
        {
            const auto& e = events[(size_t) (k % kMaxEvents)];
            if(e.seq.load()!=k*2+2)continue;
            const auto pos=e.pos.load(); const auto bits=e.bits.load();
            if(e.seq.load()!=k*2+2)continue;
            if(pos>=from&&pos<to)out.push_back({pos,uint8_t(bits),uint8_t(bits>>8),uint8_t(bits>>16),uint8_t(bits>>24)});
        }
        return out;
    }

    std::atomic<double> bpm { 124.0 };
    std::atomic<double> ppqAtWrite { 0.0 };   // ungefärlig takt-position för senaste skrivningen

private:
    static int16_t toI16 (float v) { v = v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v); return (int16_t) std::lrint (v * 32767.0f); }
    struct AtomicEvent{std::atomic<uint64_t> seq{0},pos{0};std::atomic<uint32_t> bits{0};};
    std::unique_ptr<std::atomic<uint64_t>[]> data;
    std::unique_ptr<std::atomic<uint8_t>[]> peaks;
    std::unique_ptr<AtomicEvent[]> events;
    std::atomic<uint64_t>length{0};
    std::atomic<double>sr{48000.0};
    mutable std::mutex storageMutex;
    float blockPeak = 0; int blockFill = 0;
    std::atomic<uint64_t> written { 0 }, eventCount { 0 };
    struct TempoRecord{std::atomic<uint64_t>seq{0},pos{0},bits{0};};
    TempoRecord tempo[kMaxTempo]; std::atomic<uint64_t>tempoCount{0};double lastTempo=0;
};
} // namespace mh
