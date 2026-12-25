#include "TestHarness.h"
#include <string.h>
#include <stdlib.h>
#include <vector>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

namespace DuiTest
{
	int g_fail = 0;

	namespace
	{
		struct TestEntry { const char* name; TestFn fn; };
		std::vector<TestEntry>& Registry()
		{
			static std::vector<TestEntry> s;
			return s;
		}

		std::function<void()> g_later;
		void CALLBACK LaterProc(HWND, UINT, UINT_PTR id, DWORD)
		{
			::KillTimer(NULL, id);
			std::function<void()> f = g_later;
			g_later = nullptr;
			if( f ) f();
		}

		const TCHAR* kSkin =
			_T("<Window size=\"420,300\"><Font id=\"0\" font-family=\"Microsoft YaHei UI\" font-size=\"12\" default=\"true\"/>")
			_T("<vbox name=\"root\" background-color=\"#FFFFFFFF\">")
			_T("<Button name=\"btn\" text=\"b\" height=\"30\"/>")
			_T("<Button name=\"btn2\" text=\"b2\" height=\"30\"/>")
			_T("</vbox></Window>");
	}

	TestRegistrar::TestRegistrar(const char* name, TestFn fn)
	{
		TestEntry e = { name, fn };
		Registry().push_back(e);
	}

	void Pump(DWORD ms)
	{
		DWORD t0 = ::GetTickCount();
		for( ;; ) {
			MSG msg;
			// 内层也要看时间：控件若每次绘制都 Invalidate，WM_PAINT 会源源不断
			while( ::PeekMessage(&msg, NULL, 0, 0, PM_REMOVE) ) {
				if( msg.message == WM_QUIT ) { ::PostQuitMessage((int)msg.wParam); return; }
				if( !CPaintManagerUI::TranslateMessage(&msg) ) { ::TranslateMessage(&msg); ::DispatchMessage(&msg); }
				if( ::GetTickCount() - t0 >= ms ) return;
			}
			if( ::GetTickCount() - t0 >= ms ) return;
			::Sleep(5);
		}
	}

	void Later(DWORD ms, std::function<void()> f)
	{
		g_later = f;
		::SetTimer(NULL, 0, ms, LaterProc);
	}

	HWND FindPopup(LPCTSTR cls)
	{
		struct Ctx { LPCTSTR cls; HWND h; } ctx = { cls, NULL };
		::EnumThreadWindows(::GetCurrentThreadId(), [](HWND h, LPARAM lp) -> BOOL {
			Ctx* c = (Ctx*)lp;
			TCHAR n[128] = { 0 };
			::GetClassName(h, n, 128);
			if( _tcscmp(n, c->cls) == 0 ) { c->h = h; return FALSE; }
			return TRUE;
		}, (LPARAM)&ctx);
		return ctx.h;
	}

	void Click(HWND h, CControlUI* c)
	{
		RECT rc = c->GetPos();
		LPARAM lp = MAKELPARAM((rc.left + rc.right) / 2, (rc.top + rc.bottom) / 2);
		::SendMessage(h, WM_MOUSEMOVE, 0, lp);
		::SendMessage(h, WM_LBUTTONDOWN, MK_LBUTTON, lp);
		if( ::IsWindow(h) ) ::SendMessage(h, WM_LBUTTONUP, 0, lp);
	}

	CDuiString Repeat(TCHAR ch, int n)
	{
		CDuiString s;
		for( int i = 0; i < n; i++ ) s += ch;
		return s;
	}

	CTestWnd::~CTestWnd()
	{
		if( pGone ) *pGone = true;
	}

	CDuiString CTestWnd::GetSkinFile()
	{
		return kSkin;
	}

	LPCTSTR CTestWnd::GetWindowClassName(void) const
	{
		return _T("DuiLibTestWnd");
	}

	void CTestWnd::Notify(TNotifyUI& msg)
	{
		if( onNotify ) onNotify(msg);
		else WindowImplBase::Notify(msg);
	}

	void CTestWnd::OnFinalMessage(HWND h)
	{
		WindowImplBase::OnFinalMessage(h);
		if( deleteSelf ) DeleteSelf();
	}

	CTestWnd* NewWnd()
	{
		CTestWnd* w = new CTestWnd;
		w->Create(NULL, _T("DuiLib test"), WS_POPUP | WS_CLIPCHILDREN, WS_EX_TOOLWINDOW, 60, 60, 420, 300);
		SETUP(w->GetHWND() != NULL);
		::ShowWindow(w->GetHWND(), SW_SHOW);
		::SetFocus(w->GetHWND());
		Pump(80);
		SETUP(w->Root() != NULL);
		return w;
	}

	void Finish(CTestWnd* w)
	{
		Pump(150);
		::DestroyWindow(w->GetHWND());
		Pump(100);
		delete w;
	}
}

namespace
{
	// 场景卡死时打印主线程调用栈后以退出码 3 结束（超时秒数：环境变量 DUITEST_HANG_SEC，默认 30）
	HANDLE g_hMainThread = NULL;

	DWORD WINAPI HangWatchdog(LPVOID param)
	{
		::Sleep((DWORD)(UINT_PTR)param);
		HANDLE hProcess = ::GetCurrentProcess();
		::SymSetOptions(SYMOPT_UNDNAME | SYMOPT_LOAD_LINES | SYMOPT_DEFERRED_LOADS);
		::SymInitialize(hProcess, NULL, TRUE);
		::SuspendThread(g_hMainThread);
		CONTEXT ctx;
		::ZeroMemory(&ctx, sizeof(ctx));
		ctx.ContextFlags = CONTEXT_FULL;
		::GetThreadContext(g_hMainThread, &ctx);
		STACKFRAME64 frame;
		::ZeroMemory(&frame, sizeof(frame));
		frame.AddrPC.Offset = ctx.Rip;    frame.AddrPC.Mode = AddrModeFlat;
		frame.AddrFrame.Offset = ctx.Rbp; frame.AddrFrame.Mode = AddrModeFlat;
		frame.AddrStack.Offset = ctx.Rsp; frame.AddrStack.Mode = AddrModeFlat;
		printf("HANG: main thread stack\n");
		for( int i = 0; i < 64; i++ ) {
			if( !::StackWalk64(IMAGE_FILE_MACHINE_AMD64, hProcess, g_hMainThread, &frame, &ctx, NULL,
				::SymFunctionTableAccess64, ::SymGetModuleBase64, NULL) || frame.AddrPC.Offset == 0 )
				break;
			char buf[sizeof(SYMBOL_INFO) + 256] = { 0 };
			SYMBOL_INFO* sym = reinterpret_cast<SYMBOL_INFO*>(buf);
			sym->SizeOfStruct = sizeof(SYMBOL_INFO);
			sym->MaxNameLen = 255;
			DWORD64 disp = 0;
			DWORD dispLine = 0;
			IMAGEHLP_LINE64 line;
			::ZeroMemory(&line, sizeof(line));
			line.SizeOfStruct = sizeof(line);
			const char* name = ::SymFromAddr(hProcess, frame.AddrPC.Offset, &disp, sym) ? sym->Name : "?";
			if( ::SymGetLineFromAddr64(hProcess, frame.AddrPC.Offset, &dispLine, &line) )
				printf("  #%02d %s  %s:%lu\n", i, name, line.FileName, line.LineNumber);
			else
				printf("  #%02d %s  0x%llx\n", i, name, (unsigned long long)frame.AddrPC.Offset);
		}
		fflush(stdout);
		_exit(3);
	}

	void StartHangWatchdog()
	{
		DWORD sec = 30;
		char val[16] = { 0 };
		if( ::GetEnvironmentVariableA("DUITEST_HANG_SEC", val, sizeof(val)) > 0 && atoi(val) > 0 ) sec = (DWORD)atoi(val);
		::DuplicateHandle(::GetCurrentProcess(), ::GetCurrentThread(), ::GetCurrentProcess(), &g_hMainThread, 0, FALSE, DUPLICATE_SAME_ACCESS);
		HANDLE h = ::CreateThread(NULL, 0, HangWatchdog, (LPVOID)(UINT_PTR)(sec * 1000), 0, NULL);
		if( h != NULL ) ::CloseHandle(h);
	}
}

int main(int argc, char** argv)
{
	std::vector<DuiTest::TestEntry>& tests = DuiTest::Registry();
	if( argc < 2 ) {
		for( size_t i = 0; i < tests.size(); i++ ) printf("%s\n", tests[i].name);
		return 0;
	}
	StartHangWatchdog();
	::OleInitialize(NULL);
	CPaintManagerUI::SetInstance(::GetModuleHandle(NULL));
	for( size_t i = 0; i < tests.size(); i++ ) {
		if( strcmp(tests[i].name, argv[1]) != 0 ) continue;
		tests[i].fn();
		printf(DuiTest::g_fail ? "RESULT fail\n" : "RESULT pass\n");
		fflush(stdout);
		_exit(DuiTest::g_fail);
	}
	printf("unknown test: %s\n", argv[1]);
	return 2;
}
