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
