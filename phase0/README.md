# Desktop Alive · Phase 0 实验夹具
这是性能和交互对照场景，不是桌面安装包，也不是最终美术方案。默认只运行在普通窗口。
不使用桌面 Shell，不隐藏系统图标，不启动应用，不安装常驻进程。

## 已实现
- 同一 CSV 定义桥、两块岛、工坊、图书馆、水面以及居民行走路线。Y 向上，按世界坐标计量。相机为正交，位置 (11,14,14)，观察原点，竖直取景 22 世界单位。Godot 原型使用方向光，Raylib 初版使用无光照纯色；构图和负载可对照，光照尚未对齐，禁止据此做性能排名。
- 使用 3、30、50 三个居民档；10 Hz 固定轨迹采样，120 tick 同一循环及固定初相。游戏式寻路、社交和个性化不属于此夹具。
- Godot Compatibility 适配器显示场景；普通窗口下 R 归位/恢复漫游，P 暂停/恢复逻辑和渲染。没有按键启动软件或自动遮挡检测。Qt/Win32 等外层的输入和呈现不是无头运行测得的。
- 共享负载可用 Python 3 重新生成，不下载资产、不引入第三方源代码。

## 试用世界包 Signal Bay

从本目录执行 `./build/desktop-alive-raylib --village --world=signal-bay`，按 R 观察沿岸灯塔和船舱随居民归巢变色。Godot 对照入口是 `godot --path godot -- --world=signal-bay --residents=30`，显示带相同地标的基准场景，不含 Raylib 村落的角色卡片。两条路线读取同一份纯数据，默认不选包。见 [格式、创作与验证](worldpacks/README.md)。

## 复现
源文件位于 godot/。安装 Godot 4 后，在本目录运行（终端命令名称因平台而异）：
```
godot --path godot --max-fps 30 -- --residents=30
godot --headless --path godot -- --self-test --residents=50
```
发布包需显式保留三个 CSV 作为原始数据；编辑器和源目录运行不需要导出。

## 首轮测法与淘汰条件
1. 先跑普通窗口，再跑相同负载的桌面层，不混合归因。先以单色标记窗验证桌面宿主：Win+D、Explorer 重启、杀渲染器、显示器布局和 DPI 切换。以临时合成居民和模拟派发计数验证输入；原生图标和任务栏全程可用。任何输入误触和退出后无法恢复先修，在此之前不启用隐藏原生图标。
2. 同机、同刷新率、同一电源模式以及固定 1920×1080。每条件预热 30 秒，采样 60 秒，至少三轮。记录空桌面、仅宿主、普通窗口与桌面态；桌面态分别记录可见、半遮挡、全遮挡。先以渲染器自报提交计数及 Windows [PresentMon](https://github.com/GameTechDev/PresentMon) 追踪交叉验证，完全遮挡要看到稳定期零提交，不以截图不变化代替。DWM 单列，与同设置空桌面对照。记录 GPU 引擎和实际适配器，不混同软件 GPU、集成显卡与独显。
3. GPU 驱动、交换链类型、呈现事件、原生图标行为与真实 Shell 入口均要在 Windows 验收。每条路线先做到同一输入和视觉负载可对照，再测试表达上限。帧时间与资源预算未实测，不按 Linux 无头数据判优劣。
4. 只有通过输入/恢复之后，才按性能余量、内容作者工作量、维护复杂度选型；Web 预览不是第四条已经通过的后端。

## 已核到的关键差别
- [Godot RenderingServer](https://docs.godotengine.org/en/stable/classes/class_renderingserver.html#class-renderingserver-property-render-loop-enabled) 可关绘制但不自动停逻辑；宿主可见性、渲染和模拟应分别控制。普通父窗测试可试 [Godot --wid](https://docs.godotengine.org/en/stable/tutorials/editor/command_line_tutorial.html)，但不能据此认定 Explorer 桌面层和跨进程恢复已兼容。
- [DXGI 状态说明](https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/dxgi-status) 明确 flip-model 不返回 DXGI_STATUS_OCCLUDED，不能把它当作通用停止信号。Raylib 路线也不以引擎最小化状态替代宿主可见性判断。
- [LuminWallpaper MIT 固定版](https://github.com/jensroth-git/LuminWallpaper/tree/880a6807e37bc16d557974053147c6c11e00f307) 先跑 Raylib 样例，重点验证输入归属；[Raylib 5.5](https://github.com/raysan5/raylib/tree/c1ab645ca298a2801097931d1079b10ff7eb9df8) zlib/libpng 许可，首轮对照候选；[FeatherWall MIT 固定版](https://github.com/RitvikDayal/featherwall/tree/3c86faa2e16cc3a37be2b6ad24898a4082f7bd75) 对照原生合成和恢复；[Lively 固定版](https://github.com/lively-community/lively/tree/bbffe033a85e5b4b6f65e127bd01efef72ffa703) 仅对照拓扑和生命周期，不复制实现。

## 本轮实测
2026-12-06，Linux 云电脑 Godot 4.7.2，三个居民档均通过无头自检（场景装载、轨迹、归位、暂停、恢复）。Godot 本轮未实测出图。Raylib 5.5 用官方 Linux SDK 编译，三档逻辑自检通过。另用其固定源码构建 GLFW Null + OSMesa 测试适配（不影响标准 SDK，不作为发行依赖），Mesa llvmpipe 真正渲染 1920×1080 像素；三个档位均检查第一个可辨识居民的旧位置与归位后位置，不以控制台状态替代出图。原生探针已在 Linux 交叉编译，当时尚未测试 Windows 运行及合成性能，LuminWallpaper 尚未接线。


## Raylib 复现

1. 下载[上游 5.5 发行版](https://github.com/raysan5/raylib/releases/tag/5.5)的 Linux AMD64 SDK，解压后用 `RAYLIB_SDK=/absolute/sdk bash raylib/build-linux.sh` 编译。SDK 压缩包在本次校验的 SHA-256 为 `3d95ef03d5b38dfa55c0a16ca122d382134b078f0e5b270b52fe7eae0549c000`。
2. 在项目目录运行 `./build/desktop-alive-raylib --self-test --residents=50`。在有窗口系统时，去掉 `--self-test` 可看场景；R 归位，P 暂停，不派发真实应用。
3. 软件渲染复现：指定[固定 Raylib 源码压缩包](https://codeload.github.com/raysan5/raylib/tar.gz/c1ab645ca298a2801097931d1079b10ff7eb9df8)及本机能加载的 `libOSMesa.so.8` 所在目录，运行 `bash raylib/software-smoke-linux.sh /path/to/source.tgz /path/to/mesa-lib`。脚本只在新建临时目录修改测试用 GLFW 平台配置。三档原始输出在 `results/raylib-software-render.txt`，三居民实出图对比在 `results/Raylib-归巢实验.png`。

## Windows D3D11 标记窗

`windows/native_probe.c` 是标准窗口内的 flip-discard 标记窗，不挂桌面层、不改变图标、不调用真实快捷方式。P 暂停，Esc 退出。日志记录 DPI、父窗口、成功 Present 次数和交给测试窗口的双击，不装全局输入钩子。最小化或主动暂停时不调用 Present；对普通应用的完整遮挡与 DWM 行为未获验证，不等同于零桌面开销。

Visual Studio 开发者命令行可用 `windows\build.cmd` 构建。后续 [主分支托管烟测](https://github.com/windfile1-del/desktop-alive/actions/runs/47624675144/job/146003338123) 已在 Windows Server 2025 用 MSVC 构建成功，验证了 D3D11 普通窗口的暂停、恢复与正常退出（成功 Present 计数为 66、66、131）。这未验证鼠标输入、Explorer 挂载或实际 GPU 性能。以下是此前的 Zig 0.14.1 交叉编译命令：
```
zig cc -target x86_64-windows-gnu -std=c11 -Wall -Wextra -Werror -O2 \
  windows/native_probe.c -ld3d11 -ldxgi -ldxguid -luser32 -o desktop-alive-native-probe.exe
```
查看 `results/windows-cross-compile.txt` 的 PE 头和导入 DLL。源码包不包含可执行文件。后续在隔离 Windows 用户桌面先跑普通窗口行为和生命周期对照，再接 LuminWallpaper、最后测真实桌面挂载与回退。

## 交互片段 Lantern Reach

普通 Raylib 窗口：从本目录运行 `./build/desktop-alive-raylib --village`。R 切换归巢与漫游；1、2、3 或 Tab 选中居民；Enter 或双击预览该居民的入口。模拟打开只在界面和标准输出里记一条事件，不触碰实际程序或用户文件。绘制和交互片段不改变用于三路线比较的标准场景。

`./build/desktop-alive-raylib --village-test` 运行确定性交互自检。离屏绘制脚本还会输出漫游、正在归位和到家三张实际渲染帧；这不算对 Windows 原生输入系统的测试。
