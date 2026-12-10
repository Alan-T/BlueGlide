# BlueGlide 1.3

BlueGlide 是一款适用于 Windows x64 的鼠标指针工具，支持预览、切换深浅色主题和恢复系统指针。每套主题包含 17 种指针。浅色主题采用冰白色主体和深蓝色描边，两套主题的轮廓、点击位置和动画节奏相同。

## 放置源码

把压缩包直接解压到 `D:\github`，项目根目录应为 `D:\github\BlueGlide`。如果已经解压到别处，可双击项目内的 `Copy-to-D.cmd`。脚本只会复制文件，保留原位置的源码。目标项目目录已存在时会停止，请手动合并。脚本不会编译或运行程序，也不会提交 Git。

## Windows 本地编译

使用 Visual Studio 2022 的「使用 C++ 的桌面开发」工作负载和 Windows SDK。打开 **x64 Native Tools Command Prompt for VS 2022**，运行以下命令。

```bat
cd /d D:\github\BlueGlide
windows\build.cmd
```

编译成功后，打开 `build\BlueGlide.exe`。程序已内置全部 34 个指针文件，可单独运行。Windows 本地编译无需安装 Python。

## 使用

- 在右上角点击「浅色」或「深色」，或用键盘左右方向键切换。悬停于图标上可以试用对应指针。预览时不会更改系统。
- 点击「应用方案」将当前用户的指针切换为所选主题。重开工具时会根据当前「正常选择」指针的文件路径识别已应用的主题。
- 点击「恢复系统指针」将全部 17 种指针切换到 Windows 自带的默认方案（Windows Aero）。即使之前用的是第三方指针，或从未应用过 BlueGlide，也能直接恢复 Windows 默认样式。已安装的方案和文件会保留，方便以后切换。
- 只管理 Windows 标准指针。Word 等应用自带的专用指针不会被此工具直接替换。无需后台服务。

## 源码结构

| 路径 | 用途 |
| --- | --- |
| `app/ui.c` | 原生 Win32 窗口、主题选择、图标预览、悬停和键盘操作 |
| `app/install.c` | 备份、写入、恢复及出错回退 |
| `Cursors/`、`Light/` | 深色及浅色指针，资源编号分别为 101–117、118–134 |
| `windows/` | Windows 原生编译脚本、资源表、清单与图标 |
| `artwork/` | 两套配色、矢量轮廓和 CUR、ANI 生成程序，Original.cur 为工具图标原型 |
| `package.py`、`mkresource.py` | Linux 交叉编译及 Windows 资源打包 |
| `verify_pe.py`、`check_assets.py` | 检查交叉编译的程序、内置资源、动画、蒙版和点击位置 |
| `uitest/` | 界面和安装过程的模拟测试 |

## 兼容和备份

BlueGlide 沿用旧版指针的存放路径和备份位置，升级后仍可识别当前主题并恢复系统指针。应用新方案时，程序会保留已有的同名方案，必要时在新名称后添加编号。

- 深色方案 `BlueGlide` 使用 `%LOCALAPPDATA%\CodexBlue\Size80`。
- 浅色方案 `BlueGlide 浅色` 使用 `%LOCALAPPDATA%\CodexBlue\Size80Light`。
- 程序只修改当前用户的指针设置。首次应用 BlueGlide 主题时，会将原设置备份到 `HKCU\Software\CodexBlue\Size80` 的 `PreviousCursors`。恢复 Windows 默认指针时不会读取或删除这份备份。
- 恢复前会检查 Windows 自带的指针文件。如果文件缺失，程序会保留当前方案。如果写入设置失败，程序会尝试回退到操作前的状态。

## Linux 交叉编译和验证

在 Linux x86-64 上交叉编译时，使用 GCC 14、GNU binutils 2.44（ld 支持 i386pep）、Python 3.12、NumPy 2.3.5 和 Pillow 13.0.0。在项目根目录运行以下命令，生成并验证 `BlueGlide.exe`。

```sh
python3 package.py
python3 verify_pe.py
```

如需调整图形，可修改 `artwork/art.py` 与 `artwork/arrow_art.py`。重新渲染指针还需要系统库 librsvg-2 和 GdkPixbuf。以下命令分别重新生成深色与浅色文件，会覆盖对应资源目录内的同名文件。完成后再编译。

```sh
python3 artwork/export.py
python3 artwork/export.py --light
```

每套包含 15 个静态 CUR 文件和 2 个动态 ANI 文件。每帧支持 32、40、48、56、64、72、80、96 和 128 像素九档尺寸。动画每秒 30 帧。若改变文件结构、尺寸列表或帧数，请同步调整 `app/ui.c` 的资源读取逻辑及测试。

在 Linux 上执行模拟测试的示例命令如下。测试使用模拟的 Windows 接口，不修改本机鼠标设置。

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
