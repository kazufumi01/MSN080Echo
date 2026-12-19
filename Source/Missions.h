// Copyright (c) Johan Plus Kei, Kazufumi Nishida
#pragma once
#include "LabMission.h"
#include <array>
#include <vector>

// MSN080 Echo: the 4 missions of v0.1 (Study Note beginner 8 "Delay": Send and Time, note length, Feedback, Low cut / High cut).
// All numbers are PROVISIONAL until calibrated on the demo loops (test/proc_test.cpp "Calibration").
// Tolerances are the "advanced" ones; jpk::lab::toleranceScale() widens them for intermediate and beginner.
// Time is a note value; the tempo is the demo loop's (Lessons) or the host's (My Mix). "Echo time" is judged as a multiple of one beat.
namespace ec
{
using jpk::lab::Text;

enum class Metric { WetDry, TimeRatio, Repeats, LowBand, HighBand };

struct Goal { Metric m; Text name; const char* unit; float ref, tol; int decimals; };

struct Mission
{
    const char* code;
    Text title, task;
    unsigned stems;                       // bit mask of StemSynth stems (0 kick, 1 bass, 2 snare+shaker, 3 lead)
    bool freeNote, freeMix, freeFb, freeLow, freeHigh;
    int note; float mix, fb, low, high;   // start values (also the locked values); note = index of jpk::dly::Note
    bool needsBypass;
    std::vector<Goal> goals;
    std::array<Text, 3> hints;
};

inline const std::array<Mission, 4>& missions()
{
    using M = Metric;
    static const std::array<Mission, 4> t { {
        { "8-1", { "センド：少しずつ送る", "Send: a little at a time" },
          { "リードにディレイを送ります。Time は 1/4 のまま、Mix（センド量）だけを動かし、返りが元の音の約 −14 dB（返り÷元の音）になるまで下げる。", "Send the lead to the delay. Keep Time at 1/4 and move Mix only, until the repeats sit about −14 dB below the dry sound (repeats ÷ dry)." },
          1u << 3, false, true, false, false, false, 3, 70.0f, 0.3f, 20.0f, 20000.0f, false,
          { { M::WetDry, { "返りの量（返り÷元の音）", "Repeat level (repeats ÷ dry)" }, "dB", -14.0f, 3.0f, 1 } },
          { { { "Mix は、ディレイに送る量です。0 で返りなし。右の「Wet / Dry」が返りの量です。", "Mix is how much goes to the delay. 0 = no repeats. The \"Wet / Dry\" reading is the amount of repeats." },
              { "最初は多すぎます。メロディが濁る手前まで下げて、Bypass と聴き比べる。", "It starts too loud. Bring it down until the melody stops getting cluttered, and compare with Bypass." },
              { "Mix 10〜18 % あたりから探す。", "Try Mix 10 to 18 %." } } } },
        { "8-2", { "音符の長さを選ぶ", "Pick the note length" },
          { "1/4 の返りが元のメロディとぶつかっています。Time だけを動かし、返りを拍の間（付点8分＝拍の 0.75 倍）に入れる。", "The 1/4 repeats collide with the melody. Move Time only, to put the repeats between the beats (dotted 1/8 = 0.75 of a beat)." },
          1u << 3, true, false, false, false, false, 3, 18.0f, 0.25f, 20.0f, 20000.0f, false,
          { { M::TimeRatio, { "返りの時間（拍に対する倍率）", "Repeat time (× one beat)" }, "x", 0.75f, 0.06f, 2 } },
          { { { "Time は音符で選びます。1 拍＝ 60000 ÷ BPM ms。1/4 が 1.0 倍、1/8 が 0.5 倍です。", "Time is a note value. One beat = 60000 ÷ BPM ms. 1/4 is 1.0 beat, 1/8 is 0.5." },
              { "右の返りのグラフで、赤い棒が拍の目盛り（縦線）の間に入るのが付点8分です。", "In the repeat graph on the right, dotted 1/8 puts the red bars between the beat lines." },
              { "Time 1/8.（付点8分）を選ぶ。", "Pick Time 1/8. (dotted eighth)." } } } },
        { "8-3", { "フィードバック：返る回数", "Feedback: how many repeats" },
          { "返りが次のフレーズまで残って散らかっています。Feedback だけを動かし、返りの回数（最初の返りから −30 dB まで）を約 3 回にする。", "The repeats last into the next phrase. Move Feedback only, until the number of repeats (down to −30 dB below the first) is about 3." },
          1u << 3, false, false, true, false, false, 2, 18.0f, 0.7f, 20.0f, 20000.0f, false,
          { { M::Repeats, { "返りの回数", "Number of repeats" }, "", 3.0f, 1.0f, 0 } },
          { { { "Feedback は、返りをもう一度ディレイに戻す量です。大きいほど返る回数が増えます。", "Feedback sends the repeats back into the delay. More feedback = more repeats." },
              { "右の返りのグラフで、棒の本数を数える。歌ものは 2〜3 回で十分。", "Count the bars in the repeat graph. For vocals, 2 or 3 repeats are enough." },
              { "Feedback 20〜35 % あたりから探す。", "Try Feedback 20 to 35 %." } } } },
        { "8-4", { "まとめ：返りを後ろへ", "Wrap-up: push the repeats back" },
          { "返りがリードとスネアの前に出て、うるさくなっています。Low cut と High cut だけを動かし、返りの低域（300 Hz 以下）と高域（3 kHz 以上）を削って、暗く遠くする。Bypass と聴き比べる。", "The repeats are in front of the lead and snare. Move Low cut and High cut only, to trim the lows (below 300 Hz) and highs (above 3 kHz) of the repeats so they sit dark and far away. Compare with Bypass." },
          (1u << 2) | (1u << 3), false, false, false, true, true, 2, 18.0f, 0.3f, 20.0f, 20000.0f, true,
          { { M::LowBand, { "返りの低域（300 Hz 以下）の変化", "Change in the lows of the repeats (below 300 Hz)" }, "dB", -9.0f, 3.0f, 1 }, { M::HighBand, { "返りの高域（3 kHz 以上）の変化", "Change in the highs of the repeats (above 3 kHz)" }, "dB", -15.0f, 4.0f, 1 } },
          { { { "Low cut と High cut は帰還の中にあります。返るたびに少しずつ暗く細くなります。", "Low cut and High cut sit inside the feedback: each repeat gets a little darker and thinner." },
              { "Low cut を上げ、High cut を下げて、Bypass と聴き比べる。削りすぎると返りが聞こえなくなる。", "Raise Low cut, lower High cut and compare with Bypass. Too much and the repeats disappear." },
              { "Low cut 300 Hz、High cut 3 kHz あたりから探す。", "Try Low cut 300 Hz and High cut 3 kHz." } } } },
    } };
    return t;
}
inline Text answerAt (int i)
{
    static const Text a[4] {
        { "例：Mix 10〜18 %。", "Example: Mix 10 to 18 %." },
        { "例：Time 1/8.（付点8分）。", "Example: Time 1/8. (dotted eighth)." },
        { "例：Feedback 20〜35 %。", "Example: Feedback 20 to 35 %." },
        { "例：Low cut 300 Hz、High cut 3 kHz。", "Example: Low cut 300 Hz, High cut 3 kHz." } };
    return a[(size_t) juce::jlimit (0, 3, i)];
}
// Flat Instrument: one line per step (** = bold: the control name), and the English short name for the lesson selector.
struct Steps { std::array<Text, 4> s; };
inline const Steps& stepsAt (int i)
{
    static const Steps t[4] {
        { { { { "**TIME 1/4** は固定", "**TIME 1/4** fixed" },
               { "**MIX** だけを動かす", "Move **MIX** only" },
               { "返り÷元の音を −14 dB 前後に", "Repeats ÷ dry about −14 dB" },
               { "**JUDGE** を押す", "Press **JUDGE**" } } } },
        { { { { "**TIME** だけを動かす", "Move **TIME** only" },
               { "返りを拍の間に入れる（付点8分）", "Put the repeats between the beats (dotted 1/8)" },
               { "返りのグラフで赤い棒の位置を見る", "Check the red bars in the repeat graph" },
               { "**JUDGE** を押す", "Press **JUDGE**" } } } },
        { { { { "**FEEDBACK** だけを動かす", "Move **FEEDBACK** only" },
               { "返りの回数を約 3 回に", "About 3 repeats" },
               { "返りのグラフで棒の本数を数える", "Count the bars in the repeat graph" },
               { "**JUDGE** を押す", "Press **JUDGE**" } } } },
        { { { { "**LOW CUT** と **HIGH CUT** だけを動かす", "Move **LOW CUT** and **HIGH CUT** only" },
               { "返りを暗く遠くする", "Make the repeats darker and further back" },
               { "**BYPASS** と聴き比べる", "Compare with **BYPASS**" },
               { "**JUDGE** を押す", "Press **JUDGE**" } } } }
    };
    return t[juce::jlimit (0, 3, i)];
}
inline const char* shortName (int i)
{
    static const char* n[4] { "SEND / MIX", "TIME / NOTE LENGTH", "FEEDBACK / REPEATS", "LOW CUT / HIGH CUT" };
    return n[juce::jlimit (0, 3, i)];
}
inline const Mission& missionAt (int i) { return missions()[(size_t) juce::jlimit (0, (int) missions().size() - 1, i)]; }
}
