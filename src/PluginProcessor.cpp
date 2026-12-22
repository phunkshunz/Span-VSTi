#include "PluginProcessor.h"
#include "Licens.h"
#include "PluginEditor.h"
#include "PresetBank.h"

using namespace sp;

SpanProcessor::SpanProcessor()
    : AudioProcessor (BusesProperties().withInput ("Sidokedja", juce::AudioChannelSet::stereo(), false)
                                     .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SPAN", createLayout())
{
#if SPAN_TEST_UNLOCKED
    licens::upplast().store (true);
#else
    if (! SpanProcessor::isDemo) licens::kontrollera(); // fullversionen: finns en giltig nyckel?
#endif
    cache.init (apvts);
    midiSpel = apvts.getRawParameterValue ("midispel");
    installBank (factory::build (0xfab));
    setLatencySamples (Engine::latency());
    slingan.open();
    if (isDemo) { applyPreset (demoPresets().front()); undoStack.clear(); }
    startTimerHz (10);
}

const std::vector<int>& SpanProcessor::demoPresets()
{
    static const std::vector<int> v = []
    {
        std::vector<int> out;
        juce::String last;
        const auto& all = presets();
        for (int i = 0; i < (int) all.size(); ++i)
            if (all[(size_t) i].group != last) { last = all[(size_t) i].group; out.push_back (i); }
        if (out.empty()) out.push_back (0);
        return out;
    }();
    return v;
}

bool SpanProcessor::presetAllowed (int index)
{
    if (! isDemo) return true;
    const auto& d = demoPresets();
    return std::find (d.begin(), d.end(), index) != d.end();
}

SpanProcessor::~SpanProcessor()
{
    stopTimer();
    alive.reset();
    pool.removeAllJobs (true, 4000);
}

bool SpanProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    // SIDOKEDJA: av, mono eller stereo
    const auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void SpanProcessor::prepareToPlay (double sampleRate, int maxBlock)
{
    sideBuf.setSize (2, std::max (maxBlock, 512) * 2);
    timeline.reset();
    engine.prepare (sampleRate, guldMinutes ((int) pv (apvts, "guldmin")));
    if (hasCustomDna) engine.setCustomDna (customDna);
    setLatencySamples (Engine::latency());
}

void SpanProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // Ingen giltig nyckel: tyst tills maskinen låses upp
    if (! SpanProcessor::isDemo && ! licens::upplast().load (std::memory_order_relaxed)) { buffer.clear(); midi.clear(); return; }
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0) return;

    double bpm = 124.0, ppq = freePpq; bool playing = true, host = false, looping=false;
    tf::LoopRange loop{};
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) { bpm = *b; host = true; }
            if (auto q = pos->getPpqPosition()) { ppq = *q; host = true; }
            playing = pos->getIsPlaying();
            looping=pos->getIsLooping();
            if(auto lp=pos->getLoopPoints()) loop={looping,lp->ppqStart,lp->ppqEnd};
            if (! host) playing = true;
        }
    bpm = juce::jlimit (40.0, 300.0, bpm);

    // SPELA MIDI: C1–G1 slår an de åtta spåren, från C3 och uppåt spelas TON-spånen i tonhöjd.
    const bool spela = midiSpel != nullptr && midiSpel->load() > 0.5f;
    for (const auto meta : midi)
    {
        if(meta.numBytes<1 || meta.numBytes>3)continue;
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            const int k = m.getNoteNumber();
            if (spela)
            {
                const float vel = juce::jlimit (0.15f, 1.0f, m.getFloatVelocity());
                if (k >= 36 && k < 36 + sp::kLanes) engine.midiHit (k - 36, -1, vel, meta.samplePosition);
                else if (k >= 48) engine.midiHit (sp::LTon, k, vel, meta.samplePosition);
            }
            else held.set((size_t)k);
        }
        else if (m.isNoteOff()) held.reset((size_t)m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) held.reset();
    }
    if (spela) held.reset();
    int lowest = -1;
    for(int k=0;k<128;++k)if(held.test((size_t)k)){lowest=k;break;}
    engine.heldNote.store (lowest);
    midi.clear();

    // Copy only the current bounded slice of the sidechain before writing
    // output: correct for mono output + stereo sidechain and oversized blocks.
    auto output=getBusBuffer(buffer,false,0);
    if(output.getNumChannels()<1)return;
    const bool sideEnabled=getBusCount(true)>0&&getBus(true,0)&&getBus(true,0)->isEnabled();
    const float* sideL=nullptr;const float* sideR=nullptr;
    if(sideEnabled){
        auto in=getBusBuffer(buffer,true,0);
        if(in.getNumChannels()>0){sideL=in.getReadPointer(0);sideR=in.getReadPointer(std::min(1,in.getNumChannels()-1));}
    }
    cache.read(params);
    float* L=output.getWritePointer(0);float* R=output.getNumChannels()>1?output.getWritePointer(1):nullptr;
    const double inc=bpm/60.0/getSampleRate();
    timeline.begin(playing,ppq,inc,loop,looping);
    int done=0;
    while(done<n){
        auto seg=timeline.next(std::min({2048,n-done,sideBuf.getNumSamples()}),inc);
        if(seg.wrapsBefore)engine.transportWrap();
        if(sideL){sideBuf.copyFrom(0,0,sideL+done,seg.samples);sideBuf.copyFrom(1,0,sideR+done,seg.samples);}
        float tmp[2048]{};
        engine.process(params,bpm,seg.ppq,playing,L+done,R?R+done:tmp,seg.samples,sideL?sideBuf.getReadPointer(0):nullptr,sideL?sideBuf.getReadPointer(1):nullptr,done);
        if(!R)for(int i=0;i<seg.samples;++i)L[done+i]=0.5f*(L[done+i]+tmp[i]);
        done+=seg.samples;
    }
    timeline.finish();
    freePpq=timeline.nextPpq();

}

// ------------------------------------------------------------ banker
void SpanProcessor::installBank (std::shared_ptr<Bank> b,uint64_t generation)
{
    if(b)b->updatePreviews();
    const juce::ScopedLock sl (bankLock);
    if(generation&&generation!=bankEpoch.load())return;
    if (bank != nullptr) retired.push_back ({ bank, juce::Time::getMillisecondCounter() });
    bank = std::move (b);
    engine.bank.store (bank.get());
}

void SpanProcessor::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();
    {
        // gamla banker får leva 5 s, så att röster som spelar hinner klart
        const juce::ScopedLock sl (bankLock);
        retired.erase (std::remove_if (retired.begin(), retired.end(), [this] (auto& r) { return !engine.usesBank(r.first.get()); }), retired.end());
    }
    const bool playing = engine.isPlaying.load();
    const int64_t bar = engine.currentBar.load();

    // RADIO: byt källfil var N:e takt
    if (playing && pv (apvts, "radio") > 0.5f && librarySize() > 0 && busyJobs.load() == 0)
    {
        const int every = radioBars ((int) pv (apvts, "radiotakt"));
        if (lastRadioBar < 0 || bar < lastRadioBar) lastRadioBar = bar;
        if (bar - lastRadioBar >= every)
        {
            lastRadioBar = bar;
            juce::File f;
            { const juce::ScopedLock sl (libLock); juce::StringArray available;for(const auto& path:library)if(juce::File::isAbsolutePath(path)&&juce::File(path).existsAsFile())available.add(path);if(!available.isEmpty())f=juce::File(available[random.nextInt(available.size())]); }
            ++busyJobs;
            std::weak_ptr<int> weak = alive;
            pool.addJob ([this, weak, f,epoch=bankEpoch.load()] { if (weak.expired()) return; chopIntoBank (f, 120, 0.25f,epoch); --busyJobs; });
        }
    }

    // SPÖKET: klipp nya spån ur eget utljud och/eller VENTIL var 8:e sekund
    if (playing && now - lastSpoke > 8000)
    {
        lastSpoke = now;
        std::weak_ptr<int> weak = alive;
        pool.addJob ([this, weak,epoch=bankEpoch.load()] { if (weak.expired()) return; refreshSpoke(epoch); });
    }
}

void SpanProcessor::chopIntoBank (const juce::File& f, int maxSpans, float replaceFraction,uint64_t generation)
{
    if(generation!=bankEpoch.load())return;
    if(!f.existsAsFile())return;
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
    if (rd == nullptr) return;
    const int len = (int) std::min<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 240.0));
    if (len < 256) return;
    juce::AudioBuffer<float> buf (2, len);
    rd->read (&buf, 0, len, 0, true, true);
    if (rd->numChannels == 1) buf.copyFrom (1, 0, buf, 0, 0, len);
    const uint32_t seed = (uint32_t) f.getFullPathName().hashCode();
    auto spans = chop (buf.getReadPointer (0), buf.getReadPointer (1), len, rd->sampleRate, maxSpans, seed, -1,
                       (int) pv (apvts, "kalla"), engine.guld.bpm.load());
    if (spans.empty()) return;

    auto nb = std::make_shared<Bank> (*currentBank());
    nb->generation++;
    int perBox[kAllBoxes] {};
    for (auto& s : spans) ++perBox[s->box];
    mh::Rng rng (seed ^ nb->generation);
    for (int b = 0; b < kNumBoxes; ++b)
    {
        auto& v = nb->boxes[(size_t) b];
        if (nb->factory[(size_t) b] && perBox[b] >= 6) { v.clear(); nb->factory[(size_t) b] = false; }   // eget material tar över
        int toReplace = (int) (replaceFraction * (float) v.size());
        for (auto& s : spans)
        {
            if (s->box != b) continue;
            if (toReplace > 0 && ! v.empty()) { v[(size_t) rng.below ((int) v.size())] = s; --toReplace; }
            else if ((int) v.size() < kMaxPerBox) v.push_back (s);
            else v[(size_t) rng.below ((int) v.size())] = s;
        }
        sortBox (v);
    }
    installBank(nb,generation);
    if(generation!=bankEpoch.load())return;
    const juce::ScopedLock sl (libLock);
    lastName = f.getFileNameWithoutExtension();
}

void SpanProcessor::refreshSpoke(uint64_t generation)
{
    if(generation!=bankEpoch.load())return;
    const int src = (int) pv (apvts, "spokekalla");   // 0 EGET, 1 VENTIL, 2 BÅDA, 3 SIDOKEDJA
    std::vector<float> l, r;
    double rate = getSampleRate() > 0 ? getSampleRate() : 48000.0;

    const bool useVentil = (src == 1 || (src == 2 && (++spokeToggle & 1))) && slingan.isOpen() && slingan.isAlive (slingaChannel());
    if (src == 3)
    {
        // SIDOKEDJA: det spår du skickar in
        const auto w = engine.sideRec.totalWritten();
        const uint64_t want = (uint64_t) (30.0 * engine.sideRec.sampleRate());
        engine.sideRec.copyOut (w > want ? w - want : 0, w, l, r);
        rate = engine.sideRec.sampleRate();
    }
    else if (useVentil)
    {
        slingan.readLatest (slingaChannel(), 30.0f, l, r);
        rate = mh::Slingan::kRate;
    }
    else
    {
        const auto w = engine.guld.totalWritten();
        const uint64_t want = (uint64_t) (30.0 * engine.guld.sampleRate());
        engine.guld.copyOut (w > want ? w - want : 0, w, l, r);
        rate = engine.guld.sampleRate();
    }
    if (l.size() < 4096) return;
    const int kalla = (int) pv (apvts, "kalla");
    const double bpm = engine.guld.bpm.load();
    const uint32_t seed = (uint32_t) juce::Time::getMillisecondCounter();
    auto spans = chop (l.data(), r.data(), (int) l.size(), rate, 48, seed, kSpokeBox, kalla, bpm);
    if (spans.empty()) return;
    auto nb = std::make_shared<Bank> (*currentBank());
    nb->generation++;
    nb->boxes[kSpokeBox] = spans;
    sortBox (nb->boxes[kSpokeBox]);
    // ÄTA: samma ljud sprids också ut i de fem lådorna, lite i taget
    const float ata = pv (apvts, "ata");
    if (ata > 0.001f && ! isDemo)
    {
        auto food = chop (l.data(), r.data(), (int) l.size(), rate, 64, seed ^ 0xa7a, -1, kalla, bpm);
        mixInto (*nb, food, 0.04f + 0.21f * ata, seed ^ 0x3e);
    }
    installBank(nb,generation);
}

void SpanProcessor::addToLibrary (const juce::StringArray& paths)
{
    if (isDemo) return; // eget ljudbibliotek finns i fullversionen
    juce::StringArray found;
    for (const auto& p : paths)
    {
        const juce::File f (p);
        if (f.isDirectory())
        {
            for (const auto& e : juce::RangedDirectoryIterator (f, true, "*", juce::File::findFiles))
            {
                if (isAudioFile (e.getFile())) found.add (e.getFile().getFullPathName());
                if (found.size() >= 4000) break;
            }
        }
        else if (isAudioFile (f)) found.add (f.getFullPathName());
    }
    if (found.isEmpty()) return;
    {
        const juce::ScopedLock sl (libLock);
        for (auto& s : found) library.addIfNotAlreadyThere (s);
        while (library.size() > 4000) library.remove (0);
    }
    // hacka direkt: upp till 12 av de nya filerna (alla om de är få)
    juce::StringArray pick;
    if (found.size() <= 12) pick = found;
    else for (int i=0;i<12;++i)pick.add(found[i]);
    std::weak_ptr<int> weak = alive;
    for (auto& s : pick)
    {
        ++busyJobs;
        pool.addJob ([this, weak, s,epoch=bankEpoch.load()] { if (weak.expired()) return; chopIntoBank (juce::File (s), 160, 0.0f,epoch); --busyJobs; });
    }
}

int SpanProcessor::missingReferences() const{return missingCount.load();}
int SpanProcessor::relinkMissing(const juce::File& directory)
{
    if(isDemo||!directory.isDirectory())return 0;
    juce::StringArray available;
    for(const auto& e:juce::RangedDirectoryIterator(directory,true,"*",juce::File::findFiles)){
        if(isAudioFile(e.getFile()))available.add(e.getFile().getFullPathName());
        if(available.size()>=4000)break;
    }
    juce::StringArray chosen;
    {
        const juce::ScopedLock sl(libLock);
        for(int i=0;i<library.size();++i){
            auto path=library[i];if(juce::File::isAbsolutePath(path)&&juce::File(path).existsAsFile())continue;
            auto base=sp::portable::fileNameOnly(path);juce::String match;int n=0;
            for(const auto& candidate:available)if(sp::portable::fileNameOnly(candidate)==base){match=candidate;++n;}
            if(n==1){library.set(i,match);chosen.addIfNotAlreadyThere(match);}
        }
    }
    missingCount.store(std::max(0,missingCount.load()-chosen.size()));if(!chosen.isEmpty())addToLibrary(chosen);
    return chosen.size();
}

void SpanProcessor::clearLibrary()
{
    if (isDemo) return;
    { const juce::ScopedLock sl (libLock); library.clear(); lastName.clear();missingCount.store(0); }
    reloadFactory();
}

void SpanProcessor::reloadFactory()
{
    const auto epoch=bankEpoch.fetch_add(1)+1;
    auto nb = factory::build (0xfab);
    if (auto cur = currentBank()) nb->boxes[kSpokeBox] = cur->boxes[kSpokeBox];
    installBank(nb,epoch);
}

void SpanProcessor::loadGroove (const juce::File& f)
{
    if (isDemo) return;
    std::weak_ptr<int> weak = alive;
    ++busyJobs;
    pool.addJob ([this, weak, f]
    {
        if (weak.expired()) return;
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
        if (rd == nullptr) { --busyJobs; return; }
        const int len = (int) std::min<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 60.0));
        juce::AudioBuffer<float> buf (2, std::max (1, len));
        rd->read (&buf, 0, len, 0, true, true);
        mh::OnsetDetector od; od.prepare ((float) rd->sampleRate, 40.0f); od.setSensitivity (0.7f);
        std::vector<int> on; std::vector<float> st;
        for (int i = 0; i < len; ++i)
        {
            const float m = 0.5f * (buf.getSample (0, i) + buf.getSample (rd->numChannels > 1 ? 1 : 0, i));
            const float s = od.tick (m);
            if (s > 0) { on.push_back (i); st.push_back (s); }
        }
        // anta hela takter i nuvarande tempo
        const double secs = len / rd->sampleRate;
        const int bars = std::max (1, (int) std::lround (secs * engine.guld.bpm.load() / 240.0));
        mh::Dna d;
        if (mh::extractDna (on, st, len, bars, d))
        {
            engine.setCustomDna (d);
            juce::MessageManager::callAsync ([this, weak, d]
            {
                if (weak.expired()) return;
                customDna = d; hasCustomDna = true;
                setParam ("dna", (float) (mh::kNumDna - 1));
            });
        }
        --busyJobs;
    });
}

void SpanProcessor::fetchVentilFallback()
{
    if (isDemo) return;
    const auto f = mh::Slingan::fallbackFile (slingaChannel());
    if (! f.existsAsFile()) return;
    std::weak_ptr<int> weak = alive;
    ++busyJobs;
    pool.addJob ([this, weak, f,epoch=bankEpoch.load()]
    {
        if (weak.expired()) return;
        if(epoch!=bankEpoch.load()){--busyJobs;return;}
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
        if (rd != nullptr)
        {
            const int len = (int) std::min<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 120.0));
            juce::AudioBuffer<float> buf (2, std::max (1, len));
            rd->read (&buf, 0, len, 0, true, true);
            if (rd->numChannels == 1) buf.copyFrom (1, 0, buf, 0, 0, len);
            auto spans = chop (buf.getReadPointer (0), buf.getReadPointer (1), len, rd->sampleRate, 64, 0x5107e, kSpokeBox,
                               (int) pv (apvts, "kalla"), engine.guld.bpm.load());
            if (! spans.empty())
            {
                auto nb = std::make_shared<Bank> (*currentBank());
                nb->boxes[kSpokeBox] = spans; sortBox (nb->boxes[kSpokeBox]);
                installBank(nb,epoch);
            }
        }
        --busyJobs;
    });
}

// ------------------------------------------------------------ åtgärder
void SpanProcessor::setParam (const juce::String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

void SpanProcessor::applyPreset (int index)
{
    const auto& all = presets();
    if (index < 0 || index >= (int) all.size() || ! presetAllowed (index)) return;
    const auto& pr = all[(size_t) index];
    static const juce::StringArray keep { "ut", "radio", "radiotakt", "spokekalla", "slingakanal", "guldmin", "foljmidi", "kalla", "svar", "ata", "midispel" };
    pushUndo();
    auto lockedParameter=[&](const juce::String& id){
       for(int l=1;l<kLanes;++l)if(pv(apvts,lid(l,"frys"))>.5f)
           for(auto n:{"niva","drift","tathet","farg","frys","tyst","steg","ton","langd","bakl","pan","alder","lada"})
               if(id==lid(l,n))return true;
       return false;
    };
    for (auto* prm : getParameters())
        if (auto* a = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (! keep.contains (a->paramID) && !lockedParameter(a->paramID))
            { a->beginChangeGesture(); a->setValueNotifyingHost (a->getDefaultValue()); a->endChangeGesture(); }
    for (const auto& [id,v]:pr.values)if(!lockedParameter(id))setParam(id,v);
    currentPreset.store (index);
    // nya mönster i presetens anda (efter att parametrarna har landat)
    const uint32_t seed = pr.seed;
    engine.push({Cmd::NextAll,0,seed});
}

void SpanProcessor::nextAll() { engine.push ({ Cmd::NextAll, 0, (uint32_t) random.nextInt() }); }
void SpanProcessor::nextLane (int lane) { engine.push ({ Cmd::NextLane, lane, (uint32_t) random.nextInt() }); }
void SpanProcessor::back() { engine.push ({ Cmd::Back }); }
void SpanProcessor::bookmark()
{
    const int i = nextBookmark.load();
    engine.push ({ Cmd::Bookmark, 0, 0, i % Engine::kMaxBookmarks });
    nextBookmark.store (i + 1);
}
void SpanProcessor::recall (int index) { engine.push ({ Cmd::Recall, 0, 0, index }); }

// ------------------------------------------------------------ slump och ångra
void SpanProcessor::pushUndo()
{
    juce::MemoryBlock state; getStateInformation(state); undoStack.push_back(std::move(state));
    if (undoStack.size() > 24) undoStack.erase (undoStack.begin());
}

bool SpanProcessor::undo()
{
    if (isDemo) return false;
    if (undoStack.empty()) return false;
    auto state=std::move(undoStack.back()); undoStack.pop_back();
    restoreState(state.getData(),(int)state.getSize(),false);
    return true;
}

// Slumpa ett spår inom gränser som passar dess roll, och ge det ett nytt mönster.
static void randomLaneParams (SpanProcessor& p, int lane, juce::Random& r)
{
    auto rnd = [&] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    auto set = [&] (const char* n, float v) { p.setParam (lid (lane, n), v); };
    if (lane == LKick)
    {
        p.setParam ("k_ton", rnd (46.0f, 56.0f));
        p.setParam ("k_langd", rnd (0.2f, 0.45f));
        p.setParam ("k_klick", rnd (0.2f, 0.5f));
        p.setParam ("k_driv", rnd (0.15f, 0.45f));
        return;
    }
    if (lane == LBas)
    {
        set ("drift", rnd (0.1f, 0.3f)); set ("tathet", rnd (0.3f, 0.6f)); set ("farg", rnd (-0.5f, 0.1f)); set ("langd", rnd (0.25f, 0.6f));
        set ("steg", 0.0f);
        return;
    }
    const bool skew = lane == LRost || lane == LTon || lane == LSpoke;
    set ("drift", lane == LLuft ? rnd (0.05f, 0.25f) : rnd (0.2f, 0.55f));
    set ("tathet", lane == LLuft ? rnd (0.2f, 0.5f) : rnd (0.3f, 0.7f));
    set ("farg", rnd (-0.4f, 0.4f));
    static const int odd[] = { 5, 7, 9, 11, 13 };
    set ("steg", skew && r.nextFloat() < 0.3f ? (float) odd[r.nextInt (5)] : 0.0f);
    set ("ton", (lane == LRost || lane == LSpoke) && r.nextFloat() < 0.25f ? (float) (r.nextBool() ? -12 : -5) : 0.0f);
    set ("langd", lane == LTick ? rnd (0.3f, 0.9f) : rnd (0.5f, 1.0f));
    set ("bakl", lane == LSpoke ? rnd (0.3f, 0.7f) : (r.nextFloat() < 0.3f ? rnd (0.05f, 0.3f) : 0.0f));
    set ("pan", rnd (0.2f, 0.8f));
    set ("alder", r.nextFloat() < 0.8f ? 0.0f : (float) (1 + r.nextInt (4)));
    set ("lada", r.nextFloat() < 0.85f ? 0.0f : (float) (1 + r.nextInt (6)));
}

void SpanProcessor::randomiseLane (int lane)
{
    if (isDemo || lane<0 || lane>=kLanes || (lane>0 && pv(apvts,lid(lane,"frys"))>0.5f)) return;
    pushUndo();
    juce::Random r;
    randomLaneParams (*this, lane, r);
    currentPreset.store (-1);
    if (lane > 0)
        nextLane(lane);
}

void SpanProcessor::randomiseAll()
{
    if (isDemo) return;
    pushUndo();
    juce::Random r;
    auto rnd = [&] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    // Preserve confirmed tonality during global randomisation.

    setParam ("dna", (float) r.nextInt (kNumDna - 1));
    setParam ("svang", rnd (0.5f, 1.0f));
    setParam ("glid", rnd (0.15f, 0.5f));
    setParam ("alder", (float) r.nextInt (4));
    setParam ("skiva", rnd (0.0f, 0.3f));
    setParam ("band", rnd (0.1f, 0.45f));
    setParam ("ettan", (float) r.nextInt (2));
    for (int l=1;l<kLanes;++l)if(pv(apvts,lid(l,"frys"))<0.5f)randomLaneParams(*this,l,r);
    currentPreset.store (-1);
    nextAll();
}

void SpanProcessor::newSounds()
{
    if (isDemo) return;
    if (librarySize() > 0)
    {
        juce::File f;
        { const juce::ScopedLock sl (libLock); juce::StringArray available;for(const auto& path:library)if(juce::File::isAbsolutePath(path)&&juce::File(path).existsAsFile())available.add(path);if(!available.isEmpty())f=juce::File(available[random.nextInt(available.size())]); }
        ++busyJobs;
        std::weak_ptr<int> weak = alive;
        pool.addJob ([this, weak, f,epoch=bankEpoch.load()] { if (weak.expired()) return; chopIntoBank (f, 160, 0.5f,epoch); --busyJobs; });
        return;
    }
    auto nb = factory::build ((uint32_t) random.nextInt());
    if (auto cur = currentBank()) nb->boxes[kSpokeBox] = cur->boxes[kSpokeBox];
    installBank (nb);
}

// ------------------------------------------------------------ läge
void SpanProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset.load(), nullptr);
    {
        const juce::ScopedLock sl (libLock);
        state.setProperty ("bibliotek", library.joinIntoString ("\n"), nullptr);
    }
    const auto saved = engine.saveState();
    juce::MemoryBlock mb (&saved, sizeof (saved));
    state.setProperty ("rulle", mb.toBase64Encoding(), nullptr);
    if (hasCustomDna)
    {
        juce::MemoryBlock dm (&customDna, sizeof (customDna));
        state.setProperty ("egen", dm.toBase64Encoding(), nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void SpanProcessor::setStateInformation (const void* data,int size){restoreState(data,size,true);}
void SpanProcessor::restoreState(const void* data,int size,bool restoreLibrary)
{
    if (isDemo) return; // demon sparar inget
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto t = juce::ValueTree::fromXml (*xml);
    currentPreset.store ((int) t.getProperty ("preset", -1));
    const juce::String lib = t.getProperty ("bibliotek", "").toString();
    const juce::String rulle = t.getProperty ("rulle", "").toString();
    const juce::String egen = t.getProperty ("egen", "").toString();
    apvts.replaceState (t);

    if (rulle.isNotEmpty())
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (rulle) && mb.getSize() == sizeof (SavedRoll))
        {
            SavedRoll s;
            std::memcpy (&s, mb.getData(), sizeof (s));
            for(auto& l:s.lane){l.base.len=std::clamp(l.base.len,1,kMaxSteps);l.baseBar=std::max<int64_t>(0,l.baseBar);if(!std::isfinite(l.base.tone))l.base.tone=0;}
            engine.setLoadState(s);
        }
    }
    if (egen.isNotEmpty())
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (egen) && mb.getSize() == sizeof (mh::Dna))
        {
            std::memcpy (&customDna, mb.getData(), sizeof (customDna));
            hasCustomDna = true;
            engine.setCustomDna (customDna);
        }
    }
    if (restoreLibrary)
    {
        juce::StringArray paths; paths.addLines (lib);
        paths.removeEmptyStrings();
        juce::StringArray exist;
        for(auto& path:paths)if(juce::File::isAbsolutePath(path)&&juce::File(path).existsAsFile())exist.add(path);
        { const juce::ScopedLock sl (libLock); library = paths;missingCount.store(paths.size()-exist.size()); }
        reloadFactory();
        // samma filer i samma ordning varje gång -> samma spån
        std::weak_ptr<int> weak = alive;
        for (int i = 0; i < std::min (12, exist.size()); ++i)
        {
            const auto s = exist[i];
            ++busyJobs;
            pool.addJob ([this, weak, s,epoch=bankEpoch.load()] { if (weak.expired()) return; chopIntoBank (juce::File (s), 160, 0.0f,epoch); --busyJobs; });
        }
    }
}

juce::AudioProcessorEditor* SpanProcessor::createEditor() { return new SpanEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SpanProcessor(); }
