# BlueGlide

BlueGlide 是一款适用于 **Windows x64** 的鼠标指针工具。你可以在窗口里试用深浅两套指针，选好后一次切换全部 17 种标准指针。关闭程序后，所选方案仍然生效。

![BlueGlide 指针对照图。上排为深色，下排为浅色，最右侧是「后台运行」和「忙碌」动画。](docs/cursors.webp)

上排为深色主题，下排为浅色主题。两套指针互换了深蓝和冰白的填充色与描边色，形状、点击位置和动画节奏保持一致。每套都包含 **15 种静态指针和 2 种动态指针**。

## 在 Windows 上运行

已有 `BlueGlide.exe` 的话，双击即可运行。全部 34 个指针文件都已内置，无需另外复制资源目录。

从 GitHub 下载的源码需要先编译。安装 Visual Studio 2022，勾选「使用 C++ 的桌面开发」和 Windows SDK，然后打开 **x64 Native Tools Command Prompt for VS 2022**。

```bat
git clone https://github.com/Alan-T/BlueGlide.git
cd BlueGlide
windows\build.cmd
build\BlueGlide.exe
```

也可以[下载源码压缩包](https://github.com/Alan-T/BlueGlide/archive/refs/heads/main.zip)，解压后进入包含 `README.md` 的目录，执行最后两行命令。Windows 本地编译无需安装 Python。

## 试用和切换

1. 点击右上角的「深色」或「浅色」，也可以按 `←` 选择深色、按 `→` 选择浅色。
2. 把鼠标移到任一图标上，试用对应的指针。预览期间不会修改系统设置。
3. 点击「应用方案」，为当前 Windows 用户启用所选主题。应用成功后即可关闭窗口。

用键盘操作时，按 `Tab` 在按钮间切换，按 `Enter` 确认，按 `Esc` 关闭窗口。

> [!IMPORTANT]
> **「恢复系统指针」会切换到 Windows 自带的默认方案（Windows Aero）。** 即使没有备份也能使用。若你之前使用第三方方案，想换回它，请在 Windows 的「鼠标属性」→「指针」中选择已保存的方案。

## 常见问题

**为什么有些应用里的指针没有变化？**

BlueGlide 只更改 Windows 标准指针。应用自行绘制的指针仍由该应用控制。如果 BlueGlide 提示「设置已保存，重新登录后生效」，请先保存工作，再注销并重新登录 Windows。

**恢复系统指针后，还能再用 BlueGlide 吗？**

可以。恢复时会保留已安装的指针文件和方案。你可以重新打开 BlueGlide 应用主题，也可以在「鼠标属性」中选择已安装的方案。

<details>
<summary>查看方案名称、文件位置和备份行为</summary>

| 主题 | Windows 方案名称 | 指针文件目录 |
| --- | --- | --- |
| 深色 | `BlueGlide` | `%LOCALAPPDATA%\CodexBlue\Size80` |
| 浅色 | `BlueGlide 浅色` | `%LOCALAPPDATA%\CodexBlue\Size80Light` |

为兼容旧版，BlueGlide 沿用原来的存储路径。如果同名方案指向其他文件，程序会给新方案追加编号，保留已有方案。

首次应用主题时，程序将当前指针设置备份到 `HKCU\Software\CodexBlue\Size80` 的 `PreviousCursors`。切换主题会保留这份备份。恢复 Windows 默认指针时，程序不会读取或删除它。

恢复前，程序会检查 Windows 默认指针文件是否齐全。文件缺失时会保留当前方案，写入失败时会尝试回退到操作前的状态。

</details>

## 开发与测试

| 要做的事 | 相关文件 |
| --- | --- |
| 修改界面、预览和键盘操作 | [app/ui.c](app/ui.c) |
| 调整方案安装、备份和恢复逻辑 | [app/install.c](app/install.c) |
| 查看指针资源 | [深色](Cursors/) · [浅色](Light/) |
| 修改 Windows 构建脚本和资源表 | [windows/build.cmd](windows/build.cmd) · [windows/BlueGlide.rc](windows/BlueGlide.rc) |
| 调整指针外观 | [artwork/art.py](artwork/art.py) · [artwork/arrow_art.py](artwork/arrow_art.py) |

以下命令均从项目根目录开始执行。

<details>
<summary>运行界面和安装模拟测试（Linux）</summary>

测试使用模拟的 Windows 接口，覆盖三种显示缩放比例、悬停动画、键盘操作、恢复默认指针和写入失败回退，不会改动本机的鼠标设置。

```sh
mkdir -p build
cd uitest
gcc -fshort-wchar -O2 mock.c -o ../build/mock
gcc -fshort-wchar -O2 verify_install.c -o ../build/verify_install
../build/mock 96 32 -1 0
../build/mock 144 48 0 1
../build/mock 192 64 1 1
../build/verify_install
```

</details>

<details>
<summary>交叉编译并验证 Windows 程序（Linux x86-64）</summary>

参考环境为 GCC 14、GNU binutils 2.44（`ld` 支持 `i386pep`）、Python 3.12、NumPy 2.3.5 和 Pillow 13.0.0。

```sh
python3 package.py
python3 verify_pe.py
```

交叉编译会在项目根目录生成 `BlueGlide.exe`。[验证脚本](verify_pe.py)会读取这次编译的中间文件，检查可执行文件、内置资源以及两套指针的形状和点击位置。

</details>

<details>
<summary>重新生成指针资源（Linux）</summary>

除 Python、NumPy 和 Pillow 外，渲染还需要 librsvg-2 和 GdkPixbuf。以下命令会分别覆盖 `Cursors/` 和 `Light/` 下的同名文件。更新后需要重新编译程序。

```sh
python3 artwork/export.py
python3 artwork/export.py --light
python3 -c "from check_assets import ROOT, validate; validate(); validate(ROOT / 'Light')"
```

每个静态指针和每帧动画都包含 32、40、48、56、64、72、80、96、128 像素九档尺寸。「后台运行」和「忙碌」每秒播放 30 帧，一秒循环一次。改变尺寸列表、帧数或文件结构时，请同步更新 [资源读取逻辑](app/ui.c) 和 [模拟测试](uitest/)。

</details>
