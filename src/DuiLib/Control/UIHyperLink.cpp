#include "StdAfx.h"
#include "UIHyperLink.h"
#include <shellapi.h>

#pragma comment(lib, "shell32.lib")

namespace DuiLib
{
	IMPLEMENT_DUICONTROL(CHyperLinkUI)

	CHyperLinkUI::CHyperLinkUI()
	{
		// 默认表现贴近浏览器里的 <a>：
		//   1) 文字带下划线 —— 走 CLabelUI 的字体下划线通道（与 Label 一致）。
		//      D2D 后端原先因 IDWriteTextFormat 没有下划线属性而画不出来，
		//      已在 CD2dRenderContext::DrawText 里改用 IDWriteTextLayout 补齐，
		//      两种后端表现已统一，故本控件不再自绘。
		//   2) 手型光标 —— 用 SetCursor 而非 GetControlFlags 里硬编码，
		//      这样 skin 仍可用 cursor="arrow" 之类覆盖
		//   3) 可点击 —— 打开父类的 clickable 分支，既拿到按下/抬起的视觉反馈，
		//      也能正常发出 DUI_MSGTYPE_CLICK 供应用监听
		SetFontUnderline(true);
		SetCursor(DUI_HAND);
		SetClickable(true);
	}

	LPCTSTR CHyperLinkUI::GetClass() const
	{
		return _T("HyperLinkUI");
	}

	LPVOID CHyperLinkUI::GetInterface(LPCTSTR pstrName)
	{
		if( _tcsicmp(pstrName, DUI_CTR_HYPERLINK) == 0 ) return static_cast<CHyperLinkUI*>(this);
		return CLabelUI::GetInterface(pstrName);
	}

	void CHyperLinkUI::SetHref(LPCTSTR pstrHref)
	{
		m_sHref = pstrHref ? pstrHref : _T("");
		Invalidate();
	}

	LPCTSTR CHyperLinkUI::GetHref() const
	{
		return m_sHref.GetData();
	}

	void CHyperLinkUI::SetUnderline(bool bUnderline)
	{
		// 直接复用父类的字体下划线通道，不另存状态：
		// 这样文本渲染、DPI 重建字体、主题套色都与 Label 完全同源。
		SetFontUnderline(bUnderline);
	}

	bool CHyperLinkUI::IsUnderline() const
	{
		return m_bFontUnderline;
	}

	void CHyperLinkUI::OpenHref()
	{
		if( m_sHref.IsEmpty() ) return;
		// 交给系统外壳打开：http/https 走默认浏览器，mailto 走邮件客户端，
		// 本地路径走关联程序。失败（返回值 <= 32）不弹窗，避免打断用户。
		::ShellExecuteW(NULL, L"open", m_sHref.GetData(), NULL, NULL, SW_SHOWNORMAL);
	}

	void CHyperLinkUI::DoEvent(TEventUI& event)
	{
		// 抬起时若仍命中自己，视为一次有效点击 —— 条件与 CLabelUI::DoEvent
		// 内部发 CLICK 的判定保持一致（按下过 + 启用 + 指针仍在控件内）。
		// 必须放在调用父类之前：父类会把 m_bLButtonDown 清掉。
		if( event.Type == UIEVENT_BUTTONUP
			&& m_bLButtonDown && IsEnabled() && ::PtInRect(&m_rcItem, event.ptMouse) ) {
			OpenHref();
		}
		CLabelUI::DoEvent(event);
	}

	void CHyperLinkUI::SetAttribute(LPCTSTR pstrName, LPCTSTR pstrValue)
	{
		if( _tcsicmp(pstrName, _T("href")) == 0
			|| _tcsicmp(pstrName, _T("link")) == 0
			|| _tcsicmp(pstrName, _T("url")) == 0 ) {
			SetHref(pstrValue);
		}
		// underline：本控件额外的便捷开关，等价于 text-decoration 的下划线部分。
		// 只认 true/false/1/0，其余值忽略（保持当前状态）。
		else if( _tcsicmp(pstrName, _T("underline")) == 0
			|| _tcsicmp(pstrName, _T("show-underline")) == 0 ) {
			if( pstrValue != NULL ) {
				if( _tcsicmp(pstrValue, _T("true")) == 0 || _tcscmp(pstrValue, _T("1")) == 0 )
					SetUnderline(true);
				else if( _tcsicmp(pstrValue, _T("false")) == 0 || _tcscmp(pstrValue, _T("0")) == 0 )
					SetUnderline(false);
			}
		}
		else {
			// text-decoration / color / color-hover / cursor / clickable
			// 以及字体族字号等全部交给父类，与 Label 行为完全一致。
			CLabelUI::SetAttribute(pstrName, pstrValue);
		}
	}
}
