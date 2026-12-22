# EH3D-NODE-PNP-HEAD: 配線と書き込みのガイド

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · **日本語** · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[ユーザーマニュアル](USER_MANUAL_jpn.md)

> **ここに書かれていることは、基板、モジュール、機械のいずれでも試していません。** すべてソースコード、その設定、公開ファイルに基づきます。各ピンは基板の回路図とテスターで確認し、工具を外し、主電源スイッチに手を添えてください。これらは安全装置ではありません。

*ネイティブによる確認を受けていない翻訳です。正本は英語版です。*

ピックアンドプレース機のヘッド用ノードのロジックです。

## 1. 必要なもの

- C++17 コンパイラーと CMake 3.16 以降が入ったコンピューター。ハードウェアは不要です。

## 2. 基板と電源

**このノードのファームウェアはありません。書き込むものも配線するものもまだありません。** 制御基板（ESP32-S3 モジュールを想定）、ドライバー、モーター、センサー、電源は未選定で、基板は作られていません。

## 3. 配線: 入力と出力

以下はハードウェアの暫定的な形（[HARDWARE.md](HARDWARE.md)）で、配線図ではありません:

| 部品 | 備考 |
|---|---|
| 真空ポンプとノズルごとのバルブ（1〜6） | それぞれに駆動回路が必要 |
| ノズルごとの真空センサー | アナログ圧力センサーまたはデジタルスイッチ |
| ノズルごとの Z と回転 | モーター未選定 |
| 上下の照明 | PWM の LED ドライバー |

設定にある唯一のピン番号（`actuator_1_pin`〜`actuator_4_pin`、`xy_clear_pin`、`stop_pin`、すべて `-1`）は、まだ何も駆動しません。

## 4. 物理停止

- **任意の停止ボタン。初期状態は無効です。** `stop_input = nc` と `stop_pin = <GPIO>`（初期値は `off` と `-1`）。そのピンと GND の間に常閉（NC）接点を接続し、ピンにはプルアップ（3.3 V）が必要です。回路が閉じていれば動作し、ボタン押下、断線、コネクタ抜けで停止します。
- 作動すると、すべての動きはその場で止まり（上昇もしません）、弁が閉じてポンプが停止し（`safe_vacuum = hold` を除く）、エアブローが終わり、アクチュエーター、ディスペンサー、照明が切れ、停止は保持されます。 ボタンを離しても解除されません。回路を `stop_release_ms`（50）の間閉じ、トークン付きで `POST /api/ack` を送ってください。 その前に、トークン付きの `GET /api/status` を約 1 秒ごとに 3 秒間読み取ってください。そうしないと応答は `still_active` です。
- `stop_input = nc` でピン未指定の場合、ノードは停止したままです。**基板では一度も試しておらず、ファームウェアもまだないため、現在はどのピンも読みません**。実行したのはシミュレーターだけです。実機試験は [HARDWARE.md](HARDWARE.md) の H-17 です。
- 実機ではハードウェアの非常停止がそれ自体でモーター、ポンプ、駆動部を遮断する必要があります。

## 5. ファームウェアの書き込み

バイナリーは公開していません。リリース 0.0.7 はソースコードです。このリポジトリの最新リリースから `eh3d-node-pnp-head-0.0.7-source.zip` と `eh3d-node-pnp-head-0.0.7-source.zip.sha256` をダウンロードします。

PowerShell でダウンロードを確認します。2 つの値が一致しない場合、そのファイルは使わないでください。

```powershell
(Get-FileHash .\eh3d-node-pnp-head-0.0.7-source.zip -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-head-0.0.7-source.zip.sha256
```

## 6. 初回起動

アーカイブを展開し、そのフォルダーでロジックをビルドしてシミュレーターで実行します:

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. 確認方法

`ctest` がすべてのテストの成功を報告すること。これはコンピューター上のロジックの確認で、ハードウェアについては何も示しません。ハードウェアができた後のベンチ試験は [HARDWARE.md](HARDWARE.md) にあります。

## 8. 分かっていないこと

- 基板、すべてのピン、電圧、コネクター、電源。
- モーター、センサー、ドライバー、したがってそれらに依存するすべての値。
