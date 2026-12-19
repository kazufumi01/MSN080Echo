// Copyright (c) Johan Plus Kei, Kazufumi Nishida
#include "PluginEditor.h"

using namespace jpk::flat;

namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
juce::String num (double v, int d) { return d <= 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, d); }
const juce::String kMinus = juce::String::fromUTF8 ("\xe2\x88\x92");
juce::String signedNum (double v, int d) { return (v < -0.0001 ? kMinus : juce::String()) + juce::String (std::abs (v), d); }
juce::String fmtDb (float v) { return v <= -89.0f ? juce::String::fromUTF8 ("\xe2\x80\x94") : signedNum (v, 1); }

const char* levelShort (int l) { static const char* n[3] { "BEG", "INT", "ADV" }; return n[juce::jlimit (0, 2, l)]; }
}


//==============================================================================
void SpectrumView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (col::panel); g.fillRect (r);
    drawCaps (g, "SPECTRUM (1/6 OCT)", { 16, 16, 260, 14 });
    {   // legend
        const float x = r.getRight() - 16.0f - 172.0f, y = 23.0f;
        g.setColour (col::sub); g.drawLine (x, y, x + 16.0f, y, 1.5f);
        g.setFont (caps (11.0f, 0.08f)); g.drawText ("BEFORE", juce::Rectangle<float> (x + 22.0f, y - 8.0f, 62.0f, 16.0f).toNearestInt(), juce::Justification::centredLeft, false);
        g.setColour (col::data); g.drawLine (x + 94.0f, y, x + 110.0f, y, 1.8f);
        g.drawText ("AFTER", juce::Rectangle<float> (x + 116.0f, y - 8.0f, 56.0f, 16.0f).toNearestInt(), juce::Justification::centredLeft, false);
    }
    const juce::Rectangle<float> a (r.getX() + 52.0f, r.getY() + 56.0f, r.getWidth() - 52.0f - 24.0f, r.getHeight() - 56.0f - 36.0f);
    const float lo = -100.0f, hi = -20.0f;
    auto yOf = [&] (float db) { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (db - lo) / (hi - lo)); };
    auto xOf = [&] (float hz) { return a.getX() + a.getWidth() * std::log2 (hz / 20.0f) / std::log2 (1000.0f); };
    for (float db = lo; db <= hi + 0.1f; db += 20.0f)
    {
        g.setColour (col::ring); g.fillRect (a.getX(), yOf (db) - 0.5f, a.getWidth(), 1.0f);
        g.setColour (col::sub); g.setFont (sans (11.0f));
        g.drawText (kMinus + juce::String ((int) -db), juce::Rectangle<float> (a.getX() - 46.0f, yOf (db) - 7.0f, 40.0f, 14.0f).toNearestInt(), juce::Justification::centredRight, false);
    }
    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        g.setColour (col::ring); g.fillRect (xOf (hz) - 0.5f, a.getY(), 1.0f, a.getHeight());
        g.setColour (col::sub); g.setFont (sans (11.0f));
        g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "k" : juce::String ((int) hz), juce::Rectangle<float> (xOf (hz) - 20.0f, a.getBottom() + 5.0f, 40.0f, 14.0f).toNearestInt(), juce::Justification::centred, false);
    }
    auto build = [&] (const std::array<float, EchoProcessor::kPts>& v, bool close)
    {
        juce::Path p;
        for (int i = 0; i < EchoProcessor::kPts; ++i)
        {
            const float x = xOf ((float) jpk::SpectrumAnalyzer::pointFreq (i)), y = yOf (v[(size_t) i]);
            if (i == 0) { if (close) { p.startNewSubPath (x, a.getBottom()); p.lineTo (x, y); } else p.startNewSubPath (x, y); } else p.lineTo (x, y);
        }
        if (close) { p.lineTo (xOf ((float) jpk::SpectrumAnalyzer::pointFreq (EchoProcessor::kPts - 1)), a.getBottom()); p.closeSubPath(); }
        return p;
    };
    g.setColour (col::sub.withAlpha (0.14f)); g.fillPath (build (inPts, true));
    g.setColour (col::sub); g.strokePath (build (inPts, false), juce::PathStrokeType (1.2f));
    g.setColour (col::data.withAlpha (0.22f)); g.fillPath (build (outPts, true));
    g.setColour (col::data); g.strokePath (build (outPts, false), juce::PathStrokeType (1.8f));
    if (! proc.signalInWindow())
    {
        g.setColour (col::sub); g.setFont (sans (13.0f));
        g.drawText (proc.isMyMix() ? "Play the DAW to see the spectrum" : "Press PLAY", a.toNearestInt(), juce::Justification::centred, false);
    }
}

void RepeatView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (col::panel); g.fillRect (r);
    const auto& an = proc.analysis();
    const bool on = proc.effective2 (pid::mix) > 0.05f;
    const float half = std::floor ((r.getWidth() - 3 * 16.0f) * 0.5f);
    drawCaps (g, "REPEATS (LEVEL OF EACH REPEAT)", { 16, 16, (int) half, 14 });
    const juce::Rectangle<float> a (r.getX() + 16.0f + 40.0f, r.getY() + 48.0f, half - 40.0f, r.getHeight() - 48.0f - 40.0f);
    const double span = std::max (an.spanMs, 2.0 * proc.beatMs());
    auto xOf = [&] (double ms) { return a.getX() + a.getWidth() * (float) std::min (1.0, ms / span); };
    auto yOf = [&] (float db) { return a.getY() + a.getHeight() * juce::jlimit (0.0f, 1.0f, -db / 40.0f); };
    g.setColour (col::ring.darker (0.3f)); g.fillRect (a);
    for (float db : { 0.0f, -10.0f, -20.0f, -30.0f, -40.0f })
    {
        g.setColour (col::ring); g.fillRect (a.getX(), yOf (db) - 0.5f, a.getWidth(), 1.0f);
        g.setColour (col::sub); g.setFont (sans (11.0f));
        g.drawText (db == 0.0f ? "0" : kMinus + juce::String ((int) -db), juce::Rectangle<float> (a.getX() - 38.0f, yOf (db) - 7.0f, 32.0f, 14.0f).toNearestInt(), juce::Justification::centredRight, false);
    }
    int beat = 0;
    for (double t = 0.0; t <= span; t += proc.beatMs(), ++beat)
    {
        g.setColour (col::target.withAlpha (beat % 4 == 0 ? 0.7f : 0.4f)); g.fillRect (xOf (t) - 0.5f, a.getY(), 1.0f, a.getHeight());
        g.setColour (col::sub); g.setFont (sans (11.0f));
        g.drawText (juce::String (beat + 1), juce::Rectangle<float> (xOf (t) - 10.0f, a.getBottom() + 5.0f, 20.0f, 14.0f).toNearestInt(), juce::Justification::centred, false);
    }
    g.setColour (col::text); g.fillRect (juce::Rectangle<float> (a.getX(), a.getY(), 3.0f, a.getHeight()));   // the dry sound
    if (on)
    {
        for (int k = 0; k < an.shown; ++k)
        {
            const float x = xOf (an.firstMs * (k + 1)), y = yOf (an.echoDb[(size_t) k]);
            if (x > a.getRight()) break;
            g.setColour (col::data); g.fillRect (juce::Rectangle<float> (x - 2.0f, y, 4.0f, a.getBottom() - y));
        }
        g.setColour (col::sub); g.setFont (sans (11.0f, true));
        g.drawText (juce::String (juce::roundToInt (an.firstMs)) + " ms  " + juce::String::fromUTF8 ("\xc3\x97") + juce::String (an.firstMs / proc.beatMs(), 2) + " beat   " + juce::String (an.repeats) + " repeats",
                    juce::Rectangle<float> (a.getX(), a.getY() - 17.0f, a.getWidth(), 14.0f).toNearestInt(), juce::Justification::centredRight, false);
    }

    const float rx = r.getX() + 16.0f * 2.0f + half;
    drawCaps (g, "SPECTRUM OF THE REPEATS (AFTER CUTS)", { (int) rx, 16, (int) half, 14 });
    const juce::Rectangle<float> plot (rx + 40.0f, r.getY() + 48.0f, half - 40.0f, r.getHeight() - 48.0f - 40.0f);
    auto fx = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log2 (hz / 20.0f) / std::log2 (1000.0f); };
    auto fy = [&] (float db) { return plot.getBottom() - plot.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };
    g.setColour (col::ring.darker (0.3f)); g.fillRect (plot);
    for (float db : { 0.0f, -20.0f, -40.0f, -60.0f })
    {
        g.setColour (col::ring); g.fillRect (plot.getX(), fy (db) - 0.5f, plot.getWidth(), 1.0f);
        g.setColour (col::sub); g.setFont (sans (11.0f));
        g.drawText (db == 0.0f ? "0" : kMinus + juce::String ((int) -db), juce::Rectangle<float> (plot.getX() - 38.0f, fy (db) - 7.0f, 32.0f, 14.0f).toNearestInt(), juce::Justification::centredRight, false);
    }
    for (float hz : { 100.0f, 1000.0f, 10000.0f })
    {
        g.setColour (col::ring); g.fillRect (fx (hz) - 0.5f, plot.getY(), 1.0f, plot.getHeight());
        g.setColour (col::sub); g.setFont (sans (11.0f));
        g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "k" : juce::String ((int) hz), juce::Rectangle<float> (fx (hz) - 20.0f, plot.getBottom() + 5.0f, 40.0f, 14.0f).toNearestInt(), juce::Justification::centred, false);
    }
    if (on)
    {
        const auto& sp = proc.irSpectrum();
        juce::Path p, line;
        for (int i = 0; i < EchoProcessor::kBands; ++i)
        {
            const float x = fx (EchoProcessor::bandFreq (i)), y = fy (sp[(size_t) i]);
            if (i == 0) { p.startNewSubPath (x, plot.getBottom()); p.lineTo (x, y); line.startNewSubPath (x, y); } else { p.lineTo (x, y); line.lineTo (x, y); }
        }
        p.lineTo (fx (EchoProcessor::bandFreq (EchoProcessor::kBands - 1)), plot.getBottom()); p.closeSubPath();
        g.setColour (col::data.withAlpha (0.22f)); g.fillPath (p);
        g.setColour (col::data); g.strokePath (line, juce::PathStrokeType (1.8f));
        g.setColour (col::target.withAlpha (0.8f));
        const float lo = proc.effective2 (pid::low), hi = proc.effective2 (pid::high);
        if (lo > 20.5f) g.fillRect (fx (lo) - 0.5f, plot.getY(), 1.0f, plot.getHeight());
        if (hi < 19990.0f) g.fillRect (fx (hi) - 0.5f, plot.getY(), 1.0f, plot.getHeight());
    }
    else { g.setColour (col::sub); g.setFont (sans (13.0f)); g.drawText ("MIX 0: no repeats", plot.toNearestInt(), juce::Justification::centred, false); }
}

//==============================================================================
EchoView::EchoView (EchoProcessor& p) : proc (p), spec (p), curve (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (spec); addAndMakeVisible (curve);
    for (auto* b : std::initializer_list<juce::Component*> { &bypassBtn, &matchBtn, &picker, &prevBtn, &nextBtn, &retryBtn, &langBtn, &modeLessonBtn, &modeMyBtn,
                                                              &levelBtn[0], &levelBtn[1], &levelBtn[2], &stopBtn, &demoBtn, &trackBtn, &songBtn, &hintBtn, &compareBtn, &roleBtn,
                                                              &judgeBtn, &revealBtn, &liveBtn, &helpBtn, &vuBtn[0], &vuBtn[1], &zoom, &credit })
        addAndMakeVisible (b);
    addAndMakeVisible (help);

    helpBtn.setClickingTogglesState (true); helpBtn.setToggleState (true, juce::dontSendNotification);
    helpBtn.onClick = [this] { helpOn = helpBtn.getToggleState(); help.hide(); repaint(); };
    for (int k = 0; k < 2; ++k)
    {
        vuBtn[k].setToggleState (k == vuSrc, juce::dontSendNotification); vuBtn[k].setShowDot (false); vuBtn[k].setTracking (0.06f);
        vuBtn[k].onClick = [this, k] { vuSrc = k; for (int m = 0; m < 2; ++m) vuBtn[m].setToggleState (m == k, juce::dontSendNotification); repaint (vuArea); };
    }
    prevBtn.setIcon (FB::Icon::Prev); nextBtn.setIcon (FB::Icon::Next); retryBtn.setIcon (FB::Icon::Retry);
    picker.onSelect = [this] (int i) { if (i != proc.getMission()) { proc.setMission (i); refreshTexts(); } };
    retryBtn.onClick = [this] { proc.retry(); refreshTexts(); };
    prevBtn.onClick  = [this] { if (proc.getMission() > 0) { proc.setMission (proc.getMission() - 1); refreshTexts(); } };
    nextBtn.onClick  = [this] { proc.setMission ((proc.getMission() + 1) % (int) ec::missions().size()); refreshTexts(); };
    langBtn.onClick  = [this] { proc.setJapanese (! proc.isJapanese()); refreshTexts(); };
    for (int i = 0; i < 3; ++i) levelBtn[i].onClick = [this, i] { proc.setLevel (i); refreshTexts(); };
    revealBtn.setClickingTogglesState (true);
    revealBtn.onClick = [this] { proc.revealed = revealBtn.getToggleState(); refreshTexts(); };
    hintBtn.onClick = [this] { proc.openHint(); refreshTexts(); };
    judgeBtn.setToggleState (true, juce::dontSendNotification); judgeBtn.onClick = [this] { judge(); };
    liveBtn.setClickingTogglesState (true);
    liveBtn.onClick = [this] { proc.setLiveScore (liveBtn.getToggleState()); refreshTexts(); };
    modeMyBtn.onClick = [this] { proc.setMode (jpk::lab::Mode::MyMix); applyMode(); };
    modeLessonBtn.onClick = [this] { proc.setMode (jpk::lab::Mode::Lessons); applyMode(); };
    compareBtn.onStateChange = [this] { proc.compareHeld = compareBtn.isDown(); };
    roleBtn.onClick = [this]
    {
        juce::PopupMenu m;
        for (int i = 0; i < jpk::lab::kNumRoles; ++i) m.addItem (i + 1, u8 (jpk::lab::roleName (i, false)), true, i == proc.getRole());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&roleBtn), [this] (int r) { if (r > 0) { proc.setRole (r - 1); refreshTexts(); } });
    };
    songBtn.onClick = [this]
    {
        juce::PopupMenu m;
        for (int s = 0; s < StemSynth::kNumVariations; ++s) m.addItem (s + 1, StemSynth::variationName (s, false), true, s == proc.getStyle());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&songBtn), [this] (int r) { if (r > 0) { proc.setStyle (r - 1); refreshTexts(); } });
    };
    stopBtn.onClick = [this] { if (! proc.isTrackSource()) proc.setPlaying (! proc.isPlaying()); };
    demoBtn.onClick = [this] { proc.setTrackSource (false); refreshTexts(); };
    trackBtn.onClick = [this] { proc.setTrackSource (true); refreshTexts(); };
    bypassBtn.setClickingTogglesState (true);
    bypassAtt = std::make_unique<BA> (proc.apvts, pid::bypass, bypassBtn);
    matchBtn.setTracking (0.04f); songBtn.setTracking (0.02f);
    matchBtn.onClick = [this] { if (auto* pr = proc.apvts.getParameter (pid::matchLvl)) pr->setValueNotifyingHost (pr->getValue() > 0.5f ? 0.0f : 1.0f); };
    bypassBtn.setTracking (0.05f);
    compareBtn.setTracking (0.05f);

    const char* ids[4] { pid::mix, pid::fb, pid::low, pid::high };
    const AK::Size sizes[4] { AK::Size::Large, AK::Size::Large, AK::Size::Small, AK::Size::Small };
    const char* names[4] { "MIX", "FEEDBACK", "LOW CUT", "HIGH CUT" };
    const char* units[4] { "%", "%", "", "" };
    const double defs[4] { 15.0, 30.0, 20.0, 20000.0 };
    for (size_t i = 0; i < 4; ++i)
    {
        knobs[i] = std::make_unique<AK> (sizes[i]);
        knobs[i]->setCaption (names[i], units[i]);
        knobs[i]->setDoubleClickReturnValue (true, defs[i]);
        addAndMakeVisible (*knobs[i]);
        knobAtt[i] = std::make_unique<SA> (proc.apvts, ids[i], *knobs[i]);
    }
    for (int t = 0; t < 6; ++t)
    {
        typeBtn[t].setClickingTogglesState (false); addAndMakeVisible (typeBtn[t]);
        typeBtn[t].onClick = [this, t] { if (! proc.toolFree (pid::note)) return; if (auto* q = proc.apvts.getParameter (pid::note)) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) t)); q->endChangeGesture(); } };
    }
    lastHash = toolsHash();
    setupHelp();
    help.toFront (false);
    refreshTexts();
    startTimerHz (30);
}

EchoView::~EchoView() { proc.compareHeld = false; stopTimer(); setLookAndFeel (nullptr); }

void EchoView::refreshPicker()
{
    std::vector<LessonPicker::Item> items;
    for (size_t i = 0; i < ec::missions().size(); ++i)
        items.push_back ({ ec::missions()[i].code, ec::shortName ((int) i), proc.getProgress().isPassed (ec::missions()[i].code) });
    picker.set (std::move (items), proc.getMission());
}

void EchoView::refreshTexts()
{
    const bool j = ja();
    refreshPicker();
    for (int i = 0; i < 3; ++i) levelBtn[i].setToggleState (i == proc.getLevel(), juce::dontSendNotification);
    prevBtn.setEnabled (proc.getMission() > 0);
    revealBtn.setToggleState (proc.revealed, juce::dontSendNotification);
    langBtn.setButtonText (j ? "JA" : "EN");
    hintBtn.setButtonText ("HINT " + juce::String (proc.hints.opened) + " / 3");
    hintBtn.setEnabled (proc.hints.canOpenMore());
    liveBtn.setToggleState (proc.isLiveScore(), juce::dontSendNotification);
    roleBtn.setButtonText (u8 (jpk::lab::roleName (proc.getRole(), false)));
    applyMode();
    resized();
    repaint();
}

void EchoView::applyMode()
{
    const bool mm = proc.isMyMix();
    lastMode = mm ? 0 : 1;
    modeMyBtn.setToggleState (mm, juce::dontSendNotification);
    modeLessonBtn.setToggleState (! mm, juce::dontSendNotification);
    for (auto* c : std::initializer_list<juce::Component*> { &prevBtn, &picker, &nextBtn, &levelBtn[0], &levelBtn[1], &levelBtn[2], &retryBtn, &revealBtn, &judgeBtn, &liveBtn, &hintBtn, &stopBtn, &demoBtn, &trackBtn, &songBtn })
        c->setVisible (! mm);
    judgeBtn.setVisible (! mm);
    compareBtn.setVisible (mm); roleBtn.setVisible (mm);
    const char* ids[4] { pid::mix, pid::fb, pid::low, pid::high };
    for (size_t i = 0; i < 4; ++i) knobs[i]->setEnabled (proc.toolFree (ids[i]));
    for (auto& b : typeBtn) b.setEnabled (proc.toolFree (pid::note));
    resized(); repaint();
}

void EchoView::judge()
{
    const double now = juce::Time::getMillisecondCounterHiRes(), ready = proc.lastToolChange + 6500.0;   // the 6 s measuring window must settle
    if (now < ready) { proc.judgePendingAt = ready; repaint(); return; }
    proc.judge();
    repaint();
}

float EchoView::toolsHash() const
{
    float h = 0.0f, k = 1.0f;
    for (auto* id : { pid::note, pid::mix, pid::fb, pid::low, pid::high, pid::bypass }) { h += k * proc.apvts.getRawParameterValue (id)->load(); k *= 1.37f; }
    return h;
}

void EchoView::timerCallback()
{
    if (lastMode != (proc.isMyMix() ? 0 : 1) || proc.getMission() != lastMission) { lastMission = proc.getMission(); refreshTexts(); }
    if (proc.isMyMix()) guide = proc.guideItems();
    reading = proc.reading();
    score = proc.currentScore();
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float h = toolsHash();
    if (h != lastHash) { lastHash = h; proc.lastToolChange = now; if (proc.hasJudged) proc.judgedStale = true; }
    if (proc.judgePendingAt > 0.0 && now >= proc.judgePendingAt) judge();
    if (! proc.isMyMix() && proc.isLiveScore() && score.valid && score.passed && ! proc.getProgress().isPassed (proc.mission().code))
    { proc.getProgress().markPassed (proc.mission().code); refreshPicker(); }
    judgeBtn.setEnabled (proc.judgePendingAt <= 0.0);
    matchBtn.setToggleState (proc.apvts.getRawParameterValue (pid::matchLvl)->load() > 0.5f, juce::dontSendNotification);
    // SOURCE: the selected source is the white (hot) one; STOP / PLAY is for the demo only
    const bool tr_ = proc.isTrackSource(), pl = proc.isPlaying();
    demoBtn.setSkin (tr_ ? FB::Skin::Panel : FB::Skin::Hot); trackBtn.setSkin (tr_ ? FB::Skin::Hot : FB::Skin::Panel);
    demoBtn.setToggleState (! tr_, juce::dontSendNotification); trackBtn.setToggleState (tr_, juce::dontSendNotification);
    stopBtn.setIcon (pl ? FB::Icon::Stop : FB::Icon::Play); stopBtn.setSmallCaption (pl ? "STOP" : "PLAY"); stopBtn.setEnabled (! tr_);
    {
        auto nm = juce::String (StemSynth::variationName (proc.getStyle(), false)).fromFirstOccurrenceOf (". ", false, false).replace (" (", u8 (" \xc2\xb7 ")).replace (")", "");
        songBtn.setButtonText (tr_ ? juce::String ("DAW TRACK INPUT") : (pl ? u8 ("\xe2\x96\xb6 ") : juce::String()) + nm);
        songBtn.setEnabled (! tr_);
    }
    vuShown = (vuSrc == 0 ? proc.vuInDb() : proc.vuDb()) + 18.0f;
    { const int ty = (int) std::lround (proc.effective2 (pid::note)); for (int t = 0; t < 6; ++t) typeBtn[t].setToggleState (t == ty, juce::dontSendNotification); }
    spec.update();
    repaint (cardArea); repaint (vuArea); repaint (readoutArea); repaint (judgeArea); curve.repaint();
}

//==============================================================================
void EchoView::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    drawTopBar (g, barArea);
    {   // brand
        auto b = barArea.reduced (12, 0).withWidth (224);
        g.setColour (col::text); g.setFont (caps (14.0f, 0.08f));
        g.drawText ("MSN080 ECHO", b.removeFromTop (barArea.getHeight() / 2 + 4).withTrimmedTop (4), juce::Justification::bottomLeft, false);
        g.setColour (col::sub); g.setFont (sans (11.0f));
        g.drawText (u8 ("Mix Study Note \xc2\xb7 Echo \xc2\xb7 v" JucePlugin_VersionString), b, juce::Justification::topLeft, false);
    }
    for (int i = 0; i < 4; ++i) if (sepX[i] > 0) drawBarSeparator (g, sepX[i], barArea);
    drawPanel (g, cardArea);
    if (proc.isMyMix()) paintLeftMyMix (g); else paintLeftLesson (g);
    paintVU (g); paintReadout (g);
    if (proc.isMyMix()) paintGuide (g); else paintJudge (g);
    paintDialsPanel (g);
}

juce::String EchoView::criteriaName (const juce::String& s) const
{
    juce::String out; int depth = 0;
    for (auto it = s.getCharPointer(); ! it.isEmpty(); ++it)
    {
        const auto c = *it;
        if (c == 0xFF08 || c == '(') { ++depth; continue; }
        if (c == 0xFF09 || c == ')') { depth = juce::jmax (0, depth - 1); continue; }
        if (depth == 0) out += juce::String::charToString (c);
    }
    return out.trim();
}

void EchoView::paintLeftLesson (juce::Graphics& g)
{
    const auto& m = proc.mission();
    const bool j = ja();
    g.setColour (col::target); g.setFont (mono (13.0f, true));
    g.drawText (juce::String (m.code) + u8 (" \xc2\xb7 ") + levelShort (proc.getLevel()), codeR, juce::Justification::centredLeft, false);
    drawLines (g, m.title.get (j), titleR, sans (18.0f, true), col::text, 2, 1.4f);
    drawCaps (g, "MISSION", missionLabelR);
    const auto& st = ec::stepsAt (proc.getMission());
    for (int i = 0; i < 4; ++i)
    {
        auto row = stepR[i];
        const auto chip = row.removeFromLeft (dim::chip).removeFromTop (dim::chip).translated (0, 0);
        g.setColour (col::hotBg); g.fillRect (chip);
        g.setColour (col::hotFg); g.setFont (mono (12.0f, true)); g.drawText (juce::String (i + 1), chip, juce::Justification::centred, false);
        row.removeFromLeft (10);
        drawLines (g, st.s[(size_t) i].get (j).replace ("**", ""), row.withTrimmedTop (0), sans (15.0f), col::text, 2, 1.2f);
    }
    {   // PASS CRITERIA: amber rule at the left, name over mono numbers
        g.setColour (col::target); g.fillRect (critR.getX(), critR.getY(), 3, critR.getHeight());
        auto c = critR.withTrimmedLeft (13);
        drawCaps (g, "PASS CRITERIA", c.removeFromTop (18), col::target);
        const float s = jpk::lab::toleranceScale (proc.getLevel());
        for (const auto& gl : m.goals)
        {
            auto row = c.removeFromTop (34);
            g.setColour (col::target); g.setFont (sans (13.0f));   // item name = amber, number = white
            g.drawFittedText (criteriaName (gl.name.get (j)), row.removeFromTop (17), juce::Justification::centredLeft, 1, 0.9f);
            g.setColour (col::text); g.setFont (mono (13.0f));
            g.drawText (num (gl.ref, gl.decimals) + u8 (" \xc2\xb1 ") + num (gl.tol * s, gl.decimals) + (gl.unit[0] ? juce::String (" ") + gl.unit : juce::String()), row, juce::Justification::centredLeft, false);
        }
    }
    drawCaps (g, "SOURCE", sourceLabelR);
    {   // AUTO checkbox
        auto a = autoR; auto box = a.removeFromLeft (14).withSizeKeepingCentre (11, 11).toFloat();
        if (proc.isAutoSource()) { g.setColour (col::text); g.fillRect (box); } else { g.setColour (col::sub); g.drawRect (box, 1.0f); }
        g.setColour (col::sub); g.setFont (sans (11.0f));
        g.drawText (u8 ("AUTO \xc2\xb7 DAW PLAY \xe2\x86\x92 TRACK") , a.withTrimmedLeft (6), juce::Justification::centredLeft, false);
    }
    drawCaps (g, "LISTEN", listenLabelR);
    if (proc.hints.opened > 0)
    {
        const int n = juce::jmin (proc.hints.opened, 3);
        auto r = hintTextR;
        drawCaps (g, "HINT " + juce::String (n), r.removeFromTop (14), col::target);
        g.setColour (col::text); g.setFont (sans (12.0f));
        g.drawFittedText (m.hints[(size_t) (n - 1)].get (j), r, juce::Justification::topLeft, 3, 0.95f);
    }
    {
        const int total = (int) ec::missions().size();
        int passed = 0;
        for (int i = 0; i < total; ++i) if (proc.getProgress().isPassed (ec::missions()[(size_t) i].code)) ++passed;
        g.setColour (col::ring); g.fillRect (progBarR);
        g.setColour (col::sub); g.fillRect (progBarR.withWidth (progBarR.getWidth() * passed / juce::jmax (1, total)));
        g.setFont (sans (11.0f)); g.drawText ("COURSE " + juce::String (passed) + " / " + juce::String (total), progLabelR, juce::Justification::centredLeft, false);
    }
}

void EchoView::paintLeftMyMix (juce::Graphics& g)
{
    const bool j = ja();
    g.setColour (col::target); g.setFont (mono (13.0f, true)); g.drawText ("MY MIX", codeR, juce::Justification::centredLeft, false);
    drawLines (g, tr ("自分の曲のディレイ", "Delay on your track"), titleR, sans (18.0f, true), col::text, 2, 1.4f);
    g.setColour (col::text.withAlpha (0.9f)); g.setFont (sans (13.0f));
    g.drawFittedText (tr ("DAW の入力にそのままかかります。点数や判定はありません。Time は DAW のテンポに合わせた音符で選びます。センドバスなら Mix 100 %、インサートなら 10〜20 % から。Bypass と聴き比べます。",
                          "Runs on the DAW input as a real delay. No score, no judging. Time is a note value at the DAW tempo. On a send bus set Mix to 100 %; as an insert start at 10 to 20 %. Compare with Bypass."),
                      descR, juce::Justification::topLeft, 6, 0.95f);
    drawCaps (g, "TRACK ROLE", roleLabelR);
    drawCaps (g, "CHECKPOINTS", checkR.withHeight (14));
    auto r = checkR.withTrimmedTop (22);
    for (const auto& it : guide)
    {
        auto row = r.removeFromTop (28);
        if (row.getHeight() < 28) break;
        const auto dot = row.removeFromLeft (20).toFloat();
        drawDot (g, dot.getCentreX(), dot.getCentreY(), 10.0f, jpk::lab::lampColour (it.lamp));
        auto vr = row.removeFromRight (84);
        g.setColour (col::text); g.setFont (sans (13.0f)); g.drawText (it.name.get (j), row, juce::Justification::centredLeft, false);
        g.setColour (col::sub); g.setFont (mono (12.0f)); g.drawText (it.value.isEmpty() ? u8 ("\xe2\x80\x94") : it.value, vr, juce::Justification::centredRight, false);
    }
    drawCaps (g, "LISTEN", listenLabelR);
}

void EchoView::paintDialsPanel (juce::Graphics& g)
{
    drawPanel (g, dialsArea);
    drawCaps (g, "DELAY", { dialsArea.getX() + 16, dialsArea.getY() + 16, 200, 14 });
    const auto nameR = juce::Rectangle<int> (typeBtn[0].getX(), knobs[0]->getY() + AK::kDialBand + 10 + 28 + 1, typeBtn[1].getRight() - typeBtn[0].getX(), 16);
    g.setColour (col::sub); g.setFont (sans (11.0f).withExtraKerningFactor (0.03f));
    g.drawText ("TIME", nameR, juce::Justification::centred, false);
    if (! typeBtn[0].isEnabled()) { g.setFont (caps (10.0f, 0.08f)); g.drawText (u8 ("\xe2\x80\xa2 LOCKED"), nameR.translated (0, 17), juce::Justification::centred, false); }
}

void EchoView::paintVU (juce::Graphics& g)
{
    drawPanel (g, vuArea);
    drawCaps (g, "VU METER", { vuArea.getX() + 16, vuArea.getY() + 16, 100, 14 });
    VUSpec s;
    auto frac = [] (double db) { return (float) (100.0 * std::pow (10.0, db / 20.0) / 141.25); };
    {
        for (int d : { -20, -10, -5, 0, 3 }) s.ticks.push_back ({ frac (d), d > 0 ? "+" + juce::String (d) : (d == 0 ? juce::String ("0") : kMinus + juce::String (-d)), d >= 0 });
        s.hotFrom = frac (0.0); s.hotTo = 1.0f;
        s.needle = juce::jlimit (0.0f, 1.0f, frac ((double) vuShown));
        s.valueText = vuShown > -40.0f ? signedNum (vuShown, 1) + " VU" : u8 ("\xe2\x80\x94");
    }
    drawFlatVU (g, juce::Rectangle<int> (vuArea.getX() + 16, vuArea.getY() + 48, vuArea.getWidth() - 32, vuArea.getHeight() - 56), s);
}

void EchoView::paintReadout (juce::Graphics& g)
{
    drawPanel (g, readoutArea);
    drawCaps (g, "READOUT", { readoutArea.getX() + 16, readoutArea.getY() + 16, 100, 14 });
    helpCells.clear();
    const bool ok = reading.valid;
    const auto dash = u8 ("\xe2\x80\x94");
    auto cell = [&] (int col_, int row, const juce::String& label, const juce::String& value)
    {
        if (label.isEmpty()) return;
        juce::Rectangle<int> c (readoutArea.getX() + 16 + col_ * 124, readoutArea.getY() + 48 + row * 44, 124, 40);
        helpCells.push_back ({ c, label });
        g.setColour (col::sub); g.setFont (sans (11.0f)); g.drawText (label, c.removeFromTop (15), juce::Justification::centredLeft, false);
        g.setColour (col::text); g.setFont (mono (22.0f)); g.drawText (value, c, juce::Justification::centredLeft, false);
    };
    const auto& an = proc.analysis();
    const bool mixOn = proc.effective2 (pid::mix) > 0.05f;
    cell (0, 0, "Wet / Dry", ok ? signedNum (reading.wetDryDb, 1) + " dB" : dash);
    cell (1, 0, "Echo time", mixOn ? juce::String (juce::roundToInt (an.firstMs)) + " ms" : dash);
    cell (0, 1, "Repeats", mixOn ? juce::String (an.repeats) : dash);
    cell (1, 1, "Tempo", juce::String (proc.bpm(), 0) + " BPM");
    cell (0, 2, "Lows in repeats", mixOn ? signedNum (an.lowDb, 1) + " dB" : dash);
    cell (1, 2, "Highs in repeats", mixOn ? signedNum (an.highDb, 1) + " dB" : dash);
}

juce::String EchoView::helpTextFor (const juce::String& k) const
{
    if (k == "Wet / Dry")        return tr ("返りの量。処理後から元の音を引いた「返りだけ」の音量が、元の音よりどれだけ小さいか（dB）。−14 dB 前後なら、あるのが分かる程度。−8 dB より大きいと元の音とぶつかります。", "The amount of repeats: how far the repeats alone (output minus the dry sound) sit below the dry sound (dB). Around −14 dB you just notice them. Louder than −8 dB and they fight the dry sound.");
    if (k == "Echo time")        return tr ("最初の返りが来るまでの時間（ms）。音符（Time）とテンポから決まります。1 拍 = 60000 ÷ BPM ms。", "Time until the first repeat (ms). Set by the note value (Time) and the tempo. One beat = 60000 ÷ BPM ms.");
    if (k == "Repeats")          return tr ("返りの回数。最初の返りから −30 dB まで下がる前の数。Feedback が大きいほど増えます。歌ものは 2〜3 回で十分。", "Number of repeats before they fall 30 dB below the first. More Feedback = more repeats. For vocals 2 or 3 is enough.");
    if (k == "Lows in repeats")  return tr ("返りの 300 Hz 以下が、カットなしに比べて何 dB 下がったか（0 = そのまま）。Low cut で下げます。−9 dB 前後で低音のモヤが取れます。", "How many dB the repeats below 300 Hz are down against no cut (0 = untouched). Lower it with Low cut. Around −9 dB the low haze is gone.");
    if (k == "Highs in repeats") return tr ("返りの 3 kHz 以上が、カットなしに比べて何 dB 下がったか（0 = そのまま）。High cut で下げて、返りを暗く後ろへ。", "How many dB the repeats above 3 kHz are down against no cut (0 = untouched). Lower it with High cut to push the repeats back, darker.");
    if (k == "Tempo")            return tr ("Time の計算に使うテンポ。練習モードでは素材のテンポ、自分の曲では DAW のテンポ（取得できないときは 120）。", "The tempo used for Time: the demo loop's in Lessons, the DAW's in My Mix (120 if the host gives none).");
    return {};
}

void EchoView::mouseMove (const juce::MouseEvent& e)
{
    const auto p = e.getEventRelativeTo (this).getPosition();
    if (! proc.isMyMix() && autoR.contains (p))
    {
        help.showAt (autoR, "AUTO", tr ("オンにすると、DAW が再生を始めたときデモを自動で止めて TRACK に切り替えます。", "On: when the DAW starts playing, the demo stops and the input switches to TRACK."));
        return;
    }
    for (const auto& hc : helpCells)
        if (hc.first.contains (p)) { help.showAt (hc.first, hc.second, helpTextFor (hc.second)); return; }
    help.hide();
}
void EchoView::mouseExit (const juce::MouseEvent&) { help.hide(); }
void EchoView::mouseDown (const juce::MouseEvent& e)
{
    if (! proc.isMyMix() && autoR.contains (e.getPosition())) { proc.setAutoSource (! proc.isAutoSource()); repaint (autoR); }
}

void EchoView::setupHelp()
{
    help.isOn = [this] { return helpOn; };
    help.isJa = [this] { return ja(); };
    jpk::flat::CommonControls c;
    c.help = &helpBtn; c.live = &liveBtn; c.stop = &stopBtn; c.demo = &demoBtn; c.track = &trackBtn; c.bypass = &bypassBtn; c.match = &matchBtn;
    c.judge = &judgeBtn; c.answer = &revealBtn; c.retry = &retryBtn; c.lang = &langBtn; c.lesson = &modeLessonBtn; c.myMix = &modeMyBtn; c.prev = &prevBtn; c.next = &nextBtn;
    c.vuIn = &vuBtn[0]; c.vuOut = &vuBtn[1]; c.hint = &hintBtn; c.compare = &compareBtn; c.role = &roleBtn; c.song = &songBtn; c.picker = &picker; c.zoom = &zoom;
    for (int i = 0; i < 3; ++i) c.level[i] = &levelBtn[i];
    c.stopTitle = [this] { return proc.isPlaying() ? juce::String ("STOP") : juce::String ("PLAY"); };
    c.hintTitle = [this] { return "HINT " + juce::String (proc.hints.opened) + " / 3"; };
    c.langTitle = [this] { return ja() ? juce::String ("JA") : juce::String ("EN"); };
    attachCommonHelp (help, c);
    const char* names[4] { "MIX", "FEEDBACK", "LOW CUT", "HIGH CUT" };
    const char* ja_[4] {
        "ディレイに送る量。0 で返りなし、上げるほど返りが増えます。センドなら 100 %。",
        "返りをもう一度ディレイに戻す量。大きいほど返る回数が増えます。",
        "返りの低域を削ります。返るたびに細くなり、低音のモヤが取れます。",
        "返りの高域を削ります。返るたびに暗くなり、返りが後ろへ遠のきます。" };
    const char* en_[4] {
        "How much goes to the delay. 0 = no repeats; more = louder repeats. 100 % when used as a send.",
        "How much of the repeats goes back into the delay. More = more repeats.",
        "Cuts the lows of the repeats. Each repeat gets thinner, clearing low-end mud.",
        "Cuts the highs of the repeats. Each repeat gets darker and sits further back." };
    for (size_t i = 0; i < 4; ++i) help.attach (*knobs[i], juce::String (names[i]), u8 (ja_[i]), u8 (en_[i]));
    const char* tn[6] { "TIME 1/16", "TIME 1/8", "TIME 1/8.", "TIME 1/4", "TIME 1/4.", "TIME 1/2" };
    const char* tj[6] { "16分音符の長さの返り。細かく速い返りです。", "8分音符の長さの返り。1 拍の半分です。", "付点8分の返り。1 拍の 0.75 倍で、拍の間に入ります。", "4分音符の長さの返り。1 拍ちょうどです。", "付点4分の返り。1 拍の 1.5 倍です。", "2分音符の長さの返り。2 拍で、ゆったり返ります。" };
    const char* te[6] { "Repeats a 16th note apart: fine and fast.", "Repeats an eighth note apart: half a beat.", "Dotted eighth: 0.75 of a beat, landing between the beats.", "Quarter note: exactly one beat.", "Dotted quarter: 1.5 beats.", "Half note: two beats, relaxed repeats." };
    for (int t = 0; t < 6; ++t) help.attach (typeBtn[t], juce::String (tn[t]), u8 (tj[t]), u8 (te[t]));
}

void EchoView::paintGuide (juce::Graphics& g)
{
    drawPanel (g, judgeArea);
    drawCaps (g, "GUIDE", { judgeArea.getX() + 16, judgeArea.getY() + 16, 100, 14 });
    auto r = judgeArea.reduced (16, 0).withTrimmedTop (48).withTrimmedBottom (16);
    g.setColour (col::sub); g.setFont (sans (12.0f));
    g.drawFittedText (tr ("目安です。点数ではありません。", "A rule of thumb, not a score."), r.removeFromTop (18), juce::Justification::topLeft, 1);
    r.removeFromTop (8);
    bool any = false;
    for (const auto& it : guide)
    {
        if (it.lamp != jpk::lab::Lamp::Yellow && it.lamp != jpk::lab::Lamp::Red) continue;
        any = true;
        auto row = r.removeFromTop (62);
        const auto dot = row.removeFromLeft (22).removeFromTop (22).toFloat();
        drawDot (g, dot.getCentreX(), dot.getCentreY(), 10.0f, jpk::lab::lampColour (it.lamp));
        g.setColour (col::text); g.setFont (sans (13.0f, true));
        g.drawText (it.name.get (ja()) + "  " + it.value, row.removeFromTop (20), juce::Justification::centredLeft, false);
        g.setColour (col::sub); g.setFont (sans (12.0f));
        g.drawFittedText (it.reason.get (ja()), row, juce::Justification::topLeft, 2);
    }
    if (! any)
    {
        g.setColour (reading.valid ? col::text : col::sub); g.setFont (sans (14.0f));
        g.drawFittedText (reading.valid ? tr ("気になる点はありません。", "Nothing stands out.") : tr ("再生すると表示されます（約0.2秒〜）。", "Play to see the guide."), r.removeFromTop (44), juce::Justification::topLeft, 2);
    }
}

void EchoView::paintJudge (juce::Graphics& g)
{
    drawPanel (g, judgeArea);
    drawCaps (g, "JUDGE", { judgeArea.getX() + 16, judgeArea.getY() + 16, 100, 14 });
    auto r = judgeArea.reduced (16, 0).withTrimmedTop (48).withTrimmedBottom (16 + dim::btnH + 12);
    const bool live = proc.isLiveScore();
    auto note = [&] (const juce::String& t, juce::Colour c = col::text) { g.setColour (c); g.setFont (sans (15.0f)); g.drawFittedText (t, r, juce::Justification::topLeft, 6, 0.95f); };
    if (! live && proc.judgePendingAt > 0.0) { note (tr ("判定中…（数字が落ち着くまで数秒お待ちください）", "Judging... (a few seconds while the numbers settle)"), col::target); return; }
    if (! score.valid)
    {
        note (proc.isTrackSource() ? tr ("DAW を再生すると判定できます。Bypass 中は音量差は測れません。", "Play the DAW to judge. The level difference is not measured while Bypass is on.")
              : (proc.isPlaying() ? tr ("数字が出るまで少しお待ちください（最大 6 秒）。Bypass 中は音量差は測れません。", "Wait for the numbers (up to 6 s). The level difference is not measured while Bypass is on.")
                                  : tr ("PLAY を押すと判定できます。", "Press PLAY: judging needs sound.")), col::sub);
        return;
    }
    if (! live && ! proc.hasJudged) { note (tr ("耳とメーターで設定できたら［JUDGE］を押します。", "Set it by ear and meter, then press [JUDGE].")); return; }
    const auto& sc = shownScore();
    if (! live && proc.judgedStale)
    {
        g.setColour (col::target); g.setFont (sans (12.0f));
        g.drawFittedText (tr ("設定を変えました。もう一度［JUDGE］を押してください（下は前回）。", "Settings changed. Press JUDGE again (below: the last one)."), r.removeFromTop (34), juce::Justification::topLeft, 2);
    }
    g.setColour (sc.passed ? col::text : col::target); g.setFont (mono (26.0f, true));
    g.drawText ((sc.passed ? u8 ("\xe2\x9c\x93 PASS ") : juce::String ("RETRY ")) + juce::String (juce::roundToInt (sc.score)) + " / 100", r.removeFromTop (34), juce::Justification::centredLeft, false);
    const int rowH = proc.revealed ? 34 : 44;
    for (const auto& it : sc.items)
    {
        auto row = r.removeFromTop (rowH);
        g.setColour (col::text); g.setFont (sans (12.0f));
        g.drawFittedText (criteriaName (it.name.get (ja())), row.removeFromTop (16), juce::Justification::centredLeft, 1, 0.9f);
        auto bar = row.removeFromTop (8).toFloat();
        g.setColour (col::ring); g.fillRect (bar);
        const float cx = bar.getCentreX(), half = bar.getWidth() * 0.5f;
        const float e = juce::jlimit (-2.5f, 2.5f, it.error() / it.tolerance);
        g.setColour (it.ok() ? col::data : col::target);
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (std::min (cx, cx + e / 2.5f * half), bar.getY(), std::max (cx, cx + e / 2.5f * half) + 1.0f, bar.getBottom()));
        g.setColour (col::target);
        g.fillRect (cx - half / 2.5f, bar.getY() - 2.0f, 1.0f, bar.getHeight() + 4.0f); g.fillRect (cx + half / 2.5f, bar.getY() - 2.0f, 1.0f, bar.getHeight() + 4.0f);
        g.setColour (col::text); g.fillRect (cx - 0.5f, bar.getY() - 3.0f, 1.0f, bar.getHeight() + 6.0f);
        if (! proc.revealed)
        {
            const int dec = it.unit.isEmpty() ? 1 : 2;
            g.setColour (col::sub); g.setFont (mono (11.0f));
            g.drawText (juce::String ("TARGET ") + juce::String (it.reference, dec) + "  YOURS " + juce::String (it.yours, dec) + u8 ("  TOL \xc2\xb1") + juce::String (it.tolerance, dec), row, juce::Justification::centredLeft, false);
        }
    }
    r.removeFromTop (6);
    if (proc.revealed)
    {
        g.setColour (col::sub); g.setFont (sans (12.0f));
        g.drawFittedText (ec::answerAt (proc.getMission()).get (ja()) + tr ("\n結果が合えば、別の設定でも正解です。", "\nAny other setting that reaches the result also passes."), r, juce::Justification::topLeft, 4, 0.95f);
    }
    else if (sc.passed) { g.setColour (col::text); g.setFont (sans (12.0f)); g.drawFittedText (tr ("合格！ 次のレッスンへ進めます。", "Passed! You can go on to the next lesson."), r, juce::Justification::topLeft, 2); }
}

//==============================================================================
void EchoView::resized()
{
    const int W = getWidth(), H = getHeight();
    barArea = { dim::outerX, dim::outerTop, W - 2 * dim::outerX, dim::barH };
    const int top = barArea.getBottom() + dim::panelGap, bottom = H - 24;
    cardArea = { dim::outerX, top, dim::leftW, bottom - top };
    const int rx = W - dim::outerX - dim::rightW;
    vuArea = { rx, top, dim::rightW, 220 };
    readoutArea = { rx, vuArea.getBottom() + dim::panelGap, dim::rightW, 184 };
    judgeArea = { rx, readoutArea.getBottom() + dim::panelGap, dim::rightW, bottom - (readoutArea.getBottom() + dim::panelGap) };
    const int cx = cardArea.getRight() + dim::panelGap, cw = rx - dim::panelGap - cx;
    spec.setBounds (cx, top, cw, 250);
    curve.setBounds (cx, spec.getBottom() + dim::panelGap, cw, 236);
    dialsArea = { cx, curve.getBottom() + dim::panelGap, cw, bottom - (curve.getBottom() + dim::panelGap) };
    credit.setBounds (W - dim::outerX - 240, H - 22, 240, 16);
    help.setBounds (getLocalBounds()); help.toFront (false);

    // ---- top bar
    for (auto& s : sepX) s = 0;
    {
        const bool mm = proc.isMyMix();
        auto h = barArea.reduced (12, 6);
        h.removeFromLeft (224); sepX[0] = h.getX(); h.removeFromLeft (13);
        modeLessonBtn.setBounds (h.removeFromLeft (84)); h.removeFromLeft (dim::btnGap); modeMyBtn.setBounds (h.removeFromLeft (84));
        langBtn.setBounds (h.removeFromRight (44)); h.removeFromRight (dim::btnGap);
        zoom.setBounds (h.removeFromRight (62)); h.removeFromRight (dim::btnGap);
        if (! mm) { retryBtn.setBounds (h.removeFromRight (96)); h.removeFromRight (dim::groupGap); }
        else h.removeFromRight (dim::groupGap);
        sepX[3] = h.getRight() + 6;
        if (! mm)
        {
            h.removeFromLeft (dim::groupGap); sepX[1] = h.getX(); h.removeFromLeft (13);
            prevBtn.setBounds (h.removeFromLeft (32)); h.removeFromLeft (dim::btnGap);
            picker.setBounds (h.removeFromLeft (340)); h.removeFromLeft (dim::btnGap);
            nextBtn.setBounds (h.removeFromLeft (32));
            h.removeFromLeft (dim::groupGap); sepX[2] = h.getX(); h.removeFromLeft (13);
            for (int i = 0; i < 3; ++i) { levelBtn[i].setBounds (h.removeFromLeft (52)); h.removeFromLeft (dim::btnGap); }
        }
    }

    // ---- dials
    {
        const int slot[5] { 224, 112, 112, 88, 88 };   // TIME (2 x 3), MIX, FEEDBACK, LOW CUT, HIGH CUT
        int total = 0; for (int s : slot) total += s;
        int x = dialsArea.getX() + (dialsArea.getWidth() - total) / 2;
        const int y = dialsArea.getY() + 44;
        for (int k = 0; k < 5; ++k)
        {
            if (k == 0)
            {
                const int bw = (slot[k] - 24 - dim::btnGap) / 2;
                for (int t = 0; t < 6; ++t) { typeBtn[t].setBounds (x + 12 + (t % 2) * (bw + dim::btnGap), y + 1 + (t / 2) * (dim::btnH + dim::btnGap), bw, dim::btnH); typeBtn[t].setTracking (0.06f); }
            }
            else knobs[(size_t) (k - 1)]->setBounds (x, y, slot[k], AK::kHeight);
            x += slot[k];
        }
    }
    // ---- right panels
    for (int k = 0; k < 2; ++k) vuBtn[k].setBounds (vuArea.getRight() - 16 - 2 * 46 + k * 46, vuArea.getY() + 11, 44, 24);
    helpBtn.setBounds (readoutArea.getRight() - 16 - 72, readoutArea.getY() + 11, 72, 24);
    liveBtn.setBounds (judgeArea.getRight() - 16 - 120, judgeArea.getY() + 11, 120, 24);
    {
        auto row = juce::Rectangle<int> (judgeArea.getX() + 16, judgeArea.getBottom() - 16 - dim::btnH, judgeArea.getWidth() - 32, dim::btnH);
        const int hw = (row.getWidth() - dim::btnGap) / 2;
        judgeBtn.setBounds (row.removeFromLeft (hw)); row.removeFromLeft (dim::btnGap); revealBtn.setBounds (row);
    }

    // ---- left card
    auto r = cardArea.reduced (dim::panelPad);
    for (auto* rr : { &codeR, &titleR, &missionLabelR, &critR, &sourceLabelR, &autoR, &listenLabelR, &hintTextR, &progLabelR, &progBarR, &roleLabelR, &checkR, &descR }) *rr = {};
    if (proc.isMyMix())
    {
        compareBtn.setBounds (r.removeFromBottom (dim::btnH)); r.removeFromBottom (dim::btnGap);
        auto lm = r.removeFromBottom (dim::btnH);
        const int hw = (lm.getWidth() - dim::btnGap) / 2;
        bypassBtn.setBounds (lm.removeFromLeft (hw)); lm.removeFromLeft (dim::btnGap); matchBtn.setBounds (lm);
        r.removeFromBottom (8); listenLabelR = r.removeFromBottom (14); r.removeFromBottom (16);
        codeR = r.removeFromTop (16); r.removeFromTop (4); titleR = r.removeFromTop (52); r.removeFromTop (4);
        descR = r.removeFromTop (130); r.removeFromTop (12);
        roleLabelR = r.removeFromTop (14); r.removeFromTop (8); roleBtn.setBounds (r.removeFromTop (dim::btnH)); r.removeFromTop (16);
        checkR = r;
    }
    else
    {
        codeR = r.removeFromTop (16); r.removeFromTop (4);
        titleR = r.removeFromTop (52); r.removeFromTop (10);
        missionLabelR = r.removeFromTop (14); r.removeFromTop (6);
        for (auto& s : stepR) s = r.removeFromTop (42);
        r.removeFromTop (10);
        critR = r.removeFromTop (18 + 34 * (int) proc.mission().goals.size() + 6); r.removeFromTop (16);
        sourceLabelR = r.removeFromTop (14); r.removeFromTop (8);
        {
            auto src = r.removeFromTop (dim::hotBox);
            stopBtn.setBounds (src.removeFromLeft (dim::hotBox)); src.removeFromLeft (8);
            auto seg = src.removeFromTop (28);
            const int hw = (seg.getWidth() - dim::btnGap) / 2;
            demoBtn.setBounds (seg.removeFromLeft (hw)); seg.removeFromLeft (dim::btnGap); trackBtn.setBounds (seg);
            src.removeFromTop (dim::btnGap); songBtn.setBounds (src.removeFromTop (22));
        }
        r.removeFromTop (8); autoR = r.removeFromTop (16); r.removeFromTop (16);
        listenLabelR = r.removeFromTop (14); r.removeFromTop (8);
        {
            auto lm = r.removeFromTop (dim::btnH);
            const int hw = (lm.getWidth() - dim::btnGap) / 2;
            bypassBtn.setBounds (lm.removeFromLeft (hw)); lm.removeFromLeft (dim::btnGap); matchBtn.setBounds (lm);
        }
        progLabelR = r.removeFromBottom (14); r.removeFromBottom (6);
        progBarR = r.removeFromBottom (3); r.removeFromBottom (10);
        hintBtn.setBounds (r.removeFromBottom (dim::btnH)); r.removeFromBottom (6);
        r.removeFromTop (8); hintTextR = r;
    }
}

juce::AudioProcessorEditor* EchoProcessor::createEditor() { return new EchoEditor (*this); }
