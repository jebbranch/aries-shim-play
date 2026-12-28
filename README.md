# aries-shim-play

在 **Xiaomi Mi 2S（`aries` / MSM8960 / APQ8064 / Krait ARMv7）** 上用 **RAM-only `fastboot boot`** 玩的独立小项目：保留手机原厂 Linux 3.4.113 内核，**只把 ramdisk 换成自己的**——一个约 33 KB、不依赖 libc 的裸 syscall 静态 `init`。内核启动后直接把 720×1280 的 msmfb framebuffer 和 Synaptics RMI4 触摸屏交给它，跑一个 60 FPS 的打砖块像素游戏。

不写任何分区：`fastboot boot` 只把镜像放进内存；退出游戏（暂停菜单里按 MENU）会 `reboot` 回原 Android，卡住时**长按电源约 10 秒**强制重启即可，永远不落盘。

| 游戏中 | 暂停 |
|---|---|
| ![game](docs/shot-game.png) | ![paused](docs/shot-paused.png) |

（以上是 host 预览渲染的同款画面，不是屏摄。）

## 它怎么工作

```
ABOOT --(fastboot -s <serial> boot build/aries-shim-play.img)--> 内存
  boot.img v0: page 2048 / base 0x80200000 / kernel @0x80208000 / ramdisk @0x82200000 / tags @0x80200100
  kernel  = 原厂 zImage（逐字节不变，sha256 fde16c95…8a27e9）
  ramdisk = gzip newc cpio：/init + /dev/{console,null,input/} + /sys 目录
  cmdline = 原厂 cmdline
内核启动 → 解包 initramfs → 执行 /init（PID 1）
  init：mkdir/mknod 设备节点（该内核 CONFIG_DEVTMPFS=n）→ 挂 sysfs → 背光 255
        → /dev/fb0 ioctl/mmap → 主循环（~60 Hz）：
            轮转三缓冲 k = frame % 3，画一帧，FBIOPAN_DISPLAY(yoffset = k*1280)
  输入：RMI4 触摸（event2 sensor00fn11，MT-B，x 0..1100 / y 0..1900 → 720×1280）
        电容键（event1 sensor00fn1a：HOME/MENU/BACK）、音量键（event6 gpio-keys）
        电源键（event0 pmic8xxx_pwrkey）
```

没有 libc / busybox：`src/io.h` 是原生 ARM EABI `svc #0` 系统调用（open/read/write/ioctl/mmap2/mknod/mount/mkdir/nanosleep/gettimeofday/reboot），`src/util.c` 只提供编译器可能调用的 memcpy/memset/strlen，`src/font.h` 是 7×15 像素字体（由 `tools/gen_font.py` 从 macOS Monaco 12pt 生成的 1-bit 位图）。

## 玩法与按键

- **打砖块**：5 行 × 7 列彩色砖块、球带拖尾与击碎粒子、挡板带阴影、3 条命、过关加速；HUD 左上 `FPS` 实时显示帧率。

| 操作 | 作用 |
|---|---|
| 触摸拖动 | 移动挡板 |
| 点按屏幕 | 发球 / 重开 / 暂停时恢复 |
| 音量 + / − | 挡板右 / 左移动；READY 时也可发球 |
| HOME / BACK / 短按 POWER | 暂停 ⇄ 恢复 |
| MENU（游戏中） | 进入暂停 |
| **MENU（暂停面板中）** | **退出：`reboot(RESTART)` 回正常 Android** |
| 长按电源 ~10 秒 | 硬件强制重启（随时可用） |

状态流：`TAP TO LAUNCH` → PLAY → 掉球 `LIVES-1` → `GAME OVER / TAP TO RETRY`；清空砖块 → `STAGE CLEAR / TAP FOR NEXT LEVEL`；随时可 `PAUSED`（物理、粒子、计时全冻结）。

## 构建与上机

依赖：macOS 或 Linux、Android NDK 自带的 clang / ld.lld / llvm-objcopy、python3、`adb`、`fastboot`。host 预览还需要 Pillow 与 macOS 自带 Monaco 字体（仅 `make preview` / `gen_font.py` 用到）。

```bash
# 1) 准备原厂 boot.img（同型号同版本；例如从本机 boot 分区只读导出，或从官方包 payload.bin 提取）
cp /path/to/stock-boot.img ref/stock-boot.img        # ref/ 已 gitignore

# 2) 构建
make                 # build/aries-shim-play.img

# 3) 本地预览（不碰手机；渲染 PNG 到 out/preview/）
make preview

# 4) 上机（RAM-only）
make fastboot-mode   # adb -s 433a63de reboot bootloader（也可以手动 Vol Down + Power）
make boot            # 先核对 fastboot -s 433a63de 的 product=MSM8960，再 fastboot boot
```

- 默认序列号 `433a63de`，换成你的：`make SERIAL=xxxx boot`。
- NDK 默认找 `~/Library/Android/sdk/ndk/28.2.13676358`，其他版本用 `NDK=` 或 `TOOLCHAIN=` 指到 `toolchains/llvm/prebuilt/<host>/bin`。
- `make` 产物：`build/init`（32 位静态 ARM ELF，EABI5）、`build/initramfs.cpio.gz`、`build/aries-shim-play.img`（约 5.2 MB）。

## 开机诊断页

`init` 起来先显示 `ARIES PLAY DIAG`，任何触摸/按键后进入游戏（第一下输入被消耗）。这一页在开发时定位了几个硬件层的坑，保留下来也有意思：

![diag](docs/shot-diag.png)


- `FB x720 y1280 xv720 yv3840 bpp32` / `CLR r24/8 g16/8 b8/8 t0/8` / `FIX stride736 len11304960 vis2` —— `FBIOGET_VSCREENINFO` / `FSCREENINFO` 的原始回报
- `EVFD 0:4 1:5 2:6 3:7 4:8 5:9 6:10`、`NM 0-6 pmic8 senso senso apq80 apq80 h2w gpio-` —— 7 个 `/dev/input/eventN` 的 open 结果与 sysfs 里的设备名
- `NEV`（各设备事件计数）、`LAST`（最后一条 `type:code:value`）、`IN x y dn tap mv`
- `FRAME n PN x NS y FPS f` —— 帧号、上次 `FBIOPAN_DISPLAY` / `nanosleep` 返回码、实测 FPS
- R/G/B/C/M/Y/W/K 八条纯色条 + 16 级灰阶 + 每 80 px 的 Y 刻度线（同一份摘要还会在刻度线之间重复一遍），右缘每 20 px 变色的绿黄竖条

## 目录

```
src/
  start.S        入口：设栈 → bl kmain
  io.h           原生 ARM EABI syscall 封装
  main.c         PID 1：mknod、挂 sysfs、背光、fb0 初始化、三缓冲主循环、60Hz 节拍、LED 心跳
  evdev.c        读 event0..6：RMI4 MT-B 触摸、电容键、音量键、电源键
  fb.c/.h        32bpp 绘制 + 7x15 文字（可移植，host 也能编）
  game.c/.h      打砖块：8.8 定点物理、砖块/粒子/面板/暂停、FPS 显示
  diag.c/.h      开机诊断页
  font.h         tools/gen_font.py 生成
  util.c         freestanding memcpy/memset/strlen
tests/
  preview.c      host 预览：脚本玩家 + 暂停模拟 + PPM 导出
  diag_preview.c 诊断页 host 预览
tools/
  extract_stock.py  从原厂 boot.img 抽 zImage（校验 sha256）
  mkinitramfs.py    打包 gzip newc cpio（含 /dev 节点、/dev/input、/sys 目录）
  pack_boot.py      打 aries v0 boot image
  gen_font.py       Monaco 12pt → 7x15 1-bit 字体
  ppm2png.py        PPM → PNG
docs/                README 用截图（host 预览渲染）
ref/                本地放 stock-boot.img 等（已 gitignore，不入库）
```

## 踩过的坑（都在代码注释里）

- **像素格式**：`FBIOGET_VSCREENINFO` 报 `r24/8 g16/8 b8/8 t0/8`，但实测 MDP 扫描是 **RGBX（R 在 bit0-7）**——写 `0xFF000000` 变黑、`0x00FF0000` 变蓝、`0x0000FF00` 变绿。`main.c` 硬编码 `r=0,g=8,b=16`，不信任 var 位域。
- **没有 devtmpfs**（`CONFIG_DEVTMPFS is not set`）：`/dev` 里的节点（fb0 `29:0`、eventN `13:64+N`）全靠 `mknod`；且 `/dev/input` 目录必须先存在（cpio 里带 + init 里 `mkdir`），否则 `mknod` 返回 `ENOENT`、open 表现为 `-2`。
- **显示更新 = 翻转 buffer**：fb0 是 triple buffer（`yres_virtual=3840`），一直画 buffer 0 不 pan，屏上就永远是第一帧（表现为“画面卡住、触摸无反应、FRAME 0”）。必须每帧画到下一个 buffer 再 `FBIOPAN_DISPLAY(yoffset=k*1280)`。
- **别 `FBIOBLANK(POWERDOWN)`**：想着重置 MDP，结果背光直接熄掉且 `unblank` 救不回（黑屏教训）。只保留启动时的一次 `FBIOBLANK(UNBLANK)`，并在其后补写 `lcd-backlight/brightness=255`。
- **触摸不是 atmel**：i2c `3-004a/4b/4c` 的 `atmel_mxt_ts probe failed` 是噪声。真实触摸是内置的 **Synaptics RMI4 s3202**（`rmi_i2c 3-0020`，IRQ GPIO 6，`/proc/modules` 为空、`/sys/module/rmi_*` 存在），固件随内核内置（全盘找不到 `rmi4/s3202_ver5.img` 文件），不需要任何 .ko 或固件。
- **触摸坐标**：MT-B 协议，`ABS_MT_POSITION_X ∈ 0..1100`、`Y ∈ 0..1900`，按 720×1280 等比映射。
- **触摸事件没反应先查 fd**：`open("/dev/input/event2")` 返回 `-2` 曾经是目录缺失，不是驱动问题；诊断页 `EVFD/NM/NEV/LAST/IN` 一眼分清。
- **ARM EABI syscall**：`r7` = 编号，`svc #0`；`-mcpu=cortex-a15 -mgeneral-regs-only -fno-pic -fno-pie -marm`。`gettimeofday`(78)、`nanosleep`(162)、`mmap2`(192)、`mknod`(14)、`reboot`(88) 都在设备同内核上验证过。
- **60 FPS 节拍**：不再固定 `nanosleep(16ms)`；用 `gettimeofday` 打绝对截止时刻 `deadline += 16667us`，余量 >1.5 ms 睡眠、否则自旋；每 0.5 s 统计一次真实 FPS 显示在 HUD。`FBIOPAN_DISPLAY` 若阻塞等 vsync 则由 vsync 定拍。
- **诊断页上半部分曾在 v2 被“遮”住**，v4 强制 RGBX 后消失；最终确认根因是冻结在首帧叠加颜色错乱。

## 验证状态

在真机（`aries`，序列号 `433a63de`，Android 7.1.2 / Linux 3.4.113）上：v5 起画面正常、触摸与按键全部可用（“完全能玩了”）；v6 加上暂停、MENU 退出回 Android、FPS 显示与 60Hz 节拍后用户确认无问题。所有启动均为 `fastboot boot` RAM-only，**从未执行 flash / erase**。

## License

[AGPL-3.0](LICENSE)（GNU Affero General Public License v3.0）。
