# Resonator Next

Resonator Next は、Aquanode の Resonate をベースにした CLAP・VST3 対応のオーディオエフェクトです。入力音に最大 7 基のレゾネーターで共鳴を加えます。

## 主な機能

- Modelled、Native、Crisp、Dark の 4 種類のエンジンを、余韻を保ちながら切り替えられます。
- 共鳴の音程を手動または MIDI で指定し、各レゾネーターの音量やパンを調整できます。
- 4 エンジンの設定をまとめて XML プリセットに保存し、呼び出せます。

各パラメーターの初期値や信号の流れは[製品仕様](SPEC.md)にまとめています。

## 初回セットアップ

Git、CMake 3.22 以上、C++17 対応のビルド環境が必要です。以下は Ninja を使い、リポジトリ直下で実行する例です。

ベースのソースは別リポジトリです。`references/aquanode-plugins` がまだない場合に限り、次の手順で取得してパッチを適用します。

```sh
git clone https://github.com/aquanodemusic/aquanode-plugins.git references/aquanode-plugins
git -C references/aquanode-plugins checkout --detach 35f0676f1d1ba2ac6841abc7a65bab8587a11ab0
git -C references/aquanode-plugins apply --check ../../resonate.patch &&
  git -C references/aquanode-plugins apply ../../resonate.patch
```

## ビルドとテスト

CMake が JUCE と clap-juce-extensions を指定コミットで取得します。回帰テストは既定で無効なので、ここでは有効にします。

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DRESONATOR_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

成果物は `build/ResonatorNext_artefacts/Release/` 内の `CLAP/` と `VST3/` に生成されます。
