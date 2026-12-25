# Container / 布局

| | |
|--|--|
| 类 | `CContainerUI 及布局子类` |
| XML | `<Container>` `<HBox>`/`<HorizontalLayout>` `<VBox>`/`<VerticalLayout>` `<SplitLayout>`/`<HSplit>`/`<VSplit>` `<FlowLayout>` `<TileLayout>` `<TabLayout>` `<ChildLayout>` `<LinearLayout>` |
| 源码 | `src/DuiLib/Core/UIContainer.*`、`src/DuiLib/Layout/*` |
| 继承属性 | 见 [Control.md](Control.md) |

> 本页聚焦 **属性与 HTML/CSS 的符合度**。盒模型全局约定见 [Attributes.md](Attributes.md)。

### 接近 HTML/CSS

| 属性 | 说明 |
|------|------|
| `padding` | 内边距；**CSS** / `CDuiBox`（见 [Attributes.md](Attributes.md)） |
| `gap` | 子控件间距（近似 flex/grid gap） |
| `justify-content` | — |
| `align-items` | — |
| `overflow` / `overflow-x` / `overflow-y` | 映射到滚动条：`auto`/`scroll` 启用，`hidden`/`clip`/`visible` 关闭；简写 2 值为 x y |
| `pointer-events` | `none`→自身与子均不点；`auto` 恢复（旧名 `mouse` / `mouse-child`） |
| `flex-wrap` / `wrap` | FlowLayout 换行（`nowrap`/`wrap`） |
| `row-gap` / `line-spacing` | FlowLayout 行间距 |

### 部分接近（命名或伪类形式）

| 属性 | 说明 | HTML/CSS 对照 |
|------|------|---------------|
| `align` | FlowLayout 上作 `justify-content` 别名 | justify-content |
| `v-scrollbar` / `vscrollbar` / `h-scrollbar` / `hscrollbar` | 布尔开关；优先写 `overflow-*` | overflow-y / overflow-x |

### 非标准 / 无 HTML 等价

| 属性 | 说明 | HTML/CSS 对照 |
|------|------|---------------|
| `mouse-child` | 布尔；优先容器上写 `pointer-events` | pointer-events on children |
| `v-scrollbar-style` | — | scrollbar-*（极有限） |
| `h-scrollbar-style` | — | scrollbar-* |
| `scroll-step-size` | — | 无 |
| `fixed-scrollbar` | — | 无 |
| `show-scrollbar` | — | 无 |
| `sep-width` | — | resize handle（无标准） |
| `sep-height` | — | 同上 |
| `sep-size` | — | 同上 |
| `sep-imm` | — | 同上 |
| SplitLayout `orientation` / `sep-color` | 内部分隔条，见 [SplitLayout.md](SplitLayout.md) | 无 |
| `line-spacing` | 优先 `row-gap` | row-gap |
| `item-size` | — | grid 单元格尺寸 |
| `columns` | — | grid-template-columns |
| `selected-id` | — | 无（Tab 选中索引） |
| `xml-file` | — | 无（子皮肤） |
| `animation-direction` | — | 无 |

### 布局专有

| 控件 | 非标准属性 |
|------|-----------|
| HBox / VBox | `sep-width` / `sep-height`（分隔条拖拽**自身**尺寸） |
| SplitLayout / HSplit / VSplit | `orientation`、`sep-size`、`sep-imm`、`sep-color`（拖**相邻子项**之间，见 [SplitLayout.md](SplitLayout.md)） |
| LinearLayout | `sep-size`、`sep-imm` |
| FlowLayout | `wrap`、`line-spacing`；`align` 仍作 `justify-content` 别名 |
| TileLayout | `item-size`、`columns` |
| TabLayout | `selected-id`；动态 `Add`/`SelectItem` 会恢复子项 `InternVisible`（见 [TabBar.md](TabBar.md)）。常见：页上放 `WebBrowser` 时在 **TabLayout**（或 root）写 `window-resize`，窗口 `size-box` 置 `0`，铺满仍能缩边（见 [Control.md](Control.md)、[WebBrowser.md](WebBrowser.md#原生-hwnd-与-window-resize)） |
| ChildLayout | `xml-file` |
| AnimationTabLayout | `animation-direction` |

### 动态 Add

运行时 `new` 子控件：先 `SetAttribute`（含 `theme` / `var(--token)`），再 `Add` / `AddAt`。详见 [Theme.md · 动态创建](Theme.md#动态创建)。

### 布局刷新（与窗口配合）

强制重排时：

| 做法 | 说明 |
|------|------|
| `m_pm.NeedUpdate()` | **推荐**：下一帧由 PM 用客户区给根 `SetPos` |
| `GetClientRect` → 根 `SetPos(rc)` | 需要立刻量高再填子项时用 |
| `p->SetPos(p->GetPos())` | **仅当** `p` 已有有效矩形（PM 局部更新路径）；对根 / 未布局控件在 `InitWindow` 里这样写会把高度压成 0 |

完整时机与 `OnSize` 约定见 [WinImplBase.md · 布局刷新](WinImplBase.md#布局刷新硬约束)。

### 弹性主区域与网格容器

中间「可伸缩内容区」优先：`VBox` → 中间行 `HBox`（`flexible` / 不写死高）→ 左右栏；不要在未验证时把任意网格直接塞进弹性主区。

| 控件 | 弹性高度 |
|------|----------|
| [AppGrid](AppGrid.md) | `EstimateSize` **不**按子项取最大高，适合图标墙；父级可撑满 |
| `TileLayout` | 易按子项估尺寸，父级 `flexible` 时可能被压成单格大小 |
| `VBox` + 多行 `HBox` | 弹性高度最稳妥；格点用固定宽高子控件 |

内容区高度为 0 时先查窗口侧是否误用 `SetPos(GetPos())`，再查容器 `EstimateSize` / 父级是否被压扁。
