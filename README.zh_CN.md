# esp-bsp

<a href="README.md">English</a> · [版本说明](RELEASE_NOTES.md) · [CI](docs/ci.md)

**面向 ESP32-S3 SenseCAP Watcher 的原生 Blood 板级支持包。**
[板级驱动](boards/sensecap-watcher)通过 [esp-hal](https://github.com/esp-blood/esp-hal)
控制屏幕、触控、滚轮、电源和音频硬件。[Watcher 示例](https://github.com/esp-blood/demos/blob/main/docs/native.md)
负责界面和交互，运行时无需 ESP-IDF。

> **v0.1.0-alpha · 私有源码预览版。** [真机记录](docs/qualification.md)
> 只覆盖一台 PCB 版本未知的标准版 Watcher。Watcher Plus、其他 PCB 版本和长时间运行尚未验证。

## 无需开发板，先在主机上测试驱动

在 Apple Silicon Mac 上准备 Bash、Git、Xcode 命令行工具和
[Blood 0.0.27](https://github.com/esp-blood/esp-hal/blob/main/docs/build.md#prepare-a-clean-cache)。
将可信的 esp-hal 和 [esp-tools](https://github.com/esp-blood/esp-tools)
私有仓库放在 esp-bsp 的同级目录。使用[锁定的 SDK 版本](sdk.rev)及该版本
`tools.rev` 指定的 esp-tools 提交。在 esp-bsp 根目录运行以下命令，先核对工具版本再测试。

```bash
set -eo pipefail
export ESP_BLOOD_ROOT="$PWD/../esp-hal"
tools_rev=$(git -C "$ESP_BLOOD_ROOT" show "$(cat sdk.rev):tools.rev")
test "$(git -C ../esp-tools rev-parse HEAD)" = "$tools_rev"
export PATH="$PWD/../esp-tools/bin:$PATH"
esp run tools/ci/check
esp run tests/check host
```

[测试工具](tests/check)从本地仓库导出锁定的 SDK 提交。若 SDK 位于其他位置，
请调整 `ESP_BLOOD_ROOT`。Blood 主机测试模拟外设并注入总线故障。
[集成测试](tests/boards/sensecap-watcher/integration.blood)通过模拟寄存器访问来检查 Blood HAL。

## 在 QEMU 中启动测试程序

在 SDK 仓库中[安装独立工具链](https://github.com/esp-blood/esp-hal/blob/main/docs/standalone.md#prepare-the-tools)，
保留当前终端环境并返回 esp-bsp 根目录。

```bash
esp run tests/check esp32s3
esp run tests/check image
```

QEMU 输出 `WATCHER BSP OK` 表示启动和滚轮解码检查通过。
镜像测试离线检查打包流程，并确认能拒绝损坏的输入。两个命令均不会打开串口。

如需在主机上回放全部 408 条屏幕初始化记录，并使用相同数据构建测试程序，
请[准备指定版本的 SPD2010 文件](docs/watcher-panel.md#optional-startup-input-and-host-replay)，
将 `PANEL_SOURCE` 设为其绝对路径。该文件仅提供数据。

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

请勿将 QEMU 镜像写入真机。将真机镜像写到偏移零处会覆盖引导程序，绕过原有 OTA 流程。
尚未验证恢复出厂固件的流程。

## 许可

当前适用[私有条款](LICENSE.md)。符合条件的原创部分计划采用 `MIT OR Apache-2.0` 双许可，
尚待所有者确认。源码分发包不包含厂商数据或固件。
