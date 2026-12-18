# プロジェクト作業ガイド

Resonator Next は入力音を最大 7 基のレゾネーターで共鳴させる JUCE 製の CLAP・VST3 エフェクト。環境構築とテストコマンドは [README](README.md) を参照。

## 実装とパッチの管理

- 親リポジトリが管理する実装差分は `resonate.patch`。CMake がコンパイルするのは Git 管理対象外の別リポジトリ `references/aquanode-plugins/effects/resonate/src/`。ビルド時にパッチは自動適用されない。
- 作業前に親と参照先の両方で `git status --short` を確認する。参照先の変更には適用済みのパッチが含まれる。既存の差分を消したり、パッチを重ねて適用したりしない。
- 実装変更後は参照先の基準コミットからの差分を確認し、必要な変更を `resonate.patch` に反映する。新規ファイルは通常の `git diff` に含まれない。下記の手順で再現性を確認する。
- 仕様変更時は [SPEC.md](SPEC.md) の該当箇所と `tests/DspRegression.cpp` の検証範囲を見直す。ビルド設定と依存バージョンは `CMakeLists.txt` で管理する。

## Resonator Next のリリース

- GitHub へのアクセスは `gh` を使い、SSH 接続や自動 push は行わない。公開対象の main が未送信の場合は、最後にユーザーへ `git push origin main` を案内する。タグは GitHub Release の公開時に `gh` で作成する。

- 通常のビルドは `mise run build` を使う。成果物は `build/ResonatorNext_artefacts/Release/` 内の `CLAP/` と `VST3/` に生成される。版番号は `CMakeLists.txt` の `project(ResonatorNext VERSION ...)` で管理する。
- リリース準備を依頼されたら、直近の公開タグ以降（初回は全履歴）の変更を確認する。版番号が未定なら候補と理由を提示し、ユーザーと合意した番号で `mise run prepare-release X.Y.Z` を実行する。
- [README](README.md) の手順に従い、`release-notes/vX.Y.Z.md` を利用者向けの日本語で仕上げる。版番号、タイトル、説明全文、配布 ZIP のファイル名と直下の内容、パッチ照合・ビルド・DSP 回帰テスト・署名・arm64 の検証結果をユーザーに提示する。
- リリース準備はレビュー依頼までとする。修正後は内容を再提示し、コードや版番号を変更した場合は準備タスクを再実行して検証する。
- ユーザーが公開を明示的に承認した後に、レビュー済みの変更だけをコミットする。作業ツリーがクリーンであること、対象コミットと公開先の `origin` を確認して `mise run release` を実行し、GitHub Release の公開 URL を報告する。

## 現行仕様

[SPEC.md](SPEC.md) に 4 エンジンの DSP、パラメーター一覧、信号経路、MIDI、余韻処理、プリセット互換性をまとめている。実装変更前に該当箇所を確認する。

パラメーター ID や選択肢の順序を変更する際は、保存状態とホストのオートメーションへの影響を確認する。旧形式の移行処理は `PluginProcessor.cpp` の `upgradeStateXml` にある。

## 開発時の検証

### DSP 回帰テストの範囲

[DspRegression](tests/DspRegression.cpp) は 4 エンジンで次の処理を検証します。入出力の表記は [SPEC.md](SPEC.md#入力の振り分けとステレオ処理) に従います。

- 1→1 では全 7 基が個別に発音し、Pan・Width を変えても出力が変わらないこと。I は等倍、II〜VII は各 0.5 倍で、初期音程で全基を重ねたピークが I 単独の約 4 倍になること。
- 1→2 では各基の Pan が左右に効き、Width 0% で II〜VII の合計が左右同一になり、I は Width の影響を受けないこと。Dry/Wet 0% で左右とも入力と一致し、同じ設定で Wet Only をオンにすると無音になること。50% では各側の Dry と Wet の平均になること。
- 1→1 と 1→2 で、7 音を MIDI で順に割り当てた波形が、同じ音程を手動設定した波形と一致すること。
- エンジン切り替えや MIDI・パラメーター変更を含む入力で、1→1 と 2→2 のそれぞれで準備時の容量が 513 と 64 サンプルのときに出力が一致すること。全 7 基を使う場合は、2→2 の容量差に加え、1→2 と左右同一入力の 2→2 の出力も比較する。
- Modelled と Dark ではフィルターを有効にし、48 kHz から 44.1 kHz に変更した結果が、最初から 44.1 kHz で処理した結果と一致すること。

### モノ入力の検証記録

1→1 で 48 kHz、振幅 0.5 のインパルス、初期音程、Dry/Wet 100% のときの絶対ピーク。回帰テストは下表の値を出力し、全 7 基と I 単独の比を判定します。Native では 1 を超えるため、後段のヘッドルームに注意してください。

| エンジン | I のみ | 全 7 基 |
| --- | ---: | ---: |
| Modelled | 0.015959 | 0.063837 |
| Native | 0.461886 | 1.84754 |
| Crisp | 0.098255 | 0.393022 |
| Dark | 0.015927 | 0.063707 |

モノ入力対応時には回帰テストとは別に、2→2 の変更前後の出力がバイト単位で一致することを確認しました。macOS の一時ホストでは CLAP・VST3 ともに全 3 構成の選択、再照会、64 サンプルの処理を確認しました。

UI 操作、DAW での読み込み、プリセットの往復は回帰テストの対象外です。Bitwig を含む各 DAW での構成選択・再生・保存復帰と、他 OS での動作は未検証です。

### パッチと作業中のソースを照合する

一時的な Git インデックスに基準コミットとパッチを展開し、実際のソースと比較します。作業ファイルと通常のステージ内容は変更しません。

```sh
(
  set -e
  cd references/aquanode-plugins
  tmpdir=$(mktemp -d)
  trap 'rm -f "$tmpdir/index" "$tmpdir/index.lock" && rmdir "$tmpdir"' EXIT
  export GIT_INDEX_FILE="$tmpdir/index"
  git read-tree 35f0676f1d1ba2ac6841abc7a65bab8587a11ab0
  git apply --cached ../../resonate.patch
  git status --short --untracked-files=all -- effects/resonate/src
  git diff --exit-code -- effects/resonate/src
)
```

`git status` の左列には HEAD に対するパッチの変更が表示されます。右列の変更や `??` はパッチと作業ファイルの差を示します。`git diff` は追跡対象の差分があれば終了コード 1 を返します。

## 補助作業での Python

- 補助スクリプトや調査で Python を使う場合は、リポジトリ直下の `.venv` を使用し、`uv run --active` で実行する。その前に `source .venv/bin/activate` で対象の環境を有効化する。
- `.venv` が存在しない場合は、リポジトリ直下で `uv venv .venv` を実行して作成する。
- Python ライブラリを追加する場合は、`uv pip install --python .venv/bin/python` でインストール先を明示する。システムやユーザーのグローバル環境にはインストールしない。
