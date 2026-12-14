# Phase 0 渲染和输入回归

以下命令从 `phase0/` 运行。普通窗口和离屏测试都只记录 `MOCK_OPEN`，不接入 Shell。

## 共用夹具

```sh
RAYLIB_SDK=/path/to/raylib-5.5_linux_amd64 bash raylib/build-linux.sh
python3 raylib/tests/fixtures.py
# 本机另有对应 Godot 版本的 Linux x86_64 发布模板时：
python3 raylib/tests/fixtures.py --release
```

脚本在临时副本中测试，先核对 Raylib 和 Godot 源运行，再隐藏源目录，从独立目录启动 PCK；`--release` 还会启动真正的 Linux 发布程序。正例核对退出码和实际输出人数；反例要求退出码 2、对应错误原因且不能输出 PASS。测试不修改原始 CSV。Godot 使用 `--` 分隔应用参数，例如：

```sh
godot --headless --path godot -- --self-test --residents=50
./build/desktop-alive-raylib --self-test --residents=50
```

- 未指定人数时默认 3。仅接受一次 `--residents=3`、`--residents=30` 或 `--residents=50`。独立的 Lantern Reach 村落只支持 3 人。
- 格式限定为 `make_fixture.py` 输出的无引号 ASCII 表。每行最多 255 字节，支持 LF、CRLF 和没有末尾换行的最后一行。表头、字段数和行数固定，不接受空字段、空行、额外列或数字后缀。
- 场景名按生成顺序，尺寸为正，颜色为 6 位十六进制。坐标和尺寸用普通十进制数字，可带负号和小数部分，非零绝对值范围为 0.000001 至 10000。四段路线各 1 至 120 tick，合计 120。居民 ID 严格按 1 至 50 排列，初始相位为 0 至 119。即使只显示 3 人，也检查整张表。
- 三份 `.csv.import` 必须保留 `importer="keep"`，否则编辑器可能把夹具当作翻译表。导出预设另列三份原始文件。安装匹配的模板后可分别导出：

```sh
mkdir -p build/linux build/windows
godot --headless --path godot --import
godot --headless --path godot --export-release Linux "$PWD/build/linux/DesktopAlive.x86_64"
godot --headless --path godot --export-release "Windows Desktop" "$PWD/build/windows/DesktopAlive.exe"
(cd build/linux && ./DesktopAlive.x86_64 --headless -- --self-test --residents=50)
```

每份程序要和同名 PCK 一起使用。在其他平台用 `--main-pack` 启动 Windows 的 PCK 只能验证资源和脚本，不能算 Windows 程序实测。

## Lantern Reach

```sh
./build/desktop-alive-raylib --village-test
bash raylib/software-smoke-linux.sh /path/to/raylib-source.tgz /path/to/mesa-lib
```

源码版本和离屏依赖见 [Phase 0 构建说明](../../README.md)。自检覆盖同目标的卡片和场景交叉点击、拖拽、失焦、键盘操作、遮挡、相近深度、反向行走和归队。双击必须在同一界面、同一居民上完成两次按下和释放。两次按下间隔最多 340 毫秒，位置偏差不超过 6 个逻辑像素。此处是原型阈值，未读取 Windows 系统设置。

归巢时按起始纵深排队，分三条道过桥，在各自家门口转弯。测试用整个巡游周期的 360 个起点（含全部 120 个标准相位），每个起点正、返各走 90 帧，检查头部与面部的几何间距。画面上仍可能出现正常遮挡，不保证所有角度都能看全三人。

离屏脚本使用 GLFW Null 和 OSMesa，在 `build/software-smoke/village/` 保存实际帧和回放日志。它逐点核对 7.90 秒召回后第 20 帧的可见头部主色，检查桥和归巢垫在两个角度的选中反馈，并在 1920×1080、1280×720、850×560 检查底部提示。另用测试专属链接在 `--village` 主循环中回放 Raylib 鼠标和键盘事件，固定时钟并模拟指针在窗口内。正常 SDK 构建不链接回放驱动。这些结果不代替真实系统输入、混合 DPI、桌面挂载和 GPU 性能验收。
