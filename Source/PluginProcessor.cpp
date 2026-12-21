// Copyright (c) Johan Plus Kei, Kazufumi Nishida
#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

EchoProcessor::EchoProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    modeA = (int) jpk::lab::ModePrefs::startMode (wrapperType == wrapperType_Standalone);
    uiState.setProperty ("mode", modeA.load(), nullptr);
}

APVTS::ParameterLayout EchoProcessor::createLayout()
{
    using namespace juce;
    APVTS::ParameterLayout l;
    auto lab = [] (const char* u) { return AudioParameterFloatAttributes().withLabel (u); };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::note, 1 }, "Time", StringArray { "1/16", "1/8", "1/8.", "1/4", "1/4.", "1/2" }, 3));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::mix, 1 }, "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 15.0f, lab ("%")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::fb, 1 }, "Feedback", NormalisableRange<float> (0.0f, 95.0f, 0.1f), 30.0f, lab ("%")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::low, 1 }, "Low cut", NormalisableRange<float> (20.0f, 1000.0f, 1.0f, 0.4f), 20.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("Off") : String (juce::roundToInt (v)); })
                                       .withValueFromStringFunction ([] (const String& t) { return t.trim().equalsIgnoreCase ("off") ? 20.0f : t.getFloatValue(); })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::high, 1 }, "High cut", NormalisableRange<float> (1000.0f, 20000.0f, 1.0f, 0.4f), 20000.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v >= 19990.0f ? String ("Off") : String (juce::roundToInt (v)); })
                                       .withValueFromStringFunction ([] (const String& t) { return t.trim().equalsIgnoreCase ("off") ? 20000.0f : t.getFloatValue(); })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::bypass, 1 }, "Bypass", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::matchLvl, 1 }, "Match Level", true));
    return l;
}

bool EchoProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (l.getMainInputChannelSet() == juce::AudioChannelSet::stereo() || l.getMainInputChannelSet() == juce::AudioChannelSet::mono());
}

bool EchoProcessor::toolFree (const char* id) const
{
    if (isMyMix()) return true;
    const auto& m = mission(); const juce::String q (id);
    if (q == pid::note) return m.freeNote;
    if (q == pid::mix)  return m.freeMix;
    if (q == pid::fb)   return m.freeFb;
    if (q == pid::low)  return m.freeLow;
    if (q == pid::high) return m.freeHigh;
    return true;
}

// the value the audio uses: in Lessons a locked tool is held at the mission value, whatever the host or the knob says
float EchoProcessor::effective (const char* id) const
{
    const float v = apvts.getRawParameterValue (id)->load();
    if (isMyMix()) return v;
    const auto& m = mission(); const juce::String q (id);
    if (q == pid::note && ! m.freeNote) return (float) m.note;
    if (q == pid::mix  && ! m.freeMix)  return m.mix;
    if (q == pid::fb   && ! m.freeFb)   return m.fb * 100.0f;
    if (q == pid::low  && ! m.freeLow)  return m.low;
    if (q == pid::high && ! m.freeHigh) return m.high;
    return v;
}

jpk::dly::Params EchoProcessor::currentParams() const
{
    jpk::dly::Params p;
    p.timeMs = timeMs(); p.mix = (double) effective (pid::mix) * 0.01; p.fb = (double) effective (pid::fb) * 0.01;
    p.lowHz = (double) effective (pid::low); p.highHz = (double) effective (pid::high);
    return p;
}

void EchoProcessor::computeDemoGains()
{
    // Demo level rule (DemoLevel.h): average -18 dBFS and peak -6 dBFS at most, per style and per stem combination used by the missions.
    for (int v = 0; v < StemSynth::kNumVariations; ++v)
    {
        synth.setVariation (v); synth.resetPosition();
        const int len = synth.loopLength();
        for (const auto& m : ec::missions())
        {
            jpk::lab::demolevel::Meter dm (sr);
            float l[4], r[4];
            for (int i = 0; i < len; ++i)
            {
                synth.getSampleFrame (i, l, r);
                float sl = 0.0f, sr_ = 0.0f;
                for (int s = 0; s < 4; ++s) if (m.stems & (1u << s)) { sl += l[s]; sr_ += r[s]; }
                dm.push (sl, sr_);
            }
            demoGain[(size_t) v][m.stems] = dm.gain();
        }
    }
    synth.setVariation (getStyle()); synth.resetPosition();
}

void EchoProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    for (auto* v : { &vuOutL, &vuOutR, &vuInL, &vuInR }) v->prepare (sampleRate);
    sr = sampleRate;
    core = std::make_unique<jpk::dly::Core> (sr); core->setParams (currentParams(), true); wasBypass = false;
    wetMeter.reset(); window = {}; blocks.fill ({}); blockPos = 0; blockCount = 0;
    lm.prepare (sr);
    anIn.prepare (sr, 0.5); anOut.prepare (sr, 0.5);
    const int n = std::max (16, samplesPerBlock);
    inBuf.setSize (2, n); outBuf.setSize (2, n); demoBuf.setSize (2, n);
    monoIn.assign ((size_t) n, 0.0f); monoOut.assign ((size_t) n, 0.0f);
    synth.prepare (sr); synth.setVariation (getStyle());
    computeDemoGains();
    fade = 0.0f; bypassUsed = false; sinceReading = 0;
}

void EchoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nCh = buffer.getNumChannels();
    if (core == nullptr || n > inBuf.getNumSamples()) return;   // host sent a bigger block than announced: stay safe and pass through

    const bool lessons = ! isMyMix();
    {   // host transport (AUTO): the host starts playing -> stop the demo and listen to the track
        bool hp = false;
        if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) hp = pos->getIsPlaying();
        hostPlaying = hp;
        if (hp && ! hostWasPlaying.load() && lessons && autoSrc.load()) { playing = false; trackSrc = true; }
        hostWasPlaying = hp;
    }
    const bool useDemo = lessons && ! trackSrc.load();
    if (! useDemo) if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) if (auto b = pos->getBpm()) if (*b > 20.0 && *b < 400.0) hostBpm = *b;
    if (useDemo)
    {
        renderDemo (n);
        if (! playing.load() && fade <= 0.0f) { buffer.clear(); return; }
        for (int c = 0; c < 2; ++c) inBuf.copyFrom (c, 0, demoBuf, c, 0, n);
    }
    else
    {   // mono in is duplicated to both sides
        inBuf.copyFrom (0, 0, buffer, 0, 0, n);
        inBuf.copyFrom (1, 0, buffer, nCh > 1 ? 1 : 0, 0, n);
    }

    const bool bypass = apvts.getRawParameterValue (pid::bypass)->load() > 0.5f;
    if (lessons && bypass) bypassUsed = true;
    for (int c = 0; c < 2; ++c) outBuf.copyFrom (c, 0, inBuf, c, 0, n);
    if (! bypass)
    {
        if (wasBypass) { core->reset(); core->setParams (currentParams(), true); }
        core->setParams (currentParams());
        core->process (outBuf.getWritePointer (0), outBuf.getWritePointer (1), n);
    }
    wasBypass = bypass;

    pushLevels (n);
    sinceReading += n;
    if (sinceReading >= (int) (sr * 0.1))
    {
        sinceReading = 0;
        const auto s = wetMeter.take();
        window += s; window -= blocks[(size_t) blockPos]; blocks[(size_t) blockPos] = s; blockPos = (blockPos + 1) % 64;
        // (the ring holds 64 blocks ≈ 6.4 s; the oldest is dropped as the newest comes in)
        blockCount = std::min (64, blockCount + 1);
        Reading r; r.valid = window.valid() && ! bypass; r.wetDryDb = (float) window.wetDryDb();
        const juce::SpinLock::ScopedTryLockType tl (readLock);
        if (tl.isLocked()) lastReading = r;
    }

    if (compareHeld.load() && ! bypass && ! lessons)   // the input, brought to the loudness of the output so that "louder" does not win
    {
        lm.measure (outBuf, inBuf, 2, n);
        lm.apply (inBuf, 2, n, apvts.getRawParameterValue (pid::matchLvl)->load() > 0.5f);
        for (int c = 0; c < nCh; ++c) buffer.copyFrom (c, 0, inBuf, std::min (c, 1), 0, n);
    }
    else
        for (int c = 0; c < nCh; ++c) buffer.copyFrom (c, 0, outBuf, std::min (c, 1), 0, n);
}

static const std::initializer_list<const char*> kToolIds { pid::note, pid::mix, pid::fb, pid::low, pid::high, pid::bypass };

void EchoProcessor::pushLevels (int n)
{
    auto* il = inBuf.getReadPointer (0); auto* ir = inBuf.getReadPointer (1);
    auto* ol = outBuf.getReadPointer (0); auto* orr = outBuf.getReadPointer (1);
    const double kSlow = 1.0 - std::exp (-1.0 / (0.300 * sr));
    for (int i = 0; i < n; ++i)
    {
        const double pi = 0.5 * ((double) il[i] * il[i] + (double) ir[i] * ir[i]), po = 0.5 * ((double) ol[i] * ol[i] + (double) orr[i] * orr[i]);
        msIn += (pi - msIn) * kSlow; msOut += (po - msOut) * kSlow;
        vuInL.process (il[i]); vuInR.process (ir[i]); vuOutL.process (ol[i]); vuOutR.process (orr[i]);
        wetMeter.push (il[i], ol[i]); wetMeter.push (ir[i], orr[i]);
        monoIn[(size_t) i] = 0.5f * (il[i] + ir[i]); monoOut[(size_t) i] = 0.5f * (ol[i] + orr[i]);
    }
    anIn.push (monoIn.data(), n); anOut.push (monoOut.data(), n);
    auto toDb = [] (double ms) { return ms > 1.0e-9 ? (float) (10.0 * std::log10 (ms)) : -90.0f; };
    inRms.store (toDb (msIn)); outRms.store (toDb (msOut)); 
    auto vuDbOf = [] (const meter::VU& l, const meter::VU& r)
    {
        const double a = std::sqrt (0.5 * (l.value() * l.value() + r.value() * r.value()));
        return a > 3.2e-5 ? (float) (20.0 * std::log10 (a)) : -90.0f;
    };
    vuLevel.store (vuDbOf (vuOutL, vuOutR)); vuInLevel.store (vuDbOf (vuInL, vuInR));
}

// The delay's own impulse response for the current shape (Time, Feedback, cuts; not Mix): repeats, band balance, spectrum.
void EchoProcessor::refreshAnalysis() const
{
    const auto p = currentParams();
    const double key = p.timeMs + 7919.0 * p.fb + 131.0 * p.lowHz + 1.0e6 * p.highHz;
    if (key == anKey) return;
    anKey = key;
    an = jpk::dly::analyse (p);
    constexpr int order = 16; juce::dsp::FFT fft (order);
    std::vector<float> data ((size_t) 2 << order, 0.0f);
    for (int i = 0; i < (1 << order); ++i) data[(size_t) i] = an.head[(size_t) i] * (0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) ((1 << order) - 1)));
    fft.performFrequencyOnlyForwardTransform (data.data());
    std::array<double, kBands> e {}; std::array<int, kBands> cnt {};
    for (int k = 1; k < (1 << (order - 1)); ++k)
    {
        const double f = (double) k * 48000.0 / (double) (1 << order);
        if (f < 20.0 || f > 20000.0) continue;
        const int b = juce::jlimit (0, kBands - 1, (int) (std::log (f / 20.0) / std::log (1000.0) * kBands));
        e[(size_t) b] += (double) data[(size_t) k] * data[(size_t) k]; ++cnt[(size_t) b];
    }
    double peak = 1.0e-30;
    for (int b = 0; b < kBands; ++b) { e[(size_t) b] = cnt[(size_t) b] > 0 ? e[(size_t) b] / cnt[(size_t) b] : 0.0; peak = std::max (peak, e[(size_t) b]); }
    for (int b = 0; b < kBands; ++b) irSpec[(size_t) b] = (float) std::max (-60.0, 10.0 * std::log10 (std::max (e[(size_t) b], 1.0e-30) / peak));
}

void EchoProcessor::resetTools()
{
    const auto& m = mission();
    auto put = [this] (const char* id, float plain) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (plain)); };
    put (pid::note, (float) m.note); put (pid::mix, m.mix); put (pid::fb, m.fb * 100.0f); put (pid::low, m.low); put (pid::high, m.high);
    if (auto* q = apvts.getParameter (pid::bypass)) q->setValueNotifyingHost (0.0f);
    hints.reset(); hasJudged = judgedStale = revealed = false; judgePendingAt = 0.0; bypassUsed = false; resetPending = true;
}

void EchoProcessor::setMode (jpk::lab::Mode m)
{
    if (m == getMode()) return;
    compareHeld = false;
    if (m == jpk::lab::Mode::Lessons)
    {
        jpk::lab::MyMixSnapshot::save (apvts, uiState, kToolIds);
        modeA = 1; uiState.setProperty ("mode", 1, nullptr);
        resetTools();
    }
    else
    {
        modeA = 0; uiState.setProperty ("mode", 0, nullptr);
        playing = false; hasJudged = false;
        jpk::lab::MyMixSnapshot::restore (apvts, uiState);
    }
}

void EchoProcessor::setMission (int idx)
{
    idx = juce::jlimit (0, (int) ec::missions().size() - 1, idx);
    uiState.setProperty ("mission", idx, nullptr); missionA = idx;
    resetTools();
}

void EchoProcessor::setStyle (int s)
{
    s = juce::jlimit (0, StemSynth::kNumVariations - 1, s);
    uiState.setProperty ("style", s, nullptr); styleA = s;
    resetTools();
}

void EchoProcessor::retry() { resetTools(); }

void EchoProcessor::openHint()
{
    if (! hints.canOpenMore()) return;
    progress.noteHints (mission().code, hints.openNext());
}

// ---- demo source (audio thread): the mission's stems at the Demo level (DemoLevel.h: average -18, peak -6 dBFS at most)
void EchoProcessor::renderDemo (int n)
{
    if (restartDemo.exchange (false) || resetPending.exchange (false) || synth.currentVariation() != styleA.load())
    {
        synth.setVariation (styleA.load()); synth.resetPosition(); wetMeter.reset(); window = {}; blocks.fill ({}); blockCount = 0; lm.reset(); fade = 0.0f;
        if (core != nullptr) { core->reset(); core->setParams (currentParams(), true); }
    }
    const unsigned mask = mission().stems;
    const float scale = demoGain[(size_t) styleA.load()][mask];
    const float step = 1.0f / (float) (0.020 * sr), tgt = playing.load() ? 1.0f : 0.0f;
    auto* dl = demoBuf.getWritePointer (0); auto* dr = demoBuf.getWritePointer (1);
    float l[4], r[4];
    for (int i = 0; i < n; ++i)
    {
        fade += juce::jlimit (-step, step, tgt - fade);
        synth.getSampleFrame (i, l, r);
        float sl = 0.0f, sr_ = 0.0f;
        for (int s = 0; s < 4; ++s) if (mask & (1u << s)) { sl += l[s]; sr_ += r[s]; }
        dl[i] = sl * scale * fade; dr[i] = sr_ * scale * fade;
    }
    if (playing.load() || fade > 0.0f) synth.advance (n);
}

jpk::lab::ScoreResult EchoProcessor::currentScore() const
{
    using namespace jpk::lab;
    const auto r = reading(); const auto& m = mission();
    const float s = toleranceScale (getLevel());
    const auto& a = analysis();
    std::vector<Criterion> c; bool valid = r.valid;
    for (const auto& g : m.goals)
    {
        Criterion k; k.name = g.name; k.unit = g.unit; k.reference = g.ref; k.tolerance = g.tol * s;
        switch (g.m)
        {
            case ec::Metric::WetDry:    k.yours = r.wetDryDb; break;
            case ec::Metric::TimeRatio: k.yours = (float) (a.firstMs / beatMs()); break;
            case ec::Metric::Repeats:   k.yours = (float) a.repeats; break;
            case ec::Metric::LowBand:   k.yours = (float) a.lowDb; break;
            case ec::Metric::HighBand:  k.yours = (float) a.highDb; break;
        }
        c.push_back (k);
    }
    if (m.needsBypass)
    {
        Criterion k; k.name = { "Bypassで聴き比べた", "Compared with Bypass" }; k.unit = ""; k.reference = 1.0f; k.tolerance = 0.5f;
        k.yours = bypassUsed.load() ? 1.0f : 0.0f; c.push_back (k);
    }
    return ScoreResult::from (c, valid);
}

void EchoProcessor::judge()
{
    const auto sc = currentScore();
    judgePendingAt = 0.0;
    if (! sc.valid) { hasJudged = false; return; }
    judged = sc; hasJudged = true; judgedStale = false;
    if (judged.valid && judged.passed) progress.markPassed (mission().code);
}

std::vector<jpk::lab::GuideItem> EchoProcessor::guideItems() const
{
    using jpk::lab::GuideItem; using jpk::lab::Lamp; using T = jpk::lab::Text;
    std::vector<GuideItem> g;
    const auto r = reading(); const bool ok = r.valid;
    const float mix = apvts.getRawParameterValue (pid::mix)->load();
    const auto& a = analysis();
    auto num = [] (float v, int d, const char* u) { return juce::String (v, d) + (u[0] ? juce::String (" ") + u : juce::String()); };
    {
        GuideItem it { T { "返りの量", "Repeat level" }, ok ? num (r.wetDryDb, 1, "dB") : juce::String(), Lamp::Off, {} };
        if (mix < 0.05f) it.reason = T { "Mix 0 は返りなしです", "Mix 0 means no repeats" };
        else if (ok)
        {
            if (r.wetDryDb > -8.0f)       { it.lamp = Lamp::Red;    it.reason = T { "返りが多すぎ。元の音と同じくらい聞こえます", "Too much: the repeats are as loud as the dry sound" }; }
            else if (r.wetDryDb > -12.0f) { it.lamp = Lamp::Yellow; it.reason = T { "やや多め。Bypass と聴き比べる", "A bit much. Compare with Bypass" }; }
            else                          { it.lamp = Lamp::Green; }
        }
        g.push_back (it);
    }
    {
        GuideItem it { T { "返りの回数", "Repeats" }, num ((float) a.repeats, 0, ""), Lamp::Off, {} };
        if (mix >= 0.05f)
        {
            if (a.repeats > 8)      { it.lamp = Lamp::Red;    it.reason = T { "返りが多すぎ。次のフレーズまで残って散らかります", "Too many repeats: they run into the next phrase" }; }
            else if (a.repeats > 5) { it.lamp = Lamp::Yellow; it.reason = T { "やや多め。歌ものは 2〜3 回で十分", "A bit many. For vocals 2 or 3 is enough" }; }
            else                    { it.lamp = Lamp::Green; }
        }
        g.push_back (it);
    }
    {
        GuideItem it { T { "返りの低域・高域の変化", "Change in lows / highs of repeats" }, num ((float) a.lowDb, 0, "") + " / " + num ((float) a.highDb, 0, "dB"), Lamp::Off, {} };
        if (mix >= 0.05f)
        {
            if (a.highDb > -3.0 && a.lowDb > -3.0) { it.lamp = Lamp::Yellow; it.reason = T { "返りが元の音と同じ明るさ・太さです。Low cut を上げ High cut を下げて後ろへ", "The repeats are as bright and full as the dry sound. Raise Low cut and lower High cut to push them back" }; }
            else                                   { it.lamp = Lamp::Green; }
        }
        g.push_back (it);
    }
    return g;
}

void EchoProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree root ("MSN080Echo");
    root.appendChild (apvts.copyState(), nullptr);
    root.appendChild (uiState.createCopy(), nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary (*xml, dest);
}

void EchoProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto root = juce::ValueTree::fromXml (*xml);
    auto p = root.getChildWithName (apvts.state.getType());
    if (p.isValid()) apvts.replaceState (p);
    auto ui = root.getChildWithName ("UI");
    if (ui.isValid()) uiState.copyPropertiesFrom (ui, nullptr);
    // My Mix is what a DAW session opens in (also when it was saved in Lessons: your values come back from the snapshot).
    const auto startMode = jpk::lab::ModePrefs::startMode (wrapperType == wrapperType_Standalone);
    modeA = (int) startMode; uiState.setProperty ("mode", (int) startMode, nullptr);
    compareHeld = false; playing = false; trackSrc = false;
    autoSrc = (bool) uiState.getProperty ("autoSrc", true);
    missionA = juce::jlimit (0, 3, (int) uiState.getProperty ("mission", 0));
    styleA = juce::jlimit (0, StemSynth::kNumVariations - 1, (int) uiState.getProperty ("style", 0));
    if (startMode == jpk::lab::Mode::MyMix) jpk::lab::MyMixSnapshot::restore (apvts, uiState);
    else if (! jpk::lab::MyMixSnapshot::has (uiState)) jpk::lab::MyMixSnapshot::save (apvts, uiState, kToolIds);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EchoProcessor(); }
