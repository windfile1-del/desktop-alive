# Windows D3D11 标记窗验证

## 自动验证

在有交互桌面的 Windows 10/11 用户会话中，使用 Visual Studio Developer Command Prompt，从仓库根目录运行：

~~~cmd
phase0\windows\build.cmd
powershell.exe -NoProfile -File phase0\windows\verify-marker.ps1
~~~

验证脚本也支持 PowerShell 7（`pwsh`）。它运行脚本同目录下由 `build.cmd` 生成的 `desktop-alive-native-probe.exe`。如需延长采样，可传入 `-SampleSeconds 5 -TimeoutSeconds 30`。默认在首次暂停前、暂停期间和恢复后各等待 2 秒，每次等待窗口、状态或退出的超时为 15 秒。自动验证期间请让标记窗保持可见，并避免操作该窗口。

脚本核对新进程的普通顶层窗口句柄、PID 和窗口类，直接向该 HWND 投递两次 P 和一次 Esc。出现故障时，它先尝试关闭同一进程的已核验窗口，必要时结束已启动的子进程。它输出探针原始日志、stderr 上的报错，以及成功时的计数摘要。失败会抛出错误，使用 `-File` 运行时返回非零退出码。

通过条件：

- 探针输出 `READY` 和适配器类型，`PAUSED` 时成功 Present 计数大于零。
- `RESUMED` 的计数等于 `PAUSED` 的计数，说明暂停采样期间计数保持不变。
- `EXIT` 的计数大于 `RESUMED` 的计数，进程正常退出且退出码为 0，stderr 为空。

计数来自探针内部，只包含 DXGI `Present` 返回 `S_OK` 的调用。普通窗口验证涵盖探针自身的呈现和退出行为。Windows 运行验证尚待执行。

## 可选手动检查

自动验证结束后，单独从终端启动标记窗并查看它的日志：

~~~powershell
.\phase0\windows\desktop-alive-native-probe.exe
~~~

1. 确认普通窗口显示持续变色的画面，调整窗口尺寸，查看 `RESIZED`，确认窗口能继续渲染。
2. 聚焦标记窗后按 P，等待几秒，再按 P。检查 `PAUSED` 和 `RESUMED` 的 `presents` 相同，画面恢复变化。
3. 最小化，再从任务栏还原同一窗口。检查 `MINIMIZED` 与还原时 `RESIZED` 的 `presents` 相同，确认还原后画面继续变化。
4. 在标记窗客户区内双击一次，检查 `MOCK_DOUBLE_CLICK` 中的 `mock_double_clicks` 增加 1。
5. 如果已有不同缩放比例的两台显示器，把同一窗口拖到另一屏，检查 `DPI_CHANGED` 的 `dpi` 和画面尺寸。
6. 按 Esc，检查 `EXIT`、正常退出和 PowerShell 的 `$LASTEXITCODE` 为 `0`。

Linux 预检：PowerShell 7.4.6 语法解析通过，脚本内 C# 互操作声明通过编译。预检未调用 Win32 API，不代表 D3D11 窗口测试已经通过。
