# QuickNote

![QuickNote](docs/icon.png)

Windows 桌面上的轻量纯文本笔记。按 **Ctrl + Alt + N** 呼出窗口，输入后自动保存。默认置顶，关闭窗口会收起到系统托盘。

![浅色主题下的笔记管理](docs/drawer.png)

## 使用

将 QuickNote.exe 放入一个可写的文件夹，双击启动。点击左上角展开笔记管理，可以新建、重命名、按标题或正文搜索。笔记按最近打开的顺序排列。

- 单击文件名打开笔记。悬停点击「···」或右键打开操作菜单，可原位重命名、创建副本、定位文件或确认后移到回收站。重命名其他笔记时会保留当前编辑内容和最近使用顺序。
- 在普通模式的「设置 → 窗口」中点击「进入极简模式」，或右键托盘图标勾选「极简模式」。返回普通模式时，在托盘菜单取消勾选即可。两种模式共用窗口大小和位置，极简模式下直接拖动顶部横条，或按住 Alt 并用左键拖动窗口，Ctrl + B 管理笔记。
- 点击图钉旁的箭头或按 Ctrl + Alt + P 开启鼠标穿透。窗口暂时置顶并只读。在「设置 → 窗口 → 穿透时调整背景不透明度」中可指定穿透时的背景不透明度（0% 至 100%，默认 30%），关闭开关即可保持普通模式的值。再次按快捷键、使用全局呼出键或点击托盘图标可恢复原来的置顶和透明度。若组合键被占用，可从托盘右键菜单切换。
- 点图钉切换置顶。左键点击托盘图标显示窗口，右键菜单可退出程序。
- 底部显示保存状态、光标行列、总行数、字数、字号和背景不透明度。窄窗口会隐藏总行数，选中时用“选中字数 / 全文字数”显示。字数不含空白，自动折行不计入总行数。
- 设置分为外观、编辑、窗口三页。窄窗口使用顶部标签。普通与极简模式共用行号、自动换行、自动保存和外观设置。
- 在「设置 → 外观 → 正文字体」选择系统字体，或点击「导入字体」加载 TTF、OTF 文件。字体副本保存在 Workspace\Fonts，仅用于笔记正文，选择「默认字体」可恢复。迁移到其他电脑时请一起复制 Workspace。
- 关闭自动换行后，长行可用底部滚动条或 Shift + 滚轮横向查看。
- 输入停顿约 450 毫秒后自动保存。即使关闭自动保存，切换、隐藏或退出前仍会保存。

![极简模式](docs/mini.png)

![暮光紫主题](docs/violet.png)

| 快捷键 | 操作 |
| --- | --- |
| Ctrl + Alt + N | 呼出、聚焦或隐藏窗口，可以在设置中修改 |
| Ctrl + Alt + P | 开启或解除鼠标穿透 |
| Ctrl + B / Ctrl + F | 开合笔记管理 / 搜索 |
| Ctrl + N / Ctrl + S | 新建 / 保存 |
| Ctrl + Tab | 切换笔记 |
| F2 | 重命名当前笔记，回车确认 |
| Ctrl + 滚轮 | 调整字号 |
| Esc | 取消重命名、收起面板或隐藏窗口 |

![设置页](docs/settings.png)

## 数据和升级

程序在可执行文件旁创建 Workspace 目录。每篇笔记是独立的 UTF-8 文本文件，QuickNote.ini 存放偏好和最近使用顺序。内容为明文，建议将程序放在个人可写目录，避免放入公开共享目录。

升级前从托盘退出，备份 Workspace，再替换同一目录下的 QuickNote.exe。首次运行且 Workspace 不存在时，会复制旧版 %LOCALAPPDATA%\QuickNote\Notes 下的笔记和配置，保留原文件。若保存前检测到原文件已被外部修改或移走，将当前编辑内容另存为恢复副本。

## 从源码构建

目标为 Windows 10 / 11，使用 .NET Framework 4.8、WPF 及系统自带的 C# 编译器。在项目根目录的 PowerShell 中运行以下命令，无需下载 NuGet 包。

~~~powershell
.\build.ps1
.\test.ps1
~~~

生成的单文件程序位于 artifacts\QuickNote.exe。直接运行此副本时，工作目录也位于 artifacts 下。长期使用请把程序复制到稳定的个人目录，清理构建产物前先备份数据。

测试需要 Windows 图形会话。测试程序在 artifacts\tests 中创建独立样例目录，输出渲染图，覆盖迁移、笔记操作、冲突保护、自动保存、快捷键、主题、行号、滚动条和图标。失败时脚本返回非零退出状态。

在交互式桌面会话中设置环境变量 QUICKNOTE_TEST_DESKTOP=1 后运行测试，可额外验证穿透前后的鼠标命中目标。测试会短暂显示两个重叠的测试窗口。

## 项目结构

| 路径 | 用途 |
| --- | --- |
| src/Main.xaml | 主窗口、编辑器和控件样式 |
| src/Program.cs、Window.cs | 入口、单实例与窗口事件 |
| src/WorkspaceFiles.cs、Notes.cs、NoteActions.cs、Preferences.cs | 文件读写、工作目录、笔记管理与设置 |
| src/Editor.cs、MinimalMode.cs、Appearance.cs、Fonts.cs | 编辑交互、行号与主题 |
| src/Shortcuts.cs、PassThrough.cs、Tray.cs | 快捷键和系统托盘 |
| tests/ | 独立回归测试入口与样例 |
| assets/、tools/ | 多尺寸 ICO 与生成源码 |

修改图标后可在项目根目录重建资源，然后重新编译程序。

~~~powershell
New-Item -ItemType Directory -Force artifacts | Out-Null
& "$env:windir\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /out:artifacts\MakeIcon.exe tools\MakeIcon.cs
.\artifacts\MakeIcon.exe
.\build.ps1
~~~

## 许可证

本项目采用 [MIT 许可证](LICENSE)。
