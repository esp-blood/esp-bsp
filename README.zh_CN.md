# esp-bsp · ESP32-S3 SenseCAP Watcher 板级驱动

[English](README.md) · [版本说明](RELEASE_NOTES.md) · [板级指南](docs/watcher.md) · [CI](docs/ci.md)

这个用 Blood 编写的板级支持包（BSP）可直接驱动 SenseCAP Watcher，无需 ESP-IDF。
[板级驱动](boards/sensecap-watcher)通过 [esp-hal](https://github.com/esp-blood/esp-hal)
控制 SPD2010 显示屏和触控、滚轮、按键、电源及音频硬件。
[Watcher 示例](https://github.com/esp-blood/demos/blob/v0.1.0-alpha/docs/native.md)展示了如何在同一应用中使用这些驱动。

> **v0.1.0-alpha · 仅发布源码。** [真机记录](docs/qualification.md)
> 仅覆盖一台 PCB 版本未知的标准版 Watcher。Watcher Plus、其他 PCB 版本和长时间运行尚未验证。

## 无需开发板，先在主机上测试驱动

在 Apple Silicon Mac 上准备 Bash、Git 和 Xcode 命令行工具。
首次配置时，请在空目录中克隆以下仓库的发布版本。[sdk.rev](sdk.rev) 指定 esp-hal 版本，
该版本的 `tools.rev` 指定 [esp-tools](https://github.com/esp-blood/esp-tools) 版本。

```bash
set -eo pipefail
git clone --branch v0.1.0-alpha https://github.com/esp-blood/esp-hal.git
git clone --branch v0.1.0-alpha https://github.com/esp-blood/esp-tools.git
git clone --branch v0.1.0-alpha https://github.com/esp-blood/esp-bsp.git
cd esp-bsp
git -C ../esp-hal switch --detach "$(cat sdk.rev)"
git -C ../esp-tools switch --detach "$(cat ../esp-hal/tools.rev)"
```

在 SDK 根目录下安装[主机版 Blood 0.0.27](https://github.com/esp-blood/esp-hal/blob/v0.1.0-alpha/docs/build.md#prepare-a-clean-cache)
后返回 esp-bsp 根目录。若复用现有仓库，请确保 esp-tools 工作区干净且版本与指定提交一致。
以下命令会先核对版本再运行测试。

```bash
set -eo pipefail
export ESP_BLOOD_ROOT="$PWD/../esp-hal"
tools_rev=$(git -C "$ESP_BLOOD_ROOT" show "$(cat sdk.rev):tools.rev")
test "$(git -C ../esp-tools rev-parse HEAD)" = "$tools_rev"
export PATH="$PWD/../esp-tools/bin:$PATH"
esp run tools/ci/check
esp run tests/check host
```

[测试工具](tests/check/main.blood)从本地仓库导出锁定的 SDK 提交。若 SDK 位于其他位置，
请调整 `ESP_BLOOD_ROOT`。主机测试模拟外设并注入总线故障。
[集成测试](tests/boards/sensecap-watcher/integration.blood)通过模拟寄存器访问来检查 Blood HAL。

## 在 QEMU 中启动测试程序

在 SDK 仓库中[安装独立工具链](https://github.com/esp-blood/esp-hal/blob/v0.1.0-alpha/docs/standalone.md#prepare-the-tools)。
若缓存中已有主机版 Blood，请从安装乐鑫 LLVM 的步骤继续手动配置。自动安装工具需要全新的缓存目录。
保留当前终端环境并返回 esp-bsp 根目录。

```bash
esp run tests/check esp32s3
esp run tests/check image
```

QEMU 输出 `WATCHER BSP OK` 表示启动和滚轮解码检查通过。
镜像测试离线打包测试文件，并确认能拒绝损坏的输入。两个命令均不会打开串口。

默认测试无需厂商数据。如需在主机上回放全部 408 条屏幕初始化记录，并使用相同数据构建测试程序，
请[准备指定版本的 SPD2010 文件](docs/watcher-panel.md#optional-startup-input-and-host-replay)，
将 `PANEL_SOURCE` 设为其绝对路径。

```bash
esp run tests/check host --panel-source "$PANEL_SOURCE"
esp run tests/check esp32s3 --panel-source "$PANEL_SOURCE"
```

## 接入应用

| 任务 | 从这里开始 |
| --- | --- |
| 分配引脚、读取按键和滚轮、控制电池供电保持 | [板级接口](docs/watcher.md)和 [I²C 恢复](docs/watcher-recovery.md) |
| 绘制 RGB565 矩形、读取触点 | [显示](docs/watcher-panel.md)和[触控](docs/watcher.md#capacitive-touch) |
| 播放提示音、采集音量 | [扬声器](docs/watcher-audio.md)和[麦克风](docs/watcher-mic.md) |
| 打包并检查真机镜像 | [ROM 镜像和恢复](docs/watcher-flash.md) |

[操作员实测](https://github.com/esp-blood/demos/blob/v0.1.0-alpha/docs/watcher-validation.md#operator-check-after-the-tool-migration)确认显示正常，
转动滚轮或拖动滑块均可调光，短按滚轮可恢复到 50% 亮度，点按红色水滴可听到两个音符。

**请勿将 QEMU 镜像写入真机。** 真机镜像配置面向 ESP32-S3 芯片版本 v0.2、32 MiB 闪存。
写入偏移零处会覆盖引导程序，绕过原有 OTA 流程。尚未验证恢复出厂固件的流程。
写入前请确认目标设备、串口和写入授权。

## 许可

原创源码采用 [MIT OR Apache-2.0 双许可](LICENSE.md)。分发源码时请排除厂商数据和固件。
另请参阅[第三方声明](THIRD_PARTY.md)和[屏幕数据条款](docs/licensing.md)。
