# Desktop Alive · 万物有灵

把 Windows 桌面变成一座微缩 3D 小镇，让图标既是能自己活动的居民，也能作为应用和文件的操作入口。项目目前处于 **Phase 0 技术验证**，不替换 Explorer、不隐藏原生图标，也不会修改或打开真实文件。

## 当前可以试什么

- **Lantern Reach**：三位居民在黄昏小镇巡游。按 R 召回或恢复巡游，按 1–3 或 Tab 即时选择，Enter 或双击只预览入口，不会执行真实应用。归巢途中可反向行走，不会跳回原位。
- **渲染对照**：Godot 和 Raylib 使用同一批测试场景数据。避免把软件渲染和 Windows 实机性能混在一起。
- **Windows 探针**：D3D11 普通窗口及暂停、恢复、退出验收脚本。[主分支托管烟测](https://github.com/windfile1-del/desktop-alive/actions/runs/47624675144/job/146003338123) 在 Windows Server 2025 上用 MSVC 构建并通过普通窗口验证：暂停和恢复时累计成功提交均为 66 次，正常退出时为 131 次。该测试不验证 Explorer 桌面挂载、鼠标输入或物理 GPU 性能。

[Phase 0 构建与测试](phase0/README.md) · [Windows 普通窗口验收](phase0/windows/README.md)
