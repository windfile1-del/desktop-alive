# Phase 0A · Windows 桌面宿主最小验证

**不是桌面安装包，也不是 D3D11 标记窗的升级版。** 这是独立的 Win32/GDI 纯色标记。日常运行不需要它。只在专用测试账户或可还原的 Windows 虚拟机，以普通用户权限运行桌面实验。是否能挂载、是否真的在图标下方可见、真实点击是否正常是三项不同结果。

## 先跑普通窗口

在 Visual Studio Developer Command Prompt（Windows 10 1703+ / 11，近期 Windows SDK）从仓库根目录执行：

~~~cmd
phase0\windows\lifecycle\build.cmd
powershell.exe -NoProfile -File phase0\windows\lifecycle\verify-window.ps1
phase0\windows\lifecycle\build\lifecycle.exe
~~~

- 构建后只自动执行 `--self-test`，不创建窗口。可选验证脚本**只**开普通窗口，约 3 秒后模拟绘制失败，严格核对绘制、退出码 4 和清理日志；不要中途操作或最小化该窗口。
- 不传参数等同 `--window`。正常情况下应看到蓝绿色矩形；在窗内双击会记录本窗口的按下、双击消息。拖到另一屏观察 DPI，Esc 或关闭退出。它不寻找 Explorer 宿主。
- 交互模式的消息循环约 60 秒后退出。可在启动它的终端按 Ctrl+C 提前结束。同步系统调用、拖窗或宿主挂起可能延迟退出，**这不是硬超时或独立看门狗**。

## 桌面实验必须单独选择

在同一终端进入构建目录，先**只**查看候选层：

~~~cmd
cd phase0\windows\lifecycle\build
lifecycle.exe --inspect
echo %ERRORLEVEL%
~~~

检查 `OS build`、`MONITOR` 的物理像素边界、工作区、DPI 与 `TARGET`。默认主屏，序号从 0 开始，只对本次拓扑有意义。普通窗口和检查模式均会创建本进程隐藏的 1 像素 DPI 参考窗，退出时销毁；`--inspect` 不创建桌面子窗。若返回 3，记录拒绝原因即止，**不要修改图标、壁纸、Explorer 或提升权限来绕过它**。

只有出现 `CANDIDATE`、确认测试环境和目标屏无误，才可在新一轮显式选择桌面模式。下例的 `0` 换成要测的序号，每条是独立实验：

~~~cmd
lifecycle.exe --desktop --monitor=0
lifecycle.exe --desktop --monitor=0 --simulate-renderer-failure
~~~

标记为目标屏工作区正中 192×120 DIP 的单色子窗，按该屏 DPI 缩放大小；屏幕原点保留有符号物理像素，先算标记的屏幕矩形，再减去父窗客户区的屏幕原点。拒绝越界、比例不符、父子坐标不一致的情况。不同时占用两屏。

## 边界和失败行为

1. `host.c` 据 `GetShellWindow` 定位本会话的系统 Explorer，校验系统路径、非提升状态、PID、窗口类和从属关系；保留原进程的查询/等待句柄防止仅凭 PID 重连。只接受一个可见的桌面图标根及其直接的 `SHELLDLL_DefView → SysListView32`、同一进程的主任务栏，以及图标根紧下方**已有且空闲**的经典顶层 `WorkerW`。非重定向、抬升式桌面、缺层、已有其他子窗、非 PMv2 父窗、可见性或身份不确定均拒绝。即使在经典布局，这个保守子集也可能不存在。
2. `probe.c` 在创建前复查；直接创建隐藏的自有子窗，不以顶层窗冒充桌面。使用禁用、分层透明输入、禁止父通知等样式。显示前后核对所有者、父窗、样式、位置和 DPI。只对自己的窗执行显示、绘制与销毁。不向 Explorer 发私有命令、不重排 Shell 窗口、不改壁纸、注册表或图标、不装钩子、不采集用户的鼠标轨迹、按键、窗口标题或文件名，不启动应用。
3. 消息循环等待原 Explorer 进程退出，并约每 250 ms 重新核验窗口链、显示器和工作区。身份、层级、可见性或拓扑变化，意外输入、焦点或绘制故障都结束本次实验。退出只清理自己的对象，**永不自动重连**；新一轮需要重新明确选择。没有独立渲染进程，`--simulate-renderer-failure` 是本进程内的故障分支，不是进程崩溃、GPU 丢失或 Explorer 重启实测。
4. 跨进程窗口关系和检查存在竞态，轮询也可能漏掉短促变化。禁止把本探针当作安全隔离层或常驻宿主。显示异常、焦点被抢、丢点击、图标/任务栏异常或进程滞留均是**失败**，即使日志正常。停止实验，保留日志，必要时还原测试虚拟机；不要顺带操作 Explorer。

`PREFLIGHT` / `RECHECK` 位掩码：01 所有者，02 经典布局，04 图标链，08 候选层，10 可见性，20 拓扑，40 子窗，80 显示（均为十六进制）。`CANDIDATE` 只代表当时的层级检查。`READY` / `paints` 只代表 GDI 绘制，不能证明 DWM 合成可见。
`OBSERVED` 只在状态变化时记录前台是否属于桌面、标记中心一个固定点是否落入图标根；[WindowFromPoint 会跳过禁用窗口](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-windowfrompoint)。这不是点击验证、Win+D 按键检测或遮挡率测量。`local_inputs=0` 是必要条件而非充分条件。

退出码：0 正常结束或检查找到候选层；1 自检失败；2 参数无效；3 环境/预检拒绝；4 运行中中止或模拟故障；5 无法确认清理。检查被拒或中止不计挂载通过；模拟故障必须同时看到 `SIMULATED`、`reason=render-failed` 和 `teardown=clean`，不能只看 4。

## Windows 人工验收表（本次全部未测）

每次保存命令、提交、系统构建号含补丁、架构、全部 `MONITOR` 行、预检位、开始/结束日志与退出码，再填写观察结果及异常。不要把未测或被拒填成通过。仅使用隔离环境中的无敏感内容测试图标，不启动真实入口。

| 项目 | 操作和验收条件 |
|---|---|
| 对照 | 先无探针，再普通窗口。单击测试图标、从空白处拉框、切换已有任务栏窗口，记录原生行为。 |
| 层级与点击 | 桌面模式下现场确认色块可见且位于图标下，跨色块框选、右击空白后取消、单击原图标和任务栏切换均与对照一致。看不到或挡住图标均不通过。 |
| 遮挡、Win+D | 用已有普通窗口先半挡再全挡，恢复，再连续两次 Win+D。标记不得浮到应用上，不得抢焦；层级保持正确或安全退出。分别记录“保持”和“退出”，不能称为零呈现。 |
| 混合 DPI | 例如 100% 主屏、左侧 150% 副屏，分别显式选择；核对负原点、矩形和可见大小，允许拒绝但不算双屏通过。仅在预先安排的缩放/热插拔测试中观察退出，不应漂移到另一屏。 |
| Explorer 代次 | 仅在测试环境已安排的外部替换或自然重建时观察。本程序不会触发替换。原宿主丢失须退出、无残窗、不重连；之后另行检查新代次。未观察到替换即未测。 |
| 故障与退出 | 比对正常退出和模拟故障，确认自身窗口消失、桌面原样可操作。进程硬退出和独立渲染器失联需另测，不能据此标通过。 |
| 不兼容布局 | 读检查和显式桌面模式均应拒绝，不产生可见标记或顶层替代窗。记录具体原因，与兼容布局的挂载成功分开统计。 |

## Linux 可复查的部分

~~~bash
bash phase0/windows/lifecycle/verify.sh
ZIG=/absolute/path/to/zig bash phase0/windows/lifecycle/verify.sh --cross
~~~

本轮 Linux 通过同一 `main --self-test` 的纯 C 策略测试和 CLI 负例，覆盖混合 DPI/负坐标、宿主代次或句柄变化、模拟可见性丢失、意外输入及故障后不可重连；大量断言来自 DPI 扫描，不是等量实机用例。Zig 0.14.1 已交叉编译 x86-64 与 ARM64，检查嵌入清单和有限的 API 名称；这不是运行测试。PowerShell 脚本只做了语法解析。未运行 MSVC、Windows 可执行文件或真实桌面实验，未选定引擎。

**为何没有直接接入候选库**：[固定 Lumin Windows 实现](https://github.com/jensroth-git/LuminWallpaper/blob/880a6807e37bc16d557974053147c6c11e00f307/src/platform/windows/desktop_integration_windows.cpp#L101-L161) 会请求建立桌面层，清理时重新应用壁纸，[部分路径还调整 Shell 窗口顺序](https://github.com/jensroth-git/LuminWallpaper/blob/880a6807e37bc16d557974053147c6c11e00f307/src/platform/windows/desktop_integration_windows.cpp#L228-L253)。本轮只读对照，未使用其实现。[FeatherWall 的布局说明](https://github.com/RitvikDayal/featherwall/blob/3c86faa2e16cc3a37be2b6ad24898a4082f7bd75/docs/architecture.md) 也区分了现代抬升桌面的合成路径；本实验不假定 GDI 在该层可见。Win32 依据：[分层窗口命中规则](https://learn.microsoft.com/en-us/windows/win32/winmsg/window-features#layered-windows)、[跨进程重设父窗的 DPI 风险](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setparent)、[GetDpiForWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdpiforwindow)。
