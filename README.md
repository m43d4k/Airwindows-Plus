# vst-Airwindows

Airwindows のエフェクトを拡張し、DAW で個別に使える CLAP・VST3 プラグインとしてビルドするためのプロジェクト。

[ClipOnly2+](plugins/ClipOnly2/README.md) は入力ゲイン、オートゲイン、Dry/Wet、最大ゲインリダクション表示を備えたクリッパー。

開発方針は [AGENTS.md](AGENTS.md)、参照ソースのライセンスは [Airwindows の MIT ライセンス](Airwindows-LICENSE.txt) を参照。

## ビルド

Apple Silicon 搭載の Mac で、Xcode Command Line Tools、Git、CMake 3.25 以上、Ninja を使用する。初回構成時に JUCE と CLAP 関連の依存ライブラリを取得する。

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

生成先は `build/ClipOnly2/ClipOnly2+.clap` と `build/ClipOnly2/ClipOnly2+.vst3`。個別にビルドする場合は `cmake --build build --target ClipOnly2_CLAP` または `cmake --build build --target ClipOnly2_VST3` を実行する。

## 参照ソースの追加

`references/airwindows` では Git の sparse-checkout で参照するプラグインを選べる。たとえば、現在の Clip Only 2 に Clip Only を追加するには、リポジトリ直下から次を実行する。

```bash
cd references/airwindows
git sparse-checkout add plugins/WinVST/ClipOnly
```
