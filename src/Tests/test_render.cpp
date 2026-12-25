// 渲染相关
#include "TestHarness.h"

namespace
{
	class CHtmlLabelProbe : public CLabelUI
	{
	public:
		int paints = 0;
		bool gdi = false;
		void PaintText(IRenderContext& ctx) override
		{
			paints++;
			gdi = dynamic_cast<CGdiRenderContext*>(&ctx) != NULL;
			CLabelUI::PaintText(ctx);
		}
	};
}

// P02：进程启动时先调 EnableGdiRenderDevice，之后不能再被自动切到 D2D
DUI_TEST(gdi_device_at_startup)
{
	EnableGdiRenderDevice();
	CHECK(GetRenderDevice()->GetBackendKind() == DUILIB_RENDER_GDI);
	CTestWnd* w = NewWnd();
	CHtmlLabelProbe* l = new CHtmlLabelProbe; l->SetShowHtml(true); l->SetFixedHeight(40);
	l->SetText(_T("<b>bold <i>both</i></b>"));
	w->Root()->Add(l); Pump(80);
	::RedrawWindow(w->GetHWND(), NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW); Pump(80);
	SETUP(l->paints > 0);
	CHECK(l->gdi);
	CHECK(GetRenderDevice()->GetBackendKind() == DUILIB_RENDER_GDI);
	Finish(w);
}

// H08：GDI HTML 文本嵌套 <b><i> 时，不能释放仍在字体栈上的字体。
// 直接对内存 DC 调 DrawHtmlText：测试进程默认是 D2D，标签的 HTML 走 DirectWrite，不经过这条 GDI 路径。
DUI_TEST(html_font_gdi)
{
	CTestWnd* w = NewWnd();
	HDC hScreen = ::GetDC(NULL);
	HDC hdc = ::CreateCompatibleDC(hScreen);
	HBITMAP bmp = ::CreateCompatibleBitmap(hScreen, 600, 80);
	HGDIOBJ old = ::SelectObject(hdc, bmp);
	for( int i = 0; i < 2; i++ ) {
		RECT rc = { 0, 0, 600, 80 }; int n = 0;
		CRenderEngine::DrawHtmlText(hdc, &w->PM(), rc, _T("<b>bold <i>both</i> b</b> <u>u <f Arial 18 bold>f</f> u</u> <i>it</i>"),
			0xFF000000, NULL, NULL, n, -1, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
	}
	TFontInfo* d = w->PM().GetDefaultFontInfo();
	CHECK(w->PM().GetFont(d->sFontName.GetData(), d->iSize, true, false, false, false) != NULL);
	CHECK(w->PM().GetFont(d->sFontName.GetData(), d->iSize, true, false, true, false) != NULL);
	::SelectObject(hdc, old); ::DeleteObject(bmp); ::DeleteDC(hdc); ::ReleaseDC(NULL, hScreen);
	Finish(w);
}

// H19：阴影参数 setter 要用主窗口刷新阴影（阴影窗无 parent，不能用 GetParent）
DUI_TEST(shadow_setter)
{
	CTestWnd* w = NewWnd(); Pump(100);
	HWND hs = FindPopup(_T("PerryShadowWnd"));
	SETUP(hs != NULL && ::IsWindowVisible(hs));
	w->PM().GetShadow()->SetSize(20);
	RECT rs = { 0 }, rw = { 0 };
	::GetWindowRect(hs, &rs);
	::GetWindowRect(w->GetHWND(), &rw);
	CHECK(rs.right - rs.left == rw.right - rw.left + 40);
	Finish(w);
}

// H19：图片阴影加载失败时，每次刷新都不能泄漏位图 / DC
DUI_TEST(shadow_image_leak)
{
	CTestWnd* w = NewWnd(); Pump(100);
	HWND hs = FindPopup(_T("PerryShadowWnd"));
	SETUP(hs != NULL && ::IsWindowVisible(hs));
	w->PM().GetShadow()->SetImage(_T("__no_such_shadow.png"));
	Pump(60);
	DWORD g0 = ::GetGuiResources(::GetCurrentProcess(), GR_GDIOBJECTS);
	for( int i = 0; i < 40; i++ ) {
		::SetWindowPos(w->GetHWND(), NULL, 60 + (i & 1) * 10, 60, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
		Pump(5);
	}
	DWORD g1 = ::GetGuiResources(::GetCurrentProcess(), GR_GDIOBJECTS);
	CHECK(g1 < g0 + 10);
	Finish(w);
}

// H20：分层窗口放大后遮罩要跟着重建，不能按新尺寸读旧遮罩（越界在 DIB 上，ASan 不一定能报，主要看是否崩溃）
DUI_TEST(layered_mask_resize)
{
	CTestWnd* w = NewWnd();
	w->PM().SetLayered(true);
	w->PM().SetLayeredImage(_T("__no_such_layered.png"));
	::InvalidateRect(w->GetHWND(), NULL, FALSE);
	Pump(100);
	::SetWindowPos(w->GetHWND(), NULL, 0, 0, 900, 700, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
	::InvalidateRect(w->GetHWND(), NULL, FALSE);
	Pump(200);
	CHECK(::IsWindow(w->GetHWND()));
	Finish(w);
}

// F05：按 HFONT 找不到时返回默认字体，不能是表里最后一项
DUI_TEST(fontinfo_hfont)
{
	CTestWnd* w = NewWnd();
	HFONT h50 = w->PM().AddFont(50, _T("Arial"), 13, false, false, false, false);
	SETUP(h50 != NULL);
	TFontInfo* p50 = w->PM().GetFontInfo(50);
	CHECK(w->PM().GetFontInfo(h50) == p50);
	HFONT hx = ::CreateFont(-17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, _T("Tahoma"));
	SETUP(hx != NULL);
	CHECK(w->PM().GetFontInfo(hx) == w->PM().GetDefaultFontInfo());
	::DeleteObject(hx);
	Finish(w);
}