#ifndef __WEBVIEW2ENGINE_H__
#define __WEBVIEW2ENGINE_H__

#pragma once

#include "IWebBrowserEngine.h"

#ifdef DUILIB_HAS_WEBVIEW2

#include <WebView2.h>

struct IDCompositionDevice;
struct IDCompositionTarget;
struct IDCompositionVisual;

namespace DuiLib
{
	class CWebBrowserUI;

	class CWebView2Engine : public IWebBrowserEngine
	{
	public:
		CWebView2Engine();
		virtual ~CWebView2Engine();

		virtual LPCTSTR GetName() const { return _T("webview2"); }
		virtual bool Create(CControlUI* pOwner, HWND hParent, const RECT& rc);
		virtual void Destroy();
		virtual void SetPos(const RECT& rc);
		virtual void SetVisible(bool bVisible);
		virtual void Navigate(LPCTSTR url);
		virtual void GoBack();
		virtual void GoForward();
		virtual void Refresh();
		virtual void Stop();
		virtual bool CanGoBack() const;
		virtual bool CanGoForward() const;
		virtual bool GetUrl(CDuiString& out) const;
		virtual void ExecuteScript(LPCTSTR script);
		virtual void OpenDevToolsWindow();
		virtual HWND GetHostWindow() const;
		virtual void* GetNative();
		virtual void SetHostEvents(CWebBrowserHostEvents* pEvents);
		virtual void SetUserDataFolder(LPCTSTR path);
		virtual void SetHostMode(LPCTSTR mode);
		virtual LPCTSTR GetHostMode() const;
		virtual void SetDefaultContextMenusEnabled(bool bEnable);
		virtual bool IsDefaultContextMenusEnabled() const;
		virtual void SetAllowKeyboardFocus(bool bAllow);
		virtual bool IsAllowKeyboardFocus() const;

		LRESULT HandleCompHostMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

	private:
		/// 顶层导航开始（NavigationStarting）时调用：移除上一份 document-created 脚本，
		/// 向应用层取当前站点注入 JS 并注册（让广告规则在页面解析早期就位，防闪现）。
		void ApplyDocStartCosmetic(LPCWSTR topUri);
		bool WantComposition() const;
		bool EnsureCompHostWindow();
		bool EnsureCompVisual();
		void DestroyCompHost();
		void ApplyBounds();
		void FlushPendingNavigate();
		void AttachHandlers();
		void OnControllerReady(bool composition);
		void ApplyDefaultContextMenusSetting();
		void RequestFavicon();
		HRESULT StartWindowController(ICoreWebView2Environment* env);
		HRESULT StartCompositionController(ICoreWebView2Environment* env);
		void ForwardMouse(UINT uMsg, WPARAM wParam, LPARAM lParam);
		static void RegisterCompHostClass();
		static LRESULT CALLBACK CompHostWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

		CControlUI* m_pOwner;
		CWebBrowserUI* m_pFacade;
		CWebBrowserHostEvents* m_pHostEvents;
		HWND m_hParent;
		HWND m_hCompHost;
		RECT m_rc;
		bool m_bVisible;
		bool m_bReady;
		bool m_bCompositionActive;
		bool m_bOwnDComp;
		bool m_bTrackingMouse;
		bool m_bDefaultContextMenusEnabled;
		bool m_bAllowKeyboardFocus;
		CDuiString m_sUserDataFolder;
		CDuiString m_sHostMode;
		CDuiString m_sPendingUrl;
		CDuiString m_sEffectiveHost;
		mutable CDuiString m_sCachedUrl;

		ICoreWebView2Controller* m_pController;
		ICoreWebView2CompositionController* m_pCompController;
		ICoreWebView2* m_pWebView;
		ICoreWebView2Environment* m_pEnv;   // 缓存环境（拦截时构造 403 响应用；Create 完成时 AddRef，Destroy Release）
		IDCompositionDevice* m_pDComp;
		IDCompositionTarget* m_pDCompTarget;
		IDCompositionVisual* m_pDCompVisual;

		EventRegistrationToken m_tokNavStarting;
		EventRegistrationToken m_tokNavCompleted;
		EventRegistrationToken m_tokTitleChanged;
		EventRegistrationToken m_tokNewWindow;
		EventRegistrationToken m_tokCursorChanged;
		EventRegistrationToken m_tokFaviconChanged;
		EventRegistrationToken m_tokHistoryChanged;
		EventRegistrationToken m_tokDownloadStarting;
		EventRegistrationToken m_tokWebResource;
		EventRegistrationToken m_tokWebMessage;   // 页面 postMessage 回传（观澜隐藏元素拾取用）
	};
}

#endif // DUILIB_HAS_WEBVIEW2

#endif
