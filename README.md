# heli

面向 RK3568 Linux 桌面的 Qt 5 设备控制工程，使用 C++17 和 CMake 构建。

工程生成两个程序：

- `heli-service`：底层控制服务，负责 GPIO、RS485 和设备控制逻辑。
- `heli-ui`：Qt Widgets 操作界面。

两个程序通过本机 Unix Domain Socket 通信，协议采用 4 字节大端消息长度加 JSON 数据。

## 依赖

Debian/Ubuntu 开发机需要安装 Qt 5 开发包：

```bash
sudo apt install build-essential cmake qtbase5-dev
```

## 构建

```bash
cmake -S . -B build
cmake --build build
```

也可以单独构建某个程序：

```bash
cmake --build build --target heli-service
cmake --build build --target heli-ui
```

## RK3568 交叉编译工具链

工具链：`gcc-linaro-7.5.0-2019.12-x86_64_aarch64-linux-gnu`

配置交叉编译环境：

```bash
export PATH=/tmp/gcc-linaro-7.5.0-2019.12-x86_64_aarch64-linux-gnu/bin:$PATH
export CC=aarch64-linux-gnu-gcc
export CXX=aarch64-linux-gnu-g++
export AR=aarch64-linux-gnu-ar
export STRIP=aarch64-linux-gnu-strip
```

配置完成后，可通过以下命令确认工具链：

```bash
$CC --version
$CXX --version
```

交叉编译 Qt 程序时，除了上述编译器，还必须提供为 RK3568/AArch64 编译的 Qt 5 开发库和 sysroot，并通过 CMake 工具链文件配置其路径；不能链接开发机的 x86-64 Qt 5 库。

## 运行

```bash
./build/heli-service
```

在另一个终端启动界面：

```bash
./build/heli-ui
```

界面使用无边框全屏，忽略窗口关闭请求。设备的专用操作模式使用
`deploy/kiosk/` 中的 LightDM 会话配置：直接运行界面，不启动桌面、
任务栏或窗口管理器；界面退出后自动重新启动。Xorg 配置禁用键盘切换
虚拟终端和终止 X 会话。维护通过 SSH 进行。

设备部署路径为 `/opt/heli/bin/`，控制服务由 `heli-service.service`
管理，界面日志在 `~/.local/state/heli/ui.log`。这些配置面向当前的
Ubuntu/LightDM、`linaro` 用户设备。启用专用会话需要重启 LightDM，
会结束当前桌面会话；SSH 不受影响。

SSH 维护命令：

```bash
sudo systemctl status heli-service
sudo journalctl -u heli-service -n 50
# 临时停止操作界面（不会关闭 SSH）
sudo systemctl stop lightdm
# 恢复操作界面
sudo systemctl start lightdm
```

## 设备调试记录（2026-11-27）

本次验证设备为 `Rockchip RK3568 ZYSJ 2168K V10 Board`，
运行 Ubuntu 24.04、Linux 6.1.141 / AArch64，Qt 5.15.13。
设备系统时钟与开发机日期不一致，以下日期以开发机为准。

### 编译与部署

开发机 CMake 构建已通过。设备缺少 CMake 和 Qt 开发包，且其软件源
被网络认证页面拦截；因此本次下载 Ubuntu 官方的
`qtbase5-dev_5.15.13+dfsg-1ubuntu1_arm64.deb`，仅解压到
`/home/linaro/heli-test/qt-dev`，通过设备上的 `g++` 原生编译，
链接设备已有的 Qt 运行库，没有替换系统 Qt。

设备源码位于 `/home/linaro/heli-test/src`，测试二进制位于
`/home/linaro/heli-test/bin`。以下命令在设备上重现本次编译：

```bash
cd /home/linaro/heli-test
qt_headers="$PWD/qt-dev/usr/include/aarch64-linux-gnu/qt5"
g++ -std=c++17 -O2 -fPIC -Wall -Wextra -Wpedantic \
  -Isrc/src/common -I"$qt_headers" -I"$qt_headers/QtCore" \
  -I"$qt_headers/QtNetwork" src/src/service/main.cpp \
  -o bin/heli-service -l:libQt5Core.so.5 -l:libQt5Network.so.5
g++ -std=c++17 -O2 -fPIC -Wall -Wextra -Wpedantic \
  -Isrc/src/common -I"$qt_headers" -I"$qt_headers/QtCore" \
  -I"$qt_headers/QtNetwork" -I"$qt_headers/QtWidgets" -I"$qt_headers/QtGui" \
  src/src/ui/main.cpp -o bin/heli-ui-kiosk \
  -l:libQt5Widgets.so.5 -l:libQt5Gui.so.5 \
  -l:libQt5Core.so.5 -l:libQt5Network.so.5
```

设备已安装以下文件：

| 工程文件 / 产物 | 设备安装位置 |
| --- | --- |
| ARM64 heli-ui-kiosk | `/opt/heli/bin/heli-ui` |
| ARM64 heli-service | `/opt/heli/bin/heli-service` |
| deploy/kiosk/heli-kiosk-session | `/usr/local/bin/heli-kiosk-session` |
| deploy/kiosk/heli-kiosk.desktop | `/usr/share/xsessions/heli-kiosk.desktop` |
| deploy/kiosk/heli-service.service | `/etc/systemd/system/heli-service.service` |
| deploy/kiosk/99-heli-kiosk.conf | `/etc/lightdm/lightdm.conf.d/99-heli-kiosk.conf` |
| deploy/kiosk/99-heli-kiosk-xorg.conf | `/etc/X11/xorg.conf.d/99-heli-kiosk.conf` |

控制服务已启用开机启动，默认目标为 `graphical.target`，显示管理器为
LightDM。原 LightDM 和 Xorg 配置备份在设备的
`/home/linaro/heli-test/kiosk-backup-20260729-023350/`。

### 已验证的结果与限制

- ARM64 两个程序编译成功，动态库检查没有缺失项。
- 重启 LightDM 后自动进入专用会话，SSH 连接仍正常。
- 界面覆盖 DSI-1 屏幕的 `1280×800` 区域，左上角为 `(0, 0)`。
- 中文显示正常，界面日志确认已连接控制服务。
- 未运行 XFCE 桌面、面板、窗口管理器或终端。
- 模拟 Esc、Alt+F4、Alt+Tab、Super、Ctrl+Alt+T、Ctrl+Alt+F2 后，
  仍停留在操作界面；活动终端保持 `tty7`。
- 直接发送 `WM_DELETE_WINDOW` 请求后，界面进程保持不变。
- 通过 SSH 终止界面进程后，专用会话自动重新启动界面并连接服务。
- Xorg 日志确认加载了 `DontVTSwitch` 和 `DontZap` 配置。
- 用户已现场确认显示效果；截图保存于
  [设备全屏截图](docs/debug/heli-kiosk-screen.png)。

尚未实际整机断电或重启验证；目前验证的是显示会话重启和进程恢复。
最初窗口模式的自动点击测试未通过，不能视为按钮功能验收。
当前服务只维护内存中的称重、阀门及电机状态，尚未驱动真实 GPIO、
RS485、称重模块或电机；校准仅返回接收提示。
专用会话用于限制本地日常操作，SSH 管理员仍可维护系统。

### 网络与 GPIO 调试结果

`end0` 保留 DHCP，并增加固定地址 `192.168.1.10/24`。
设备通过 `/etc/dhcpcd.exit-hook` 在启动和网络重连时恢复该地址；
对应配置保存于 `deploy/network/dhcpcd.exit-hook`，合并时应保留已有钩子。
本次 DHCP 地址为 `172.16.17.224`，不保证租约永久不变。
当前开发机的 NetworkManager 有线配置还保存了到 `192.168.1.10/32`
的直连路由。曾成功通过固定地址认证登录；后续部署使用 DHCP 地址。
此前网络中另有 MAC 应答固定地址的 ARP，来源尚未完全确认，
固定地址在其他电脑上的可达性需结合其路由和同网段配置检查。
登录账号为 `linaro`，密码不保存在仓库中。

| 驱动名称 | 芯片引脚 | 本次内核 GPIO 编号 |
| --- | --- | --- |
| user_io01 / user_io02 | GPIO3_D2 / GPIO3_D3 | 122 / 123 |
| user_io03 / user_io04 | GPIO3_A7 / GPIO3_B0 | 103 / 104 |
| user_io05 / user_io06 | GPIO3_A1 / GPIO3_A2 | 97 / 98 |
| user_io07 / user_io08 | GPIO2_D3 / GPIO2_D5 | 91 / 93 |
| i2c_sda / i2c_scl | GPIO1_A0 / GPIO1_A1 | 32 / 33 |
| i2c_irq / i2c_rst | GPIO0_A5 / GPIO0_A6 | 5 / 6 |

上述 GPIO 检查时均为输出低电平，由 `rkxx_user_gpio` 驱动占用，
提供 `/dev/user_gpio`。是否支持切换输入以及物理插针排列尚未确认；
本次没有修改这些 GPIO 的方向、电平或复用配置。

## 键盘输入测试

启动界面后默认显示“键盘输入测试”页，可切回“设备控制”页。
提供名称、备注、数量、数值四个输入框，点击输入框即可使用内置屏幕键盘，
也支持外接键盘。文字字段使用错位排列的字母键盘，数字字段自动切换为
独立数字键盘。屏幕键盘支持单次大写、大写锁定、数字与符号页、空格、
长按连续退格、光标移动及清空。点击键盘工具栏的 `EN / 中` 切换中文拼音，
再次点击 `中 / EN` 返回英文；外接键盘也可使用 Ctrl+Space 切换。

中文模式复用开源 [libpinyin](https://github.com/libpinyin/libpinyin) 2.8.1
引擎及系统词库，通过其公开 C API 动态加载 `libpinyin.so.15`，没有内置
简化拼音字表或复制引擎源码。设备已安装 `libpinyin15`、`libpinyin-data`。
引擎及词库的许可证以系统包中的版权文件为准（libpinyin 为 GPL-3.0-or-later）。
其他设备需安装相应运行库与词库；缺少依赖时保留英文输入，并显示提示。
非标准词库路径可通过 `HELI_PINYIN_DATA` 环境变量指定。

输入完整拼音（如 `nihao`、`zhongguo`）后点击候选词，或用空格选择当前页
首个候选词；可翻页选择其他候选词，外接键盘支持 1–5 和 PageUp/PageDown。
选择单字时剩余拼音会保留，退格优先删除拼音，Esc 先取消拼音。
有未确认拼音时，回车先选词；再次回车才切换到下一项。
语言或字段切换时先提交当前拼音，避免丢字；无法成词时保留原拼音。
候选词超过输入框长度限制时不会截断提交，需先删除已有内容。
数量和数值字段始终使用数字键盘。中文输入离线运行，不需要启动桌面输入法。

整数范围为 `0～999999999`，小数范围为 `-999999～999999`、最多三位小数。
页面显示当前输入预览，输入不完整时会提示。“下一项”或外接键盘回车
依次切换字段，最后一项显示“完成”并收起键盘；未完成的数值不能确认。
整数框禁用正负号和小数点，小数框已有小数点时不再插入重复的小数点。
收起键盘后再次点击输入框可重新显示，Esc 也可收起键盘。
测试输入不会下发控制指令，也不会跨进程重启保存。

本机已验证键盘随字段切换、单次大写与大写锁定、符号页、退格、选区替换、
数字格式校验、正负号切换、下一项与完成、未完成数值拦截、
外接键盘事件、键盘重新显示以及清空全部。

中英文与候选词回归测试：

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

`pinyin-input` 测试会检查常用词、点选与物理键盘选词、部分拼音提交、翻页、
模式切换、数字框、长度限制及 1280×744 布局。没有 libpinyin 或词库的
开发机将跳过此项；完整验证应在安装依赖的目标设备上执行。

本次目标设备原生编译并运行上述测试已通过，随后已更新 `/opt/heli/bin/heli-ui`，
真实全屏界面确认可以显示中文和英文混合内容。测试生成的
[中文候选词截图](docs/debug/heli-chinese-keyboard.png) 与
[实际界面截图](docs/debug/heli-keyboard-live.png) 已保存。
更新前界面备份在设备 `/home/linaro/heli-test/bin/heli-ui-before-pinyin`。
