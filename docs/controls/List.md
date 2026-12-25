# List / ListHeader / ListElement

| | |
|--|--|
| 类 | `CListUI 及相关` |
| XML | `<List>` `<ListHeader>` `<ListHeaderItem>` `<ListLabelElement>` `<ListContainerElement>` 等 |
| 源码 | `src/DuiLib/Control/UIList.*`、`UIListEx.*` |
| 继承属性 | 见 [Container.md](Container.md) |

> 本页聚焦 **属性与 HTML/CSS 的符合度**。盒模型全局约定见 [Attributes.md](Attributes.md)。
>
> 主题默认：`List` 外框 1px + 行/列分割线 + 斑马纹 + 整行 hover/选中底色；`ListHeader` 底部分隔 + 列分割线（`header-show-column-line`，与内容区 `item-show-column-line` **独立**）；`VirtualList` 外框 + 行线 + 斑马纹 + 整行 hover/选中。见 [Theme.md](Theme.md)。关闭：`border="none"` / `item-show-row-line="false"` / `item-show-column-line="false"` / `header-show-column-line="false"` / `item-alternate-background="false"`；自定义态色用 `item-background-color-hover` / `item-background-color-selected`。

### 接近 HTML/CSS

| 属性 | 说明 |
|------|------|
| `selected` | — |
| `text-align` | 表头列水平对齐：`left` / `center` / `right`；默认 `center`；内容区同列继承。**左对齐**时内容格至少沿用表头左右 padding（默认 8），避免贴列线；可用更大的 `item-padding` 覆盖 |
| `vertical-align` | 表头列垂直对齐：`top` / `middle`（或 `center`）/ `bottom`；默认垂直居中；内容区同列继承 |
| `font-family` | — |
| `font-size` | — |
| `color` | — |

### 部分接近（命名或伪类形式）

| 属性 | 说明 | HTML/CSS 对照 |
|------|------|---------------|
| `item-foreground-image-hover` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-color-hover` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-background-color-hover` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-image-hover` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-color-disabled` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-background-color-disabled` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-image-disabled` | — | 无标准等价（控件皮肤/列表项专用） |
| `image-hover` | — | :hover { background-image } |
| `image-active` | — | :active { background-image } |
| `checkbox-image-hover` | — | 无标准等价（控件皮肤/列表项专用） |
| `checkbox-image-active` | — | 无标准等价（控件皮肤/列表项专用） |
| `checkbox-image-disabled` | — | 无标准等价（控件皮肤/列表项专用） |

### 非标准 / 无 HTML 等价

| 属性 | 说明 | HTML/CSS 对照 |
|------|------|---------------|
| `header` | — | 无（列表头开关） |
| `header-background-image` | — | 无标准等价（控件皮肤/列表项专用） |
| `scroll-select` | — | 无 |
| `multi-expanding` | — | 无 |
| `item-font-family` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-font-size` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-font-weight` | `bold` / `700` / `true` | font-weight（项字体） |
| `item-text-align` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-vertical-align` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-text-overflow` | 项文字省略 | `text-overflow` |
| `item-padding` | 列表项内边距（CSS `top,right,bottom,left`） | padding |
| `item-color` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-background-color` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-background-image` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-alternate-background` | — | nth-child 斑马纹 |
| `item-alternate-background-color` | 奇数行底色；设置非 0 色时自动开启斑马纹（Theme 会写入） | nth-child |

### ListLabelElement 图标（对齐 Button 子集）

| 属性 | 说明 |
|------|------|
| `bsicon` / `lucide` / `tabler-outline` / `tabler-filled` / `iconpark` / `remixicon` | SVG 图标库 |
| `icon` / `icon-src` | SVG 文件或 PNG/BMP/JPG |
| `icon-size` / `icon-gap` | 图标边长、与文字间距（逻辑像素；光栅 `dest` 亦写逻辑边长，由 `TDrawInfo::Parse` 做一次 DPI Scale） |
| `icon-position` / `icon-pos` | `left`（默认）/ `right` / `top` / `bottom`；上下排布时文字水平居中，未写死 `height` 时 `EstimateSize` 会计入图标高度 |
| `icon-tint` / `icon-color` | **SVG**：未设则跟 `item-color*`（悬停/选中/禁用）。**光栅**：默认原图；`#色` 强制；`auto` 跟文字色；`none`/`original` 原图。亦用于 [Combo](Combo.md) 下拉项；闭合态会复用选中项图标 |
| `icon-tint-hover` / `-selected`（`-active` 同 selected）/ `-disabled` | 状态覆盖 |

```xml
<ListLabelElement text="主页" lucide="home" icon-size="16" />
<ListLabelElement text="上传" lucide="upload" icon-position="top" height="56" />
<ListLabelElement text="PNG" icon="menu/icon.png" icon-tint="auto" />
```

CSS 伪类（解析期改写到 `item-*-hover` / `item-*-selected` 等）：

```css
#list_css_demo:hover { item-background-color: #E6F4FFFF; item-color: #1677FFFF; }
#list_css_demo:checked { item-background-color: #BAE0FFFF; item-color: #0958D9FF; }
```

### 空态（Empty）

0 项时在列表体上盖一层 [Empty](Empty.md)（不计入 `GetCount`，不进行数据）。

| 属性 / 写法 | 说明 |
|-------------|------|
| 嵌套 `<Empty>` | `List::Add` 识别后挂为绝对定位覆盖层 |
| `empty-text` / `empty-description` | 懒建 Empty，并设 `description` |
| `empty-image` | 懒建 Empty，并设自定义图 |

```xml
<List empty-text="暂无数据" header="hidden" height="160" />

<List header="hidden" height="160">
  <Empty description="还没有项">
    <Button text="添加" kind="primary" width="80" height="28" />
  </Empty>
</List>
```

### 列宽（ListHeader / ListHeaderItem）

表头列宽由 `CListHeaderUI::SetPos` 排布；内容区多列（如 `ListTextElement`）跟表头同列宽度对齐。写法与全局 [Attributes.md](Attributes.md) 的 `width` 约定对齐。

| 写法 | 语义 |
|------|------|
| `width="140"` | 固定像素宽 |
| `width="30%"` | 相对表头**可用宽**的百分比（已扣纵向滚动条） |
| `width="auto"` / `width="fit-content"` | 按表头文字（+ padding / text-padding）测固有宽 |
| **不写** `width`（固定宽为 0） | **占满剩余**：与其它未定宽列均分剩余宽度 |

可混用：例如两列固定/`%`/`auto`，其余不写 `width` 吃掉剩余。各列 `width="%"` 之和不必为 100；超出可用宽时按测量结果排布（可能出现横向溢出）。

兼容旧写法：`ListHeader` 上 `scale-header="true"` + 各列 `scale="30"`（整数百分比）。开启后以 `scale` 为准，一般勿再与 `width`/`%` 混用。

```xml
<!-- 固定 + 百分比 + 占剩余 -->
<ListHeader height="40">
  <ListHeaderItem text="名称" width="140" />
  <ListHeaderItem text="类型" width="20%" />
  <ListHeaderItem text="备注" />
</ListHeader>

<!-- auto：按标题文字宽度 -->
<ListHeader height="40">
  <ListHeaderItem text="ID" width="auto" />
  <ListHeaderItem text="名称" width="30%" />
  <ListHeaderItem text="说明" />
</ListHeader>

<!-- 旧：scale-header -->
<ListHeader height="40" scale-header="true">
  <ListHeaderItem text="名称" scale="30" />
  <ListHeaderItem text="类型" scale="20" />
  <ListHeaderItem text="备注" scale="50" />
</ListHeader>
```

说明：列可拖拽改宽仍依赖 `header-show-column-line`；拖拽会写入固定像素宽，与 `%` / `scale-header` 是不同路径，拖过后该列变为固定宽。

### 其它非标准 / 无 HTML 等价（续）

| 属性 | 说明 | HTML/CSS 对照 |
|------|------|---------------|
| `item-foreground-image` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-foreground-image-selected` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-color-selected` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-background-color-selected` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-image-selected` | — | 无标准等价（控件皮肤/列表项专用） |
| `item-line-color` | 行/列分割线颜色；主题默认写入 | 无标准等价（控件皮肤/列表项专用） |
| `item-show-row-line` | 行分割线；主题默认 `true` | 无标准等价（控件皮肤/列表项专用） |
| `item-show-column-line` | 内容区列分割线；主题默认 `true`（VirtualList 无列线） | 无标准等价（控件皮肤/列表项专用） |
| `header-show-column-line` | 表头列分割线；主题默认 `true`；与 `item-show-column-line` 独立；为 `false` 时不可拖拽改列宽 | 无标准等价（控件皮肤/列表项专用） |
| `item-show-html` | — | 无 |
| `multi-select` | — | multiple（select/list） |
| `item-right-selected` | — | 无标准等价（控件皮肤/列表项专用） |
| `draggable` | — | 无 |
| `sep-width` | — | resize handle（无标准） |
| `text-overflow` | 省略号 | `text-overflow: ellipsis` |
| `showhtml` | 迷你 HTML 标签绘制，非浏览器引擎 | innerHTML（语义不同，迷你标签） |
| `image` | 状态皮肤图（DuiLib file='…' 串） | background-image / <img> |
| `image-focus` | — | :focus { background-image } |
| `sep-image` | — | background-image / <img>（取值多为 DuiLib 图串） |
| `scale` | `ListHeaderItem`：旧百分比整数（需 `scale-header`）；优先用 `width="%"` | 无（非 CSS `%`） |
| `scale-header` | `ListHeader`：旧比例模式；优先用各列 `width="%"` | 无 |
| `editable` | — | 无标准等价 |
| `comboable` | — | 无标准等价 |
| `checkable` | — | 无标准等价 |
| `checkbox-width` | — | 无标准等价（控件皮肤/列表项专用） |
| `checkbox-height` | — | 无标准等价（控件皮肤/列表项专用） |
| `checkbox-image` | — | 无标准等价（控件皮肤/列表项专用） |
| `checkbox-image-focus` | — | 无标准等价（控件皮肤/列表项专用） |
| `checkbox-image-selected` | — | 无标准等价（控件皮肤/列表项专用） |
| `checkbox-foreground-image` | — | 无标准等价（控件皮肤/列表项专用） |

列表项/表头大量 `item*`、`checkbox*`、`sep*` 均为 **DuiLib 皮肤 DSL**，无 HTML `<table>`/`<ul>` 属性对应。选中态用 `selected` / `item-*-selected`，不是 CSS `:checked`。
