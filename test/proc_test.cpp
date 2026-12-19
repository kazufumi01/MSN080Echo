// Copyright (c) Johan Plus Kei, Kazufumi Nishida
// Processor-level tests: T1 mix 0 bit-exact, latency 0, bypass, T8 mode snapshot + state round trip, locks, guide lamps, demo level, calibration.
#include "PluginProcessor.h"
#include <cstdio>
#include <random>
#include <string>

static int fails = 0;
#define CHECK(c, msg) do { const bool ok_ = (c); std::printf("  %-66s %s\n", msg, ok_ ? "OK" : "FAIL"); if (! ok_) ++fails; } while (0)

static void setP (EchoProcessor& p, const char* id, float plain)
{
    auto* q = p.apvts.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (plain));
}
static juce::AudioBuffer<float> noise (int n, float amp, unsigned seed)
{
    std::mt19937 g (seed); std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    juce::AudioBuffer<float> b (2, n);
    for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, d (g) * amp);
    return b;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000.0;
    juce::MidiBuffer midi;
    auto process = [&] (EchoProcessor& p, juce::AudioBuffer<float>& io) { for (int pos = 0; pos + 256 <= io.getNumSamples(); pos += 256) { juce::AudioBuffer<float> blk (io.getArrayOfWritePointers(), 2, pos, 256); p.processBlock (blk, midi); } };

    std::printf ("T1 Mix 0 is bit exact, defaults add echoes\n");
    {
        EchoProcessor p; p.setPlayConfigDetails (2, 2, fs, 256); p.prepareToPlay (fs, 256);
        setP (p, pid::mix, 0.0f);
        auto in = noise (48000, 0.5f, 1); auto out = in; process (p, out);
        bool same = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < in.getNumSamples(); ++i) same &= (in.getSample (c, i) == out.getSample (c, i));
        CHECK (same, "mix 0: output == input");
        CHECK (p.getLatencySamples() == 0, "latency 0");
        setP (p, pid::mix, 15.0f); auto o2 = in; process (p, o2);
        bool diff = false, fin = true; for (int i = 0; i < in.getNumSamples(); ++i) { diff |= (in.getSample (0, i) != o2.getSample (0, i)); fin &= std::isfinite (o2.getSample (0, i)); }
        CHECK (diff && fin, "mix 15: echoes are added, output is finite");
    }
    std::printf ("Echo lands on the beat\n");
    {
        EchoProcessor p; p.setPlayConfigDetails (2, 2, fs, 256); p.prepareToPlay (fs, 256);
        setP (p, pid::mix, 100.0f); setP (p, pid::fb, 0.0f); setP (p, pid::note, 3.0f);   // 1/4 at the default 120 BPM = 500 ms
        juce::AudioBuffer<float> io (2, 256 * 100); io.clear(); io.setSample (0, 10, 1.0f); io.setSample (1, 10, 1.0f); process (p, io);
        int at = -1; for (int i = 20; i < io.getNumSamples(); ++i) if (std::abs (io.getSample (0, i)) > 0.5f) { at = i; break; }
        std::printf ("    echo at sample %d (expect %d)\n", at, 10 + 24000);
        CHECK (at == 10 + 24000 || at == 10 + 24001 || at == 10 + 23999, "1/4 at 120 BPM returns after 500 ms");
    }
    std::printf ("Feedback stays finite\n");
    {
        EchoProcessor p; p.setPlayConfigDetails (2, 2, fs, 256); p.prepareToPlay (fs, 256);
        setP (p, pid::mix, 100.0f); setP (p, pid::fb, 95.0f); setP (p, pid::low, 300.0f); setP (p, pid::high, 3000.0f);
        bool fin = true; float peak = 0;
        for (int n = 0; n < 6; ++n) { setP (p, pid::note, (float) n); auto in = noise (48000 * 3, 0.3f, 5); process (p, in); for (int i = 0; i < in.getNumSamples(); ++i) { const float v = in.getSample (0, i); fin &= std::isfinite (v); peak = std::max (peak, std::abs (v)); } }
        std::printf ("    peak with fb 95 %% over all notes and note changes: %.2f\n", peak);
        CHECK (fin && peak < 6.0f, "finite, no blow-up");
    }
    std::printf ("Bypass and mono input\n");
    {
        EchoProcessor p; p.setPlayConfigDetails (1, 2, fs, 256); p.prepareToPlay (fs, 256);
        setP (p, pid::mix, 100.0f); setP (p, pid::bypass, 1.0f);
        auto in = noise (256, 0.5f, 3); juce::AudioBuffer<float> io (2, 256); io.clear();
        for (int k = 0; k < 20; ++k) { io.copyFrom (0, 0, in, 0, 0, 256); p.processBlock (io, midi); }
        bool same = true; for (int i = 0; i < 256; ++i) same &= (io.getSample (0, i) == in.getSample (0, i));
        CHECK (same, "bypass passes the input unchanged");
    }
    std::printf ("T8 mode snapshot and state\n");
    {
        EchoProcessor p; p.setPlayConfigDetails (2, 2, fs, 256); p.prepareToPlay (fs, 256);
        setP (p, pid::fb, 55.0f); setP (p, pid::mix, 40.0f); setP (p, pid::note, 1.0f);
        p.setMode (jpk::lab::Mode::Lessons);
        CHECK (std::abs (p.apvts.getRawParameterValue (pid::mix)->load() - 70.0f) < 0.2f, "Lessons starts at mission 8-1 start values (mix 70)");
        setP (p, pid::mix, 10.0f);
        p.setMode (jpk::lab::Mode::MyMix);
        CHECK (std::abs (p.apvts.getRawParameterValue (pid::fb)->load() - 55.0f) < 0.2f && std::abs (p.apvts.getRawParameterValue (pid::mix)->load() - 40.0f) < 0.2f
            && std::abs (p.apvts.getRawParameterValue (pid::note)->load() - 1.0f) < 0.1f, "My Mix values come back after Lessons");
        juce::MemoryBlock mb; p.setMode (jpk::lab::Mode::Lessons); p.getStateInformation (mb);
        EchoProcessor q; q.setPlayConfigDetails (2, 2, fs, 256); q.prepareToPlay (fs, 256);
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (q.isMyMix(), "a saved Lessons session opens in My Mix (DAW)");
        CHECK (std::abs (q.apvts.getRawParameterValue (pid::fb)->load() - 55.0f) < 0.2f, "and your values are restored");
    }
    std::printf ("Guide lamps\n");
    {
        EchoProcessor p; p.setPlayConfigDetails (2, 2, fs, 256); p.prepareToPlay (fs, 256);
        setP (p, pid::mix, 0.0f);
        auto g0 = p.guideItems();
        CHECK (! g0.empty() && g0[0].lamp == jpk::lab::Lamp::Off, "mix 0: no lamp");
        setP (p, pid::mix, 100.0f); setP (p, pid::fb, 85.0f);
        auto in = noise (48000 * 8, 0.5f, 4); process (p, in);
        auto g1 = p.guideItems();
        CHECK (g1[0].lamp == jpk::lab::Lamp::Red && g1[1].lamp == jpk::lab::Lamp::Red, "mix 100, feedback 85 %: level and repeats lamps red");
    }

    std::printf ("Lessons\n");
    auto runSec = [&] (EchoProcessor& p, double sec) { juce::AudioBuffer<float> b (2, 256); for (int k = 0; k < (int) (sec * fs / 256); ++k) { b.clear(); p.processBlock (b, midi); } return b; };
    auto fresh = [&] (EchoProcessor& p, int mission) { p.setPlayConfigDetails (2, 2, fs, 256); p.prepareToPlay (fs, 256); p.setMode (jpk::lab::Mode::Lessons); p.setMission (mission); };
    {
        EchoProcessor p; fresh (p, 0);
        CHECK (runSec (p, 0.2).getMagnitude (0, 256) == 0.0f, "stopped: silence");
        p.setPlaying (true); CHECK (runSec (p, 8.0).getNumChannels() == 2 && p.reading().valid, "playing: meter has numbers");
        CHECK (! p.toolFree (pid::note) && p.toolFree (pid::mix) && ! p.toolFree (pid::fb), "8-1: time and feedback locked, mix free");
        auto wd = [&] (float fbParam) { EchoProcessor q; fresh (q, 0); setP (q, pid::mix, 30.0f); setP (q, pid::fb, fbParam); q.setPlaying (true); runSec (q, 8.0); return q.reading().wetDryDb; };
        CHECK (std::abs (wd (5.0f) - wd (80.0f)) < 1.0e-4f, "locked feedback cannot be changed");
    }
    // Demo level: every mission x style stays under peak -6 dBFS and average -18 dBFS (measured on the processed-off input)
    {
        float worstPk = -99.0f, worstAvg = -99.0f;
        for (int mi = 0; mi < 4; ++mi) for (int st = 0; st < 5; ++st)
        {
            EchoProcessor p; fresh (p, mi); p.setStyle (st); p.setPlaying (true); setP (p, pid::bypass, 1.0f);
            jpk::lab::demolevel::Meter m (fs); juce::AudioBuffer<float> b (2, 256);
            for (int k = 0; k < (int) (fs * 12 / 256); ++k) { b.clear(); p.processBlock (b, midi); if (k > (int) (fs * 1 / 256)) for (int i = 0; i < 256; ++i) m.push (b.getSample (0, i), b.getSample (1, i)); }
            worstPk = std::max (worstPk, m.peakDb()); worstAvg = std::max (worstAvg, m.rmsDb());
        }
        std::printf ("    worst peak %.2f dBFS, worst average %.2f dBFS (dry demo)\n", worstPk, worstAvg);
        CHECK (worstPk <= -5.9f && worstAvg <= -17.9f, "Demo level rule (peak <= -6, average <= -18 dBFS)");
    }
    // calibration sweeps (printed)
    {
        std::printf ("  sweep 8-1: mix -> wet/dry dB (1/4, feedback 30 %%)\n");
        for (int st = 0; st < 5; ++st)
        {
            EchoProcessor p; fresh (p, 0); p.setStyle (st); p.setLevel (2); p.setPlaying (true);
            std::string row = "    style " + std::to_string (st) + ":";
            for (float m : { 5.0f, 8.0f, 10.0f, 12.0f, 15.0f, 18.0f, 25.0f, 40.0f, 70.0f }) { setP (p, pid::mix, m); runSec (p, 8.0); char b[64]; std::snprintf (b, sizeof b, "  %.0f:%.1f", m, p.reading().wetDryDb); row += b; }
            std::printf ("%s\n", row.c_str());
        }
        EchoProcessor p; fresh (p, 3);
        for (auto [lo, hi] : std::vector<std::pair<float, float>> { { 20.0f, 20000.0f }, { 150.0f, 20000.0f }, { 300.0f, 20000.0f }, { 300.0f, 5000.0f }, { 300.0f, 3000.0f }, { 400.0f, 2500.0f }, { 500.0f, 2000.0f }, { 600.0f, 1500.0f } })
        { setP (p, pid::low, lo); setP (p, pid::high, hi); const auto& a = p.analysis(); std::printf ("    8-4 low %.0f high %.0f: lows %.1f dB highs %.1f dB\n", lo, hi, a.lowDb, a.highDb); }
        for (float f : { 5.0f, 15.0f, 20.0f, 25.0f, 30.0f, 35.0f, 40.0f, 55.0f, 70.0f }) { fresh (p, 2); setP (p, pid::fb, f); std::printf ("    8-3 fb %.0f%%: repeats %d\n", f, p.analysis().repeats); }
    }
    std::printf ("Calibration: every mission has an answer (advanced tolerance) and the start state does not pass\n");
    for (int mi = 0; mi < 4; ++mi)
    {
        const auto& ms = ec::missionAt (mi);
        for (int st = 0; st < 5; ++st)
        {
            EchoProcessor p; fresh (p, mi); p.setStyle (st); p.setLevel (2); p.setPlaying (true);
            runSec (p, 8.0);
            const auto s0 = p.currentScore();
            const bool startPasses = s0.valid && s0.passed;
            float best = 0.0f; juce::String how;
            setP (p, pid::bypass, 1.0f); runSec (p, 1.0); setP (p, pid::bypass, 0.0f);   // the Bypass comparison counts as done
            auto tryNow = [&] (const juce::String& d) { runSec (p, 8.0); const auto s = p.currentScore(); if (s.valid && s.score > best) { best = s.score; how = d; } };
            if (mi == 0) { for (float m : { 6.0f, 8.0f, 10.0f, 12.0f, 14.0f, 18.0f }) { setP (p, pid::mix, m); tryNow ("mix " + juce::String (m, 0)); } }
            else if (mi == 1) { setP (p, pid::note, 2.0f); tryNow ("note 1/8."); }
            else if (mi == 2) { for (float f : { 20.0f, 25.0f, 30.0f, 35.0f }) { setP (p, pid::fb, f); tryNow ("fb " + juce::String (f, 0)); } }
            else { for (float lo : { 250.0f, 300.0f, 400.0f }) for (float hi : { 2500.0f, 3000.0f, 4000.0f }) { setP (p, pid::low, lo); setP (p, pid::high, hi); tryNow ("low " + juce::String (lo, 0) + " high " + juce::String (hi, 0)); } }
            std::printf ("    %s style %d: start passes=%d, best %.0f (%s)\n", ms.code, st, (int) startPasses, best, how.toRawUTF8());
            CHECK (! startPasses && best >= 60.0f, (juce::String (ms.code) + " style " + juce::String (st) + ": start fails, an answer passes").toRawUTF8());
        }
    }
    std::printf (fails == 0 ? "\nALL OK\n" : "\n%d FAILED\n", fails);
    return fails == 0 ? 0 : 1;
}
