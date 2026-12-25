# Image / Avatar

| | |
|--|--|
| 类 | `CImageUI` / `CAvatarUI` |
| XML | `<Img>` / `<Picture>` / `<ImageBox>`；`<Avatar>` |
| 源码 | `src/DuiLib/Control/UIImage.*` |
| 继承 | [Label](Label.md) → [Control](Control.md) |

专用位图控件：`object-fit` 缩放、圆角裁剪（基类 `border-radius`）、失败占位。

**不要用 `<Image>` 作为控件标签**：构建器里 `<Image name="...">` 仍是皮肤资源预声明，会被跳过。

### 最小示例

```xml
<Img src="menu/icon.png" width="72" height="72" object-fit="cover" border-radius="8" />
<Img src="bad.png" width="72" height="72" placeholder-text="加载失败" background-color="#FAFAFAFF" />
<Avatar src="menu/icon.png" size="large" />
<Avatar text="Zhang San" size="large" />
```

### Img — 接近 HTML

| 属性 | 说明 |
|------|------|
| `src` / `url` | 图片路径（支持 `url(...)`）；特殊值 `exe` = 当前程序图标，见下节 |
| `object-fit` | `fill`（默认）/ `contain` / `cover` / `none` / `scale-down` |
| `border-radius` | 圆角裁剪（基类 DoPaint round clip） |
| `padding` / `margin` | 盒模型（继承） |
| `background-color` | 无图或 contain 留白时的底色 |

### `src="exe"`：显示当前程序图标

`src` 的特殊值，直接取**当前进程 EXE 的内嵌图标**，不必再往 skin 目录拷一份 `.ico`。换图标只改 `.rc`，skin 无需同步。

```xml
<!-- 标题栏图标：与 Windows 原生行为一致 -->
<Img src="exe" width="16" height="16" object-fit="contain" />
```

行为要点：

- **取图顺序**：`PrivateExtractIcons` 取 256×256 幅面 → 失败回退 `ExtractIconEx` 的大/小图标。256 幅面下采样到小尺寸比外壳 48px 缓存更清晰。
- **按档位缓存**：目标边长取控件内容区（去 `padding`）较大边，量化到 `16/24/32/48/64/96/128/256` 八档。同一档位复用同一张位图，窗口缩放不会每帧重新栅格化。
- **不参与着色**：图标保留 EXE 内原始配色，`color` / `color-*` 对 `src="exe"` 无效。
- **判定为保留字**：`src` 值等于 `exe`（不分大小写）时走此分支，不再当作文件名去资源目录查找。若确有名为 `exe` 的图片文件，请改用 `./exe` 或完整路径。

C++ 等价调用：`CImageUI` 无专用方法，直接 `SetSrc(_T("exe"))`。

实现见 `CImageUI::ResolveExeIcon()`（`src/DuiLib/Control/UIImage.cpp`）；取图标的公共函数为 `DuiLib::LoadCurrentProcessAppIcon()`（`src/DuiLib/Utils/Utils.h`），`SvgBox` 的同名功能也复用它。

### Img — 非标准

| 属性 | 说明 | 默认 |
|------|------|------|
| `placeholder` / `placeholder-image` | 无 `src` 时占位图 | 空 |
| `error` / `error-image` | `src` 加载失败时的图 | 空 |
| `placeholder-text` | 仍无图可显示时的居中文案 | 空 |

继承 Label 的 `color` / `font` 等作用于 `placeholder-text`。

### Avatar

默认圆形（`border-radius = size/2`）、`object-fit=cover`。无可用图时画底色 + 缩写文字。

| 属性 | 说明 | 默认 |
|------|------|------|
| `src` / `url` | 头像图 | 空 |
| `text` | 姓名；无图时取缩写（两词首字母，或中文前 1～2 字） | 空 |
| `alt` | 显式缩写（优先于 `text`） | 空 |
| `size` | `small` 24 / `default`\|`medium` 32 / `large` 40 / `xlarge`\|`xl` 64，或像素 | `40` |
| `circle` | `true`/`false`；`false` 时可自设 `border-radius` | `true` |
| `fallback-background-color` | 无图底色；未设则跟当前主题 `color-primary`（热切也会变） | 主题 primary |
| `fallback-color` | 缩写文字色；未设则跟 `color-primary-text` | 主题 primary-text |
| `background-color` / `color` | 覆盖 fallback 色 | — |

失败且未配 `error-image` 时走缩写占位（不画破图）。

固定原文色块（不缩写、无图）见 [FontIcon](FontIcon.md)。
