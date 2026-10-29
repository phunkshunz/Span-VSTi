#pragma once

// MASKINHALLEN – SLINGAN: VENTIL skickar ljud till SPÅN.
// Delad ringbuffert i en minnesmappad fil i Application Support, så att två
// olika plugins (två olika binärer) i samma Bitwig kan dela ljud.
// Skrivaren (VENTIL) skriver i ljudtråden utan lås. Läsaren (SPÅN) läser i en
// bakgrundstråd. En trasig kant ibland gör inget: det blir bara spån.

#include <juce_core/juce_core.h>
#include <atomic>
#include <cstring>

namespace mh
{
class Slingan
{
public:
    static constexpr int kChannels = 4;
    static constexpr int kRate = 48000;           // lagras alltid i 48 kHz
    static constexpr int kSeconds = 20;
    static constexpr int kFrames = kRate * kSeconds;
    static constexpr uint32_t kMagic = 0x534c4e47; // "SLNG"

    struct Header
    {
        uint32_t magic;
        uint32_t version;
        std::atomic<uint64_t> writePos;   // antal skrivna ramar totalt
        std::atomic<int64_t> heartbeatMs; // senaste skrivning (millisekunder)
        char pad[64 - 24];
    };

    static juce::File folder()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
           #if JUCE_MAC
            .getChildFile ("Application Support")
           #endif
            .getChildFile ("Phunkshunz").getChildFile ("Slingan");
    }
    static juce::File file() { return folder().getChildFile ("slingan.ring"); }
    static juce::File fallbackFile (int channel) { return folder().getChildFile ("VENTIL-kanal-" + juce::String (channel + 1) + ".wav"); }

    static constexpr size_t channelBytes() { return sizeof (Header) + (size_t) kFrames * 2 * sizeof (float); }
    static constexpr size_t totalBytes() { return channelBytes() * kChannels; }

    // Öppna (skapar filen om den saknas). Inte i ljudtråden.
    bool open()
    {
        if (map != nullptr) return true;
        const auto f = file();
        f.getParentDirectory().createDirectory();
        if (! f.existsAsFile() || f.getSize() != (juce::int64) totalBytes())
        {
            juce::FileOutputStream out (f);
            if (! out.openedOk()) return false;
            out.setPosition (0); out.truncate();
            juce::HeapBlock<char> zeros (1 << 16, true);
            size_t left = totalBytes();
            while (left > 0) { const size_t n = std::min<size_t> (left, 1 << 16); out.write (zeros, n); left -= n; }
            out.flush();
        }
        map = std::make_unique<juce::MemoryMappedFile> (f, juce::MemoryMappedFile::readWrite, false);
        if (map->getData() == nullptr || map->getSize() < totalBytes()) { map.reset(); return false; }
        for (int c = 0; c < kChannels; ++c)
        {
            auto* h = header (c);
            if (h->magic != kMagic) { h->magic = kMagic; h->version = 1; h->writePos.store (0); h->heartbeatMs.store (0); }
        }
        return true;
    }

    bool isOpen() const { return map != nullptr; }

    // ---- skrivare (ljudtråden). Omsampling till 48 kHz görs av anroparen via writeResampled.
    void beginWrite (int channel, double hostRate)
    {
        ch = juce::jlimit (0, kChannels - 1, channel);
        step = (double) kRate / std::max (8000.0, hostRate);
    }
    void writeResampled (float l, float r)
    {
        if (map == nullptr) return;
        acc += step;
        while (acc >= 1.0)
        {
            acc -= 1.0;
            auto* h = header (ch);
            const uint64_t w = h->writePos.load (std::memory_order_relaxed);
            float* d = data (ch) + (size_t) (w % kFrames) * 2;
            d[0] = l; d[1] = r;
            h->writePos.store (w + 1, std::memory_order_release);
        }
    }
    void heartbeat() { if (map != nullptr) header (ch)->heartbeatMs.store ((int64_t) juce::Time::currentTimeMillis(), std::memory_order_relaxed); }

    // ---- läsare (bakgrundstråd). Kopierar de senaste `seconds` sekunderna (48 kHz).
    bool isAlive (int channel) const
    {
        if (map == nullptr) return false;
        const auto hb = header (channel)->heartbeatMs.load();
        return hb > 0 && juce::Time::currentTimeMillis() - hb < 3000;
    }
    int readLatest (int channel, float seconds, std::vector<float>& left, std::vector<float>& right) const
    {
        if (map == nullptr) return 0;
        channel = juce::jlimit (0, kChannels - 1, channel);
        const auto* h = header (channel);
        const uint64_t w = h->writePos.load (std::memory_order_acquire);
        const uint64_t n = std::min<uint64_t> ((uint64_t) (seconds * kRate), std::min<uint64_t> (w, (uint64_t) kFrames - kRate));
        left.resize ((size_t) n); right.resize ((size_t) n);
        const float* d = data (channel);
        for (uint64_t k = 0; k < n; ++k)
        {
            const size_t i = (size_t) ((w - n + k) % kFrames) * 2;
            left[(size_t) k] = d[i]; right[(size_t) k] = d[i + 1];
        }
        return (int) n;
    }

private:
    Header* header (int c) const { return reinterpret_cast<Header*> (static_cast<char*> (map->getData()) + channelBytes() * (size_t) c); }
    float* data (int c) const { return reinterpret_cast<float*> (static_cast<char*> (map->getData()) + channelBytes() * (size_t) c + sizeof (Header)); }

    std::unique_ptr<juce::MemoryMappedFile> map;
    int ch = 0;
    double step = 1.0, acc = 0.0;
};
} // namespace mh
