# Phase 0B · 桌面清单与模拟派发

这个独立探针只回答两个问题：Explorer 的桌面视图里有哪些**类型**的入口？刷新后，一个居民还能否唯一对应到原入口？它不接管输入、不隐藏或移动图标，不接入渲染器，不调用打开、执行或修改命令。没有后台服务。

## 使用

在 Visual Studio 开发者命令行、仓库根目录运行：

~~~cmd
phase0\windows\shell\build.cmd
~~~

构建后自动运行 `--self-test`。这一步与直接运行下列第一条命令一样，只用合成数据，不请求 Shell。第二条是独立、明确选择的只读盘点，需有交互式 Explorer 的 Windows 10/11 测试会话：

~~~cmd
phase0\windows\shell\build\desktop-alive-shell.exe --self-test
phase0\windows\shell\build\desktop-alive-shell.exe --inventory
~~~

不传参数只显示帮助，不会扫描。盘点连续读两次；输出为第二次的分类总数，`blocked` 是其中不可验证的项数，`retained` 是两次均唯一且身份未变的项数。它们不是额外的分类。空视图可返回零；断连、视图更换、枚举失败、枚举期间数量变化或超过 4096 项时退出码为 3，不把失败报告成空桌面。退出码 1 表示自检或内部错误，2 表示参数错误。

清单只在进程内存中存在。输出不含名称、路径、命令行、PIDL、卷号或文件 ID，也不回显非法参数。探针不解析快捷方式指向的程序或参数。对于固定盘上的普通对象，它以 `FILE_READ_ATTRIBUTES` 和 `OPEN_EXISTING` 短暂取得共享的[元数据句柄](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew)，不读取文件内容。跳过 UNC、映射网络盘、离线项及末级重解析点的文件身份确认。这不保证第三方 Shell 扩展没有自己的 I/O，也不是对任意父目录重定向的隔离。

## 身份规则

- **快照与视图**：[定位 Explorer 桌面](https://devblogs.microsoft.com/oldnewthing/20130318-00/?p=4933)，从 [IFolderView::Items](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifolderview-items) 请求 `SVGIO_ALLVIEW` 的 `IShellItemArray`。不是拼接两个 Desktop 目录；视图中的虚拟项也参与。保持同一 COM 单元中的 [IUnknown 身份](https://learn.microsoft.com/en-us/windows/win32/com/rules-for-implementing-queryinterface) 引用，引用改变即切断延续；每次刷新（含断连）换代。
- **居民**：单个会话内分配的递增编号，不是显示名、路径、列表下标或 exe。视图未变、两次都唯一且证据完全相同时才沿用；重排可保留。改名即重新分配，移除再出现也不找回旧编号。不承诺跨运行或跨改名连续。
- **目标**：比较类型和 [Shell 绝对解析名](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/ne-shobjidl_core-sigdn)。文件系统项还要匹配卷号、[128 位文件 ID](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_id_info)、创建与修改时间、大小；快捷方式看的是链接本身。虚拟项还要匹配非空的[绝对 PIDL](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-shgetidlistfromobject) 字节。无证据、解析名冲突、文件身份冲突、硬链接数非 1 或虚拟 PIDL 冲突时禁止模拟派发，不按先后顺序猜。
- **模拟请求**：只传快照代次、居民编号、会话内递增的手势号。先拒绝重复、乱序、过期、断连和不可验证的请求；再取一次新观察。仅当同一视图中仍保留相同居民编号才写一条内存回执并计数。校验刷新本身也会换代；失败的手势不补发。只在合成自检中调用此路径，真实盘点也不派发。

这是保守的短时比对，不是防替换安全边界。[文件 ID 可复用](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/ns-fileapi-by_handle_file_information)，原地修改且恢复元数据可能无法识别；普通写入或提供程序改变 PIDL 也可能丢失连续性。两次盘点非原子，没有持续监听或“校验到执行”保障，所以不能直接放开真实启动。

## 复现和验收

Linux 下从仓库根目录运行：

~~~bash
bash phase0/windows/shell/verify.sh
# 可选：C++17 + ASan / UBSan
bash phase0/windows/shell/verify.sh --sanitize
# 可选：另需 Zig、file 与 GNU objdump
ZIG=/path/to/zig bash phase0/windows/shell/verify.sh --cross
~~~

合成用例覆盖同名、同 exe 不同参数的两条快捷方式，重排、虚拟项、硬链接、重命名、同路径替换、元数据缺失、枚举中断、Explorer 换代、突发断连、旧代请求和重复手势。还核对帮助、错误退出码和输出脱敏。交叉编译只检查链接与部分导入，不能证明运行时 Shell 行为。

Windows 实测待办：在隔离的现有测试桌面上先运行自检，再显式运行盘点。与该视图已有的文件、目录、快捷方式、虚拟项数量对照，检查输出只有汇总。重复运行检查稳定性；不要为测试改图标、重启 Explorer 或双击真实入口。普通窗口 D3D11 烟测不能替代本项。

## 本轮结果

2026-12-14 UTC：Linux 上实际运行 G++ 14.2 的命令行自检、ASan 和 UBSan，均通过。该环境的 ptrace 限制阻止 LeakSanitizer，复测用 `ASAN_OPTIONS=detect_leaks=0:halt_on_error=1`，未验证泄漏。Zig 0.14.1 已交叉链接 Windows x64 和 ARM64；x64 另核对静态导入。尚未运行 MSVC、真实 Explorer 清单或 Windows 客户端。详见[验证记录](results.txt)。
