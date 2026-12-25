// 窗口 / 控件 / 弹窗生命周期：延迟释放、自删除、模态嵌套、菜单、定时器、异步通知
#include "TestHarness.h"

namespace
{
	CListLabelElementUI* Item(LPCTSTR s)
	{
		CListLabelElementUI* e = new CListLabelElementUI;
		e->SetText(s);
		return e;
	}

	CComboUI* AddCombo(CTestWnd* w)
	{
		CComboUI* c = new CComboUI;
		c->SetFixedHeight(30);
		w->Root()->Add(c);
		for( int i = 0; i < 5; i++ ) c->Add(Item(_T("item")));
		Pump(60);
		return c;
	}

	bool IsOpen(CTestWnd* w, CComboUI* c)
	{
		return c->GetItemAt(0) != NULL && c->GetItemAt(0)->GetManager() != &w->PM();
	}

	// 这里不能 Pump：测试进程不在前台时，下拉窗失焦会自己关掉
	void Open(CTestWnd* w, CComboUI* c)
	{
		c->Activate();
		SETUP(IsOpen(w, c));
		HWND h = c->GetItemAt(0)->GetManager()->GetPaintWindow();
		::RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
		SETUP(IsOpen(w, c));
	}

	const TCHAR* kMenu =
		_T("<Window size=\"160,120\"><Menu name=\"m\" background-color=\"#FFFFFFFF\">")
		_T("<MenuElement name=\"a\" text=\"a\" height=\"28\"/>")
		_T("<MenuElement name=\"sub\" text=\"sub\" height=\"28\" expland=\"true\"><MenuElement name=\"s1\" text=\"s1\" height=\"28\"/><MenuElement name=\"s2\" text=\"s2\" height=\"28\"/></MenuElement>")
		_T("</Menu></Window>");

	void CloseMenus(CTestWnd* w)
	{
		ContextMenuParam p;
		p.hWnd = w->GetHWND();
		p.wParam = 1;
		CMenuWnd::GetGlobalContextMenuObserver().RBroadcast(p);
	}

	class CTick : public CControlUI
	{
	public:
		int n = 0;
		void DoEvent(TEventUI& e) override
		{
			if( e.Type == UIEVENT_TIMER ) n++;
			else CControlUI::DoEvent(e);
		}
	};
}

// H01：CPaintManagerUI 成员不能依赖堆上的残留值
DUI_TEST(pm_uninit)
{
	void* p = malloc(sizeof(CPaintManagerUI));
	memset(p, 0xCD, sizeof(CPaintManagerUI));
	CPaintManagerUI* pm = new (p) CPaintManagerUI;
	CHECK(!pm->IsNoActivate());
	CHECK(!pm->IsPainting());
	pm->~CPaintManagerUI();
	free(p);
}

// 下拉打开时把 Combo 从控件树移除（延迟释放）
DUI_TEST(combo_owner)
{
	CTestWnd* w = NewWnd(); CComboUI* c = AddCombo(w);
	Open(w, c);
	SETUP(IsOpen(w, c));
	w->Root()->Remove(c);
	Pump(100); ::SetFocus(w->GetHWND()); Finish(w);
}

// 下拉打开时同步删除 Combo
DUI_TEST(combo_owner_direct)
{
	CTestWnd* w = NewWnd(); CComboUI* c = AddCombo(w);
	Open(w, c);
	w->Root()->SetDelayedDestroy(false);
	w->Root()->Remove(c);
	Pump(100); ::SetFocus(w->GetHWND()); Finish(w);
}

// 下拉打开时删除 / 清空条目，再重新打开
DUI_TEST(combo_items)
{
	CTestWnd* w = NewWnd(); CComboUI* c = AddCombo(w);
	Open(w, c);
	c->RemoveAt(1); Pump(60);
	CHECK(c->GetCount() == 4);
	Open(w, c);
	c->RemoveAll(); Pump(60);
	CHECK(c->GetCount() == 0);
	c->Add(Item(_T("again"))); Open(w, c);
	::SetFocus(w->GetHWND()); Pump(80);
	CHECK(c->GetItemAt(0)->GetManager() == &w->PM());
	Finish(w);
}

// ITEMSELECT 处理函数里跑嵌套消息循环
DUI_TEST(combo_modal)
{
	CTestWnd* w = NewWnd(); CComboUI* c = AddCombo(w);
	int hits = 0;
	w->onNotify = [&](TNotifyUI& m) {
		if( m.sType == DUI_MSGTYPE_ITEMSELECT ) { hits++; ::SetFocus(w->GetHWND()); Pump(150); }
	};
	Open(w, c);
	HWND h = c->GetItemAt(2)->GetManager()->GetPaintWindow();
	SETUP(h != w->GetHWND());
	Click(h, c->GetItemAt(2)); Pump(100);
	SETUP(hits > 0);
	CHECK(c->GetCurSel() == 2);
	Finish(w);
}

// 点击处理函数里删除被点的控件，然后跑嵌套消息循环：派发期间不能释放，返回后才释放
DUI_TEST(click_remove_modal)
{
	CTestWnd* w = NewWnd(); CControlUI* b = w->PM().FindControl(_T("btn"));
	bool hit = false;
	w->onNotify = [&](TNotifyUI& m) {
		if( m.sType == DUI_MSGTYPE_CLICK && m.pSender == b ) {
			hit = true; w->Root()->Remove(b); Pump(150);
			CHECK_ALIVE(b);
		}
	};
	Click(w->GetHWND(), b);
	SETUP(hit);
	Pump(150);
	CHECK_FREED(b);
	Finish(w);
}

// 窗口在自己的点击处理函数里关闭，OnFinalMessage 用 DeleteSelf() 释放
DUI_TEST(selfclose_deleteself)
{
	CTestWnd* w = NewWnd(); bool gone = false; w->deleteSelf = true; w->pGone = &gone;
	bool hit = false;
	w->onNotify = [w, &hit](TNotifyUI& m) {
		if( m.sType == DUI_MSGTYPE_CLICK ) { hit = true; w->ForceClose(); Pump(150); }
	};
	Click(w->GetHWND(), w->PM().FindControl(_T("btn")));
	Pump(100);
	SETUP(hit);
	CHECK(gone);
}

// 日期下拉打开时删除 DateTime
DUI_TEST(datetime_owner)
{
	CTestWnd* w = NewWnd(); CDateTimeUI* d = new CDateTimeUI; d->SetFixedHeight(30); w->Root()->Add(d); Pump(60);
	d->ActivateDropDown(); Pump(80);
	SETUP(d->IsDropDownOpened());
	w->Root()->SetDelayedDestroy(false);
	w->Root()->Remove(d);
	::SetFocus(w->GetHWND()); Pump(100); Finish(w);
}

// 历史记录弹窗打开时删除 EditBox：弹窗应随之关闭
DUI_TEST(editbox_owner)
{
	CTestWnd* w = NewWnd(); CEditBoxUI* e = new CEditBoxUI; e->SetFixedHeight(30); w->Root()->Add(e); Pump(60);
	e->SetHistoryEnabled(true); e->AddHistory(_T("one")); e->AddHistory(_T("two"));
	e->ShowHistoryPopup(); Pump(80);
	SETUP(e->IsHistoryPopupVisible());
	w->Root()->SetDelayedDestroy(false);
	w->Root()->Remove(e);
	Pump(100);
	CHECK(FindPopup(_T("EditBoxHistoryWnd")) == NULL);
	Click(w->GetHWND(), w->PM().FindControl(_T("btn2")));
	Finish(w);
}

// 模态下拉运行期间删除 LookupEdit
DUI_TEST(lookup_owner)
{
	CTestWnd* w = NewWnd(); CLookupEditUI* e = new CLookupEditUI; e->SetFixedHeight(30); w->Root()->Add(e); Pump(60);
	bool ran = false;
	Later(150, [&] {
		ran = true; w->Root()->Remove(e);
		Later(150, [&] {
			HWND h = ::GetActiveWindow();
			if( h != NULL && h != w->GetHWND() ) ::PostMessage(h, WM_CLOSE, 0, 0);
		});
	});
	e->Activate();
	SETUP(ran);
	Pump(150);
	CHECK_FREED(e);
	Finish(w);
}

// MessageBox 模态循环收到 WM_QUIT：要退出循环并把 WM_QUIT 重新投递给外层
DUI_TEST(msgbox_quit)
{
	CTestWnd* w = NewWnd();
	Later(200, [] { ::PostQuitMessage(7); });
	CMessageBox::Show(w->GetHWND(), _T("t"), _T("x"));
	MSG m = { 0 }; bool quit = false;
	for( int i = 0; i < 200 && !quit; i++ ) {
		while( ::PeekMessage(&m, NULL, 0, 0, PM_REMOVE) ) {
			if( m.message == WM_QUIT ) { quit = true; break; }
			::DispatchMessage(&m);
		}
		::Sleep(2);
	}
	CHECK(quit); CHECK(m.wParam == 7);
	Finish(w);
}

// MessageBox 正常关闭
DUI_TEST(msgbox_normal)
{
	CTestWnd* w = NewWnd();
	Later(200, [w] { HWND h = ::GetActiveWindow(); if( h != w->GetHWND() ) ::PostMessage(h, WM_CLOSE, 0, 0); });
	CHECK(CMessageBox::Show(w->GetHWND(), _T("t"), _T("x")) == MESSAGEBOX_CANCEL);
	Finish(w);
}

// CreateMenu 创建的菜单关闭后自动释放
DUI_TEST(menu_leak)
{
	CTestWnd* w = NewWnd();
	for( int i = 0; i < 5; i++ ) {
		POINT pt = { 150, 150 };
		CMenuWnd* m = CMenuWnd::CreateMenu(NULL, kMenu, pt, &w->PM());
		SETUP(m != NULL && m->GetHWND() != NULL);
		Pump(60); CloseMenus(w); Pump(100);
		CHECK_FREED(m);
	}
	Finish(w);
}

// 根菜单和展开的子菜单一起关闭，两者都要释放
DUI_TEST(menu_sub)
{
	CTestWnd* w = NewWnd(); POINT pt = { 150, 150 };
	CMenuWnd* m = CMenuWnd::CreateMenu(NULL, kMenu, pt, &w->PM());
	SETUP(m != NULL); Pump(80);
	CMenuUI* ui = m->GetMenuUI(); SETUP(ui != NULL && ui->GetCount() == 2);
	CMenuElementUI* sub = static_cast<CMenuElementUI*>(ui->GetItemAt(1));
	sub->CreateMenuWnd(); Pump(100);
	CMenuWnd* s = sub->GetMenuWnd(); SETUP(s != NULL);
	CloseMenus(w); Pump(200);
	CHECK_FREED(s);
	CHECK_FREED(m);
	Finish(w);
}

// new CMenuWnd + Init：由调用方负责 delete，库不能自己释放
DUI_TEST(menu_caller_owned)
{
	CTestWnd* w = NewWnd(); POINT pt = { 150, 150 };
	CMenuWnd* m = new CMenuWnd; m->Init(NULL, kMenu, pt, &w->PM()); Pump(80);
	CloseMenus(w); Pump(100);
	CHECK_ALIVE(m);
	delete m;
	CloseMenus(w); Finish(w);
}

// 托盘默认菜单反复弹出
DUI_TEST(tray_menu)
{
	CTestWnd* w = NewWnd(); POINT pt = { 150, 150 };
	for( int i = 0; i < 4; i++ ) { w->TrayMenu(pt); Pump(i % 2 ? 0 : 80); }
	Finish(w);
}

// pSender 为空的 CLICK 通知
DUI_TEST(onclick_null)
{
	CTestWnd* w = NewWnd();
	TNotifyUI m; m.sType = DUI_MSGTYPE_CLICK; m.pSender = NULL;
	w->BaseNotify(m);
	Finish(w);
}

// 异步通知排队后发送者被删除：通知应丢弃，而不是以空 pSender 送达
DUI_TEST(async_sender_gone)
{
	CTestWnd* w = NewWnd(); CControlUI* b = w->PM().FindControl(_T("btn")); int nulls = 0;
	w->onNotify = [&](TNotifyUI& m) { if( m.sType == _T("late") && m.pSender == NULL ) nulls++; };
	w->PM().SendNotify(b, _T("late"), 0, 0, true);
	w->Root()->SetDelayedDestroy(false); w->Root()->Remove(b);
	Pump(100); CHECK(nulls == 0);
	Finish(w);
}

// 大量短定时器反复创建 / 销毁后，长期定时器仍要正常触发
DUI_TEST(timer_ids)
{
	CTestWnd* w = NewWnd(); CTick* a = new CTick; CTick* b = new CTick; w->Root()->Add(a); w->Root()->Add(b);
	w->PM().SetTimer(a, 1, 20);
	for( int i = 0; i < 600; i++ ) { w->PM().SetTimer(b, 100 + i, 100000); w->PM().KillTimer(b, 100 + i); w->PM().KillTimer(b); }
	Pump(50); int n0 = a->n; Pump(300);
	CHECK(a->n - n0 >= 5);
	Finish(w);
}

// H21：ResetTextMap / ResetResourceMap 之后表里不能留下已释放的值
DUI_TEST(resmgr_reset)
{
	CResourceManager* rm = CResourceManager::GetInstance();
	SETUP(rm->LoadLanguage(_T("<Lang><Text id=\"t_a\" value=\"hello\"/></Lang>")));
	CHECK(rm->GetText(_T("t_a")) == _T("hello"));
	rm->ResetTextMap();
	CHECK(rm->GetText(_T("t_a")) == _T("t_a"));
	SETUP(rm->LoadLanguage(_T("<Lang><Text id=\"t_a\" value=\"again\"/></Lang>")));
	CHECK(rm->GetText(_T("t_a")) == _T("again"));

	SETUP(rm->LoadResource(_T("<Res><Image id=\"i_a\" path=\"a.png\"/></Res>")));
	SETUP(rm->GetImagePath(_T("i_a")) != NULL);
	rm->ResetResourceMap();
	CHECK(rm->GetImagePath(_T("i_a")) == NULL);
	CHECK(rm->GetText(_T("t_a")) == _T("t_a"));
}

// 登记了 PostPaint 的控件被删除后，管理器不能再画它
DUI_TEST(postpaint_reap)
{
	CTestWnd* w = NewWnd();
	CControlUI* c = new CControlUI; c->SetFixedHeight(20); w->Root()->Add(c); Pump(60);
	SETUP(w->PM().AddPostPaint(c));
	w->Root()->SetDelayedDestroy(false);
	w->Root()->Remove(c);
	CHECK(!w->PM().IsPostPaint(c));
	w->Root()->Invalidate(); Pump(100);
	Finish(w);
}