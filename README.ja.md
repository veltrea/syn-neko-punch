# Neko Punch

veltrea による MPC 用の冗談のシンセです。ノートが届くと、画面の 2 オクターブの鍵盤のその鍵が光ります。
画面の猫がその鍵の上へ移り、左手と右手で交互に猫パンチをします。

![Neko Punch: 猫が光った鍵盤を殴り、遠い鍵盤へは飛び込む](docs/images/neko-punch.gif)

この動画は、プラグイン自身が決めた絵の値をもとに、Mac の上で組み立てたものです（`tools/demo/make_demo.sh`）。
MPC の画面では、猫の上に 4 つのつまみ（Volume・Sound・Decay・Tone）も表示されます。

仕様書: [SPEC.ja.md](SPEC.ja.md)（英語版: [SPEC.md](SPEC.md)）

## MPC への入れ方

MPC OS 3.10.1 以降が必要です。

1. [配布ページ](https://github.com/veltrea/syn-neko-punch/releases)から zip をダウンロードして展開します。
2. 中の `veltrea - VST - Neko Punch` フォルダを、フォルダの名前を変えずに、MPC のドライブ（内蔵ドライブ・USB ドライブ・SD カード）の一番上の階層にある `VST2 Plugins` フォルダへコピーします。フォルダが無ければ作ります。
3. MPC の `Preferences > Enhancements (Beta)` で、`Enable Enhancements` と `External Plugin Support` の両方をオンにします。
4. Plugin のプログラムを作り、`External Plugins` の中の Neko Punch を選びます。パッドや鍵盤で演奏できます。

inMusic / Akai は、他社のプラグインをサポートしていません。作業はこまめに保存してください。

## つまみ

- **Volume**（-40〜+6 dB）: 全体の音量です。
- **Sound**（Nya / Toy Piano / Bleep）: 音色です。Nya は猫の鳴き声に近い音です。
- **Decay**（30〜3000 ms）: 音が鳴っている長さです。
- **Tone**（0〜100 %）: 音の明るさです。

パラメータ 4〜53（Key 01〜25、Cat 01〜25）は、画面の絵を動かすためだけのものです。プラグインが自分で値を変えます。

ノート 48〜72 が 25 鍵に対応します。範囲の外のノートは、オクターブ単位でずらして範囲の中の鍵を光らせます。
同時に 8 音まで鳴ります。

## 内蔵プログラム

Nya Nya・Toy Piano・Bleep の 3 つです。1 音を鳴らしたときの最大の音量を 0.3 dB 以内にそろえてあります。
自分の音色は `VST2 Plugins/Presets/veltrea - VST - Neko Punch/` にプリセットのファイルとして足せます。

## 今の状態

- 試験版です。32 bit と 64 bit の ARM 向けにビルドできます。シミュレータのテストは 20 項目すべて合格です。
- MPC One で、保存したプリセットを読み込むと画面のつまみがすぐ保存した値に変わることを確かめました。
- 次の 3 つは、MPC の実機でまだ確かめていません。
  1. 鍵盤と猫の絵が、プラグインの変えた値に合わせて切り替わるか
  2. 速く弾いたときに、絵の切り替えが追いつくか
  3. オートメーションを記録している間に、パラメータ 4〜53 まで記録されてしまうか

## 絵

`art/make_art.py` が `assets/` の絵をすべて描きます（猫は自作の絵です）。
`python3 art/make_art.py --ui` で、`ui.json` に入れる絵の並びを出力します。

ライセンス: MIT
