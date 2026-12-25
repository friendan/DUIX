// DuiLib 回归测试公共设施。
// 每个场景单独一个进程运行：DuiLibTests <场景名>；不带参数列出全部场景。
// 退出码：0 = 通过，1 = CHECK 失败，2 = SETUP 失败（前置条件不满足，场景未真正执行），
// 3 = 卡死（超过 DUITEST_HANG_SEC 秒，默认 30，stdout 里有主线程调用栈），其它 = 崩溃 / ASan 报错。
#pragma once

#include "UIlib.h"
#include <stdio.h>
#include <functional>
#include <string>

using namespace DuiLib;

namespace DuiTest
{
	extern int g_fail;

	typedef void (*TestFn)();
	struct TestRegistrar
	{
		TestRegistrar(const char* name, TestFn fn);
	};
}

#define DUI_TEST(name) \
	static void name(); \
	static DuiTest::TestRegistrar s_dui_test_reg_##name(#name, name); \
	static void name()

#define CHECK(c) do { if(!(c)) { printf("CHECK FAILED %s:%d: %s\n", __FILE__, __LINE__, #c); fflush(stdout); DuiTest::g_fail = 1; } } while(0)
#define SETUP(c) do { if(!(c)) { printf("SETUP FAILED %s:%d: %s\n", __FILE__, __LINE__, #c); fflush(stdout); _exit(2); } } while(0)

// 对象是否已释放只能在 ASan 构建里判断；普通构建下这两个检查为空操作
#ifdef DUILIB_TESTS_ASAN
extern "C" int __asan_address_is_poisoned(void const volatile* addr);
#define CHECK_FREED(p) CHECK(__asan_address_is_poisoned(p))
#define CHECK_ALIVE(p) CHECK(!__asan_address_is_poisoned(p))
#else
#define CHECK_FREED(p) ((void)(p))
#define CHECK_ALIVE(p) ((void)(p))
#endif

namespace DuiTest
{
	// 处理消息 ms 毫秒（收到 WM_QUIT 时重新投递并立即返回）
	void Pump(DWORD ms);
	// ms 毫秒后在消息循环里执行 f（同一时刻只保留一个）
	void Later(DWORD ms, std::function<void()> f);
	// 查找本线程中指定窗口类名的顶层窗口
	HWND FindPopup(LPCTSTR cls);
	// 依次发送 MOUSEMOVE / LBUTTONDOWN / LBUTTONUP 到控件中心
	void Click(HWND h, CControlUI* c);
	CDuiString Repeat(TCHAR ch, int n);

	// 内联皮肤：root(vbox) 下两个按钮 btn / btn2
	class CTestWnd : public WindowImplBase
	{
	public:
		bool deleteSelf = false;   // OnFinalMessage 里 DeleteSelf()
		bool* pGone = nullptr;     // 析构时置 true
		std::function<void(TNotifyUI&)> onNotify;

		~CTestWnd();
		CDuiString GetSkinFile() override;
		LPCTSTR GetWindowClassName(void) const override;
		void Notify(TNotifyUI& msg) override;
		void OnFinalMessage(HWND h) override;

		void BaseNotify(TNotifyUI& msg) { WindowImplBase::Notify(msg); }
		CPaintManagerUI& PM() { return m_pm; }
		CContainerUI* Root() { return static_cast<CContainerUI*>(m_pm.FindControl(_T("root"))); }
		void TrayMenu(POINT pt) { ShowDefaultTrayMenu(pt); }
	};

	CTestWnd* NewWnd();
	void Finish(CTestWnd* w);

	// 由 HWND 取 WindowImplBase 派生对象（窗口须由 DuiLib 创建）
	template<class T> T* WndFromHwnd(HWND h)
	{
		return h ? dynamic_cast<T*>(reinterpret_cast<CWindowWnd*>(::GetWindowLongPtr(h, GWLP_USERDATA))) : NULL;
	}
}

using namespace DuiTest;
