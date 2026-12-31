# EH3D-NODE-PNP-HEAD: 接线与烧录指南

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · **中文** · [Português](WIRING_AND_FLASHING_por.md)

[用户手册](USER_MANUAL_zho.md)

> **这里描述的内容从未在任何电路板、模组或机器上试过。** 所有信息都来自源代码、其配置和已发布的文件。请用你的电路板原理图和万用表核对每个引脚，取下刀具，并把手放在电源总开关旁。以上任何内容都不是安全系统。

*本译文未经母语者审校，以英文页面为准。*

贴片机贴装头节点的逻辑。

## 1. 所需物品

- 一台装有 C++17 编译器和 CMake 3.16 或更高版本的电脑。无需硬件。

## 2. 电路板与供电

**本节点的固件包含面板、网络、USB 配置 Wi-Fi、签名更新和机器部分（[FIRMWARE.md](FIRMWARE.md)）。机器部分在开启之前保持关闭，只驱动指定的引脚，从未在电路板上运行。** 电路板为建议方案（ESP32-S3-WROOM-1 N16R8，或带网线的 Waveshare ESP32-S3-ETH）；驱动器、电机、传感器和电源尚未选定。

## 3. 接线：输入与输出

以下是硬件的初步构想（[HARDWARE.md](HARDWARE.md)），并非接线图：

| 部件 | 说明 |
|---|---|
| 真空泵及每个吸嘴一个阀（1 到 6） | 各需自己的驱动电路 |
| 每个吸嘴的真空传感器 | 模拟压力传感器或数字开关 |
| 每个吸嘴的 Z 轴和旋转 | 电机未选定 |
| 上下照明 | PWM LED 驱动 |

出厂设置不指定任何引脚。机器部分的引脚是其专用设置（见 [FIRMWARE.md](FIRMWARE.md)），只在机器部分开启时驱动。复位时所有引脚悬空：泵、阀门和电机的驱动器需要自己的电阻才能保持关闭。

**引脚为建议方案，未在任何电路板上验证。** 不使用摄像头和 SD 卡时，这些引脚在两种板型上都空闲。出厂时固件不配置其中任何引脚：每个引脚都是机器部分的一项设置。

| 信号 | GPIO |
|---|---|
| 真空泵 | 15 |
| 阀（吸嘴 1 / 2） | 16 / 17 |
| 真空传感器（模拟，吸嘴 1 / 2） | 1 / 2 |
| Z 步进 / 方向（吸嘴 1） | 4 / 5 |
| Z 步进 / 方向（吸嘴 2） | 6 / 7 |
| 旋转 步进 / 方向（吸嘴 1） | 39 / 40 |
| 驱动器串行线（`pin_uart_tx`） | 41 |
| 堵转信号（`pin_motor_diag`） | 42 |
| 电机驱动器使能 | 8 |
| 吹气阀（`pin_blow_N`），吸嘴 1 / 2 | 18 / 21 |
| 停止按钮（`stop_pin`） | 38 |
| 吸嘴已抬起（`xy_clear_pin`） | 47 |

此表中已没有空闲引脚用于两路照明和吸嘴 2 的旋转：请按您的电路板自行选择。

## 4. 物理急停

- **可选停止按钮，默认关闭。** `stop_input = nc` 和 `stop_pin = <GPIO>`（出厂为 `off` 和 `-1`）。在该引脚与 GND 之间接常闭（NC）触点，引脚需要上拉（3.3 V）。回路闭合时节点工作；按下按钮、断线或插头脱落时节点停止。
- 触发后所有运动原地停止（也不上升），阀关闭、泵停止（`safe_vacuum = hold` 除外），吹气结束，执行器、点胶器和灯关闭，并保持锁定。松开按钮不会复位：让回路保持闭合 `stop_release_ms`（50），再带令牌发送 `POST /api/ack`。 在此之前先带令牌读取 `GET /api/status`，大约每秒一次，持续三秒，否则应答为 `still_active`。
- `stop_input = nc` 但未指定引脚时，节点保持停止。**从未在电路板上试过**；固件只在机器部分开启时读取该引脚；只在模拟器中运行过。台架测试见 [HARDWARE.md](HARDWARE.md) 的 H-17。
- 在真实机器上，硬件急停必须自行切断电机、泵和驱动器。

## 5. 烧录固件

本仓库 0.0.9 起的版本提供固件镜像。**均为实验性质：从未在实际电路板上试过。**从最新版本把 `eh3d-node-pnp-head-<version>-s3-eth-complete.bin` 和 `eh3d-node-pnp-head-<version>-s3-eth-complete.bin.sha256` 下载到同一文件夹（Wi-Fi 板用 `s3-wifi`）。

在 PowerShell 中校验下载。两个值必须一致，否则不要使用该文件。

```powershell
(Get-FileHash .\eh3d-node-pnp-head-*-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-head-*-s3-eth-complete.bin.sha256
```

用 USB 数据线连接电路板，把镜像写到地址 `0x0`（`COM5` 为示例）。这会**覆盖已保存的设置和用户**。`-app.bin` 文件仅用于节点运行后在面板中更新固件。

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 (Get-Item .\eh3d-node-pnp-head-*-s3-eth-complete.bin).FullName
```

### 没有电路板标记的镜像，以及用数据线恢复

面板更新会拒绝所有未标明电路板的镜像（`wrong_firmware`）。各版本提供的镜像带有标记；在标记能保留在镜像中之前从源码编译的镜像没有标记，会被拒绝，请使用某个版本的镜像或编译当前源码。运行旧编译版本的节点可以照常更新。

要用数据线把任意镜像写入节点（旧镜像，或恢复无法通过网络更新的节点），请连接 USB 线，并在该源码上运行以下命令（Wi-Fi 板用 `s3-wifi`；`COM5` 为示例）。数据线方式不检查标记。尚未在实际电路板上试过。

```powershell
idf.py -p COM5 -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" flash
```

## 6. 首次启动

下载该版本的源代码（其页面上的“Source code (zip)”链接），解压后在其文件夹中编译，并对照模拟器运行逻辑：

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. 如何检查

`ctest` 应报告全部测试通过。这只验证电脑上的逻辑，与硬件无关。有硬件后的台架测试见 [HARDWARE.md](HARDWARE.md)。

## 8. 尚不清楚的内容

- 电路板、所有引脚、电压、接插件和电源。
- 电机、传感器和驱动器，以及依赖它们的所有数值。
