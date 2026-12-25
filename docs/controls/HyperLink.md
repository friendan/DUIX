# HyperLink

| | |
|--|--|
| 类 | `CHyperLinkUI` |
| XML | `<HyperLink>` |
| 源码 | `src/DuiLib/Control/UIHyperLink.*` |
| 继承 | [Label](Label.md) → [Control](Control.md) |
| 依赖 | `shell32.lib`（`UIHyperLink.cpp` 内已 `#pragma comment` 自动链接） |

超链接文字：点击调系统默认程序打开 `href`。外观贴近浏览器里的 `<a>` —— 默认带下划线、手型光标。

### 最小示例

```xml
<!-- 点击打开网页 -->
<HyperLink href="https://example.com" text="示例站点" />

<!-- 关掉下划线 -->
<HyperLink href="https://example.com" text="示例站点" underline="false" />

<!-- 带链接配色：常态主色、悬停浅一档 -->
<HyperLink href="https://example.com" text="示例站点"
    color="var(--color-primary)" color-hover="var(--color-primary-hover)" />
```

### 属性

`HyperLink` 继承 [Label](Label.md) 的全部属性（字体、颜色、对齐、省略号等），额外提供：

| 属性 | 说明 | 默认 |
|------|------|------|
| `href` | 目标地址。`http`/`https`/`mailto`/本地文件路径均可，交给 `ShellExecute` 处理 | 空 |
| `link` / `url` | `href` 的别名，三者等价 | 空 |
| `underline` / `show-underline` | 是否显示下划线；`true`/`1` 开，`false`/`0` 关 | `true` |

下划线也可用继承来的 `text-decoration` 控制：`text-decoration="none"` 与 `underline="false"` 效果相同。

光标默认 `hand`，可用继承的 `cursor` 覆盖（如 `cursor="arrow"`）。

### 行为约定

- **点击打开**：鼠标在控件内按下并抬起才算一次点击（中途移出则取消），此时调 `ShellExecute` 打开 `href`。
- **`href` 为空**：退化为普通静态文字 —— 不响应点击、不显示手型，但下划线仍保留（若需完全像 Label，显式写 `underline="false"`）。
- **打开失败静默**：`ShellExecute` 返回值 `<= 32` 时不做提示，避免在没有浏览器/邮件客户端的机器上弹窗打断用户。需要提示的应用可监听点击自行处理。
- **同时发出 `DUI_MSGTYPE_CLICK`**：控件走 Label 的 `clickable` 通道，点击除了打开链接，还会正常向父窗口发通知。应用可据此埋点、拦截或替换打开方式。

### C++ 用法

```cpp
#include <UIlib.h>

CHyperLinkUI* pLink = static_cast<CHyperLinkUI*>(m_pm.FindControl(_T("link_project")));
if( pLink != NULL ) {
    pLink->SetHref(_T("https://example.com"));   // 改目标
    LPCTSTR url = pLink->GetHref();              // 取当前目标

    pLink->SetUnderline(false);                  // 关下划线
    pLink->OpenHref();                           // 从代码直接打开（不经过点击）
}
```

自定义打开方式（例如内置浏览器打开，而不是拉起系统浏览器）：

```cpp
class CMyLinkUI : public CHyperLinkUI
{
public:
    void OpenHref() override   // 需在头文件里把 OpenHref 声明为 virtual
    {
        /* 走自己的逻辑 */
    }
};
```

> 当前 `OpenHref()` 为非虚成员。若需要子类改写打开策略，请告知，可改为 `virtual`。

### 与 Button 的区别

| 场景 | 选型 |
|------|------|
| 一段可点击的**文字**，跳转外部地址 | `HyperLink` |
| 带背景/边框的**按钮**，内部触发动作 | [Button](Button.md) |
| 只有图标、无文字 | [Button](Button.md)（`icon` / `lucide` 等） |

### 实现要点

- 继承 `CLabelUI`，复用其下划线字体通道（`SetFontUnderline`）与点击通知（`clickable`），不重复造轮子。
- 默认值在构造函数里设：`SetFontUnderline(true)`、`SetCursor(DUI_HAND)`、`SetClickable(true)`。
- `DoEvent` 在调用父类**之前**判断 `UIEVENT_BUTTONUP` —— 父类会把 `m_bLButtonDown` 清掉，先判后调才能拿到正确的按下状态。
