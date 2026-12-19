# MSN080 Echo（Delay）設計文書（案・自動進行で作成。確認は後でまとめて）

作成：2026-12-18 / 対応：Mix Study Note 初級8「ディレイ」（Send と Time、音符の長さ、Feedback、Low cut／High cut。ノートの題「やまびこをテンポに乗せる」）
名称は案です（承認待ち）。コミット・push・リリースは未実施。

## 1. 設計7項目（案）
1. 範囲：初級8の4要素。範囲外：ピンポン・モジュレーション・ダッキング・テープ系（中級・DelayBasicsLab 側）
2. 名称：MSN080 Echo（副題 Delay）、Ms80 / com.jpk.msn080
3. DSP：jpk-lab-core 0.1.16 の DelayCore.h（デュアルモノのフィードバックディレイ。Low/High cut は帰還ループの中）
4. 操作：Time（1/16・1/8・1/8.・1/4・1/4.・1/2）／Mix／Feedback／Low cut／High cut／Bypass／音量をそろえる（7項目）。数値は上下ドラッグで増減
5. 読み取り（結果で採点）：Wet/Dry、Echo time（拍の何倍か）、Repeats（−30 dB まで）、Lows／Highs in repeats（カットなし比の変化 dB）、Tempo。返りの数・時間・帯域は同じ DSP のインパルス応答から測定
6. ミッション4件：8-1 センド（Mix）／8-2 音符の長さ（Time）／8-3 フィードバック／8-4 Low・High cut（Bypass 必須）。数値は校正済み（全5スタイルで開始は不合格・答えは合格）
7. 画面：シリーズ共通配置。中央に返りのグラフ（拍の線つき）と返りの帯域グラフ。デモ音量は平均 −18／ピーク −6 dBFS の厳しいほう

## 2. 9役割の議論（要点）
- Audio Engineering：Low/High cut を帰還の中に置く（返るたびに暗くなる＝ノートの「返りを後ろへ」）。Time 変更は2点クロスフェードでピッチの滑りを出さない（教材では「音符を選ぶ」ので滑りは不要）。Mix 0 はビット一致。
- Educational Designer：ノートの順（Send/Time→音符→Feedback→cut）をミッション化。1ミッション1ツール。
- UI/Interaction：Time は音符ボタン（2列×3段）で一目に。返りのグラフに拍の線を引き、「付点8分は拍の間に入る」が目で分かるようにする。
- Visual Designer：既存の配色・質感を流用（新素材なし）。
- Product & Gear Research：市販ディレイの共通操作は Time（Sync と音符）、Feedback、フィルター、Mix。教材は 4 要素に絞った（※市販製品の画面仕様の出典付き調査は今回未実施。一般的な構成としての記述）。
- Beginner Student：「付点8分」が分からない → Echo time を「拍の○倍」で表示し、ヘルプに 1 拍＝60000÷BPM を書く。
- DSP/Software Architect：テンポは Lessons では素材の BPM、My Mix では DAW の BPM（取得できなければ 120）。判定は拍に対する倍率なのでスタイル（BPM）に依らない。
- Critical Reviewer：①最初の版では帯域を「全体に対する割合」で測ったため、High cut を足すと Low の割合が逆に上がった（校正で発見）→「カットなし比の変化」に変更。②返りの数は −30 dB まで数える定義が教材の 2〜3 回と合うかは耳で未確認。③DAW のテンポ変化に Time が追従する挙動は実機未確認。
- Product Director：v0.1.0 は上記を許容して出し、残りは確認後。

## 3. 不採用にした意見
- Time を ms でも指定（Free）：ノートは音符で教える。ms は「拍の何倍か」の表示で足りる
- ピンポン／ステレオ幅：初級を超える（中級へ）
- Mod・テープ・ダッキング：DelayBasicsLab・Analog Delay Lab の領域
- 名称案：Delay（そのまま過ぎて Delay Basics Lab と衝突）、Repeat（ループ機能と紛らわしい）、Bounce（バウンス書き出しと紛れる）→ Echo を採用

## 4. 未確認
DAW 実機での耳の確認（返りの質感、Time の切替音）、DAW テンポ追従、Windows、Universal ビルド、packaging の動作、波形表示なし。
