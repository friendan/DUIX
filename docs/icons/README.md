# 内置图标库清单

DuiLib 内置 6 套开源 SVG 图标库，共 **15,880** 个图标。本目录提供按库分列的完整图标名清单，供检索与选用。

| 项目 | 位置 |
|--|--|
| 源码 | `src/DuiLib/Icons/` |
| 数据生成 | `tools/gen_icon_data.ps1` |
| 本文档生成 | `tools/gen_icon_docs.ps1` |

> 图标 SVG 在源码中经 deflate 压缩存储（省约 8.4 MB），但**图标名保持明文**，因此可直接 grep 清单文件或数据源。

## 选哪个库

| XML 属性 | 条目 | 画布 | 视觉风格 | C++ 类 |
|--|--:|--|--|--|
| [bsicon](bsicon.md) | 2,079 | 16×16 | 实心填充（`fill="currentColor"`） | `DuiLib::BootstrapIcons` |
| [iconpark](iconpark.md) | 2,658 | 48×48 | 描边为主（`fill="none"`），部分多色 | `DuiLib::IconParkIcons` |
| [lucide](lucide.md) | 1,748 | 24×24 | 线性描边（`stroke="currentColor"`） | `DuiLib::LucideIcons` |
| [remixicon](remixicon.md) | 3,229 | 24×24 | 实心填充 | `DuiLib::RemixIconIcons` |
| [tabler-filled](tabler-filled.md) | 1,054 | 24×24 | 实心填充 | `DuiLib::TablerFilledIcons` |
| [tabler-outline](tabler-outline.md) | 5,112 | 24×24 | 线性描边 | `DuiLib::TablerOutlineIcons` |

### 风格速记

| 需求 | 推荐库 |
|--|--|
| 线性描边 | `lucide`、`tabler-outline` |
| 实心填充 | `bsicon`、`remixicon`、`tabler-filled` |
| 细节最丰富 | `iconpark`（48×48 画布） |
| 覆盖面最广 | `tabler-outline`（5,112 个） |
| 小尺寸最清晰 | `bsicon`（16×16 原生） |
| 线条最统一 | `lucide` |

### 按尺寸选

- **16~20px**（标题栏、紧凑列表、行内小图标）：`bsicon`、`lucide`
- **24~32px**（工具栏、按钮、菜单项）：`lucide`、`tabler-*`、`remixicon`
- **48px+**（空状态、引导页、大卡片）：`iconpark`

`remixicon` 与 `tabler-outline` 常见 `-line` / `-fill` 成对命名，同一图标可在线性与实心间切换。

## 用法

### XML

```xml
<SvgBox lucide="settings" width="24" height="24" />
<Button tabler-filled="circle-check" text="确定" />
<SvgBox bsicon="search" width="16" height="16" color="var(--color-text-secondary)" />
```

### C++

```cpp
#include <UIlib.h>

// 1) 按名取 SVG（UTF-8；库内静态数据，勿 free）
const char* svg = DuiLib::LucideIcons::GetIcon(_T("settings"));

// 2) 统一入口：按库名访问，不必记 6 个类名
const char* svg2 = DuiLib::CIconLibrary::GetDataByName(_T("lucide"), _T("settings"));

// 3) 枚举某库全部图标（做选择器 / 预览网格）
int n = DuiLib::CIconLibrary::GetIconCount(_T("lucide"));
for( int i = 0; i < n; ++i ) {
    const wchar_t* name = DuiLib::CIconLibrary::GetNameByIndex(_T("lucide"), i);
    const char*    data = DuiLib::CIconLibrary::GetDataByIndex(_T("lucide"), i);
    // name / data 均属库内静态数据，勿 free
}
```

完整接口说明见 [SvgBox.md](../controls/SvgBox.md)。

## 查找图标

### grep（推荐）

```bash
# 跨全部库查含 settings 的图标名
grep -rn "settings" docs/icons/

# 只查某个库
grep "check" docs/icons/tabler-outline.md

# 精确匹配完整名字
grep -x "search" docs/icons/lucide.md
```

### 直接浏览

打开对应的分库文件，图标名按首字符分组（`0-9` / `a-z` / `符号`）升序排列。

## 重要：同名图标不是同一个图标

**不同库中的同名图标是各自独立的设计，不能视作等价替换。**

以 `search` 为例，5 个库中各不相同：

| 库 | 画布 | path 数 | SVG 长度 |
|--|--|--:|--:|
| bsicon | 16×16 | 1 | 315 |
| iconpark | 48×48 | 3 | 636 |
| lucide | 24×24 | 1 | 275 |
| tabler-filled | 24×24 | 1 | 284 |
| tabler-outline | 24×24 | 2 | 422 |

实测统计：15,880 个条目中同名跨库的有 2,713 条（1,944 组），但**没有任何一组的 SVG 内容完全相同** —— 即不存在真正重复的图标。

因此：换库会改变视觉风格；同一皮肤内建议保持使用同一个库，避免风格混杂。

## 相关文档

| 文档 | 说明 |
|--|--|
| [SvgBox](../controls/SvgBox.md) | 图标控件属性、着色策略、位图与 `src="exe"` |
| [Image](../controls/Image.md) | 位图控件（含 `src="exe"`） |
| [IconPicker](../controls/IconPicker.md) | 可视化图标选择器控件 |
| [Button](../controls/Button.md) | 按钮内嵌图标属性 |

## 维护

图标库更新后按顺序重新生成：

```powershell
# 1) 用上游图标包导出明文 Data.cpp，放回 src/DuiLib/Icons/
#    （仓库内现有文件已是压缩格式，不能直接作为输入）

# 2) 校验并生成压缩数据
.\tools\gen_icon_data.ps1 -Verify
.\tools\gen_icon_data.ps1 -Apply

# 3) 重新生成本目录的图标清单
.\tools\gen_icon_docs.ps1

# 4) 重新编译 DuiLib
.\build_clang_ninja_debug.bat
```
