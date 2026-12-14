# Signal Bay · 立体海港

从 `phase0/` 打开原来的入口：

```sh
RAYLIB_SDK=/path/to/raylib-5.5_linux_amd64 bash raylib/build-linux.sh
./build/desktop-alive-raylib --village --world=signal-bay
```

**R** 切换归巢与漫游。两座灯塔、船舱和浮标的灯色读自原来的 17 个信号。数字键 1–3、Tab 或单击切换焦点，Enter 或双击仅记录预览。没有桌面挂载、真实文件打开或第三方脚本。

## 模型与边界

- 岛屿用不规则轮廓放样，岩层延伸至水下。石阶穿过花圃通往栈桥。桥面仍是原高度，两侧改成弧形支撑、交叉栏杆和黄铜小灯。
- 西侧工坊用铺瓦山墙、木构、齿轮窗和条纹雨篷；东侧档案馆用四坡屋面、弧窗和铜顶阅览室。后塔落在礁石上，带四片风车叶。灯塔沿高度连续收分；渡轮按船身截面放样，包含收尖船首、舷窗和驾驶台。船与风车均为静态模型。
- 三位居民保留识别色和原步态，分别有护目镜、贝雷帽与水手领。绘制和拾取共用同一组三角面，鞋随每步平移；光影与选中环不拦截鼠标。牌面和世界仍是两个独立的双击区域。
- 这是 **Raylib 三人小镇内置的表现层**，不是世界包的新必需格式。[DAWP/1 数据](../../worldpacks/README.md) 没有改动。通过校验后，`coastal_layout` 比较 67 个部件的厘米坐标、尺寸、顺序和信号分布，匹配时才使用这组模型；改标题、ID 或配色不影响匹配。此处的 32 位指纹只用来挑选样式，不是安全校验。改换地标或重排顺序会恢复普通方块模型。Godot 和 Raylib 的 3/30/50 基准始终读取原始几何，不用这套细模。
- `mesh.inc` 提供切面、圆台、倒角、杆件和顶点着色；`terrain`、`harbor`、`houses`、`gardens` 描述地景；`cast.inc` 组装、上传并管理生命周期。网格在启动时先计数，再定额分配并填充。上限 30,000 个三角形，超限拒绝构建。碰撞先按每 32 个三角形的包围盒筛选，再与实际面相交。
- `light.inc` 将地景、建筑、树木的投影烘焙在两张 576×360 的地面/水面光照图上。固定朝向与光向，不运行逐帧投影。居民只有动态接触影。模型不是自由视角或动态日夜光照方案。

## 检查

```sh
./build/desktop-alive-raylib --village-test --world=signal-bay
python3 raylib/tests/fixtures.py --release
bash raylib/software-smoke-linux.sh /path/to/raylib-source.tgz /path/to/mesa-lib
```

依赖与脱离源目录的发布测试见 [回归说明](../tests/README.md)。输出在 `build/software-smoke/signal-bay/`。静态相机取景不变，`village-roaming.png` 是 2.5 秒的 1920×1080 原帧，`village-signal.png` 是同一时刻按下 R 后的原帧。另有独立相机的 `village-detail.png`、850×560 实际视口的 `village-compact.png` 和输入回放日志。

`tests/coast.inc` 先检查所有角色面在完整步态下能否装入上下两段包围体，再将包围体与地景的逐三角形包围盒对比；宁可报潜在相交也不忽略袖口和鞋。接地容差 0.1 毫米，铺地指南针贴花额外抬高 5 毫米防止闪烁。角色间追踪沿用原来的双向 64,800 帧测试。三档窗口的巡游头部像素中心射线单独排查道具遮挡，不把其他角色的正常前后重叠当作道具。归位后另用紧凑窗口的真实拾取路径逐个点选。

[本轮结果及成本](results.txt)只覆盖 Linux 软件渲染和合成输入，不代替 Windows 实机或常驻资源验收。
