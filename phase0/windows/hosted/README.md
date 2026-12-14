# 托管 Windows 探针检查

[工作流](../../../.github/workflows/hosted-windows-probes.yml) 只在推送到 `ci/hosted-windows-probes` 或 `main` 且工作流、本目录、`lifecycle/` 或 `shell/` 有变化时运行。不需要手动派发或先合并到主分支。使用一个 GitHub 托管的 [Windows Server 2025 x64 runner](https://docs.github.com/en/actions/reference/runners/github-hosted-runners)，仅申请仓库内容读取权限，不使用用户电脑、仓库密钥或自托管机器。

**看 Actions 的 Summary 分项，不要把总绿灯理解成桌面通过。**

- 必测：[生命周期](../lifecycle/README.md)、[Shell 身份](../shell/README.md) 各用原有 `build.cmd` 进行 MSVC x64 构建，再独立运行各自的 `--self-test`。核对零退出码、空 stderr 和完整合成输出，不只搜索 PASS。任何一项失败都会使工作流失败；另一项仍可单独留下结果。修改自检断言数或输出协议时，同步更新 `evidence.ps1` 和反例测试。
- 可选：仅当生命周期自检通过、会话非零且可交互、当前 [WTS 连接状态](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/ne-wtsapi32-wts_connectstate_class) 为 Active，且当前线程桌面的 [UOI_IO](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getuserobjectinformationw) 为真，才运行 `lifecycle.exe --window --simulate-renderer-failure`。条件不足时明确记为 **UNAVAILABLE**，不创建窗口。会话条件只在启动前和窗口测试结束后各检查一次，中间短暂断连可能漏检。结束复查发现条件丢失、执行超时、非预期消息或清理异常均计失败，不能改记为不可用。
- 普通窗口的 **PASS** 表示显示器编号连续且目标为唯一主屏、GDI 有绘制记录、已触发模拟故障、无本地点击记录且完成清理，退出码为预期的 4。模拟故障计划在第 3 秒发生，接受消息循环自报耗时 3000–5000 毫秒；整个进程另有 20 秒超时。它不证明窗口真实可见、输入可穿透、物理 GPU 工作或独立渲染器崩溃后可恢复。普通窗口自身输出的测试机版本和显示器几何只在内存中校验，不上传原始日志。
- 不读取 Explorer 条目，不挂桌面，不发送输入，不做重启、图标操作、真实派发、截图或混合 DPI 实机验收。托管 runner 不能替代 Windows 10/11 隔离桌面人工矩阵。

独立检查输出判定器（PowerShell 7，跨平台，不运行 Windows API）：

~~~powershell
pwsh -NoProfile -File phase0/windows/hosted/test-evidence.ps1
~~~

工作流在开始构建前也运行此检查。它只验证合成日志的接受和拒绝规则，不计作 Windows 构建或运行结果。
