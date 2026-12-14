# Signal Bay · 第一份可移植世界包

在原来的双岛间走一圈，再按 **R**。两座灯塔、船舱和浮标从青色转为琥珀色，居民陆续回家。再按一次，灯光和居民一起切回漫游。船停泊在岸边，不是新的一条行走路线。原有的工坊、图书馆、桥和三名居民仍由宿主管理。

## 先运行

从 `phase0/` 运行。Linux 有窗口系统并已解压 [Raylib 5.5 SDK](https://github.com/raysan5/raylib/releases/tag/5.5) 时，替换 SDK 路径即可构建并打开完整的三人小镇：

```sh
RAYLIB_SDK=/path/to/raylib-5.5_linux_amd64 bash raylib/build-linux.sh && ./build/desktop-alive-raylib --village --world=signal-bay
```

- **Raylib 村落**：数字键 1–3、Tab 或单击选中居民；双击同一居民或按 Enter 仅预览入口，记录 `MOCK_OPEN`。新增几何也参与遮挡判定。去掉 `--world=signal-bay` 仍是 Lantern Reach。
- **Godot 和 Raylib 基准**：支持 3、30、50 人，R 归位/恢复，P 暂停/继续。共用同一份几何和状态颜色；采光和摄像效果不同。Godot **不是** Raylib 完整小镇，没有村落的卡片和双击。地平线渐变只用于 Raylib 村落。

```sh
godot --path godot -- --world=signal-bay --residents=30
./build/desktop-alive-raylib --world=signal-bay --residents=30
```

只需随附的原始数据，不需要先安装 Python 包或下载素材。必须明确选择世界；未知、缺失、重复或损坏的选择返回 2，不静默退回默认世界。未选中的包不载入。

Raylib 三人小镇还会为随附的 Signal Bay 布局启用[内置立体海港模型](../raylib/coast/README.md)。变更配色仍可复用该样式；换地标或重排顺序时采用普通几何。两个引擎的 3/30/50 人基准不启用这层细模。

## 做自己的版本

复制 [signal-bay.json](signal-bay.json) 为 `my-world.json`，把 `id` 改为 `my-world`，试着把一座灯塔换成浮标。以下命令仍从 `phase0/` 运行：

```sh
python3 worldpacks/pack.py my-world.json --emit godot/worlds
./build/desktop-alive-raylib --village --world=my-world
godot --path godot -- --world=my-world
```

`--emit` 只在指定的已有目录中新建 `wp_<id>.daw`，同名文件不会被覆盖。更新时先输出到独立目录比较，再替换自有数据。只检查源文件时省略 `--emit`。Godot 发布版需要重新导出：两个预设都显式保留 `worlds/*.daw` 供 [FileAccess](https://docs.godotengine.org/en/stable/classes/class_fileaccess.html) 读取。Raylib 默认从同一个夹具目录读取，无需 Godot。

**作者格式**：最多 8192 字节的 UTF-8 JSON，所有字段必填，拒绝未知字段、重复键和数值。标题暂用默认字体可显示的 ASCII。

- `schema` 固定为 `desktop-alive.world/1`；`id` 匹配 `[a-z][a-z0-9-]{0,23}`；`title` 匹配 `[A-Za-z][A-Za-z0-9 ]{0,17}`，均要求整串匹配。
- `palette` 仅含 `sky, horizon, water, west, east` 五项。所有颜色都是六位大写 RGB，不含 #。
- `landmarks` 含 1–4 项，每项仅含 `slot, model, paint, signal`。位置不可重复，`west/east` 可放 `beacon/buoy`，`front/far` 可放 `ferry/buoy`。前者为岸边，后者为水道。造型由工具内置，`paint` 决定主色，`signal` 是两个不同的颜色，依次对应漫游/重新入队和召回/在家。

## 运行时契约 DAWP/1

[Godot 的资源包](https://docs.godotengine.org/en/stable/tutorials/export/exporting_pcks.html) 可以带脚本、覆盖同路径资源；这里不挂载第三方 PCK。[Godot JSON](https://docs.godotengine.org/en/stable/classes/class_json.html) 接受尾逗号，[Python JSON](https://docs.python.org/3/library/json.html#repeated-names-within-an-object) 默认保留重名键的最后一个值。因此用一个标准库工具严格校验源文件，展开成小型纯数据表，再由两端独立复核。数据表不指定程序、入口目标、路径、资源、回调或居民身份。它不是插件执行沙箱，也不开放任意模型导入。

文件名来自受限 ID，表头 ID 必须相符。无引号 ASCII，LF 或 CRLF，最后一条可无换行。上限 8192 字节，1–96 个长方体，至少一个有两种信号色。表格前三行的字段依次是：

```text
DAWP,1,id,title,count
paint,sky,horizon,water,west,east
x,y,z,width,height,depth,roamingRGB,recallRGB
```

第三行格式恰好重复 `count` 次。中心与尺寸用整厘米，Y 向上；十进制整数不能带加号、前导零或负零。各边长 1–300。**整个长方体**必须位于以下范围内：

- 全局 |x| ≤ 1120、|z| ≤ 680、−175 ≤ y ≤ 255；
- 侧翼 |x| ≥ 880，或前方 z ≥ 465 且 y ≤ 55，或后方 z ≤ −465 且 |x| ≥ 100。

这些边界针对当前固定岛屿和路线，避免覆盖归巢区、桥及后方塔楼。它们不保证任意视角都无遮挡。变更基础地形需重新审查范围，不应只改其中一个引擎。

## 复验

```sh
python3 worldpacks/test_pack.py -v
python3 worldpacks/pack.py worldpacks/signal-bay.json --check godot/worlds/wp_signal-bay.daw
./build/desktop-alive-raylib --village-test --world=signal-bay
python3 raylib/tests/fixtures.py --release
bash raylib/software-smoke-linux.sh /path/to/raylib-source.tgz /path/to/mesa-lib
```

前两条只需要 Python 3。无 Linux 发布模板时可去掉 `--release`，仍会导出并隔离启动 PCK。夹具测试会在临时副本中生成另一份包并通过两端的真实入口读取。测试坏包时，先从同一文件读到正常数据，再逐项破坏。离屏脚本把实际帧和输入回放日志保存在 `build/software-smoke/signal-bay/`，其中 `village-roaming.png` 和 `village-signal.png` 是同一时刻、同一机位切换 R 前后。像素自检针对随附配色，不能用与居民标记色相同的自定义素材作为命中证据。

详见 [夹具与输入测试](../raylib/tests/README.md)、[依赖与基准](../README.md) 和 [本轮结果](results.txt)。未进行 Windows 实机、真实鼠标、桌面挂载和硬件性能验收。
