# Resonator Next

Ableton Live 純正の Resonators を再現・拡張した CLAP・VST3 プラグイン。

## 主な機能

- 最大 7 基のレゾネーターを使い、共鳴の音程を手動または MIDI で指定できる。音量とパンは各基で調整できる。
- モノ入力でも全 7 基を使い、響きをステレオに広げられる。
- Modelled、Native、Crisp、Dark の 4 種類のエンジンを、余韻を保ちながら切り替えられる。
- 4 エンジンの設定をまとめて XML プリセットに保存し、呼び出せる。

各パラメーターの初期値や信号の流れは[製品仕様](SPEC.md)にまとめている。

## 初回セットアップ

Git、CMake 3.22 以上、C++17 対応のビルド環境が必要となる。以下の例では Ninja を使い、リポジトリ直下でコマンドを実行する。

`references/aquanode-plugins` がまだない場合に限り、次の手順で別リポジトリからソースを取得し、パッチを適用する。

```sh
git clone https://github.com/aquanodemusic/aquanode-plugins.git references/aquanode-plugins
git -C references/aquanode-plugins checkout --detach 35f0676f1d1ba2ac6841abc7a65bab8587a11ab0
git -C references/aquanode-plugins apply --check ../../resonate.patch &&
  git -C references/aquanode-plugins apply ../../resonate.patch
```

## ビルドとテスト

CMake が JUCE と clap-juce-extensions を指定コミットで取得する。回帰テストは既定で無効なので、ここでは有効にする。

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DRESONATOR_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

成果物は `build/ResonatorNext_artefacts/Release/` 内の `CLAP/` と `VST3/` に生成される。

## ベースとなったプラグイン

Aquanode の [Resonate](https://github.com/aquanodemusic/aquanode-plugins/tree/35f0676f1d1ba2ac6841abc7a65bab8587a11ab0/effects/resonate) から、4 種類のエンジンと MIDI による音程制御を引き継いだ。初期設定の Modelled が Resonators の実測モデルにあたる。

Resonator Next では CLAP 対応とモノ入力からのステレオ出力を追加し、モノ入力時に一部のレゾネーターが鳴らない問題を修正した。

## ライセンス

[GNU Affero General Public License v3.0](LICENSE)（`AGPL-3.0-only`）
