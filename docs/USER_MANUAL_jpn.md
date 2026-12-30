# EH3D-NODE-PNP-HEAD: ユーザーマニュアル

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · **日本語** · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[配線と書き込みのガイド](WIRING_AND_FLASHING_jpn.md)**

ピックアンドプレース機のヘッド用ノードのロジックです。真空ポンプとノズルごとの弁（1〜6）、圧力センサーまたは真空スイッチ、エアブロー、各ノズルの Z と回転、2 系統の照明とインターロック。ピックアンドプレースのプログラムが計画し、このノードが実行して安全でないものを拒否します。

状況: **マシン部分はシミュレーターでのみ動かしました。ファームウェアはパネル、ネットワーク、署名付き更新、有効にするまで停止しているマシン部分を備えます。基板で動かしたことはなく、ポンプ、弁、センサー、モーターに接続したこともありません。**

## 配線

**コードは配線を定義していません。** ピン番号は設定で、初期状態ではどれもありません。マシン部分が有効な場合にのみ駆動します。以下の部品は暫定で未検証です。

| 部品 | 意味 |
|---|---|
| コントローラ | ESP32-S3 モジュールを想定。 |
| ポンプと弁 | 小型ダイヤフラムポンプ、ノズルごとのドライバ付き電磁弁、ブロー弁。 |
| 真空検出 | ノズルごと: ゲージ圧センサー（アナログ）または真空スイッチ（デジタル）。 |
| Z と回転 | 軸とノズルごとにモーター 1 個。型式未定。 |
| 照明 | 上向き・下向きカメラ用の PWM LED。 |
| アクチュエータ | `actuator_1_pin`〜`actuator_4_pin`、すべて `-1`。 |
| ノズル上昇信号線 | `xy_clear_pin = -1`、`xy_clear_active_high = 1`。 |

## 初期設定

書き込むものはありません。現在実行できるのはシミュレーター付きのロジックで、C++17 コンパイラと CMake 3.16 以降がある PC が必要です:

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. `head.cfg.example` を `head.cfg` にコピーして必要な箇所を変更します。
2. `token`（8〜64 文字）を設定します。なければ移動や変更の指令はすべて拒否されます。
3. `nozzles` と各ノズルのセンサー種別を設定します。
4. アナログセンサーの校正は `calibration_enabled = 1` の場合のみ。大気開放でゼロ、次に既知の真空。

## Web パネル

このノードには Web パネルも画面もありません。

## インターフェース

これらのリクエストはシミュレーター内のノードロジックが応答します。まだどのサーバープログラムもファームウェアも提供していません。応答は 1 行の JSON、トークンは `Authorization: Bearer`。全項目は CONTRACT.md。

| リクエスト | 意味 |
|---|---|
| `GET /api/status` | ヘッドと全ノズル（トークン不要）。 |
| `GET /api/nozzle?n=N` | ノズル 1 本。 |
| `POST /api/nozzle/pick?n=N` | 弁を開き `held` か `vacuum_not_reached` を返します。 |
| `POST /api/nozzle/place?n=N` | ブローで置く。低い位置のみ。 |
| `POST /api/nozzle/blow?n=N` | ブローのみ。保持中は不可。 |
| `POST /api/z?n=N&mm=H` | 高さ H へ移動。 |
| `POST /api/rotate?n=N&deg=D` | 角度 D へ回転。十分な高さのみ。 |
| `POST /api/light?up=P&down=Q` | 照明（パーセント）。 |
| `POST /api/stop` | すべての移動を停止。真空は維持。 |
| `POST /api/ack[?n=N]` | ノズルの故障を解除。`n` なしは安全状態を解除。 |
| `POST /api/vacuum/calibrate?n=N&kind=zero\|scale[&kpa=K]` | アナログセンサーのゼロまたは傾き。 |
| `POST /api/xy?moving=1\|0` | 機械が XY 移動を要求、または停止を報告。 |
| `GET\|POST /api/actuator?id=I[&percent=P]` | 汎用アクチュエータ。 |
| `GET /api/dispenser, POST /api/dispenser/pulse\|prime\|stop` | ペーストディスペンサーのプロファイル（シミュレーター）。 |

## 設定

`head.cfg` に記述。範囲外の値や未知のキーは報告され、初期値が使われます。

| キー | 初期値 | 意味 |
|---|---|---|
| `token` | — | アクセストークン。 |
| `port` | `80` | HTTP ポート。 |
| `nozzles` | `2` | 1〜6。 |
| `z_min_mm / z_max_mm / z_safe_mm` | `0 / 40 / 35` | 移動量と安全高さ。 |
| `z_speed_mm_s / rot_speed_deg_s` | `30 / 360` | 軸の速度。 |
| `rot_min_deg / rot_max_deg` | `-180 / 180` | 回転の限界。 |
| `rotate_min_z_mm / release_max_z_mm` | `10 / 5` | 回転できる最低高さ、置ける最大高さ。 |
| `vacuum_target_kpa / vacuum_hold_min_kpa` | `50 / 35` | 保持に必要な真空。下の値未満は部品喪失。 |
| `vacuum_settle_ms / vacuum_loss_ms / blow_ms` | `600 / 100 / 80` | 安定時間、喪失時間、ブロー時間。 |
| `pump_max_run_s` | `600` | ポンプ連続運転の上限（秒）。 |
| `nozzle_1_sensor .. nozzle_6_sensor` | `analog` | `analog` または `digital`。 |
| `pressure_zero / pressure_scale` | `0 / 0.1` | kPa =（生値 - ゼロ）x 係数。 |
| `calibration_enabled` | `0` | 校正を許可。 |
| `link_lost_ms` | `2000` | 安全状態に入るまでのサーバー無通信時間。 |
| `ack_min_heartbeats / ack_min_window_ms` | `3 / 3000` | 安全状態を解除する前に必要な状態読み取りの連続。`0 / 0` は不要にします。 |
| `safe_vacuum / safe_z_retract` | `off / 1` | 真空 `off` か `hold`。ノズルを上げる。 |
| `open_stop / open_stop_gap_ms` | `1 / 250` | トークンなし停止と頻度制限。 |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | 停止ボタン：`off` または `nc`（断線で停止）、ピン、回路が閉じている必要がある時間。 |
| `token_brake_tries` | `5` | ロックするまでの誤トークン数。 |

## 安全と停止時の動作

- 指令がなければポンプは停止し弁は閉じます。
- トークン付きリクエストが `link_lost_ms` 来ないと安全状態になります。ポンプ停止、弁閉（`safe_vacuum = hold` 以外は部品が落ち得ます）、ノズル上昇、照明消灯を確認まで維持します。指令待ちの間も問い合わせを続けてください。 `POST /api/ack` で安全状態を解除する前に、トークン付きの `GET /api/status` を約 1 秒ごとに 3 秒間読み取ってください（`ack_min_heartbeats`、`ack_min_window_ms`）。それまでの応答は `still_active` です。
- 停止では部品を離さず、初期状態ではトークン不要です。
- 故障または安全状態のノズルは下降しません。上昇は可能です。
- XY 移動の許可は全ノズルが上がっている場合のみ。その間は下降できません。
- 任意の停止ボタン（NC 接点、`stop_input = nc` と `stop_pin`、初期状態は無効）：押下や断線でヘッドは一切動かずに直ちに安全状態となり、回路を閉じて `POST /api/ack` を送るまで保持されます。シミュレーターのみで、基板では未試験です。
- モーターを駆動するヘッドでは、**起動のたびに**（電源投入、再起動、更新）ノードはノズルの位置を知りません。ノズルが上端にあり回転がゼロであることを確認してから、トークンを付けて `POST /api/parked` を送ってください。それまではノズルは動かず、X と Y の移動も許可されません。
- **安全システムではありません。** 非常停止と限界は機械側のものです。

## エラーコード

自己診断コード（`selfcheck_codes` に出力。判定は `ok`、`warn`、`fail`）:

| コード | 重大度 | 意味 |
|---|---|---|
| `HDN-S01` | warn | トークンなし。 |
| `HDN-S02` | fail | 安全状態。 |
| `HDN-F01` | warn | 故障中のノズルあり。 |
| `HDN-V01` | info | 吸着で真空に達しなかった。 |
| `HDN-C01` | info | 校正が許可されている。 |

| コード | 意味 |
|---|---|
| `HEAD-V01` | 真空未到達（警報であり故障ではない）。 |
| `HEAD-V02` | 保持部品を喪失。故障。 |
| `HEAD-S01` | センサー値があり得ない。故障。 |
| `HEAD-S02` | センサー値が固着。故障。 |
| `HEAD-P01` | ポンプの長時間運転。故障。 |
| `HEAD-L01` | ヘッドは安全状態。 |
| `HEAD-E01` | 停止ボタンが押されたか回路が開いています（保持）。 |
| `HEAD-T01` | 起動検査: 静止時の値が不正。 |
| `HEAD-T02` | 起動検査: 真空不足。 |
| `HEAD-T03` | 起動検査: 閉じても真空が残る。 |
| `HEAD-T04` | 起動検査: 部品を保持している。 |
| `HEAD-T05` | 起動検査: 照明が応答しない。 |

リクエストが拒否される理由:

| コード | 意味 |
|---|---|
| `401 unauthorized` | トークンがないか違う。 |
| `429 too_many_attempts / too_many_requests` | 誤トークンでロック中、または停止要求が多すぎる。 |
| `safe_state` | 先に確認してください。 |
| `fault / busy` | ノズルが故障か動作中、または別の指令が待機中。 |
| `not_holding / holding` | 部品を保持していない、または保持している。 |
| `interlock_release_high` | 置く前に下げてください。 |
| `interlock_rotate_low` | 回転するには上げてください。 |
| `interlock_xy_nozzle_low / interlock_xy_moving` | 下がったノズルがあるか、機械が移動中。 |
| `out_of_range / bad_request` | 値が範囲外か読めない。 |

## トラブルシューティング

| 症状 | 確認・対処 |
|---|---|
| すべて 401 で拒否される。 | 8 文字以上のトークンを設定し、ヘッダーで送ります。 |
| ヘッドが何度も安全状態になる。 | `link_lost_ms` より短い間隔でトークン付き問い合わせをし、`POST /api/ack`。 その前に、トークン付きの `GET /api/status` を約 1 秒ごとに 3 秒間読み取ってください。そうしないと応答は `still_active` です。 |
| 常に `vacuum_not_reached`。 | 実機ではシール、配管、目標値を確認。シミュレーターでは注入した故障を確認。 |
| 故障が解除できない。 | `still_active`: センサーがまだ異常値です。 |
| 設定が効かない。 | 範囲外か他と矛盾し、そのグループが初期値に戻っています。 |
| 校正が `disabled` か `not_analog`。 | 許可してください。スイッチ式には係数がありません。 |

## 制限事項

- ファームウェアのマシン部分は有効にするまで停止しており、基板で動かしたことはありません（原点復帰、ラック、交換機、起動時の自己点検はありません）。
- 模擬の真空、ノイズ、遅れは仮の値で、調整されたものはありません。
- サーバーのプラグインはまだこのノードを使いません。カメラはありません。
- 平文 HTTP: 工房内ネットワーク限定。

## 実機で未確認

すべてです。HARDWARE.md の作業台テスト H-01〜H-16 が最初の実機ヘッドで行うことを示します。
