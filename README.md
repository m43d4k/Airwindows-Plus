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
