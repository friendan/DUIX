# DuiLib 已知隐患清单

审查日期：2026-12-23。源码根目录：`src/DuiLib`。

- 状态：`[ ]` 未修复，`[x]` 已修复。修复后请在条目末尾注明修改说明。
- 「已核实」= 已对照源码确认；「较可能」= 代码路径成立，但是否触发取决于调用时序或使用方式；未标注的条目来自分组审查，修复前请先复核。
- 行号以审查时的源码为准，修改代码后可能偏移，请以函数名为准定位。
- 「JimuCode」标记表示 JimuCode 当前用到了相关代码。

---

## 一、高危：崩溃 / 内存破坏

### 核心

- [x] **H01 `CPaintManagerUI` 成员未初始化**（已核实，JimuCode）
  - 位置：`Core/UIManager.h:725` `m_bNoActivate`、`:782` `m_bIsPainting`；读取处 `UIManager.cpp:2660/2730/2772/2821`
  - 现象：构造函数没有初始化这两个成员，鼠标按下时是否 `SetFocus` 是随机的。Debug 下值为 0xCD（非零），表现为点击不抢焦点。
  - 修复：在构造函数初始化列表里补 `m_bNoActivate(false)`、`m_bIsPainting(false)`。
  - 已修复（2026-12-23）：构造函数体内初始化为 false。

- [x] **H02 拖放文件时栈溢出**（已核实）
  - 位置：`Core/UIManager.cpp:5536`
  - 现象：`DragQueryFile(hDrop, 0, szFileName, sizeof(szFileName))` 传的是字节数，Unicode 下会写越界。
  - 修复：改为 `_countof(szFileName)`。
  - 已修复（2026-12-23）：改为 `_countof(szFileName)`。

- [x] **H03 `CDuiString` 从 ANSI/UTF-8 赋值或追加时栈溢出**（已核实）
  - 位置：`Utils/Utils.cpp:526`、`:543`
  - 现象：`_alloca(cchStr)` 只分配了 cchStr 个字节，随后却写入 cchStr 个 WCHAR。
  - 修复：改为 `_alloca((cchStr + 1) * sizeof(WCHAR))`，并确认字符串以 0 结尾。
  - 已修复（2026-12-23）：改为先用 MultiByteToWideChar 求长度，再在堆上分配。

- [x] **H04 `CDuiString::TrimLeft` 先释放再拷贝**（已核实，JimuCode 共调用 Trim 32 次）
  - 位置：`Utils/Utils.cpp:711`
  - 现象：传给 `Assign` 的指针指向自身的堆缓冲区，`Assign` 先 free 再拷贝，属于 use-after-free。
  - 修复：先拷贝到临时 `CDuiString` 再赋值；或者原地 `memmove` 后更新长度。
  - 已修复（2026-12-23）：`Assign` 改为先拷贝再释放，并支持源指针指向自身缓冲区。

- [x] **H05 `CDuiString::Append` 用了已释放的缓冲区**（已核实）
  - 位置：`Utils/Utils.cpp:445`
  - 现象：堆字符串在新长度较短时会 free 掉缓冲区，然后切回栈缓冲区 `m_szBuffer`，但栈缓冲区里是旧内容，导致拼接结果错误甚至越界。
  - 修复：切回栈缓冲区之前，先把现有内容拷过去；或者在这个分支里不释放堆缓冲区。
  - 已修复（2026-12-23）：`Append` 重写：短串不再回退到栈缓冲区，支持 `s += s` 这类自引用。

- [x] **H06 `CDuiString::SmallFormat` 缓冲区长度按字节传入**（已核实）
  - 位置：`Utils/Utils.cpp:818`
  - 现象：传的是 `sizeof(szBuffer)`，按字符计算会多出一倍，长度超过一半时溢出。Progress、Slider、Combo 等格式化坐标时会用到。
  - 修复：改为 `_countof(szBuffer)`。
  - 已修复（2026-12-23）：改为 `_countof(szBuffer) - 1`，超长时截断到 63 字符。

- [x] **H07 `CDuiString::InnerFormat` 没有处理返回值 -1**（已核实）
  - 位置：`Utils/Utils.cpp:856`
  - 现象：格式化失败返回 -1 时，结果被当作长度使用。
  - 修复：小于 0 时扩容重试，或者返回空串。
  - 已修复（2026-12-23）：用 `va_copy` 求长度；返回负值或分配失败时清空并返回错误。

- [x] **H08 HTML 文本绘制可能访问已释放的字体**（较可能）
  - 位置：`Core/UIRender.cpp:23` `static int g_iFontID = MAX_FONT_ID` 从不变化；`UIManager.cpp:4046` `AddFont` 会删除同 id 的旧字体
  - 现象：`DrawHtmlText` 里 `<b>/<i>/<u>/<f>` 每次 AddFont 都用同一个 id，前面拿到的 `TFontInfo*` 会被后面的调用删掉。
  - 修复：给每次临时字体分配递增的 id 并在使用后移除；或者按「字体名+大小+样式」缓存复用。
  - 已修复（2026-12-23）：GDI（UIRender.cpp）和 D2D（D2dRenderDevice.cpp）的 HTML 临时字体都改用 `EnsureFont`：同样式复用同一编号，新样式分配不冲突的新编号，并按编号取字体信息。

### 弹窗 / 浏览器

- [x] **H09 WebView2 异步回调使用裸 `this`**（较可能，JimuCode 重点）
  - 位置：`WebView2Engine.cpp:310`（环境创建）、`:338`（控制器创建）、`:441`（网站图标）、`:679`（ExecuteScript）、`:921`
  - 现象：创建尚未完成或脚本结果还没回来时，如果控件已经销毁，回调会访问已释放的对象。
  - 修复：引擎持有一个 `std::shared_ptr<bool> alive`（或代际计数），lambda 捕获 `weak_ptr`，回调开头检查；析构时置为失效。
  - 已修复（2026-12-23）：完成回调改为捕获“引擎指针 + 代号”，`Create` 登记新代号，`Destroy` 注销，回调开头先校验；引擎已销毁时，迟到的控制器会被直接 `Close`。头文件未改。

- [x] **H10 主题选择器、图标选择器弹窗的 `m_pOwner` 会悬空**（已核实）
  - 位置：`Control/UIThemeSwitcher.cpp:1049-1059`、`Control/UIconPicker.cpp:547-557`
  - 现象：`s_pActive` 弹窗只保存了裸的 owner 指针，owner 析构时没有解除绑定。弹窗打开期间删掉控件或关掉主窗口就会崩溃。
  - 修复：owner 析构时如果 `s_pActive->m_pOwner == this`，就把指针置空并关闭弹窗（参考 Combo/LookupEdit 已修复的做法）。
  - 已修复（2026-12-23）：两个 owner 控件新增析构，调用弹窗的 `DetachOwner`：主题选择窗只解绑（仍可切主题），图标选择窗解绑并关闭。

- [x] **H11 菜单 `lstrcpy` 写越界**
  - 位置：`Control/UIMenu.cpp:268`、`:1219-1221`、`:1719`
  - 现象：名称、userdata 或文字过长时，写出定长缓冲区。
  - 修复：改用 `_tcsncpy_s` 或 `lstrcpyn` 并按 `_countof` 截断；或者改成 `CDuiString` 字段。
  - 已修复（2026-12-23）：5 处 `lstrcpy` 改为 `lstrcpyn(..., _countof(dest))`，超长时截断。

- [x] **H12 IE 宿主的 `QueryService` 返回错误的 this**
  - 位置：`WebBrowserIeEngine.cpp:598-613`
  - 现象：返回的接口指针类型不对，另外两个安全相关的接口不填写输出参数，可能崩溃。
  - 修复：按 IID 用 `static_cast` 到对应接口再 `AddRef`；不支持的接口把 `*ppv = NULL` 并返回 `E_NOINTERFACE`。
  - 已修复（2026-12-23）：`CWebBrowserIeHost` 改为真正继承 `IDownloadManager`（原先并未继承，返回的接口指针虚表是错的）；`QueryService`/`QueryInterface` 按接口 `static_cast` 并 `AddRef`。安全管理器：`ProcessUrlAction` 显式写入 `URLPOLICY_ALLOW`（保持原来全部放行的行为），其余方法返回 `INET_E_DEFAULT_ACTION`，并把输出参数置空。

### 控件

- [x] **H13 `CListExUI` 注册通知后没有注销**（已核实）
  - 位置：`Control/UIListEx.cpp:39` `AddNotifier(this)`
  - 修复：在析构或 `SetManager(NULL)` 时调用 `RemoveNotifier(this)`。
  - 已修复（2026-12-23）：新增析构函数注销通知；重写 `SetManager`，控件换到别的窗口时注册跟着迁移；`InitListCtrl` 加空指针检查。

- [x] **H14 TreeView 的删除和插入有缺陷**（已核实）
  - 位置：`Control/UITreeView.cpp:995`（`Remove` 没有从父节点的 `mTreeNodes` 摘除）、`:933`（`AddAt` 插入第一个子节点后就返回）、`:1007`（`RemoveAt` 没有判空）
  - 修复：在 Remove 中调用 `pParent->RemoveChildNode(node)`；AddAt 递归插入全部子节点；RemoveAt 加空指针检查。
  - 已修复（2026-12-23）：`Remove` 遇到非顶层节点时交给父节点 `RemoveAt` 摘除；`AddAt` 依次插入全部子节点，返回整棵子树之后的下标；`RemoveAt` 加空指针和类型检查。

- [x] **H15 Carousel 等控件缓存的子控件指针会悬空**（已核实 Carousel）
  - 位置：`Control/UICarousel.h`（没有重写 Remove/RemoveAll，`m_pControlBar`/`m_pPageLabel` 会悬空）；Accordion、ToolCard、TitleBar、Empty 同类
  - 修复：重写 `Remove/RemoveAt/RemoveAll`，删除时把缓存指针置空，使用前判空。
  - 已修复（2026-12-23）：`CContainerUI` 新增虚函数 `OnDescendantRemoving`，`Remove/RemoveAt/RemoveAll` 删除前沿父链逐级通知（容器自身析构不通知）；新增静态 `IsSelfOrDescendant`，从被删子树往下搜（挂到窗口前及摘下后父指针不可靠）。Carousel、CarouselItem、AccordionItem、ToolCard、TitleBar、Empty 重写该函数置空缓存指针，使用处原本已判空。ToolCard 的 `AdoptHeaderSlot/AdoptBodySlot` 与 Empty 的 `EnsureBuilt` 改用局部变量持有旧控件；Empty 重建时只把用户子控件放回操作区（原来会把旧图标、描述、操作区一起塞进去）。**`CContainerUI` 虚表变化，所有派生类和链接本库的工程须全量重编。**
  - 同时修复（测试中发现）：`CEmptyUI::DoPaint` 每帧调 `SetColor` 同步描述色，`SetColor` 无条件 `Invalidate`，窗口无限重绘、CPU 占满；改为颜色变化时才设。

- [x] **H16 Spin 输入大数时进程终止**（已核实，JimuCode 用到 Spin）
  - 位置：`Control/UISpin.cpp:94`
  - 现象：`_stprintf_s` 写入 `buf[64]`，取值范围却是 ±1e100，输入约 70 位的数或 `1e80` 就会触发安全检查，直接终止进程。
  - 修复：加大缓冲区（例如 512）；或者把取值范围限制在 ±1e15 并对输入值 clamp。
  - 已修复（2026-12-23）：`FormatValue` 缓冲区加大到 512（`%.8f` 格式化 DBL_MAX 约 320 字符）；`RoundToPrecision` 对绝对值 ≥1e15 的值不再乘 10^n（会溢出成 inf）；`ClampValue` 遇到 NaN 保持原值。取值范围不变。

- [x] **H17 Slider 在 max == min 时除零**（已核实）
  - 位置：`Control/UISlider.cpp:61/67`
  - 修复：除数为 0 时直接返回起点；`SetMinValue/SetMaxValue` 里保证 max > min。
  - 已修复（2026-12-23）：`GetThumbRect` 在 max <= min 时滑块停在起点。没有在 `SetMinValue/SetMaxValue` 里强制 max > min：XML 按属性顺序逐个设置，强制纠正会让结果依赖属性顺序；Progress 绘制本身已有兜底；鼠标路径的除数是控件长度减滑块长度，为 0 时前两个分支已覆盖全部坐标，走不到除法。

- [x] **H18 SidePanel 和动画的通知回调重入**（较可能）
  - 位置：`Control/UISidePanel.cpp:797`、`Core/UIAnimation.cpp:163-199`
  - 现象：`OnAnimationStop` 同步发出通知，业务代码在回调里 Show/Hide 会删掉动画数据，返回后继续使用 `pData` 就是 use-after-free。
  - 修复：先把状态保存到局部变量、移除动画，再发通知；或者改用 `PostMessage` 异步通知。
  - 已修复（2026-12-23）：实际位置是 `Control/UIAnimation.cpp` 的 `CUIAnimation::OnAnimationElapse`。改为先记下帧号、推进帧（非循环动画到最后一帧时先移除并释放动画数据），再依次调用 Start / Step / Stop 回调；回调之间若动画已被停止或替换就不再继续，最后一个回调之后不再访问成员。行为变化：非循环动画的 `OnAnimationStop` 里 `IsAnimationRunning` 已为 false，可以直接重新 `StartAnimation` 同一 ID。库内 FadeButton、AnimationTabLayout、SidePanel 的回调已核对不受影响。

- [x] **H19 阴影参数设置失效，图片阴影泄漏 GDI 资源**
  - 位置：`Utils/UIShadow.cpp:667-766`（9 个 setter 用 `GetParent(m_hWnd)` 取父窗口，得到的是 NULL）；`:346-364`（图片加载失败时位图和设备上下文没有释放）
  - 现象：前者修改参数后不刷新；后者窗口每移动或缩放一次就泄漏一份，最终 GDI 资源耗尽，整个程序画不出东西。
  - 修复：改用已保存的父窗口句柄；失败分支里调用 `DeleteObject/DeleteDC`。
  - 已修复（2026-12-23）：新增 `GetParentWnd()`（取 `m_pManager->GetPaintWindow()`），9 处 `GetParent(m_hWnd)` 全部替换，构造时 `m_pManager` 置空。`Update`：父窗口为空或尺寸 <= 0 时直接返回；`CreateDIBSection` / `CreateCompatibleDC` 失败时释放已创建的资源后返回（原来会对空 `pvBits` 清零）；图片取不到时画透明并照常更新、释放资源，不再提前 return。

- [x] **H20 分层窗口遮罩在 resize 后越界读取**（较可能）
  - 修复：尺寸变化时重建遮罩缓冲区，读取前检查尺寸。
  - 已修复（2026-12-23）：位置是 `Core/UIManager.cpp` WM_PAINT 分层分支：`m_pBackgroundSurface`（`layered-image` 遮罩）只在首次创建或 `m_bLayeredChanged` 时按客户区尺寸 `Ensure`，窗口放大后 `ApplyLayeredMask` 按新宽度读旧遮罩。现在尺寸不一致也重建，`Ensure` 失败时不再对空指针清零；GDI（`GdiRenderContext.cpp`）与 D2D（`D2dRenderDevice.cpp`）的 `ApplyLayeredMask` 在遮罩与内容尺寸不一致时直接跳过，GDI 版另把读写范围钳到位图内。

- [x] **H21 资源表 Reset 后指针悬空**（已核实）
  - 位置：`Core/UIResourceManager.cpp:251` `ResetTextMap`，`:129` `ResetResourceMap`
  - 现象：只 delete 了值，map 里的项没有移除，再次查找或切换语言时会访问已释放的内存。
  - 修复：delete 后调用 `RemoveAll()`。
  - 已修复（2026-12-23）：`ResetResourceMap` 清空图片、XML、文本三张表，`ResetTextMap` 清空文本表。

---

## 二、功能异常

- [x] **F01 DateTime 永远不发 `VALUECHANGED`**（已核实）
  - 位置：`Control/UIDateTime.cpp:1116/1123`
  - 现象：`OnLiveTimeChanged` 先改了 `m_sysTime`，`OnPicked` 再比较新旧值时两者已经相同。
  - 修复：保留弹出前的原值，用它来比较。
  - 已修复（2026-12-23）：新增 `m_stNotified`（业务最后得知的值，`SetTime` 和发通知时更新，实时预览不改），`OnPicked` 与它比较。弹层的实时预览改值是保留的（关闭不回滚），所以 Esc 或点外面关闭时也在 `OnFinalMessage` 里补发一次；控件析构时先清 `m_pWindow`，析构路径不发通知。

- [x] **F02 `h-scrollbar-style` 设置成了纵向滚动条**（已核实）
  - 位置：`Core/UIContainer.cpp:842`
  - 修复：改为 `EnableScrollBar(GetVerticalScrollBar()!=NULL, TRUE)`，并改为设置横向滚动条的样式。
  - 已修复（2026-12-23）：按上述修改（样式本来就设到横向滚动条上，只是没创建出来）。`v-/h-scrollbar-style` 取样式时 `m_pManager` 判空。

- [x] **F03 `SuspendLayout` 期间添加的子控件一直不显示**（已核实）
  - 位置：`Core/UIContainer.cpp:97/110`
  - 修复：`ResumeLayout` 时对子控件重新调用 `SetInternVisible(IsVisible())`；或者 Add 时不受锁影响。
  - 已修复（2026-12-23）：`Add/AddAt` 只在容器不可见时才 `SetInternVisible(false)`，布局锁只影响是否 `NeedUpdate`。

- [x] **F04 `SetItemIndex` 下标越界时控件丢失**（已核实）
  - 位置：`Core/UIContainer.cpp:70-78`
  - 修复：先检查下标再移除；越界时返回 false，保持原样。
  - 已修复（2026-12-23）：按上述修改，有效范围 `[0, GetCount()-1]`。

- [x] **F05 `GetFontInfo` 找不到时返回错误的字体**（已核实）
  - 位置：`Core/UIManager.cpp:4357`
  - 现象：循环结束后 `pFontInfo` 仍指向最后一项，不会再去共享字体表查找。
  - 修复：未命中时把它置为 NULL。
  - 已修复（2026-12-23）：`GetFontInfo(HFONT)` 只在命中时赋值，自定义表、共享表都没有时返回默认字体。同文件其它按 HFONT 查找的函数命中即 return，没有这个问题。

- [x] **F06 图片 `align=bottom` 计算错误**（已核实）
  - 位置：`Core/UIRender.cpp:316` `rcDest.bottom = rcDest.top + rcDest.top`
  - 修复：改为 `rcDest.top + 图片高度`。
  - 已修复（2026-12-23）：按上述修改。没有自动测试。

- [x] **F07 GDI 的 HTML 文本把斜体画成删除线**（已核实）
  - 位置：`Core/UIRender.cpp:1914-1915`，`CreateFont` 的 italic 和 strikeout 参数位置互换了
  - 修复：交换这两个参数。
  - 已修复（2026-12-23）：修 H08 时一起修正（参数顺序改为 bold, underline, italic=true, strikeout）。

- [x] **F08 D2D 的 HTML 文本把链接地址转成小写**
  - 位置：`Core/D2dRenderDevice.cpp:1310`
  - 修复：只对标签名做小写比较，不修改参数内容。
  - 已修复（2026-12-23）：标签名仍按小写比较，参数从原文副本 `sTagArgs` 取。除链接地址外，`<i 图片名>` 的图片名（资源表键区分大小写）、`<f 字体名>` 也受影响，一并改。没有自动测试：测试窗口里 HTML 文本取不到链接（与 P02 同一现象）。

- [x] **F09 Edit/HotKey 的 `SetInternVisible` 没有调用基类**（JimuCode）
  - 位置：`Control/UIEdit.cpp:1334`、`Control/UIHotKey.cpp:456`
  - 现象：切换 Tab 页后，原生输入窗口可能残留或仍能拿到焦点。
  - 修复：先调用 `CLabelUI::SetInternVisible(bVisible)`，再处理原生窗口。
  - 已修复（2026-12-23）：按上述修改。原来 `m_bInternVisible` 从不更新，隐藏后 `IsVisible()` 仍为 true，后面关原生窗口的判断永远不成立。其它重写 `SetInternVisible` 的控件都已调用基类。

- [x] **F10 `COptionUI::SetManager` 跳过了按钮那一层**（已核实）
  - 位置：`Control/UIOption.cpp:31`（应调用 `CButtonUI::SetManager`，见 `UIButton.cpp:165`）
  - 现象：按钮图标、加载圈的管理器没有同步。
  - 修复：改为调用 `CButtonUI::SetManager`。
  - 已修复（2026-12-23）：按上述修改。CheckBox 继承自 Option，一并生效。全库检查其它 `SetManager` 没有再跳层的。

- [x] **F11 CList 多选时，插入或删除条目后选中下标错位**
  - 修复：Add/Remove 时同步调整 `m_aSelItems` 中大于等于插入点的下标。
  - 已修复（2026-12-23）：原来 `AddAt` 只调整当前项那一个下标；`Remove/RemoveAt` 只在删除点在当前项之前时才平移，删掉“选中但不是当前项”的条目时下标残留。现在 `AddAt` 走 `ShiftIndicesOnInsert`，`Remove/RemoveAt` 共用 `OnItemRemovedAt`，统一调整 `m_aSelItems`、`m_iCurSel`、`m_iFirstSel`（Shift 多选起点）、`m_iExpandedItem`。行为变化：多选时删掉当前项，如果还有其它选中项，当前项改为最近选中的那一项并发 `itemselect`，不再清空其它选中项；单选时与原来一样选相邻项。

- [x] **F12 `CListUI::Remove(header)` 后 `m_pHeader` 悬空**
  - 修复：删除的是表头时把 `m_pHeader` 置空。
  - 已修复（2026-12-23）：`m_pHeader` 有 27 处直接解引用，置空会到处崩，改为删除当前表头时换上一个空表头（与构造时状态相同）。另一个后果是空态时表头登记在 PostPaint 里，删除后管理器每次绘制都访问已释放的表头。`CPaintManagerUI::ReapObjects` 现在统一把被删控件从 PostPaint 表摘除，所有登记了 PostPaint 的控件都受益。

- [x] **F13 IPAddressEx 按删除键无效**
  - 位置：`Control/UIIPAddressEx.cpp:164`，Delete/Backspace 处理因编码损坏被并入了注释行
  - 修复：用 UTF-8 恢复换行和代码。
  - 已修复（2026-12-23）：损坏段是 UTF-16 错位一个字节，按字节交换解码还原出原代码（Delete/Backspace 清零当前段）；两行中文注释已无法还原，按代码含义重写。该文件在 svn 中被标成 `svn:mime-type=application/octet-stream`（导致 diff 显示为二进制），已删除该属性。全库扫描没有其它同类损坏。

- [x] **F14 RichEdit `GetText` 用了未初始化的 `lResult`**
  - 位置：`Control/UIRichEdit.cpp:1585-1621`
  - 修复：初始化为 0，并检查调用是否成功。
  - 已修复（2026-12-23）：文件里几十处 `LRESULT lResult;` 都不初始化就交给 `TxSendMessage`，文本服务未创建（未挂窗口）时拿到的是栈上垃圾值；`GetText` 再用它 `new`，可能申请超大内存。现在 `TxSendMessage` 入口先把结果置 0；`GetText` 无文本服务时返回 `SetText` 保存的 `m_sText`，长度为负按 0；`GetTxDropTarget` 对 `m_pTwh` 判空。

- [x] **F15 Combo `SortItems` 后当前选中项过期**
  - 修复：排序后按指针重新定位 `m_iCurSel`。
  - 已修复（2026-12-23）：两个 `SortItems` 重载排序前记下选中控件，排序后按指针重新定位 `m_iCurSel`，选中状态保留，不发 `itemselect`。原来会清掉所有条目的选中标记却保留旧下标，闭合时显示的是排到该位置的另一项。

- [x] **F16 LookupEdit 忽略了 `Activate()` 的返回值**
  - 位置：`Control/UILookupEdit.cpp:931-935`
  - 修复：返回 false 时不再弹出下拉框。
  - 已修复（2026-12-23）：`Activate()` 内部跑模态循环，返回 false 可能是宿主窗口已在弹层期间销毁，原代码返回后仍写 `m_uButtonState`。现在返回 false 就直接退出。另外鼠标抬起已被模态循环消费，返回后不再置“按下 + 捕获”态（原来会让控件一直显示按下，直到下次抬起）。没有自动测试。

- [x] **F17 Modal `CloseModal` 先回调结果，再恢复 owner**
  - 现象：在回调里打开第二个模态框时，第二个会失去模态。
  - 修复：先 `EnableWindow(owner, TRUE)` 并恢复焦点，再触发结果回调。
  - 已修复（2026-12-23）：`CloseModal` 改为先撤遮罩、启用 owner、隐藏并投递 WM_CLOSE，最后才 `FireResult`。测试 `modal_callback_reopen`。

- [x] **F18 Button 加载圈不转**（较可能）
  - 现象：`IsControlAlive` 用 FindControl 判断，控件不在命中路径上时被当作已删除。
  - 修复：改用存活登记表或代际校验。
  - 已修复（2026-12-23）：`CPaintManagerUI` 新增存活登记表（`AddAliveControl` / `RemoveAliveControl` / `IsAliveControlRegistered`），`IsControlAlive` 先查表再搜控件树；控件析构（`ReapObjects`）时自动注销。`CLoadingUI` 启动队列定时器时登记、停止时注销；换管理器时从旧管理器注销，挂上新管理器后如仍在转则重启定时器。`CPaintManagerUI` 新增成员，须全量重编。测试 `button_loading_alive`。

- [x] **F19 其它控件**
  - SvgBox `LoadFromMemory` 加载后不显示。（已修复 2026-12-23：`EnsureCache` 的“无数据”判断漏了 `m_vBitmapData`，内存位图一律当成空。测试 `svgbox_memory_bitmap`）
  - PageControl 使用写死的单选组名，同一窗口里的多个实例会互相干扰。（已修复 2026-12-23：组名改为 `PAGE_OPT_<this 指针>`。测试 `pagecontrol_group`）
  - TabLayout `MoveItem` 强制把 AutoDestroy 设为 true。（已修复 2026-12-23：移动前保存、移动后恢复调用方的设置。测试 `tablayout_moveitem_autodestroy`）
  - AnimationTabLayout 的 `m_pCurrentControl` 会悬空。（已修复 2026-12-23：重写 `OnDescendantRemoving` 置空，`OnAnimationStep` 判空；原来切换动画第一帧之前删掉目标页会访问已释放的内存）
  - TabBar `RemoveTab` 使用了过期的下标。（已修复 2026-12-23：`TABCLOSING` 通知返回后重新查下标，页签已不在就退出；先按指针查表再解引用。批量删除改为先收集指针再逐个删，原来回调删掉页签后循环会从 `m_tabs` 读到已释放的指针）
  - Flash `Invoke` 在第 67 行提前返回，导致事件全部失效。（已修复 2026-12-23：去掉提前返回，`pDispParams` 为空才退出；进度 / 状态事件先检查参数个数，再用 `VariantChangeType` 转成整数。没有自动测试）
  - Loading 把用户属性直接当作格式串使用，属于格式串注入。（已修复 2026-12-23：`BuildWaitBodyText` 手工替换，只认 `%d`（秒数）和 `%%`，其余 `%` 原样输出。测试 `loading_wait_format`）

- [x] **F20 DragDrop**
  - `CopyMedium` 写到了源对象而不是目标对象。
  - `Drop` 总是返回 `DROPEFFECT_NONE`。
  - 已修复（2026-12-23）：`CopyMedium` 的 `TYMED_FILE` 用 `CoTaskMemAlloc` 给目标复制一份文件名；`Drop` 在 `OnDrop` 成功时保留效果，否则才置 `DROPEFFECT_NONE`。测试 `dataobject_file_medium`（`Drop` 没有自动测试）。

- [x] **F21 `CEventSource` 遍历时，处理函数修改了列表**
  - 修复：遍历前先拷贝一份，或者用延迟删除标记。
  - 已修复（2026-12-23）：`Utils/UIDelegate.cpp`。分发期间 `-=` / `Clear()` 只把槽位置空，委托对象等最外层分发结束后再释放；本轮只调用分发开始时已有的委托，回调里新加的下次才调用；回调里析构了宿主（比如删掉了控件）时，靠栈上的标志检测到后立即返回，不再访问成员。`CEventSource` 新增成员，`CControlUI` 布局随之变化，链接本库的工程须全量重编。

- [x] **F22 渲染层**（较可能）
  - DComp 模式下 `CopyCompToGdi` 必定失败，影响圆角和半透明窗口。
  - 没有处理 D3D 设备丢失，显卡驱动重置后窗口空白。
  - 已修复（2026-12-23）：
    - `CopyCompToGdi` 改为在合成上下文上建 `CPU_READ | CANNOT_DRAW` 位图，`CopyFromBitmap` 后 `Map` 读回，逐行拷进 DIB。原来跨资源域取像素必失败。
    - `PresentLayeredDComp` 的回退路径同样跨资源域（拿 BitmapRT 的位图画到合成上下文），改为用 GDI 像素在合成上下文上重建位图。
    - 设备丢失：`EndDraw` / `Present` 返回 `D2DERR_RECREATE_TARGET` 或 `DXGI_ERROR_DEVICE_REMOVED` 等时，表面调用 `OnBackendLost`，销毁合成链和各渲染目标并重绘；`D3D` 设备确实已移除时 `ShutdownGpu`，下次 `EnsureGpu` 重建并递增代号，合成链按代号判断是否要重建。`FlushToGdi` 也处理了 `D2DERR_RECREATE_TARGET`。
    - `CD2dRenderSurface`、`CD2dRenderDevice` 新增成员，须全量重编。没有自动测试（无法模拟驱动重置），需在真机上用 DComp 模式的圆角 / 半透明窗口验证。

- [x] **F23 其它杂项**
  - WM_MBUTTONUP 之后没有清空 `m_pEventClick`。（已修复 2026-12-23。测试 `mbuttonup_clears_click`）
  - `TranslateMessage` 对子 DuiLib 窗口重复处理消息。（已修复 2026-12-23：先判断消息窗口是否为该管理器的窗口或其后代，每个管理器只处理一次。没有自动测试）
  - 托盘图标自动创建失败后不再重试。（已修复 2026-12-23：未创建成功时，收到 `TaskbarCreated` 或窗口隐藏时再调用 `EnsureAutoTray`。没有自动测试）
  - `Shadow::Create` 调用两次会递归。（已修复 2026-12-23：阴影窗仍存在、父窗口已在阴影表里时直接返回；`CreateWindowEx` 失败时撤销登记。测试 `shadow_double_create`）

- [x] **F24 可编辑 RichEdit 空闲时不停重绘**（已核实，JimuCode）
  - 位置：`Control/UIRichEdit.cpp` `CTxtWinHost::SetColor`；调用处 `CRichEditUI::DoPaint`
  - 现象：`DoPaint` 每次绘制都调用 `SetColor`，而 `SetColor` 无条件发 `OnTxPropertyBitsChange(TXTBIT_CHARFORMATCHANGE)`，文本引擎随即回调 `TxInvalidateRect` / `TxViewChange` 把控件重新标脏，绘制结束又产生下一次 `WM_PAINT`。界面上只要有一个可见的可编辑 RichEdit，主线程就会持续重绘（JimuCode 空闲时约 170 次/秒，占满一个核）。只读 RichEdit 不调 `SetColor`，不受影响。
  - 已修复（2026-12-24）：`SetColor` 计算出的颜色与当前 `cf.crTextColor` 相同时直接返回，不再发格式变更通知。测试 `richedit_paint_no_reinvalidate`（改前强制绘制后窗口仍有脏区，三次检查全部失败）。

---

## 三、资源泄漏

- [x] **L01** 控件用内存设置的背景图（image key）在控件删除后不会移除。
  - 已修复（2026-12-23）：`CControlUI` 新增 `m_bMemBkImage`，三个“从内存 / SVG 设背景”的接口置位，析构时移除 `_dui_ctrl_bg_<指针>` 图片。须全量重编。
- [x] **L02** `GdiplusLoadImage` 泄漏 IStream，局部变量 x/y 未初始化。
  - 已修复（2026-12-23）：x/y/n 初始化为 0；`GlobalAlloc`、建流失败判空；状态不对的 Image 删除；流用完一律 Release（GDI+ 自己持有引用）；失败时 `GlobalFree`。stb 解码失败时尺寸取 GDI+ 图片的。
- [x] **L03** IE 内核的 `m_pWebBrowser2` 泄漏，每次导航还泄漏两个 BSTR；Flash 和 IE 的 `ReleaseControl` 没有调用基类。
  - 已修复（2026-12-23）：IE `ReleaseControl` 管理器判空、有 cookie 才注销、释放 `_pHtmlWnd2` 和 `m_pWebBrowser2` 后调用基类；`NavigateUrl` 改用 `CComBSTR`；顺带修了 `GetHtmlWindow` 泄漏 `pDp` / 旧窗口指针、脚本错误处理里 VARIANT 未初始化和接口未释放。Flash `ReleaseControl` 加 cookie 判断并调用基类。没有自动测试。
- [x] **L04** `DPI.cpp` 里 OpenProcess 得到的句柄没有关闭；窗口图标 HICON 泄漏。
  - 已修复（2026-12-23）：改用 `GetCurrentProcess()` 伪句柄，两处都补了 `FreeLibrary`；`CWindowWnd` 记下 `SetIcon` 创建的大小图标，再次设置或窗口销毁（WM_NCDESTROY）时销毁。`CWindowWnd` 新增成员，须全量重编。
- [x] **L05** 菜单 `DestroyMenu` 用 `Resize(0)` 破坏了勾选信息表，之后每次点击都泄漏一个对象。
  - 已修复（2026-12-23）：改为逐项 `delete` 后 `RemoveAll()`；`SetMenuItemInfo` / `CMenuElementUI::SetItemInfo` 插入失败时删除新对象并返回 NULL。测试 `menu_destroy_reuse`。
- [x] **L06** DlgBuilder 在非容器控件下写子节点时，整棵子树泄漏；运行时 Create 之后又执行了 `SetManager(NULL)`。
  - 已修复（2026-12-23）：未知控件一律跳过（调试版输出 TRACE）；父控件不是容器时删除子控件并继续；控件已挂到活动的父控件上时，不再执行两次 `SetManager`。没有自动测试（Windows 版 ASan 不查泄漏）。
- [x] **L07** `CMarkup::LoadFromMem` 没有先 Release 旧数据。
  - 已修复（2026-12-23）：入口先 `Release()`。测试 `markup_reload_mem` 只验证重复加载结果正确，泄漏本身测不出。
- [x] **L08** ActiveX 的 `DoCreateControl` 和 `Move` 有空指针解引用。
  - 已修复（2026-12-23）：`DllGetClassObject` 和类工厂判空，拿不到 `IOleControl` 时退回 `CoCreateInstance`；`SetPos` / `Move` 检查 `m_pControl` 和 `m_pWindow`。没有自动测试。

---

## 四、XML 写错时的健壮性

- [x] **R01** 多处属性解析用 `_tcstol(pstr + 1)`，缺少逗号时会读过字符串结尾。
  - 已修复（2026-12-23）：`Utils.h` 新增 `DuiSkipSep`（已到结尾就停在结尾），替换了 13 个文件里 40 处 `pstr + 1`，以及 ComboBox 3 处、`UIControl.cpp` 3 处 `_tcstod`。测试 `attr_short_value`。
- [x] **R02** `<Include>` 包含自身、style 引用自身时无限递归，最终栈溢出。需要加深度上限。
  - 已修复（2026-12-23）：style / class 展开和 `<Include>` 各限 16 层，超过的部分忽略（`<Include>` 会输出 TRACE）；`<Include count>` 限制在 0~1000。测试 `style_self_reference`。
- [x] **R03** `line-size=0` 时除零。
  - 已修复（2026-12-23）：`SetLineSize` 最小为 1。测试 `scrollbar_linesize_zero`。
- [x] **R04** GifAnim 等控件的属性值没有校验范围。
  - 已修复（2026-12-23）：GifAnim 维度数为 0 时不加载；没有帧延迟属性或读取失败时按 100ms；帧下标超出延迟表时按 100ms；≤10ms 的延迟按 100ms（与浏览器一致）。Loading 的内外半径不小于 0、辐条数不超过 360；Carousel 的 `controls-gap`、`page-width`、`page-gap` 不小于 0。Skeleton 的 setter 本来就有范围校验。没有自动测试。
- [x] **R05** GDI 平铺图片时，图片尺寸为 0 会除零（`UIRender.cpp:656-713`、`:874-928`）。
  - 已修复（2026-12-23）：8 处平铺次数计算在“图片尺寸减去九宫格四角”不大于 0 时取 0，不画中间部分。没有自动测试。

---

## 五、待定（后续统一再看）

- [x] **P01 IE 内核 `ProcessUrlAction` 对所有 URL 一律放行**（不修改，需求如此）
  - 位置：`Control/WebBrowserIeEngine.h`（`CWebBrowserIeHost::ProcessUrlAction`）
  - 现状：修 H12 时保留了原有行为，只是把「返回 S_OK 却不写策略」改成显式写 `URLPOLICY_ALLOW`。内嵌 IE 打开的任何页面都不会受 IE 安全区域限制（脚本、ActiveX 等全部放行）。
  - 待定：如果内嵌 IE 可能打开不可信页面，应改为只对指定站点（如本地资源、白名单域名）放行，其余返回 `INET_E_DEFAULT_ACTION` 交给 IE 默认策略。需要先确认业务里 IE 内核的实际用途。
  - 结论（2026-12-24）：不修改，需求如此。全部放行是有意保留的行为，IE 引擎只用于加载可信页面；JimuCode 默认用 WebView2，不走 IE 引擎。已在 `WebBrowserIeEngine.h` 的 `ProcessUrlAction` 处和 `docs/controls/WebBrowser.md`（“IE 引擎安全策略”）注明。以后如需用 IE 引擎打开不可信页面，再按上面的白名单方案改。

- [x] **P02 测试窗口里 HTML 标签不走 `DrawHtmlText`（原因未查）**
  - 现象：ASan 测试中，在测试窗口放一个 `show-html` 的 `CLabelUI`，先 `EnableGdiRenderDevice()` 再 `RedrawWindow(RDW_INVALIDATE | RDW_UPDATENOW)`。绘制后管理器里没有生成任何 HTML 临时字体，说明 `<b>/<i>` 根本没被解析，`CRenderEngine::DrawHtmlText` 没有执行到。H08 的用例最后改成用内存 DC 直接调用 `DrawHtmlText` 才复现问题。
  - 可能原因（未验证）：运行时切换渲染设备对已创建的窗口不生效；或测试窗口（`WS_POPUP`、非前台）在该时机没有真正走控件绘制；也可能是标签绘制路径另有条件。
  - 待查：确认 `EnableGdiRenderDevice()` 之后新建窗口的实际渲染设备，以及标签 `PaintText` 是否被调用。如果是库的问题（如运行时切换设备不生效），需要另立条目修复。
  - 已查明并修复（2026-12-24）：是库的问题。`EnableGdiRenderDevice()` 只是 `SetRenderDevice(NULL)`，而 `GetRenderDevice()` 第一次被调用时见到 NULL 会自动启用 D2D。进程启动时（还没调用过 `GetRenderDevice`）调 `EnableGdiRenderDevice()` 因此完全无效，之后照样用 D2D；D2D 的 HTML 文本走 DirectWrite，不经过 GDI 的 `DrawHtmlText`，也就不生成 GDI 临时字体。标签本身绘制正常。
    - 修复：`Core/GdiRenderContext.cpp` 记录“调用方是否显式选过设备”，`SetRenderDevice`（含传 NULL）之后不再自动启用 D2D。没调用过时行为不变（首次自动尝试 D2D）。
    - `IRenderDevice.h` / `D2dRenderDevice.h` 注明：设备须在创建任何窗口之前选定，已有窗口的表面、字体、图片由原设备创建，运行中切换不会重建。
    - 测试 `gdi_device_at_startup`（改前设备仍是 D2D、标签用 D2D 上下文绘制，三项检查都失败）。
## 已排除的误报

- 「OptionGroup 延迟删除后留下悬空指针」：复核后不成立，不需要处理。
