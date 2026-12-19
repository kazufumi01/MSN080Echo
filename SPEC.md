# SPEC — MSN080 Echo（Delay）

設計の正本：docs/DESIGN.md（名称は案・未承認）。ここには実装に必要な現在の仕様だけを書く（経緯は DECISIONS.md）。

## 識別
- PRODUCT_NAME / PLUGIN_NAME：`MSN080 Echo`　UI タイトル：`Mix Study Note 080 Echo`（副題 Delay）
- PLUGIN_CODE `Ms80`、MANUFACTURER `Jpkl`、BUNDLE_ID `com.jpk.msn080`、フォルダ `MSN080Echo`
- 対応：Study Note 初級8「ディレイ」。範囲外：ピンポン・モジュレーション・テープ系

## DSP
- jpk-lab-core 0.1.16 の `jpk::dly::Core`（DelayCore.h）。デュアルモノ。Low cut／High cut は帰還ループの中（返るたびに暗く細くなる）。Time 変更は 40 ms の2点クロスフェード。Mix 0 は素通し（ビット一致）。レイテンシ 0。最初の返りのレベル＝ Mix。
- Time は音符（1/16・1/8・1/8.・1/4・1/4.・1/2）。ms ＝ 60000 ÷ BPM × 拍数（上限 3000 ms）。BPM は Lessons では素材、My Mix では DAW（取得できないとき 120）。

## パラメータ（ID は追加のみ）
| ID | 範囲 | 既定 |
|---|---|---|
| note | 1/16 … 1/2（6択） | 1/4 |
| mix | 0…100 % | 15 |
| fb | 0…95 % | 30 |
| low | 20…1000 Hz（20＝Off） | 20 |
| high | 1…20 kHz（20k＝Off） | 20000 |
| bypass | bool | off |
| matchLvl | bool | on |

## モード
- My Mix：DAW 入力にそのままかかる。ガイドランプ（返りの量・返りの回数・低域/高域の変化。閾値は仮）。
- Lessons：4ミッション（`Source/Missions.h`）。8-1 センド（Mix）／8-2 音符（Time）／8-3 Feedback／8-4 Low・High cut（Bypass 必須）。
- デモ音量：DemoLevel.h の規則（平均 −18 dBFS 以下・ピーク −6 dBFS 以下）。

## 読み取り・採点（許容は上級×1、中級×1.6、初級×2.5）
- Wet / Dry：出力−入力（返りだけ）÷入力のエネルギー比（dB、直近約6秒）
- Echo time（拍に対する倍率）・Repeats（最初の返りから −30 dB までの数）・Lows／Highs in repeats（300 Hz 以下／3 kHz 以上が、カットなしに比べて何 dB 変わったか）：現在の設定のインパルス応答から測定（`jpk::dly::analyse`）
- 目標：8-1 Wet/Dry −14±3、8-2 Echo time 0.75±0.06 拍、8-3 Repeats 3±1、8-4 Lows −9±3・Highs −15±4 dB（校正済み）

## 画面（1400×740、シリーズ共通配置）
左：学習カード／中央：スペクトル＋返りのグラフ＋返りの帯域グラフ＋ツール（Time 6ボタン・Mix・Feedback・Low cut・High cut）／右：VU・読み取り・判定。数値の上下ドラッグで増減（Shift で細かく）。

## 未実装・未確認
DAW 実機の耳の確認、DAW テンポ追従、Windows、Universal ビルド、packaging の動作（雛形は複製・未検証）、波形表示。
