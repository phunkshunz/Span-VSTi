#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace mu;

MasugnProcessor::MasugnProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MASUGN", createLayout())
{
    midiEvents.reserve (1024);
}

MasugnProcessor::~MasugnProcessor()
{
    alive.reset();
    loader.removeAllJobs (true, 4000);
}

bool MasugnProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == out;
}

void MasugnProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

static float pv (const juce::AudioProcessorValueTreeState& s, const juce::String& id) { return s.getRawParameterValue (id)->load(); }

Patch MasugnProcessor::readPatch() const
{
    Patch p;
    p.source = (int) pv (apvts, "kalla");
    p.frys = pv (apvts, "frys") > 0.5f;
    p.klav = pv (apvts, "klav") > 0.5f;
    p.omsmalt = pv (apvts, "omsmalt");
    p.skanna = pv (apvts, "skanna");
    p.tathet = pv (apvts, "tathet");
    p.storlekMs = pv (apvts, "storlek");
    p.position = pv (apvts, "position");
    p.jitter = pv (apvts, "jitter");
    p.tonhojd = pv (apvts, "tonhojd");
    p.spridning = pv (apvts, "spridning");
    p.skala = (int) pv (apvts, "skala");
    p.baklanges = pv (apvts, "baklanges");
    p.stereo = pv (apvts, "stereo");
    p.form = (int) pv (apvts, "form");
    p.moln = pv (apvts, "moln");
    for (int f = 0; f < kForms; ++f)
    {
        auto& fp = p.forms[(size_t) f];
        fp.on = pv (apvts, fid (f, "on")) > 0.5f;
        fp.steps = (int) std::lround (pv (apvts, fid (f, "steg")));
        fp.hits = std::min (fp.steps, (int) std::lround (pv (apvts, fid (f, "slag"))));
        fp.rot = (int) std::lround (pv (apvts, fid (f, "vrid")));
        fp.rate = (int) pv (apvts, fid (f, "takt"));
        fp.back = (int) pv (apvts, fid (f, "bak"));
        fp.langd = pv (apvts, fid (f, "langd"));
        fp.ton = pv (apvts, fid (f, "ton"));
        fp.korn = (int) std::lround (pv (apvts, fid (f, "korn")));
        fp.bakl = pv (apvts, fid (f, "bakl"));
        fp.niva = pv (apvts, fid (f, "niva"));
    }
    p.ettanBars = ettanBars ((int) pv (apvts, "ettan"));
    p.dejavu = pv (apvts, "dejavu");
    p.kaos = pv (apvts, "kaos");
    p.glod = pv (apvts, "glod");
    p.filter = pv (apvts, "filter");
    p.rymd = pv (apvts, "rymd");
    p.mix = pv (apvts, "mix");
    p.outGain = juce::Decibels::decibelsToGain (pv (apvts, "ut"));
    return p;
}

void MasugnProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0) return;
    const int inCh = getTotalNumInputChannels();
    for (int c = inCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);

    double bpm = 120.0, ppq = freePpq; bool playing = true, host = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            host = true;
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying();
            if (playing) if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    if (! host) playing = true;
    bpm = juce::jlimit (20.0, 400.0, bpm);
    playingLive.store (playing);

    midiEvents.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (midiEvents.size() >= midiEvents.capacity()) break;
        if (m.isNoteOn()) midiEvents.push_back ({ meta.samplePosition, m.getNoteNumber(), m.getFloatVelocity(), true });
        else if (m.isNoteOff()) midiEvents.push_back ({ meta.samplePosition, m.getNoteNumber(), 0.0f, false });
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            for (int k = 0; k < 128 && midiEvents.size() < midiEvents.capacity(); ++k) midiEvents.push_back ({ meta.samplePosition, k, 0.0f, false });
    }

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : L;
    if (R == L)
    {
        float tmp[1024];
        for (int s = 0; s < n; s += 1024)
        {
            const int m = std::min (1024, n - s);
            std::copy (L + s, L + s + m, tmp);
            engine.process (readPatch(), bpm, ppq + s * bpm / 60.0 / getSampleRate(), playing, L + s, tmp, m,
                            s == 0 ? midiEvents.data() : nullptr, s == 0 ? (int) midiEvents.size() : 0);
            for (int i = 0; i < m; ++i) L[s + i] = 0.5f * (L[s + i] + tmp[i]);
        }
    }
    else engine.process (readPatch(), bpm, ppq, playing, L, R, n, midiEvents.data(), (int) midiEvents.size());
    midi.clear();
    freePpq = ppq + n * bpm / 60.0 / getSampleRate();
}

void MasugnProcessor::loadFile (const juce::File& f)
{
    if (! f.existsAsFile()) return;
    fileLoading.store (true);
    std::weak_ptr<int> weak = alive;
    loader.addJob ([this, weak, f]
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
        if (rd == nullptr) { if (! weak.expired()) fileLoading.store (false); return; }
        auto d = std::make_shared<FileData>();
        const int len = (int) std::min<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 180.0)); // högst 3 minuter
        d->buf.setSize (2, std::max (1, len));
        rd->read (&d->buf, 0, len, 0, true, true);
        if (rd->numChannels == 1) d->buf.copyFrom (1, 0, d->buf, 0, 0, len);
        d->sampleRate = rd->sampleRate;
        d->name = f.getFileNameWithoutExtension();
        d->path = f.getFullPathName();
        // normalisera försiktigt så att tysta filer också smälter
        const float mag = d->buf.getMagnitude (0, len);
        if (mag > 1.0e-4f && mag < 0.5f) d->buf.applyGain (0.5f / mag);
        // vågform för fönstret
        const int nb = 512;
        d->peaks.assign (nb, 0.0f);
        for (int b = 0; b < nb; ++b)
        {
            const int a = (int) ((juce::int64) b * len / nb), e = std::max (a + 1, (int) ((juce::int64) (b + 1) * len / nb));
            d->peaks[(size_t) b] = std::max (d->buf.getMagnitude (0, a, e - a), d->buf.getMagnitude (1, a, e - a));
        }
        if (weak.expired()) return;
        engine.setFile (d);
        juce::MessageManager::callAsync ([this, weak, path = d->path]
        {
            if (weak.expired()) return;
            filePath = path;
            fileLoading.store (false);
        });
    });
}

void MasugnProcessor::clearFile() { engine.setFile (nullptr); filePath.clear(); }

void MasugnProcessor::setParam (const juce::String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

void MasugnProcessor::applyPreset (int index)
{
    const auto& all = presets();
    if (index < 0 || index >= (int) all.size()) return;
    const auto& pr = all[(size_t) index];
    // först allt tillbaka till grundläget, sedan receptets värden
    for (auto* prm : getParameters())
        if (auto* a = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (a->paramID != "ut" && a->paramID != "kalla")
            { a->beginChangeGesture(); a->setValueNotifyingHost (a->getDefaultValue()); a->endChangeGesture(); }
    for (const auto& [id, v] : pr.values) setParam (id, v);
    currentPreset.store (index);
}

void MasugnProcessor::randomiseAll()
{
    auto& r = juce::Random::getSystemRandom();
    setParam ("tathet", 2.0f + 40.0f * r.nextFloat() * r.nextFloat());
    setParam ("storlek", 20.0f + 600.0f * r.nextFloat() * r.nextFloat());
    setParam ("position", r.nextFloat() * 0.6f);
    setParam ("jitter", r.nextFloat() * 0.7f);
    setParam ("tonhojd", r.nextFloat() < 0.6f ? 0.0f : (float) (r.nextInt (5) - 2) * 12.0f);
    setParam ("spridning", r.nextFloat() < 0.5f ? 0.0f : (float) r.nextInt (13));
    setParam ("skala", (float) r.nextInt (5));
    setParam ("baklanges", r.nextFloat() * 0.5f);
    setParam ("form", (float) r.nextInt (4));
    setParam ("omsmalt", r.nextFloat() < 0.6f ? 0.0f : r.nextFloat() * 0.6f);
    for (int f = 0; f < kForms; ++f)
    {
        static const int good[] = { 16, 16, 12, 8, 7, 5, 9, 11, 13, 6 };
        const int st = good[r.nextInt (10)];
        setParam (fid (f, "on"), f == 0 || r.nextFloat() < 0.5f ? 1.0f : 0.0f);
        setParam (fid (f, "steg"), (float) st);
        setParam (fid (f, "slag"), (float) (1 + r.nextInt (std::max (1, st / 2))));
        setParam (fid (f, "vrid"), (float) r.nextInt (st));
        setParam (fid (f, "takt"), (float) (1 + r.nextInt (4)));
        setParam (fid (f, "bak"), (float) r.nextInt (7));
        setParam (fid (f, "langd"), 0.3f + 0.7f * r.nextFloat());
        setParam (fid (f, "ton"), r.nextFloat() < 0.7f ? 0.0f : (float) (r.nextInt (3) - 1) * 12.0f);
        setParam (fid (f, "korn"), (float) (r.nextFloat() < 0.6f ? 1 : 2 + r.nextInt (3)));
        setParam (fid (f, "bakl"), r.nextFloat() < 0.6f ? 0.0f : r.nextFloat());
    }
    setParam ("kaos", r.nextFloat() * 0.4f);
    setParam ("glod", r.nextFloat() * 0.5f);
    setParam ("rymd", r.nextFloat() * 0.5f);
    currentPreset.store (-1);
}

void MasugnProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset.load(), nullptr);
    state.setProperty ("fil", filePath, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void MasugnProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto t = juce::ValueTree::fromXml (*xml);
            currentPreset.store ((int) t.getProperty ("preset", -1));
            const juce::String path = t.getProperty ("fil", "").toString();
            apvts.replaceState (t);
            if (path.isNotEmpty() && juce::File (path).existsAsFile()) loadFile (juce::File (path));
        }
}

juce::AudioProcessorEditor* MasugnProcessor::createEditor() { return new MasugnEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MasugnProcessor(); }
