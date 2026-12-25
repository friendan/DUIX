// 具体控件：菜单、主题 / 图标选择器、ListEx、TreeView、复合控件缓存指针、Spin / Slider、动画回调、
// List / Combo 下标、AnimationTabLayout、TabBar、CEventSource 重入、DateTime 通知、容器增删、
// Edit / Option / IPAddressEx / RichEdit
#include "TestHarness.h"

namespace
{
	// 构造一个名为 btn_ok 的点击通知，直接送给窗口的 Notify
	void ClickOk(WindowImplBase* p)
	{
		CButtonUI ok;
		ok.SetName(_T("btn_ok"));
		TNotifyUI m;
		m.sType = DUI_MSGTYPE_CLICK;
		m.pSender = &ok;
		p->Notify(m);
	}

	CTreeNodeUI* Node(LPCTSTR s)
	{
		CTreeNodeUI* n = new CTreeNodeUI;
		n->SetItemText(s);
		return n;
	}
}

// H11：菜单项名超长时截断，不能写越界
DUI_TEST(menu_longname)
{
	CStdStringPtrMap infos;
	CMenuWnd::GetGlobalContextMenuObserver().SetMenuCheckInfo(&infos);
	CDuiString s = Repeat(_T('m'), 400);
	MenuItemInfo* p = CMenuWnd::SetMenuItemInfo(s.GetData(), true);
	CHECK(p != NULL && _tcslen(p->szName) == 255);
	for( int i = 0; i < infos.GetSize(); i++ )
		if( LPCTSTR k = infos.GetAt(i) ) delete (MenuItemInfo*)infos.Find(k);
	CMenuWnd::GetGlobalContextMenuObserver().SetMenuCheckInfo(NULL);
}

// H10：主题选择窗打开期间删除 ThemeSwitcher，再点“确定”
DUI_TEST(themepicker_owner)
{
	CTestWnd* w = NewWnd();
	CThemeSwitcherUI* ts = new CThemeSwitcherUI; ts->SetFixedHeight(30); w->Root()->Add(ts); Pump(60);
	ts->OpenPicker(); Pump(200);
	HWND h = FindPopup(_T("ThemePickerWnd")); SETUP(h != NULL);
	CThemePickerWnd* p = WndFromHwnd<CThemePickerWnd>(h); SETUP(p != NULL);
	w->Root()->SetDelayedDestroy(false); w->Root()->Remove(ts); Pump(100);
	ClickOk(p); Pump(200);
	CHECK(FindPopup(_T("ThemePickerWnd")) == NULL);
	Finish(w);
}

// H10：图标选择窗打开期间删除 IconPicker：选择窗应随之关闭
DUI_TEST(iconpicker_owner)
{
	CTestWnd* w = NewWnd();
	CIconPickerUI* ip = new CIconPickerUI; ip->SetFixedHeight(30); w->Root()->Add(ip); Pump(60);
	ip->OpenPicker(); Pump(200);
	HWND h = FindPopup(_T("IconPickerWnd")); SETUP(h != NULL);
	CIconPickerWnd* p = WndFromHwnd<CIconPickerWnd>(h); SETUP(p != NULL);
	w->Root()->SetDelayedDestroy(false); w->Root()->Remove(ip); Pump(200);
	bool closed = FindPopup(_T("IconPickerWnd")) == NULL;
	CHECK(closed);
	if( !closed ) { ClickOk(p); Pump(200); }
	Finish(w);
}

// H13：ListEx 注册过通知后被删除，管理器再发通知
DUI_TEST(listex_notifier)
{
	CTestWnd* w = NewWnd();
	CListExUI* l = new CListExUI; l->SetFixedHeight(60); w->Root()->Add(l); Pump(60);
	l->InitListCtrl();
	w->Root()->SetDelayedDestroy(false); w->Root()->Remove(l);
	w->PM().SendNotify(w->PM().FindControl(_T("btn")), _T("ping"));
	Finish(w);
}

// H14：删除子节点后，父节点的子节点表里不能残留
DUI_TEST(tree_remove)
{
	CTestWnd* w = NewWnd();
	CTreeViewUI* tv = new CTreeViewUI; tv->SetFixedHeight(150); w->Root()->Add(tv); Pump(60);
	CTreeNodeUI* a = Node(_T("a")); tv->Add(a);
	CTreeNodeUI* b = Node(_T("b")); a->Add(b);
	CTreeNodeUI* c = Node(_T("c")); b->Add(c);
	SETUP(tv->GetCount() == 3 && a->GetCountChild() == 1);
	tv->Remove(b); Pump(100);
	CHECK(a->GetCountChild() == 0);
	CHECK(tv->GetCount() == 1);
	tv->Remove(a); Pump(100);
	CHECK(tv->GetCount() == 0);
	CHECK(!tv->RemoveAt(5));
	Finish(w);
}

// H14：AddAt 要插入整棵子树
DUI_TEST(tree_addat)
{
	CTestWnd* w = NewWnd();
	CTreeViewUI* tv = new CTreeViewUI; tv->SetFixedHeight(150); w->Root()->Add(tv); Pump(60);
	tv->Add(Node(_T("x")));
	CTreeNodeUI* p = Node(_T("p"));
	p->Add(Node(_T("c1"))); p->Add(Node(_T("c2"))); p->Add(Node(_T("c3")));
	SETUP(p->GetCountChild() == 3);
	long next = tv->AddAt(p, 0);
	CHECK(tv->GetCount() == 5);
	CHECK(next == 4);
	CHECK(tv->GetItemAt(0) == p);
	Finish(w);
}

// H15：复合控件 RemoveAll 删掉内部 chrome 后，缓存指针要置空，之后的调用不能访问已删除控件
DUI_TEST(carousel_removeall)
{
	CTestWnd* w = NewWnd();
	CCarouselUI* c = new CCarouselUI; c->SetFixedHeight(120); w->Root()->Add(c); Pump(60);
	c->Add(new CCarouselItemUI); c->Add(new CCarouselItemUI);
	SETUP(c->GetCount() == 3);
	c->SetDelayedDestroy(false);
	c->RemoveAll();
	c->ApplyThemeChrome(0x101010FF, 0xFFFFFFFF, 0x808080FF, 0xFFFFFFFF);
	c->Add(new CCarouselItemUI);
	CHECK(c->GetCount() == 2);
	Pump(60);
	Finish(w);
}

// H15：未挂到窗口前（Add 不设父指针）RemoveAll 也要能识别出缓存的子孙控件
DUI_TEST(carousel_detached)
{
	CCarouselUI* c = new CCarouselUI;
	c->RemoveAll();
	c->ApplyThemeChrome(0x101010FF, 0xFFFFFFFF, 0x808080FF, 0xFFFFFFFF);
	c->Add(new CCarouselItemUI);
	CHECK(c->GetCount() == 2);
	delete c;
}

DUI_TEST(accordion_removeall)
{
	CTestWnd* w = NewWnd();
	CAccordionUI* acc = new CAccordionUI;
	CAccordionItemUI* it = new CAccordionItemUI;
	acc->Add(it); w->Root()->Add(acc); Pump(60);
	it->SetTitle(_T("a"));
	it->SetDelayedDestroy(false);
	it->RemoveAll();
	it->SetTitle(_T("b"));
	it->SetActive(true, false);
	it->Add(new CLabelUI);
	CHECK(it->GetCount() == 2);
	Pump(60);
	Finish(w);
}

DUI_TEST(toolcard_removeall)
{
	CTestWnd* w = NewWnd();
	CToolCardUI* card = new CToolCardUI; w->Root()->Add(card); Pump(60);
	card->SetBodyText(_T("a"));
	card->SetDelayedDestroy(false);
	card->RemoveAll();
	card->SetBodyText(_T("b"));
	card->SetExpanded(false, false);
	card->SetTitle(_T("t"));
	CHECK(_tcscmp(card->GetBodyText(), _T("")) == 0);
	Pump(60);
	Finish(w);
}

// H15：替换 header / body 插槽时旧插槽要释放，body 里的文本标签随内容迁移
DUI_TEST(toolcard_adopt)
{
	CTestWnd* w = NewWnd();
	CToolCardUI* card = new CToolCardUI; w->Root()->Add(card); Pump(60);
	card->SetBodyText(_T("a"));
	CControlUI* oldBody = card->FindSubControl(_T("toolcard_body"));
	CControlUI* oldSlot = card->FindSubControl(_T("toolcard_header"));
	SETUP(oldBody != NULL && oldSlot != NULL);
	card->Add(new CToolCardBodyUI);
	CHECK_FREED(oldBody);
	CHECK(_tcscmp(card->GetBodyText(), _T("a")) == 0);
	card->Add(new CToolCardHeaderUI);
	CHECK_FREED(oldSlot);
	card->SetBodyText(_T("b"));
	Pump(60);
	Finish(w);
}

DUI_TEST(titlebar_removeall)
{
	CTestWnd* w = NewWnd();
	CTitleBarUI* t = new CTitleBarUI; w->Root()->Add(t); Pump(60);
	t->SetTitle(_T("a"));
	t->SetDelayedDestroy(false);
	t->RemoveAll();
	t->SetTitle(_T("b"));
	t->SyncSysButtonChrome();
	t->SetShowMax(false);
	CHECK(t->GetTitle().IsEmpty());
	Pump(60);
	Finish(w);
}

// H15：Empty 重建（SetImage）时只把用户子控件放进操作区；RemoveAll 后缓存指针置空
DUI_TEST(empty_rebuild)
{
	CTestWnd* w = NewWnd();
	CEmptyUI* e = new CEmptyUI;
	CButtonUI* b = new CButtonUI; b->SetName(_T("act")); e->Add(b);
	e->SetFixedHeight(200); w->Root()->Add(e);
	Pump(60);
	SETUP(e->GetCount() == 3);
	e->SetDelayedDestroy(false);
	e->SetImage(_T("__no_such_empty.png"));
	CHECK(e->GetCount() == 3);
	CContainerUI* extra = e->GetCount() == 3 ? static_cast<CContainerUI*>(e->GetItemAt(2)->GetInterface(DUI_CTR_CONTAINER)) : NULL;
	CHECK(extra != NULL && extra->GetCount() == 1 && extra->GetItemAt(0) == b);
	e->RemoveAll();
	e->SetDescription(_T("x"));
	e->SetShowImage(false);
	SIZE sz = { 32, 32 };
	e->SetImageSize(sz);
	Pump(60);
	Finish(w);
}

// Empty 每帧 DoPaint 都同步描述色：颜色不变时不能 Invalidate，否则窗口无限重绘
DUI_TEST(empty_no_repaint_loop)
{
	CTestWnd* w = NewWnd();
	CEmptyUI* e = new CEmptyUI; e->SetFixedHeight(200); w->Root()->Add(e);
	Pump(300);
	CHECK(!::GetUpdateRect(w->GetHWND(), NULL, FALSE));
	Finish(w);
}

// H16：Spin 格式化超大值不能溢出缓冲区
DUI_TEST(spin_bignum)
{
	CTestWnd* w = NewWnd();
	CSpinUI* s = new CSpinUI; w->Root()->Add(s); Pump(60);
	s->SetValue(1e100);
	CHECK(s->GetValue() == 1e100);
	CHECK(s->GetText().GetLength() > 100);
	s->SetMax(1.7e308);
	s->SetPrecision(8);
	s->SetValue(1.7e308);
	CHECK(s->GetText().GetLength() > 300);
	s->SetText(_T("nan"));
	CHECK(s->GetValue() == 1.7e308);
	Pump(60);
	Finish(w);
}

// H17：Slider max == min 时不能除零
DUI_TEST(slider_range0)
{
	CTestWnd* w = NewWnd();
	CSliderUI* sl = new CSliderUI; sl->SetFixedHeight(20); w->Root()->Add(sl);
	sl->SetMinValue(5); sl->SetMaxValue(5); sl->SetValue(5);
	Pump(100);
	RECT r = sl->GetThumbRect();
	CHECK(r.left == sl->GetPos().left);
	Finish(w);
}

// H18：关闭通知里重新打开 SidePanel（回调里 Stop/Start 动画）
DUI_TEST(sidepanel_reopen)
{
	CTestWnd* w = NewWnd();
	CSidePanelUI* sp = new CSidePanelUI; sp->SetDuration(100); w->Root()->Add(sp); Pump(60);
	bool reopened = false;
	w->onNotify = [&](TNotifyUI& m) {
		if( m.pSender == sp && m.sType == DUI_MSGTYPE_SIDEPANELCLOSE && !reopened ) {
			reopened = true;
			sp->Show(false);
		}
	};
	sp->Show(false); Pump(60);
	sp->Hide(true); Pump(600);
	CHECK(reopened);
	CHECK(sp->IsOpen());
	w->onNotify = nullptr;
	Finish(w);
}

namespace
{
	class CAnimProbe : public CControlUI, public CUIAnimation
	{
	public:
		int mode = 0;
		int stops = 0;
		CAnimProbe() { Attach(this); }
		~CAnimProbe() { StopAnimation(); }
		void OnAnimationStep(int /*nTotalFrame*/, int /*nCurFrame*/, int nAnimationID) override
		{
			if( mode == 1 ) StopAnimation(nAnimationID);
		}
		void OnAnimationStop(int nAnimationID) override
		{
			++stops;
			if( mode == 2 ) {
				StopAnimation(nAnimationID);
				StartAnimation(1000, 3, nAnimationID);
			}
		}
	};
}

// H18：OnAnimationStep 里停止动画
DUI_TEST(anim_step_stop)
{
	CAnimProbe* p = new CAnimProbe;
	p->mode = 1;
	SETUP(p->StartAnimation(1000, 3, 7));
	p->OnAnimationElapse(7);
	CHECK(!p->IsAnimationRunning(7));
	delete p;
}

// H18：OnAnimationStop 里重启同一动画
DUI_TEST(anim_stop_restart)
{
	CAnimProbe* p = new CAnimProbe;
	p->mode = 2;
	SETUP(p->StartAnimation(1000, 1, 7));
	p->OnAnimationElapse(7);
	p->OnAnimationElapse(7);
	CHECK(p->stops == 1);
	CHECK(p->IsAnimationRunning(7));
	CHECK(p->GetCurrentFrame(7) == 0);
	delete p;
}

namespace
{
	CListLabelElementUI* Row(LPCTSTR s)
	{
		CListLabelElementUI* p = new CListLabelElementUI;
		p->SetText(s);
		p->SetFixedHeight(20);
		return p;
	}

	// 选中项恰好是 a、b 两个控件（顺序不限）
	bool SelectedAre(CListUI* l, CControlUI* a, CControlUI* b)
	{
		if( l->GetSelectItemCount() != 2 ) return false;
		int i0 = l->GetNextSelItem(-1);
		int i1 = l->GetNextSelItem(i0);
		CControlUI* p0 = l->GetItemAt(i0);
		CControlUI* p1 = l->GetItemAt(i1);
		return (p0 == a && p1 == b) || (p0 == b && p1 == a);
	}
}

// F12：删除表头后 m_pHeader 换成新表头，PostPaint 里不能留着旧表头
DUI_TEST(list_header_remove)
{
	CTestWnd* w = NewWnd();
	CListUI* l = new CListUI; l->SetFixedHeight(120); w->Root()->Add(l);
	CListHeaderItemUI* hi = new CListHeaderItemUI; hi->SetText(_T("col")); hi->SetFixedWidth(80);
	l->Add(hi);
	l->SetEmptyControl(new CEmptyUI);
	Pump(100);
	CListHeaderUI* old = l->GetHeader();
	SETUP(w->PM().IsPostPaint(old));
	l->Remove(old);   // 表头挂在 List 外层，走延迟销毁（SetDelayedDestroy 只作用于列表体）
	CHECK(l->GetHeader() != NULL && l->GetHeader() != old);
	CHECK(!w->PM().IsPostPaint(old));
	l->Invalidate(); Pump(100);
	CHECK_FREED(old);
	l->Add(Row(_T("a"))); Pump(60);
	Finish(w);
}

// F11：多选时插入 / 删除条目，选中下标跟着条目走
DUI_TEST(list_multisel_shift)
{
	CTestWnd* w = NewWnd();
	CListUI* l = new CListUI; l->SetFixedHeight(200); w->Root()->Add(l);
	l->SetMultiSelect(true); l->SetDelayedDestroy(false);
	CControlUI* r[5];
	for( int i = 0; i < 5; i++ ) { r[i] = Row(_T("r")); l->Add(r[i]); }
	Pump(60);
	l->SelectMultiItem(1); l->SelectMultiItem(3);
	SETUP(SelectedAre(l, r[1], r[3]));
	l->RemoveAt(0);
	CHECK(SelectedAre(l, r[1], r[3]));
	l->AddAt(Row(_T("n")), 0);
	CHECK(SelectedAre(l, r[1], r[3]));
	l->Remove(r[1]);   // 删除选中但不是当前项的条目
	CHECK(l->GetSelectItemCount() == 1);
	CHECK(l->GetItemAt(l->GetCurSel()) == r[3]);
	Finish(w);
}

// F15：Combo 排序后选中项仍是原来那个控件
DUI_TEST(combo_sort_keepsel)
{
	CTestWnd* w = NewWnd();
	CComboUI* c = new CComboUI; c->SetFixedHeight(24); w->Root()->Add(c);
	CControlUI* pc = Row(_T("c"));
	c->Add(pc); c->Add(Row(_T("a"))); c->Add(Row(_T("b")));
	Pump(60);
	SETUP(c->SelectItem(0));
	c->SortItems();
	CHECK(c->GetCurSel() == 2 && c->GetItemAt(2) == pc);
	CHECK(c->GetText() == _T("c"));
	Finish(w);
}

// F19：AnimationTabLayout 切换动画第一帧之前删掉目标页
DUI_TEST(animtab_remove_current)
{
	CTestWnd* w = NewWnd();
	CAnimationTabLayoutUI* t = new CAnimationTabLayoutUI; t->SetFixedHeight(100); w->Root()->Add(t);
	t->Add(new CControlUI);
	CControlUI* p1 = new CControlUI; t->Add(p1);
	Pump(60);
	t->SelectItem(1);
	t->SetDelayedDestroy(false);
	t->Remove(p1);
	CHECK_FREED(p1);
	Pump(400);
	Finish(w);
}

// F19：TABCLOSING 处理函数里增删页签后，绑定的 TabLayout 要删对页；批量删除不能读过期指针
DUI_TEST(tabbar_closing_reentry)
{
	CTestWnd* w = NewWnd();
	CTabBarUI* bar = new CTabBarUI; bar->SetFixedHeight(30);
	bar->SetAttribute(_T("bind-tab-layout-name"), _T("tl"));
	bar->SetDelayedDestroy(false);
	w->Root()->Add(bar);
	CTabLayoutUI* tl = new CTabLayoutUI; tl->SetName(_T("tl")); tl->SetFixedHeight(60);
	tl->SetDelayedDestroy(false);
	w->Root()->Add(tl);
	CControlUI* pg[3];
	for( int i = 0; i < 3; i++ ) { pg[i] = new CControlUI; tl->Add(pg[i]); bar->AddTab(_T("t")); }
	Pump(60);
	SETUP(bar->GetTabCount() == 3 && tl->GetCount() == 3);

	CTabButtonUI* t0 = bar->GetTab(0);
	bool once = false;
	w->onNotify = [&](TNotifyUI& m) {
		if( m.pSender == bar && m.sType == DUI_MSGTYPE_TABCLOSING && !once ) {
			once = true;
			bar->RemoveTab(t0);
		}
	};
	bar->RemoveTab(2);
	CHECK(bar->GetTabCount() == 1);
	CHECK(tl->GetCount() == 1 && tl->GetItemAt(0) == pg[1]);

	for( int i = 0; i < 3; i++ ) { tl->Add(new CControlUI); bar->AddTab(_T("t")); }
	SETUP(bar->GetTabCount() == 4);
	once = false;
	w->onNotify = [&](TNotifyUI& m) {
		if( m.pSender == bar && m.sType == DUI_MSGTYPE_TABCLOSING && !once ) {
			once = true;
			while( bar->GetTabCount() > 0 ) bar->Remove(bar->GetTab(0));
		}
	};
	bar->RemoveUnlockedTabs();
	CHECK(bar->GetTabCount() == 0);
	w->onNotify = nullptr;
	Finish(w);
}

namespace
{
	int g_evA = 0, g_evB = 0, g_evC = 0;
	CEventSource* g_ev = NULL;
	bool EvB(void*) { ++g_evB; return true; }
	bool EvC(void*) { ++g_evC; return true; }
	bool EvA(void*)
	{
		++g_evA;
		*g_ev -= EvA;
		*g_ev -= EvB;
		*g_ev += EvC;
		return true;
	}

	struct EvHost { CEventSource ev; };
	EvHost* g_host = NULL;
	bool EvKill(void*) { delete g_host; g_host = NULL; return true; }
}

// F21：回调里增删委托、析构宿主
DUI_TEST(eventsource_reentry)
{
	CEventSource ev;
	g_ev = &ev;
	ev += EvA; ev += EvB;
	ev(NULL);
	CHECK(g_evA == 1 && g_evB == 0 && g_evC == 0);
	ev(NULL);
	CHECK(g_evA == 1 && g_evB == 0 && g_evC == 1);
	ev.Clear();
	CHECK(!ev);

	g_host = new EvHost;
	g_host->ev += EvKill;
	g_host->ev += EvB;
	g_host->ev(NULL);
	CHECK(g_host == NULL);
	CHECK(g_evB == 0);
}

namespace
{
	class CDtProbe : public CDateTimeUI
	{
	public:
		using CDateTimeUI::OnPicked;
		using CDateTimeUI::OnLiveTimeChanged;
	};

	class CIpProbe : public CIPAddressExUI
	{
	public:
		void Section(int n) { m_nActiveSection = n; }
	};

	class COptProbe : public COptionUI
	{
	public:
		CControlUI* Loading() const { return reinterpret_cast<CControlUI*>(m_pLoading); }
	};
}

// F01：弹层实时预览改值后确定 / 关闭，都要发 VALUECHANGED；程序 SetTime 不发
DUI_TEST(datetime_valuechanged)
{
	CTestWnd* w = NewWnd();
	CDtProbe* d = new CDtProbe; d->SetFixedHeight(24); w->Root()->Add(d); Pump(60);
	int n = 0;
	w->onNotify = [&](TNotifyUI& m) { if( m.pSender == d && m.sType == DUI_MSGTYPE_VALUECHANGED ) ++n; };

	SYSTEMTIME st = d->GetTime();
	st.wDay = (st.wDay == 1) ? 2 : 1;
	d->OnLiveTimeChanged(st);
	d->OnPicked(st, false);
	Pump(60);
	CHECK(n == 1);

	SYSTEMTIME st2 = st;
	st2.wMonth = (st.wMonth == 1) ? 2 : 1;
	st2.wDay = 1;
	d->SetTime(st2);
	d->ActivateDropDown(); Pump(150);
	SETUP(d->IsDropDownOpened());
	SYSTEMTIME st3 = d->GetTime();
	st3.wDay = 2;
	d->OnLiveTimeChanged(st3);
	d->CloseDropDown(); Pump(200);
	CHECK(!d->IsDropDownOpened());
	CHECK(n == 2);
	w->onNotify = nullptr;
	Finish(w);
}

// F02：h-scrollbar-style 只开横向滚动条
DUI_TEST(container_hscroll_style)
{
	CTestWnd* w = NewWnd();
	CVerticalLayoutUI* c = new CVerticalLayoutUI; c->SetFixedHeight(60); w->Root()->Add(c); Pump(30);
	c->SetAttribute(_T("h-scrollbar-style"), _T("showbutton1=\"false\""));
	CHECK(c->GetHorizontalScrollBar() != NULL);
	CHECK(c->GetVerticalScrollBar() == NULL);
	Finish(w);
}

// F03：SuspendLayout 期间添加的子控件在 ResumeLayout 后可见
DUI_TEST(container_suspend_add)
{
	CTestWnd* w = NewWnd();
	CVerticalLayoutUI* c = new CVerticalLayoutUI; c->SetFixedHeight(60); w->Root()->Add(c); Pump(30);
	c->SuspendLayout();
	CControlUI* k = new CControlUI; k->SetFixedHeight(10);
	c->Add(k);
	c->ResumeLayout();
	Pump(60);
	CHECK(k->IsVisible());
	Finish(w);
}

// F04：SetItemIndex 下标越界时返回 false，控件保持原样
DUI_TEST(container_setitemindex_oob)
{
	CVerticalLayoutUI c;
	CControlUI* a = new CControlUI;
	CControlUI* b = new CControlUI;
	c.Add(a); c.Add(b);
	CHECK(!c.SetItemIndex(a, 2));
	CHECK(c.GetCount() == 2 && c.GetItemIndex(a) == 0);
	CHECK(c.SetItemIndex(a, 1) && c.GetItemIndex(a) == 1);
}

// F09：Edit 随容器隐藏时自身也要算作不可见
DUI_TEST(edit_internvisible)
{
	CTestWnd* w = NewWnd();
	CVerticalLayoutUI* box = new CVerticalLayoutUI; box->SetFixedHeight(40); w->Root()->Add(box);
	CEditUI* e = new CEditUI; e->SetFixedHeight(24); box->Add(e);
	Pump(60);
	SETUP(e->IsVisible());
	box->SetVisible(false);
	CHECK(!e->IsVisible());
	box->SetVisible(true);
	CHECK(e->IsVisible());
	Finish(w);
}

// F10：Option 挂到窗口时，按钮层的加载圈也要拿到管理器
DUI_TEST(option_setmanager)
{
	CTestWnd* w = NewWnd();
	COptProbe* o = new COptProbe; o->SetFixedHeight(24);
	o->SetLoading(true);
	SETUP(o->Loading() != NULL);
	w->Root()->Add(o); Pump(60);
	CHECK(o->Loading()->GetManager() == &w->PM());
	o->SetLoading(false);
	Finish(w);
}

// F13：IPAddressEx 按 Delete 清空当前段
DUI_TEST(ipaddress_delete)
{
	CTestWnd* w = NewWnd();
	CIpProbe* ip = new CIpProbe; ip->SetFixedHeight(24); w->Root()->Add(ip); Pump(60);
	ip->SetIP(_T("1.2.3.4"));
	SETUP(ip->GetIP() == _T("1.2.3.4"));
	ip->Section(2);
	TEventUI ev = {};
	ev.Type = UIEVENT_KEYDOWN;
	ev.chKey = VK_DELETE;
	ev.pSender = ip;
	ip->DoEvent(ev);
	CHECK(ip->GetIP() == _T("1.0.3.4"));
	Finish(w);
}

// F14：RichEdit 未挂窗口（无文本服务）时 GetText 返回 SetText 的内容
DUI_TEST(richedit_gettext_detached)
{
	CRichEditUI* r = new CRichEditUI;
	r->SetText(_T("abc"));
	CHECK(r->GetText() == _T("abc"));
	CHECK(r->GetTextLength() == 0);
	delete r;
}

// F24：可编辑 RichEdit 绘制后不能把自己重新标脏（否则空闲时 WM_PAINT 死循环）
DUI_TEST(richedit_paint_no_reinvalidate)
{
	CTestWnd* w = NewWnd();
	CRichEditUI* r = new CRichEditUI;
	r->SetFixedHeight(60);
	r->SetColor(0xFF333333);
	w->Root()->Add(r); Pump(200);
	HWND h = w->GetHWND();
	SETUP(r->GetManager() != NULL && !r->IsReadOnly());
	RECT rc = { 0 };
	for( int i = 0; i < 3; i++ ) {
		::RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
		CHECK(!::GetUpdateRect(h, &rc, FALSE));
	}
	Finish(w);
}

namespace
{
	class CBtnProbe : public CButtonUI
	{
	public:
		CControlUI* Loading() const { return reinterpret_cast<CControlUI*>(m_pLoading); }
	};

	class CSvgProbe : public CSvgBoxUI
	{
	public:
		bool Cache(int w, int h) { return EnsureCache(w, h, 0); }
	};

	COptionUI* FirstOption(CContainerUI* c)
	{
		for( int i = 0; i < c->GetCount(); i++ )
			if( COptionUI* o = static_cast<COptionUI*>(c->GetItemAt(i)->GetInterface(DUI_CTR_OPTION)) ) return o;
		return NULL;
	}

	class CUpCounter : public CButtonUI
	{
	public:
		int ups = 0;
		void DoEvent(TEventUI& e) override
		{
			if( e.Type == UIEVENT_BUTTONUP ) ups++;
			CButtonUI::DoEvent(e);
		}
	};

	HWND s_modalOwner = NULL;
	HWND s_modalSecond = NULL;
	void CALLBACK OpenSecondModal(bool, LPCTSTR, void*)
	{
		s_modalSecond = CModal::Show(_T("second"), CModalOptions().Owner(s_modalOwner));
	}
}

// F17：结果回调里再弹一个 Modal，第一个框关闭时不能把 owner 重新启用
DUI_TEST(modal_callback_reopen)
{
	CTestWnd* w = NewWnd(); Pump(60);
	s_modalOwner = w->GetHWND();
	s_modalSecond = NULL;
	HWND h1 = CModal::Show(_T("first"), CModalOptions().Owner(s_modalOwner).OnResult(OpenSecondModal));
	Pump(100);
	SETUP(h1 != NULL && !::IsWindowEnabled(s_modalOwner));
	CModal::Dismiss(h1);
	Pump(150);
	SETUP(s_modalSecond != NULL && ::IsWindow(s_modalSecond));
	CHECK(!::IsWindowEnabled(s_modalOwner));
	CModal::Dismiss(s_modalSecond);
	Pump(150);
	CHECK(::IsWindowEnabled(s_modalOwner));
	Finish(w);
}

// F18：按钮内嵌的加载圈不在控件树里，要登记到存活表（IsControlAlive 据此放行 tick），销毁时注销
DUI_TEST(button_loading_alive)
{
	CTestWnd* w = NewWnd();
	CBtnProbe* b = new CBtnProbe; b->SetFixedHeight(24); w->Root()->Add(b); Pump(60);
	b->SetLoading(true); Pump(60);
	CControlUI* l = b->Loading();
	SETUP(l != NULL);
	CHECK(w->PM().IsAliveControlRegistered(l));
	w->Root()->Remove(b); Pump(60);
	CHECK(!w->PM().IsAliveControlRegistered(l));
	Finish(w);
}

// F19：LoadFromMemory 给的位图数据要能生成缓存
DUI_TEST(svgbox_memory_bitmap)
{
	// 2x2 32 位 BMP
	BYTE bmp[54 + 16] = { 0 };
	BITMAPFILEHEADER* fh = (BITMAPFILEHEADER*)bmp;
	fh->bfType = 0x4D42; fh->bfSize = sizeof(bmp); fh->bfOffBits = 54;
	BITMAPINFOHEADER* ih = (BITMAPINFOHEADER*)(bmp + sizeof(BITMAPFILEHEADER));
	ih->biSize = sizeof(BITMAPINFOHEADER); ih->biWidth = 2; ih->biHeight = 2;
	ih->biPlanes = 1; ih->biBitCount = 32; ih->biCompression = BI_RGB;
	memset(bmp + 54, 0xFF, 16);
	CSvgProbe s;
	s.LoadFromMemory(bmp, sizeof(bmp));
	CHECK(s.Cache(16, 16));
}

// F19：同一窗口里的两个分页器，页码选项不能共用一个组
DUI_TEST(pagecontrol_group)
{
	CTestWnd* w = NewWnd();
	CPageControlUI* a = new CPageControlUI; a->SetFixedHeight(30); w->Root()->Add(a);
	CPageControlUI* b = new CPageControlUI; b->SetFixedHeight(30); w->Root()->Add(b);
	a->SetMaxPages(10, 5); b->SetMaxPages(10, 5); Pump(60);
	COptionUI* oa = FirstOption(a); COptionUI* ob = FirstOption(b);
	SETUP(oa != NULL && ob != NULL);
	CHECK(_tcscmp(oa->GetGroup(), ob->GetGroup()) != 0);
	Finish(w);
}

// F19：MoveItem 不能改掉调用方设的 AutoDestroy
DUI_TEST(tablayout_moveitem_autodestroy)
{
	CTabLayoutUI* t = new CTabLayoutUI;
	CControlUI* c0 = new CControlUI; CControlUI* c1 = new CControlUI;
	t->Add(c0); t->Add(c1);
	t->SetAutoDestroy(false);
	SETUP(t->MoveItem(0, 1));
	CHECK(!t->IsAutoDestroy());
	CHECK(t->GetItemAt(1) == c0);
	t->RemoveAll();
	delete c0; delete c1; delete t;
}

// F19：等待文案格式串来自 XML，%s 等不能交给 Format
DUI_TEST(loading_wait_format)
{
	CLoadingUI l;
	l.SetWaitTextThresholdSec(0);
	l.SetWaitElapsedFormat(_T("%s %d %% %n"));
	CDuiString t = l.GetWaitDisplayText();
	CHECK(t.Find(_T("%s 0 % %n")) >= 0);
}

// F20：TYMED_FILE 的 GetData 要给调用方一份独立的文件名
DUI_TEST(dataobject_file_medium)
{
	CIDataObject* d = new CIDataObject(NULL);
	d->AddRef();
	FORMATETC fe = { (CLIPFORMAT)::RegisterClipboardFormat(_T("DuiTestFile")), NULL, DVASPECT_CONTENT, -1, TYMED_FILE };
	STGMEDIUM sm = { 0 };
	sm.tymed = TYMED_FILE;
	sm.lpszFileName = (LPOLESTR)::CoTaskMemAlloc(sizeof(L"C:\\a.txt"));
	memcpy(sm.lpszFileName, L"C:\\a.txt", sizeof(L"C:\\a.txt"));
	SETUP(SUCCEEDED(d->SetData(&fe, &sm, TRUE)));
	STGMEDIUM out = { 0 };
	SETUP(SUCCEEDED(d->GetData(&fe, &out)));
	CHECK(out.lpszFileName != NULL && out.lpszFileName != sm.lpszFileName);
	CHECK(out.lpszFileName != NULL && wcscmp(out.lpszFileName, L"C:\\a.txt") == 0);
	::ReleaseStgMedium(&out);
	d->Release();
}

// F23：中键抬起后，后面的左键抬起不能被当成对中键按下控件的点击
DUI_TEST(mbuttonup_clears_click)
{
	CTestWnd* w = NewWnd();
	CUpCounter* c = new CUpCounter; c->SetFixedHeight(30); w->Root()->Add(c); Pump(60);
	RECT rc = c->GetPos();
	LPARAM lp = MAKELPARAM((rc.left + rc.right) / 2, (rc.top + rc.bottom) / 2);
	::SendMessage(w->GetHWND(), WM_MBUTTONDOWN, MK_MBUTTON, lp);
	::SendMessage(w->GetHWND(), WM_MBUTTONUP, 0, lp);
	c->ups = 0;
	::SendMessage(w->GetHWND(), WM_LBUTTONUP, 0, lp);
	CHECK(c->ups == 0);
	Finish(w);
}

// F23：同一窗口重复 Create 阴影，不能二次子类化（否则父窗口过程调用自己，栈溢出）
DUI_TEST(shadow_double_create)
{
	CTestWnd* w = NewWnd(); Pump(100);
	SETUP(FindPopup(_T("PerryShadowWnd")) != NULL);
	w->PM().GetShadow()->Create(&w->PM());
	::SendMessage(w->GetHWND(), WM_NULL, 0, 0);
	::SetWindowPos(w->GetHWND(), NULL, 70, 70, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
	Pump(60);
	CHECK(::IsWindow(w->GetHWND()));
	Finish(w);
}

// L05：DestroyMenu 后勾选表还要能继续用
DUI_TEST(menu_destroy_reuse)
{
	CStdStringPtrMap infos;
	CMenuWnd::GetGlobalContextMenuObserver().SetMenuCheckInfo(&infos);
	SETUP(CMenuWnd::SetMenuItemInfo(_T("a"), true) != NULL);
	CMenuWnd::DestroyMenu();
	CHECK(infos.Find(_T("a")) == NULL);
	CHECK(CMenuWnd::SetMenuItemInfo(_T("b"), true) != NULL);
	CHECK(infos.Find(_T("b")) != NULL);
	CMenuWnd::DestroyMenu();
	CMenuWnd::GetGlobalContextMenuObserver().SetMenuCheckInfo(NULL);
}

// R01：逗号分隔的属性值少于约定个数时（如 border-width="1,2"），解析不能越过字符串结尾
DUI_TEST(attr_short_value)
{
	// 结尾 '\0' 之后紧跟其它数字：越界读取会把它们当成后面几项的值
	TCHAR v[] = { _T('1'), _T(','), _T('2'), 0, _T('7'), 0, _T('8'), 0, 0, 0, 0, 0 };
	CControlUI c;
	c.SetAttribute(_T("border-width"), v);
	RECT rc = c.GetBorderRectWidth();
	CHECK(rc.left == 1 && rc.top == 2);
	CHECK(rc.right == 0 && rc.bottom == 0);
}

// R02：样式引用自己时不能无限递归
DUI_TEST(style_self_reference)
{
	CTestWnd* w = NewWnd();
	w->PM().AddStyle(_T("loop_style"), _T("style=\"loop_style\" width=\"33\""));
	CControlUI* c = new CControlUI; w->Root()->Add(c);
	c->SetAttribute(_T("style"), _T("loop_style"));
	CHECK(c->GetFixedWidth() == 33);
	Finish(w);
}

// R03：滚动条行距为 0 时滚动不能原地不动
DUI_TEST(scrollbar_linesize_zero)
{
	CScrollBarUI s;
	s.SetLineSize(0);
	CHECK(s.GetLineSize() >= 1);
}