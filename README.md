# vst-Airwindows

Airwindows のエフェクトを拡張し、DAW で個別に使える CLAP・VST3 プラグインとしてビルドするためのプロジェクト。

現在は最初の移植対象である [Clip Only 2](references/airwindows/plugins/WinVST/ClipOnly2/) の参照ソースを収録している。CLAP・VST3 のビルド環境は準備段階。

開発方針は [AGENTS.md](AGENTS.md)、参照ソースのライセンスは [Airwindows の MIT ライセンス](references/airwindows/LICENSE) を参照。

## 参照ソースの追加

`references/airwindows` では Git の sparse-checkout で参照するプラグインを選べる。たとえば、現在の Clip Only 2 に Clip Only を追加するには、リポジトリ直下から次を実行する。

```bash
cd references/airwindows
git sparse-checkout add plugins/WinVST/ClipOnly
```
