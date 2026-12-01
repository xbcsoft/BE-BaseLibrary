# BEC 模块封装规范（CMake 产物打包指南）

`.bec` 本质是标准 **ZIP 压缩包**（打包后将扩展名 `.zip` 改为 `.bec`）。  
白易 VC++（BEVCpp）通过压缩包内**顶层目录名**与**固定子目录结构**自动识别模块并生成 `#include` 与 `#pragma comment(lib, ...)`，无需额外清单文件。

---

## 1. 顶层结构与唯一入口

ZIP 根目录**必须且只能有一个**以模块名命名的文件夹 `$ModuleName`：

- **目录命名**：必须为合法的 C/C++ 标识符（英文字母、数字、下划线，也支持中文；避免空格和特殊符号）。
- **唯一入口头文件**：`$ModuleName/$ModuleName.h`
  - 用户导入模块后，`BEMod.h` 会自动生成 `#include "$ModuleName/$ModuleName.h"`。
  - 入口头文件可直接声明导出符号，或继续 `#include` 同目录/子目录下的其他头文件（如第三方库的 `include/` 内容）。
  - 若模块依赖 Windows 系统库（如 `ws2_32.lib`、`crypt32.lib`），可在入口头文件中直接写 `#pragma comment(lib, "ws2_32.lib")`。
- **入口头文件元数据注释（推荐）**：在 `$ModuleName.h` 开头（`#pragma once` 之后）保留标准文档注释，`get_bec_info` 与 IDE 会直接提取该块作为模块简介：
  
  ```cpp
  #pragma once
  /**@ModuleTitle: 模块显示标题（可中文，留空则使用目录名）
   * @version:     1.0
   * @platform:    win32(x86|x64)
   * @compiler:    source 或具体编译器 msvc141
   * @author:      作者
   * @datetime:    2026-01-01
   * @description: 模块功能简述
   */
  ```
  - **`@version` 版本号规范（必填且严格比对）**：
    - **主格式**：`$主版本号.$次版本号`（以小数点分隔且**仅限一个**有效小数点）。
    - **数值比对逻辑**：小数点后数字视为同一级，前导零不改变版本数值提取（`1.01 == 1.1`、`1.10 == 1.010`）；第二个小数点及其后数字仅作开发参考，不参与有效版本比对（例如 `1.0.1` 等价于 `1.0`，故 `1.01 > 1.0.1`）。
    - **特殊标识字符**：可附带 `beta`、`rc`、`alpha` 等示意字符，白易版本检测机制会默认过滤掉非数字部分。
    - **最低兼容扩展（白易 0.9+）**：`$主版本号.$次版本号|>=$最低主版本号.$最低次版本号`（必须是硬编码 `"|>="`）。给出该扩展格式后会优先检测最低版本号，只要引用者声明版本 `>=` 该最低版本号即给予兼容（检测报告仅提示可更新，启动时不弹错）。

---

## 2. 静态库（`.lib`）封装规范

### 2.1 目录与命名映射（最多 8 种组合，可按需裁剪）

白易通过目录区分**架构**与**构建配置**，通过文件名后缀 `_static` 区分 **CRT 运行时链接方式**：

```text
$ModuleName.bec (ZIP)
└── $ModuleName/
    ├── $ModuleName.h              # 唯一入口头文件（必需）
    ├── <其他头文件或子目录>/       # 可选，如 third_party/*.h
    ├── Debug/                     # x86 (Win32) Debug
    │   ├── *.lib                  # 动态 CRT (/MDd)
    │   ├── *_static.lib           # 静态 CRT (/MTd)
    │   └── *.pdb                  # 可选，建议保留以便调试
    ├── Release/                   # x86 (Win32) Release
    │   ├── *.lib                  # 动态 CRT (/MD)
    │   └── *_static.lib           # 静态 CRT (/MT)
    └── x64/
        ├── Debug/                 # x64 Debug
        │   ├── *.lib              # 动态 CRT (/MDd)
        │   ├── *_static.lib       # 静态 CRT (/MTd)
        │   └── *.pdb              # 可选
        └── Release/               # x64 Release
            ├── *.lib              # 动态 CRT (/MD)
            └── *_static.lib       # 静态 CRT (/MT)
```

> **规则说明**：
> - `.lib` 文件名**不要求**必须等于 `$ModuleName`（例如可同时放入 `libcurl-d.lib`、`zlibd.lib` 等多个依赖库）；只要**目录路径正确**且**静态 CRT 版以 `_static.lib` 结尾**即可。
> - 若某库仅需支持部分配置（例如仅 x64 Release），只需保留对应目录即可。

### 2.2 CMake 编译参数对照表

| 目标目录 | 目标文件后缀 | 架构 (`-A`) | 配置 (`--config`) | MSVC 运行时 (`CMAKE_MSVC_RUNTIME_LIBRARY`) |
| :--- | :--- | :--- | :--- | :--- |
| `Debug/` | `*.lib` | `Win32` | `Debug` | `MultiThreadedDebugDLL` (`/MDd`) |
| `Debug/` | `*_static.lib` | `Win32` | `Debug` | `MultiThreadedDebug` (`/MTd`) |
| `Release/` | `*.lib` | `Win32` | `Release` | `MultiThreadedDLL` (`/MD`) |
| `Release/` | `*_static.lib` | `Win32` | `Release` | `MultiThreaded` (`/MT`) |
| `x64/Debug/` | `*.lib` | `x64` | `Debug` | `MultiThreadedDebugDLL` (`/MDd`) |
| `x64/Debug/` | `*_static.lib` | `x64` | `Debug` | `MultiThreadedDebug` (`/MTd`) |
| `x64/Release/` | `*.lib` | `x64` | `Release` | `MultiThreadedDLL` (`/MD`) |
| `x64/Release/` | `*_static.lib` | `x64` | `Release` | `MultiThreaded` (`/MT`) |

---

## 3. 动态库（`.dll`）封装规范

动态库模块与静态库采用相同的架构/配置目录，但每个目录下需同时存放 **DLL 导入库（`.lib`）** 与 **DLL 本体（`.dll`）**：

```text
$ModuleName.bec (ZIP)
└── $ModuleName/
    ├── $ModuleName.h              # 唯一入口头文件（声明导入符号/C接口）
    ├── Debug/
    │   ├── *.lib                  # DLL 导入库
    │   ├── *.dll                  # DLL 本体
    │   └── *.pdb                  # 可选
    ├── Release/
    │   ├── *.lib
    │   └── *.dll
    └── x64/
        ├── Debug/   (*.lib, *.dll, *.pdb)
        └── Release/ (*.lib, *.dll)
```

> **使用注意事项**：
> - 入口头文件应正确声明导出/导入函数（推荐使用 `extern "C"` C 接口以降低跨编译器 ABI 风险）。
> - 导入后编译链接可自动完成，但**运行时**需确保能加载到 `.dll`：可将 `.dll` 拷贝至主程序 `.exe` 同级目录，或在 VS 调试属性的 `PATH` 环境变量中添加解压后的模块目录（如 `$(ProjectDir)BEMod\$ModuleName\Debug` 等）。

---

## 4. 源码模式封装（补充）

若以纯源码形式发布，无需架构子目录，在 `$ModuleName/` 根目录下提供 `#srclist.txt`：
- 每行填写一个需参与编译的源文件路径（支持 `/` 相对子目录）。
- 仅识别 `.cpp`、`.c`、`.ixx`、`.cppm` 四种后缀；**建议优先使用 `.cpp`**（白易在嵌套子模块时依赖 C++ 命名空间进行符号隔离，纯 `.c` 不支持）。

---

## 5. 模块内部引用系统模块（`BEModG`）与嵌套子模块

如果封装的 `.bec` 模块自身依赖白易系统模块（如 `BECore`、`BEWin32Base`、`BEWin32UI`、`msvcrt_legacy` 等），需在模块内通过 `stdafx.h` + `BEMod/BEMod.h` 进行标准引用：

1. **头文件链路**：
   - `$ModuleName.h` 开头 `#include "stdafx.h"`
   - `stdafx.h` 开头 `#include "BEMod/BEMod.h"`
2. **在 `BEMod/BEMod.h` 中引入系统模块**：
   - 使用尖括号 `#include <系统模块名/系统模块名.h>`（`$BEModG` 已在系统包含目录中）。
   - **必须用 `#ifndef _LIB` 包裹 `#pragma comment(lib, ...)`**：当本模块自身处于静态库编译期（定义了 `_LIB`）时不提前链接系统 `.lib`；仅在最终用户工程（EXE/DLL）引入时，按 `_DEBUG` / `_WIN64` / `_DLL` 宏自动选择对应架构与 CRT 的系统 `.lib`（路径相对于 `$BEModG`）：

```cpp
#pragma once

#pragma region BECore
//#version 0.8
#include <BECore/BECore.h>
#ifndef _LIB
#ifdef _DEBUG
#ifdef _WIN64
#ifdef _DLL
#pragma comment(lib,"BECore/x64/Debug/BECore.lib")
#else
#pragma comment(lib,"BECore/x64/Debug/BECore_static.lib")
#endif
#else
#ifdef _DLL
#pragma comment(lib,"BECore/Debug/BECore.lib")
#else
#pragma comment(lib,"BECore/Debug/BECore_static.lib")
#endif
#endif
#else
#ifdef _WIN64
#ifdef _DLL
#pragma comment(lib,"BECore/x64/Release/BECore.lib")
#else
#pragma comment(lib,"BECore/x64/Release/BECore_static.lib")
#endif
#else
#ifdef _DLL
#pragma comment(lib,"BECore/Release/BECore.lib")
#else
#pragma comment(lib,"BECore/Release/BECore_static.lib")
#endif
#endif
#endif
#endif
#pragma endregion
```

3. **常见变体**：
   - **老版本 MSVC 库兼容**（如 VC2008 `msvc90` 编译的旧库）：在 `BEMod/BEMod.h` 中直接 `#include <msvcrt_legacy/msvcrt_legacy.h>`（其头文件内部已自带 `#ifndef _LIB` 的各版本 `msvcrt_legacy.lib` 链接逻辑）。
   - **内联嵌套子模块**：若将子模块直接打包在 `$ModuleName/BEMod/$SubMod/` 下，在 `BEMod/BEMod.h` 中按 `<$ModuleName/BEMod/$SubMod/$SubMod.h>` 包含，并将 `#pragma comment(lib, ...)` 路径写为 `"$ModuleName/BEMod/$SubMod/..."`。

---

## 6. AI 编译与打包避坑清单（ABI 与链接兼容）

1. **必须关闭全程序优化（LTCG / `/GL`）**：
   - Release 编译静态库时，务必确保关闭 `/GL`（CMake 中不要开启 `CMAKE_INTERPROCEDURAL_OPTIMIZATION`），否则生成的 `.lib` 无法跨 VS 版本（如 VS2017 -> VS2022）链接。
2. **VS Toolset 向前兼容（VS2015+）**：
   - VS2015 / 2017 / 2019 / 2022（均属于 v14x / `vcruntime140`）支持**旧版本编译的库在新版本主程中使用**；反过来（新 VS 编译给旧 VS 用）可能失败。
3. **CRT 模式严格对齐**：
   - 动态 CRT（`/MD`、`/MDd`）与静态 CRT（`/MT`、`/MTd`）不可混用；如果主程与静态库分别链接了动态与静态 CRT，会导致进程内存在两份独立的 CRT 全局状态（堆分配、文件句柄、`locale` 等会崩溃）。
   - 因此编译静态库时，若不确定主程模式，建议按 2.2 表同时编出 `*.lib`（`/MD*`）和 `*_static.lib`（`/MT*`）两套。
4. **Debug 与 Release 不可混用**：
   - 两者 STL 内存布局与调试校验机制不同，跨模式传递 C++ 对象（如 `std::string`、`std::vector`）极易崩溃。
   - 若万不得已只有 Release 库需在 Debug 主程使用，接口必须满足：**纯 C 接口 + 平凡结构体 或 若C++不透明指针 + 谁分配谁释放**。
5. **打包检查**：
   - 确认压缩包解压第一层就是 `$ModuleName/`（不要多套一层外层目录）。
   - 确认存在 `$ModuleName/$ModuleName.h` 且其中 `#include` 的子头文件路径相对于 `$ModuleName/` 可正常解析。

