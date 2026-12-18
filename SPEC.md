# Resonator Next 現行仕様

Resonator Next は入力音を共鳴させる CLAP・VST3 エフェクト。オーディオ入出力はモノ → モノ（1→1）、モノ → ステレオ（1→2）、ステレオ → ステレオ（2→2）に対応する。MIDI は共鳴の音程を制御する。各エンジンには 7 基のレゾネーター（I〜VII）がある。

## エンジン

| engine 値 | 名前 | ID 接頭辞 | 共鳴処理の特徴 | DSP 実装 |
| --- | --- | --- | --- | --- |
| 0 | Modelled（初期選択） | なし | 実測モデル。遅延の小数部分を 1 次オールパスで補間 | `ResonatorCore.h` |
| 1 | Native | `nat_` | Resonate v2 由来のコムフィルター。帰還信号を減衰させ、入力との合成に tanh を適用 | `NativeEngine.h` |
| 2 | Crisp | `crs_` | コムフィルターに LFO コーラスや 2 倍オーバーサンプリングを追加可能 | `CrispEngine.h` |
| 3 | Dark | `drk_` | 実測モデル。遅延の小数部分を 4 点ラグランジュ補間で処理 | `ResonatorCoreDark.h` |

## パラメーター一覧

範囲と初期値は `PluginProcessor.cpp` の `createParameterLayout` と `addEngineParameters` に基づく。選択肢は表の順に 0 から番号が付く。全体 5 個、各エンジン 65 個、Crisp 専用 7 個の計 272 個をホストに公開する。

数値の刻みは原則 0.1。例外はフィルター周波数（1 Hz）、Note・Pitch（1 半音）、Width（1%）、LFO Rate（0.01 Hz）、Crisp の共通・個別 Decay（固定刻みなし）。

### プラグイン全体

| ID | 範囲・選択肢 | 初期値 |
| --- | --- | --- |
| `engine` | Modelled / Native / Crisp / Dark | Modelled |
| `midi_enabled` | オフ / オン | オン |
| `gain` | −48〜+12 dB | 0 dB |
| `drywet` | 0〜100% | 100% |
| `wet_only` | オフ / オン | オフ |

### エンジンごとの設定

以下の ID にはエンジン表の接頭辞を付ける。例えば Native の Decay は `nat_decay`。切り替えても各エンジンの値を保持する。

| ID | 範囲・選択肢 | 初期値 | Crisp の初期値 |
| --- | --- | --- | --- |
| `filter_enabled` | オフ / オン | オフ | オフ |
| `filter_freq` | 20〜12000 Hz | 1000 Hz | 1000 Hz |
| `filter_type` | Lowpass / Highpass / Bandpass / Notch | Lowpass | Lowpass |
| `mode` | Full / Odd | Full | Full |
| `decay` | 0〜100 | 75 | 80 |
| `color` | 0〜100 | 45 | 52 |
| `const_mode` | オフ / オン | オフ | オフ |
| `per_res_mode` | Global / Individual | Global | Global |
| `res1_note` | MIDI ノート番号 0〜127 | 48 | 60 |
| `width` | 0〜100% | 100% | 100% |

Global では Decay・Color・Const を全基で共有する。Individual にすると、この 3 つの共通操作が無効になり、各基の Decay・Color・Const と Pan が表示される。Shape（Full / Odd）、フィルター、Width はどちらのモードでもエンジン内で共通。

- フィルターは共鳴処理の前にかかる。オフの間は周波数と種類を変更しても出力に影響しない。Modelled・Dark では、このスイッチとは独立して入力を 0.25 倍し、約 327 Hz のハイパスを通す。
- Full は正帰還、Odd は負帰還を使う。Native・Crisp は Odd で基準遅延も半分にする。Modelled・Dark では帰還の符号だけが変わる。
- Decay は帰還量、Color は帰還経路の高域の減衰を調整する。Const は音程に応じた帰還量の補正方法を切り替える。Modelled・Native・Dark のノブ中央は Decay 75、Color 40。共通設定と個別設定で同じカーブを使う。

### レゾネーターごとの設定

`N` は 1〜7。エンジンの接頭辞は同様に付ける。例えば Dark の II の Pan は `drk_res2_pan`。

| ID | 範囲・選択肢 | 初期値 |
| --- | --- | --- |
| `resN_enabled` | オフ / オン | I のみオン |
| `resN_pitch` | −24〜+24 半音（II〜VII のみ） | 0 |
| `resN_fine` | −50〜+50 セント | 0 |
| `resN_gain` | −48〜+12 dB | 0 dB |
| `resN_pan` | −100（左）〜+100（右） | I は中央、II から順に左端と右端を交互に配置 |
| `resN_decay` | 0〜100 | 50（Crisp は 95） |
| `resN_color` | 0〜100 | 50（Crisp は 74.2） |
| `resN_const` | オフ / オン | オフ |

### Crisp 専用

| ID | 操作 | 範囲・選択肢 | 初期値 |
| --- | --- | --- | --- |
| `crs_center_mode` | DC Center | オフ / オン | オン |
| `crs_exp_decay` | Exp Decay | オフ / オン | オフ |
| `crs_oversample_2x` | 2x OS | オフ / オン | オフ |
| `crs_smooth` | Smooth | 0〜100 | 0 |
| `crs_chorus` | Chorus | 0〜100 | 0 |
| `crs_lfo_rate` | LFO Rate | 0.1〜5 Hz | 0.5 Hz |
| `crs_lfo_depth` | LFO Depth | 0〜20 セント | 5 セント |

- Decay は値 90〜100 にノブの移動量の 45% を割り当てる。Color は直線的に変化する。
- DC Center をオフにすると、各基の出力に音量に応じた正のオフセットを加える。帰還経路には加えない。Exp Decay は音程に応じた減衰係数を使い、余韻が小さくなると出力をさらに絞る。
- Smooth は共鳴処理の前後を平滑化する。0 でも平滑化は残り、値を上げるほど強くなる。2x OS は Crisp の Wet 処理をホストの 2 倍のサンプルレートで行う。
- LFO Rate は各基の速度の基準値。基ごとの速度差を加えた後、速度と深さの両方に Chorus / 100 を掛ける。Chorus が 0 のときは LFO による音程変調も止まる。

## 入力の振り分けとステレオ処理

| レゾネーター | ステレオ入力 | モノ入力 | ステレオ出力時の Pan |
| --- | --- | --- | --- |
| I | Modelled・Dark は左右の平均を共鳴させて両側に出力。Native・Crisp は左右を独立に処理 | モノ信号を処理 | 左右のバランス |
| II・IV・VI | 左チャンネル | モノ信号を処理 | 定電力パン |
| III・V・VII | 右チャンネル | モノ信号を処理 | 定電力パン |

ステレオ出力時の Width は II〜VII の合計の左右差だけを調整する。0% で左右が同じになり、100% で元の広がりを保つ。I の出力はその後に加算する。Pan は Global でも各基の設定値が有効で、操作は Individual で行う。

1→1 では Pan と Width を無視し、各基の Gain 適用後に I を等倍、II〜VII を各 0.5 倍で加算する。これは初期 Pan・Width の左右平均に相当する係数。発音数による自動補正は行わない。初期音程で全基を重ねると I 単独の約 4 倍（+12 dB）になり得る。既存のモノ設定では、III・V・VII の発音や Pan の無効化、加算係数の変更により音色と音量が変わる。

1→2 は入力を左右に複製して 2→2 と同じ処理を行う。2→2 は左右同一の信号でもステレオとして処理する。構成はホストが指定する。CLAP では初期構成を 2→2 とし、`clap.audio-ports-config` で 3 構成を公開する。選択できる構成はホストの対応による。

## 出力ミックス

選択中のエンジンと余韻が残るエンジンの出力を合計し、全体の Gain を適用した信号を Wet とする。Dry は元の入力（1→2 では左右とも等倍）、w は Dry/Wet の値を 100 で割った比率。

| Wet Only | 出力 |
| --- | --- |
| オフ | (1 − w) × Dry + w × Wet |
| オン | w × Wet |

Wet Only がオンで Dry/Wet が 0% のときは無音になる。

## MIDI と音程

- Note On は選択中のエンジンでオンの空き枠に順番に割り当て、満杯ならオンの枠のうち最古のものを使う。全基オフなら無視する。1→1・1→2 でも同じ規則で、III・V・VII も割り当てた音程で共鳴する。
- Note Off は同じノート番号を持つ使用中の枠を I から探し、最初の 1 枠を解放する。All Notes Off と All Sound Off は全枠を解放する。いずれも音程は保持し、各エンジンで共有する。割り当てに MIDI チャンネルやベロシティの強弱は使わない。
- MIDI In がオンで保持音がある枠では、Note と Pitch の代わりに MIDI ノート番号を使う。オフのときや保持音がない枠では、I の Note を基準に II〜VII の各 Pitch を加える。Fine はどちらの場合も適用する。
- MIDI In がオフでも受信したノートの割り当てと保持は続く。オンに戻すと保持中の音程が反映される。
- MIDI の保持音が有効な枠では、画面上の Note または Pitch が無効になる。Fine は引き続き操作できる。

音程の基準は MIDI 69 = 440 Hz。Modelled・Dark は Fine 加算後のノート番号を 0〜135 に制限し、周期計算に使う周波数を 1 Hz〜サンプルレートの 45% に収める。Native・Crisp は目標周波数を 20〜20000 Hz、変調前の基準遅延を 2〜8190 サンプルに制限する。

## エンジン切り替えとブロック処理

- エンジン切り替え時は 5 ms で入力を切り替え、旧エンジンの余韻を混ぜる。ピークが約 −70 dBFS 未満で 100 ms 続くと 30 ms、余韻が 10 秒を超えると 300 ms でフェードアウトする。定数は `PluginProcessor.h` にある。
- 余韻の判定には全体の Gain と Dry/Wet を適用する前のエンジン別ピークを使う。フェード完了後にそのエンジンをリセットする。完了前に再選択すると内部状態を引き継ぐ。
- `processBlock` は準備した容量を超える入力を内部で分割する。MIDI 処理・パラメーター更新・余韻の終了判定はホストのブロック単位で行う。ブロック内の MIDI イベントは先にすべて処理し、最終的な割り当てをブロック先頭から適用する。

## 保存と互換性

ホストの保存状態と XML プリセットには選択中のエンジン、全体設定、全 4 エンジンの設定を含める。Save / Load の初期フォルダーはユーザーの書類フォルダー内の `AquaNode/Resonate Presets`。

旧形式は読み込み時に `upgradeStateXml` で移行する。旧ベータ版の接頭辞なしのエンジン設定は Crisp に移し、Native の個別設定がない旧共有形式では Modelled の設定を Native に複製する。エンジン指定もベータ版固有の ID もない旧形式は、接頭辞なしの Modelled 設定として扱う。
