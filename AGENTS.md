# プロジェクト作業ガイド

## 補助作業での Python

- 補助スクリプトや調査で Python を使う場合は、リポジトリ直下の `.venv` を使用し、`uv run --active` で実行する。その前に `source .venv/bin/activate` で対象の環境を有効化する。
- `.venv` が存在しない場合は、リポジトリ直下で `uv venv .venv` を実行して作成する。
- Python ライブラリを追加する場合は、`uv pip install --python .venv/bin/python` でインストール先を明示する。システムやユーザーのグローバル環境にはインストールしない。
