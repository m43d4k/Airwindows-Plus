# Airwindows Plus

[Airwindows](https://github.com/airwindows/airwindows) のエフェクトを、自分の音楽制作環境に合わせてカスタマイズする非公式プロジェクト。

オリジナルの DSP を維持しながら、操作性やモニタリング機能を拡張する。Apple Silicon 搭載の Mac に対応し、各エフェクトを独立した CLAP・VST3 プラグインとして使用できる。

## プラグイン

### [ClipOnly2+](plugins/ClipOnly2/README.md)

元の Clip Only 2 のクリッピング処理を維持しながら、入力ゲインでクリップの深さを調整できる。

- 入力ゲイン（±24 dB）
- オートゲイン（入力ゲインの増減を出力側で相殺）
- 遅延補正付きの Dry/Wet とバイパス
- クリッピングによる差分の試聴（Delta）
- 最大ゲインリダクションの数値表示（クリックでリセット）

[使い方](plugins/ClipOnly2/README.md) · [仕様・設計判断](plugins/ClipOnly2/spec.md)

## ビルド

macOS（arm64）で Xcode Command Line Tools、Git、CMake 3.25 以上、Ninja を用意し、リポジトリ直下で実行する。初回は JUCE と CLAP 関連の依存ライブラリを自動で取得する。

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

| 形式 | 生成先 | 個別ビルド |
|---|---|---|
| CLAP | `build/ClipOnly2/ClipOnly2+.clap` | `cmake --build build --target ClipOnly2_CLAP` |
| VST3 | `build/ClipOnly2/ClipOnly2+.vst3` | `cmake --build build --target ClipOnly2_VST3` |

mise と uv があれば `mise run build` でも全デバイスをビルドできる。初回はリポジトリ直下に `.venv` を作成する。テストは `ctest --test-dir build --output-on-failure` で実行する。

## リリース

デバイス単位で公開する。mise、uv、認証済みの GitHub CLI（`gh`）を使う。以下は ClipOnly2+ の例で、デバイス名には `+` を付けない。

1. `mise run prepare-release ClipOnly2 X.Y.Z` を実行する。版番号は `v` を付けずに指定する。対象の `warf_plugin` の版番号を更新し、前回の公開タグ以降（初回は全履歴）のコミットから `release-notes/cliponly2-vX.Y.Z.md` を作成する。再実行時は既存のノートを保持する。
2. 音声処理テスト、署名、arm64、版番号、ライセンスの検証結果を確認する。`build/release/ClipOnly2Plus-vX.Y.Z-macOS-arm64.zip` の直下に `ClipOnly2+.clap` と `ClipOnly2+.vst3` が入る。
3. ノートの先頭行を `# リリースタイトル`、以降を利用者向けの日本語の説明に仕上げる。`<!-- DRAFT -->` と作業用のコミット一覧は削除する。
4. 公開の承認後、版番号とノートを含む変更をコミットし、そのコミットを GitHub に反映しておく。リリースタスクはコミットを送信しない。
5. 作業ツリーがクリーンな状態で `mise run release ClipOnly2` を実行する。GitHub に HEAD のコミットがあることを確認し、再ビルドと検証を行う。`gh api` でそのコミットにタグ `cliponly2-vX.Y.Z` を作成し、`gh release create` で ZIP を添付して公開する。GitHub に同名タグがある場合は、HEAD を直接指す場合に限り再利用する。

## インストール

ビルドしたプラグインを、形式に応じて以下のディレクトリに配置する。ディレクトリが存在しない場合は作成する。

- CLAP: `~/Library/Audio/Plug-Ins/CLAP/`
- VST3: `~/Library/Audio/Plug-Ins/VST3/`

## 開発用の参照ソース

元の DSP と比較したい場合は、リポジトリ直下から Git の sparse-checkout で参照ソースを取得する。通常のビルドではこの手順を省略できる。

```bash
git clone --filter=blob:none --sparse https://github.com/airwindows/airwindows.git references/airwindows
git -C references/airwindows sparse-checkout add plugins/WinVST/ClipOnly2
```

さらに Clip Only を追加する例。

```bash
git -C references/airwindows sparse-checkout add plugins/WinVST/ClipOnly
```

## クレジット

元の DSP は Chris Johnson による Airwindows の実装を使用している。[Airwindows の MIT ライセンス](Airwindows-LICENSE.txt)
