# WindowImplBase / 消息映射

| | |
|--|--|
| 类 | `WindowImplBase`、`CNotifyPump` |
| 源码 | `src/DuiLib/Utils/WinImplBase.*`、`src/DuiLib/Core/UIBase.*`、`src/DuiLib/Core/UIDefine.h` |
| 相关 | 窗口属性见 [Window.md](Window.md)；HWND 消息号见 [Messages.md](Messages.md) |

面向**独立业务工程**（自有 `AGENTS.md`、链接本库）写窗体时的约定。本库用 clang-cl `/W3` 时，缺 `override` 会报 **`-Winconsistent-missing-override`**，每个包含该头的 TU 都会刷日志。

---

## 最小窗体骨架

```cpp
class CMyWnd : public WindowImplBase
{
public:
	CDuiString GetSkinFile() override;           // WindowImplBase 首次引入 → 子类用 override
	LPCTSTR GetWindowClassName() const override; // 覆写 CWindowWnd
	void InitWindow() override;                  // 覆写 WindowImplBase::InitWindow
	void OnFinalMessage(HWND hWnd) override;     // 覆写 CWindowWnd
	void Notify(TNotifyUI& msg) override;        // 覆写 INotifyUI

	DUI_DECLARE_MESSAGE_MAP()                    // 派生类宏；勿用 BASE 版
	void OnClick(TNotifyUI& msg) override;       // 覆写 WindowImplBase::OnClick
};
```

`.cpp`：

```cpp
DUI_BEGIN_MESSAGE_MAP(CMyWnd, WindowImplBase)
	DUI_ON_MSGTYPE(DUI_MSGTYPE_CLICK, CMyWnd::OnClick)
DUI_END_MESSAGE_MAP()
```

---

## 消息映射宏（必分清）

定义在 `UIDefine.h`：

| 宏 | 谁用 | 说明 |
|----|------|------|
| `DUI_DECLARE_MESSAGE_MAP_BASE()` | **仅** `CNotifyPump` | 首次 `virtual GetMessageMap()` |
| `DUI_DECLARE_MESSAGE_MAP()` | `WindowImplBase` 及所有派生窗 / `CNotifyPump` 子类 | 声明为 `GetMessageMap() const override` |
| `DUI_BEGIN_MESSAGE_MAP(子, 父)` / `DUI_END_MESSAGE_MAP` | `.cpp` | 表项实现 |
| `DUI_BASE_BEGIN_MESSAGE_MAP(CNotifyPump)` | 库内根类实现 | 业务勿用 |

**错误：** 派生窗再写一套「`virtual GetMessageMap()` 且无 `override`」——旧版单一宏会这样，现已拆开。业务工程请更新到含 `DUI_DECLARE_MESSAGE_MAP_BASE` 的头文件版本。

---

## 布局刷新（硬约束）

`OnCreate` 里顺序是：`AttachDialog` →（可选）`ResizeClient` → **`InitWindow()`** → 之后才进入消息泵 / 绘制。首次把根控件摆到客户区，发生在 `CPaintManagerUI` 绘制路径里（`m_bUpdateNeeded`）：用 **`GetClientRect`**（分层再减 `layered` padding、根 `margin`）调用 `m_pRoot->SetPos(rcRoot, true)`，**不是**回写 `GetPos()`。

因此在 `InitWindow`（以及部分过早的延后刷新）里：

| | |
|--|--|
| `GetRoot()->GetPos()` | 常仍是 `(0,0,0,0)` 或宽有高无 |
| 再 `SetPos(GetPos())` | 等于把整棵 UI 压成零矩形 → 子控件已 `Add` 也看不见 |

### 禁止

```cpp
// InitWindow / 首次刷新 — 禁止
CControlUI* pRoot = m_pm.GetRoot();
if( pRoot ) pRoot->SetPos(pRoot->GetPos());
```

（对**尚未**被 PM 摆过的任意控件同理；仅当该控件 `GetPos()` 已是有效矩形时，`SetPos(GetPos(), true)` 才是 PM 局部重排的合法写法。）

### 推荐

**只标记、交给下一帧布局**（优先）：

```cpp
m_pm.NeedUpdate();   // 下一帧按客户区（含 layered/margin）SetPos 根
```

**必须立刻量尺寸再填内容**（例如按区高算分页）时，用客户区，不要回写 `GetPos()`：

```cpp
RECT rc = {};
::GetClientRect(GetHWND(), &rc);
if( rc.right - rc.left < 8 || rc.bottom - rc.top < 8 ) return;
// 分层窗口：与 PM 一致时再减 layered padding；根有 margin 时再减 margin
m_pm.GetRoot()->SetPos(rc, true);
```

首帧布局完成后会发 `DUI_MSGTYPE_WINDOWINIT`（`m_bFirstLayout`）。依赖真实宽高的填充：可在该通知后再算，或 `OnSize` / `PostMessage` 重试直到区域高度就绪。

### `OnSize` 与 `HandleCustomMessage`

`WM_SIZE` 由 `WindowImplBase::OnSize` 处理，**不会**进 `HandleCustomMessage`。随窗口尺寸重算分页 / 重填网格等逻辑应 **override `OnSize`**；自定义延后消息才放 `HandleCustomMessage`。

### 表面现象与误判

| 现象 | 勿先当成 | 先查 |
|------|----------|------|
| 预览 / 列表空白 | 数据没枚到 / `FindControl` 失败 | 根或内容区高度是否为 0 |
| 网格宽正常、高为 0 | 只怪容器类型 | 是否 `SetPos(GetPos())`；父级是否被 `EstimateSize` 压扁（见 [Container.md](Container.md)、[AppGrid.md](AppGrid.md)） |
| 延后刷新仍空白 | 定时器没跑 | 消息是否进了 `HandleCustomMessage`（`WM_SIZE` 不会） |

独立工程可复制摘要见文末；排障经验来源：业务侧「勿用 `SetPos(GetPos())`」笔记。

---

## 退出进程（硬约束）

**点 × 关闭主窗口后，窗口消失但进程残留在任务管理器** —— 这是最常见的落地问题。

### 根因

消息泵本身是标准 `GetMessage` 循环，只有收到 `WM_QUIT` 才结束：

```cpp
void CPaintManagerUI::MessageLoop()   // UIManager.cpp
{
	MSG msg = { 0 };
	while( ::GetMessage(&msg, NULL, 0, 0) ) { ... TranslateMessage / DispatchMessage ... }
}
```

而基类的 `WM_DESTROY` 处理**不发退出消息**：

```cpp
LRESULT WindowImplBase::OnDestroy(UINT, WPARAM, LPARAM, BOOL& bHandled)   // WinImplBase.cpp
{
#if defined(WIN32) && !defined(UNDER_CE)
	ClearTaskbarLivePreview(m_hWnd);   // 只清任务栏预览缩略图
#endif
	bHandled = FALSE;
	return 0;
}
```

窗口销毁 → `GetMessage` 返回 0 的唯一来源缺席 → 主线程继续阻塞等待，进程不退。

`OnFinalMessage`（`CWindowWnd` 的）同样只做资源清理，**不要**指望它发退出消息。

### 推荐写法

主窗口重写 `OnDestroy`，先走基类再做退出投递：

```cpp
// .h
LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) override;

// .cpp
LRESULT CMyWnd::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
	const LRESULT lr = WindowImplBase::OnDestroy(uMsg, wParam, lParam, bHandled);
	::PostQuitMessage(0);   // 缺这句 → 进程残留
	return lr;
}
```

先调基类保留 `ClearTaskbarLivePreview` 等既有清理，再补退出消息，两者不冲突。

### 易错点

| 情况 | 说明 |
|------|------|
| 只在 `OnFinalMessage` 里发 | 位置不对：该回调不保证在泵退出前触发，且基类语义是清资源 |
| 用 `WM_CLOSE` 代替 `WM_DESTROY` | `OnClose` 默认实现可能走「关闭到托盘」（`FindCloseToTrayTitleBar` 命中时 `bHandled = TRUE` 并隐藏窗口），窗口根本没销毁，发退出消息会与托盘逻辑冲突 |
| 多窗口 / 有子窗的程序 | **只在该退出的那个窗口**（通常是主窗）发；所有窗口都发会导致提前退出，其他窗口状态来不及保存 |
| 托盘常驻程序 | 本就期望进程不退出，此时应有显式的「退出」菜单项调用 `ForceClose()` 或直接 `PostQuitMessage(0)` |

### 对照示例

本库示例均为该写法，可直接参照：

| 文件 | 做法 |
|------|------|
| `src/Demos/duidemo/MainWnd.cpp` | `OnDestroy` 内 `PostQuitMessage(0)`（注释「退出程序」） |
| `src/Demos/FrameWnd.cpp` | `OnDestroy` 内 `::PostQuitMessage(0)` |
| `src/Demos/PopWnd.cpp` | `OnSysCommand` 收到 `SC_CLOSE` 时 `::PostQuitMessage(0L)` |

---

## 窗口与控件的释放（硬约束）

DuiLib 的回调经常跑在**嵌套消息循环**里：点击处理里 `ShowModal`、弹 `CMessageBox`、ComboBox 的 `itemselect` 里开对话框等。外层的处理函数此刻还在栈上，若对象在嵌套循环里被释放，外层返回时就会访问已释放的内存（表现为随机崩溃，常见于改名、删列表项、关窗口这类操作）。库内已集中处理，业务代码需配合以下约定。

### 自删除窗口用 `DeleteSelf()`，不要 `delete this`

```cpp
void CMyWnd::OnFinalMessage(HWND hWnd)
{
	WindowImplBase::OnFinalMessage(hWnd);
	DeleteSelf();   // 不要写 delete this
}
```

`CWindowWnd::DeleteSelf()`（protected）：若本窗口的消息处理还在栈上，推迟到最外层返回后再删；否则立即删。调用后不要再访问成员。`delete this` 在「窗口在自己的点击回调里被关闭」时仍会崩溃。

由调用方持有、在别处 `delete` 的窗口（如主窗 `MessageLoop` 之后 `delete pFrame`）不受影响。

### 控件删除会推迟到最外层

- `Remove` / `RemoveAt` 等经 `AddDelayedCleanup` 进入延迟删除队列；**只在最外层消息处理返回后**才真正 `delete`。在嵌套模态循环期间被移除的控件会先隐藏，等模态关闭后再释放。
- 因此「在 click 处理里删掉 `msg.pSender`，再弹模态框」是安全的；但**不要**自己 `delete` 仍在树上或正在派发事件的控件，应走 `Remove`。
- 发送者已被移除的**异步通知**（`SendNotify(..., true)`）会被直接丢弃，不会再以 `pSender == NULL` 广播。
- `Notify` / `OnClick` 仍应容忍 `msg.pSender == NULL`（`WindowImplBase::OnClick` 已判空）。

### 弹层随宿主控件销毁

Combo 下拉、DateTime 日历、EditBox 历史、LookupEdit 下拉在**宿主控件析构或被移除时同步关闭**，不会再回调已释放的控件。LookupEdit 的模态下拉期间若宿主被移除，`Activate()` 返回 `false` 且不发 `itemselect`。

### 改动库头文件后必须全量重编

`CWindowWnd`、`CPaintManagerUI` 等类布局变化后，**所有链接本库的工程都要全量重新编译**（不能只重新链接），否则成员偏移不一致，运行时随机崩溃。

---

## 哪些声明必须 `override`

### 覆写基类 / 接口（必须 `override`）

| 基类 / 接口 | 典型函数 |
|-------------|----------|
| `CWindowWnd` | `OnFinalMessage`、`HandleMessage`、`GetWindowClassName`、`GetClassStyle` |
| `INotifyUI` | `Notify` |
| `IMessageFilterUI` | `MessageHandler` |
| `IDialogBuilderCallback` | `CreateControl` |
| `IQueryControlText` | `QueryControlText` |
| `WindowImplBase`（子类覆写） | `InitWindow`、`OnClick`、`GetSkinFile`、`OnDestroy`、`HandleCustomMessage`、`OnSysCommand` 等 |

### `WindowImplBase` 上首次引入（基类里写 `virtual`，子类覆写时再 `override`）

`InitResource`、`InitWindow`、`OnClick`、`GetSkinFile`、`GetSkinType`、`GetManagerName`、`IsInStaticControl`，以及 `OnClose` / `OnCreate` / `OnSize` 等以 `WindowImplBase` 为入口的虚钩子。

**禁止：** 在基类首次声明处写 `override`；**禁止**为压 warning 删基类 `virtual` 或 `#pragma` 关 `-Winconsistent-missing-override`。

---

## 可粘贴到业务工程 `AGENTS.md` 的摘要

独立工程若自有 Agent 规则，可复制：

```markdown
## DuiLib 窗口 / override（clang-cl）

- 派生窗：`DUI_DECLARE_MESSAGE_MAP()`；勿对业务窗使用 `DUI_DECLARE_MESSAGE_MAP_BASE()`（仅 CNotifyPump）。
- 凡覆写 `WindowImplBase` / `CWindowWnd` / `INotifyUI` / `IMessageFilterUI` 等虚函数，声明末尾写 `override`。
- 编译若出现 `-Winconsistent-missing-override`：只修报警指向的那一个声明；勿全库脚本批量替换。
- **布局**：`InitWindow` 里禁止 `GetRoot()->SetPos(GetRoot()->GetPos())`（此时 pos 常为 0）；优先 `m_pm.NeedUpdate()`，立刻布局用 `GetClientRect` 再 `SetPos`。尺寸逻辑 override `OnSize`，勿指望 `HandleCustomMessage` 收到 `WM_SIZE`。
- **退出**：`MessageLoop` 是 `GetMessage` 循环，只认 `WM_QUIT`；基类 `OnDestroy` 不发退出消息。主窗必须 override `OnDestroy`，调完基类后 `::PostQuitMessage(0)`，否则关窗后进程残留。多窗程序只在该退出的那个窗口发。
- **释放**：`OnFinalMessage` 里自删用 `DeleteSelf()`，禁止 `delete this`（回调里关窗/开模态时会崩）。删控件走 `Remove`，勿直接 `delete` 树上控件。`CMenuWnd::CreateMenu` 返回的菜单关闭后自动释放，勿 `delete`、勿长期保存指针。`Notify` 里 `msg.pSender` 可能为 NULL。
- **升级 DuiLib 后全量重编**：库内类布局变了只重新链接会随机崩溃。
- 详情：DuiLib 仓库 `docs/controls/WinImplBase.md`
```

---

## 对照示例

本库已按上述规则整理：`WinImplBase.h`、`UIThemeSwitcher` / `UIconPicker` 等内嵌窗，以及 `duidemo` 各 `*Wnd.h`。可参考 `src/Demos/duidemo/PopWnd.h`、`MainWnd.h`。

