#include "StdAfx.h"
#include "UIHotKey.h"
namespace DuiLib{
	CHotKeyWnd::CHotKeyWnd(void) : m_pOwner(NULL), m_hBkBrush(NULL), m_bInit(false)
	{
	}
	void CHotKeyWnd::Init(CHotKeyUI * pOwner)
	{
		m_pOwner = pOwner;
		do  {
			if (NULL == m_pOwner) {
				break;
			}
			RECT rcPos = CalPos();
			UINT uStyle = WS_CHILD | ES_AUTOHSCROLL;
			HWND hWnd = Create(m_pOwner->GetManager()->GetPaintWindow(), NULL, uStyle, 0, rcPos);
			if (!IsWindow(hWnd)) {
				break;
			}
			SetWindowFont(m_hWnd, m_pOwner->GetManager()->GetFontInfo(m_pOwner->GetFont())->hFont, TRUE);
			SetHotKey(m_pOwner->m_wVirtualKeyCode, m_pOwner->m_wModifiers);
			m_pOwner->m_sText = GetHotKeyName();
			::EnableWindow(m_hWnd, m_pOwner->IsEnabled() == true);
			::ShowWindow(m_hWnd, SW_SHOWNOACTIVATE);
			::SetFocus(m_hWnd);
			m_bInit = true;   
		} while (0); 
	}


	RECT CHotKeyWnd::CalPos()
	{
		CDuiRect rcPos = m_pOwner->GetPos();
		RECT rcPadding = m_pOwner->GetTextPadding();
		rcPos.left += rcPadding.left;
		rcPos.top += rcPadding.top;
		rcPos.right -= rcPadding.right;
		rcPos.bottom -= rcPadding.bottom;
		LONG lHeight = m_pOwner->GetManager()->GetFontInfo(m_pOwner->GetFont())->tm.tmHeight;
		if( lHeight < rcPos.GetHeight() ) {
			rcPos.top += (rcPos.GetHeight() - lHeight) / 2;
			rcPos.bottom = rcPos.top + lHeight;
		}
		return rcPos;
	}


	LPCTSTR CHotKeyWnd::GetWindowClassName() const
	{
		return _T("HotKeyClass");
	}

	void CHotKeyWnd::CloseAndDetach()
	{
		m_bInit = false;
		if( m_pOwner != NULL && m_pOwner->m_pWindow == this )
			m_pOwner->m_pWindow = NULL;
		m_pOwner = NULL;
		if( ::IsWindow(m_hWnd) )
			::DestroyWindow(m_hWnd);
		else
			DeleteSelf();
	}

	void CHotKeyWnd::OnFinalMessage(HWND /*hWnd*/)
	{
		if( m_hBkBrush != NULL ) {
			::DeleteObject(m_hBkBrush);
			m_hBkBrush = NULL;
		}
		if( m_pOwner != NULL && m_pOwner->m_pWindow == this )
			m_pOwner->m_pWindow = NULL;
		m_pOwner = NULL;
		DeleteSelf();
	}

	LRESULT CHotKeyWnd::HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam)
	{
		LRESULT lRes = 0;
		BOOL bHandled = TRUE;
		if( uMsg == WM_KILLFOCUS ) lRes = OnKillFocus(uMsg, wParam, lParam, bHandled);
		else if( uMsg == OCM_COMMAND ) {
			if( GET_WM_COMMAND_CMD(wParam, lParam) == EN_CHANGE ) lRes = OnEditChanged(uMsg, wParam, lParam, bHandled);
			else if( GET_WM_COMMAND_CMD(wParam, lParam) == EN_UPDATE ) {
				RECT rcClient;
				::GetClientRect(m_hWnd, &rcClient);
				::InvalidateRect(m_hWnd, &rcClient, FALSE);
			}
		}
		else if( uMsg == WM_KEYDOWN && TCHAR(wParam) == VK_RETURN ) {
			if( m_pOwner != NULL )
				m_pOwner->GetManager()->SendNotify(m_pOwner, _T("return"));
		}
		else if ( (uMsg == WM_NCACTIVATE) || (uMsg == WM_NCACTIVATE) || (uMsg == WM_NCCALCSIZE) )
		{
			return 0;
		}
		else if (uMsg == WM_PAINT)
		{
			if( m_pOwner == NULL ) {
				bHandled = TRUE;
			}
			else {
			PAINTSTRUCT ps = { 0 };
			HDC hDC = ::BeginPaint(m_hWnd, &ps);
			DWORD dwColor = m_pOwner->GetColor();
			DWORD dwBackgroundColor = m_pOwner->GetNativeBackgroundColor();
			CDuiString strText = GetHotKeyName();
			::RECT rect;
			::GetClientRect(m_hWnd, &rect);
			::SetBkMode(hDC, TRANSPARENT);
			::SetTextColor(hDC, DuiColorToCOLORREF(dwColor));
			HBRUSH hBrush =  CreateSolidBrush( DuiColorToCOLORREF(dwBackgroundColor) );
			::FillRect(hDC, &rect, hBrush);
			::DeleteObject(hBrush);
			HFONT hOldFont = (HFONT)SelectObject(hDC, GetWindowFont(m_hWnd));
			::SIZE size = { 0 };
			::GetTextExtentPoint32(hDC, strText.GetData(), strText.GetLength(), &size) ;
			::DrawText(hDC, strText.GetData(), -1, &rect, DT_LEFT|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
			::SelectObject(hDC, hOldFont);
			::SetCaretPos(size.cx, 0);
			::EndPaint(m_hWnd, &ps);
			bHandled = TRUE;
			}
		}
		else bHandled = FALSE;
		if( !bHandled ) return CWindowWnd::HandleMessage(uMsg, wParam, lParam);
		return lRes;
	}


	LPCTSTR CHotKeyWnd::GetSuperClassName() const
	{
		return HOTKEY_CLASS;
	}


	LRESULT CHotKeyWnd::OnKillFocus(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
	{
		LRESULT lRes = ::DefWindowProc(m_hWnd, uMsg, wParam, lParam);
		::SendMessage(m_hWnd, WM_CLOSE, 0, 0);
		return lRes;
	}


	LRESULT CHotKeyWnd::OnEditChanged(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
	{
		if( !m_bInit ) return 0;
		if( m_pOwner == NULL ) return 0;
		GetHotKey(m_pOwner->m_wVirtualKeyCode, m_pOwner->m_wModifiers);
		if (m_pOwner->m_wVirtualKeyCode == 0) {
			m_pOwner->m_sText = _T("无");
			m_pOwner->m_wModifiers = 0;
		}
		else {
			m_pOwner->m_sText = GetHotKeyName();
		}
		m_pOwner->GetManager()->SendNotify(m_pOwner, _T("textchanged"));
		return 0;
	}


	void CHotKeyWnd::SetHotKey(WORD wVirtualKeyCode, WORD wModifiers)
	{
		ASSERT(::IsWindow(m_hWnd));  
		::SendMessage(m_hWnd, HKM_SETHOTKEY, MAKEWORD(wVirtualKeyCode, wModifiers), 0L);
	}

	DWORD CHotKeyWnd::GetHotKey() const
	{
		ASSERT(::IsWindow(m_hWnd));
		return (::SendMessage(m_hWnd, HKM_GETHOTKEY, 0, 0L));
	}

	void CHotKeyWnd::GetHotKey(WORD &wVirtualKeyCode, WORD &wModifiers) const
	{
		DWORD dw = GetHotKey();
		wVirtualKeyCode = LOBYTE(LOWORD(dw));
		wModifiers = HIBYTE(LOWORD(dw));
	}

	void CHotKeyWnd::SetRules(WORD wInvalidComb, WORD wModifiers)
	{ 
		ASSERT(::IsWindow(m_hWnd));  
		::SendMessage(m_hWnd, HKM_SETRULES, wInvalidComb, MAKELPARAM(wModifiers, 0)); 
	}


	CDuiString CHotKeyWnd::GetKeyName(UINT vk, BOOL fExtended)
	{
		UINT nScanCode = ::MapVirtualKeyEx( vk, 0, ::GetKeyboardLayout( 0 ) );
		switch( vk )
		{
			// Keys which are "extended" (except for Return which is Numeric Enter as extended)
		case VK_INSERT:
		case VK_DELETE:
		case VK_HOME:
		case VK_END:
		case VK_NEXT: // Page down
		case VK_PRIOR: // Page up
		case VK_LEFT:
		case VK_RIGHT:
		case VK_UP:
		case VK_DOWN:
			nScanCode |= 0x100; // Add extended bit
		}
		if (fExtended)
			nScanCode |= 0x01000000L;

		TCHAR szStr[ MAX_PATH ] = {0};
		::GetKeyNameText( nScanCode << 16, szStr, MAX_PATH );

		return CDuiString(szStr);
	}


	CDuiString CHotKeyWnd::GetHotKeyName()
	{
		ASSERT(::IsWindow(m_hWnd));
		WORD wCode = 0;
		WORD wModifiers = 0;
		GetHotKey(wCode, wModifiers);
		return CHotKeyUI::FormatHotKeyName(wCode, wModifiers);
	}


	//////////////////////////////////////////////////////////////////////////
	IMPLEMENT_DUICONTROL(CHotKeyUI)

	CHotKeyUI::CHotKeyUI() : m_pWindow(NULL), m_uButtonState(0),
		m_dwHotKeybkColor(0), m_bNativeBkColorCustom(false), m_bReadOnly(false),
		m_wVirtualKeyCode(0), m_wModifiers(0)
	{
		SetTextPadding(CDuiRect(4, 3, 4, 3));
		SetBackgroundColor(0xFFFFFFFF);
	}

	CHotKeyUI::~CHotKeyUI()
	{
		if( m_pManager != NULL && m_pManager->GetFocus() == this )
			m_pManager->ReapObjects(this);
		if( m_pWindow != NULL ) {
			CHotKeyWnd* pWnd = m_pWindow;
			m_pWindow = NULL;
			pWnd->CloseAndDetach();
		}
	}

	LPCTSTR CHotKeyUI::GetClass() const
	{
		return _T("HotKeyUI");
	}

	LPVOID CHotKeyUI::GetInterface(LPCTSTR pstrName)
	{
		if( _tcscmp(pstrName, _T("HotKey")) == 0 ) return static_cast<CHotKeyUI *>(this);
		return CLabelUI::GetInterface(pstrName);
	}

	UINT CHotKeyUI::GetControlFlags() const
	{
		if( !IsEnabled() ) return CControlUI::GetControlFlags();
		if( m_bReadOnly ) return UIFLAG_SETCURSOR;
		return UIFLAG_SETCURSOR | UIFLAG_TABSTOP;
	}

	void CHotKeyUI::SetReadOnly(bool bReadOnly)
	{
		if( m_bReadOnly == bReadOnly ) return;
		m_bReadOnly = bReadOnly;
		if( m_bReadOnly && m_pWindow != NULL ) {
			CHotKeyWnd* pWnd = m_pWindow;
			m_pWindow = NULL;
			pWnd->CloseAndDetach();
		}
		Invalidate();
	}

	void CHotKeyUI::DoEvent(TEventUI& event)
	{
		if( !IsMouseEnabled() && event.Type > UIEVENT__MOUSEBEGIN && event.Type < UIEVENT__MOUSEEND ) {
			if( !BubbleEvent(event) ) CLabelUI::DoEvent(event);
			return;
		}

		if( event.Type == UIEVENT_SETCURSOR && IsEnabled() )
		{
			::SetCursor(::LoadCursor(NULL, m_bReadOnly ? IDC_ARROW : IDC_IBEAM));
			return;
		}
		if( event.Type == UIEVENT_WINDOWSIZE )
		{
			if( m_pWindow != NULL ) m_pManager->SetFocusNeeded(this);
		}
		if( event.Type == UIEVENT_SCROLLWHEEL )
		{
			if( m_pWindow != NULL ) return;
		}
		if( event.Type == UIEVENT_SETFOCUS && IsEnabled() ) 
		{
			if( m_bReadOnly ) {
				Invalidate();
				return;
			}
			if( m_pWindow ) return;
			if( m_pParent == NULL || m_pManager == NULL || m_pManager->GetFocus() != this ) {
				Invalidate();
				return;
			}
			m_pWindow = new CHotKeyWnd();
			ASSERT(m_pWindow);
			m_pWindow->Init(this);
			Invalidate();
		}

		if( event.Type == UIEVENT_KILLFOCUS && IsEnabled() ) 
		{
			Invalidate();
		}

		if( event.Type == UIEVENT_BUTTONDOWN || event.Type == UIEVENT_DBLCLICK || event.Type == UIEVENT_RBUTTONDOWN) 
		{
			if( IsEnabled() && !m_bReadOnly ) {
				GetManager()->ReleaseCapture();
				if( IsFocused() && m_pWindow == NULL ) {
					m_pWindow = new CHotKeyWnd();
					ASSERT(m_pWindow);
					m_pWindow->Init(this);
				}
			}
			return;
		}
		if( event.Type == UIEVENT_MOUSEMOVE ) 
		{
			return;
		}
		if( event.Type == UIEVENT_BUTTONUP ) 
		{
			return;
		}
		if( event.Type == UIEVENT_CONTEXTMENU )
		{
			return;
		}
		if( event.Type == UIEVENT_MOUSEENTER )
		{
			if( IsEnabled() ) {
				m_uButtonState |= UISTATE_HOT;
				Invalidate();
			}
			return;
		}
		if( event.Type == UIEVENT_MOUSELEAVE )
		{
			if( IsEnabled() ) {
				m_uButtonState &= ~UISTATE_HOT;
				Invalidate();
			}
			return;
		}
		CLabelUI::DoEvent(event);
	}

	void CHotKeyUI::SetEnabled(bool bEnable)
	{
		CControlUI::SetEnabled(bEnable);
		if( !IsEnabled() ) {
			m_uButtonState = 0;
		}
	}

	void CHotKeyUI::SetText(LPCTSTR pstrText)
	{
		m_sText = pstrText;
		if( m_pWindow != NULL ) Edit_SetText(*m_pWindow, m_sText.GetData());
		Invalidate();
	}

	LPCTSTR CHotKeyUI::GetImage()
	{
		return m_sImage.GetData();
	}

	void CHotKeyUI::SetImage(LPCTSTR pStrImage)
	{
		m_sImage = pStrImage;
		Invalidate();
	}

	LPCTSTR CHotKeyUI::GetHoverImage()
	{
		return m_sHoverImage.GetData();
	}

	void CHotKeyUI::SetHoverImage(LPCTSTR pStrImage)
	{
		m_sHoverImage = pStrImage;
		Invalidate();
	}

	LPCTSTR CHotKeyUI::GetFocusImage()
	{
		return m_sFocusImage.GetData();
	}

	void CHotKeyUI::SetFocusImage(LPCTSTR pStrImage)
	{
		m_sFocusImage = pStrImage;
		Invalidate();
	}

	LPCTSTR CHotKeyUI::GetDisabledImage()
	{
		return m_sDisabledImage.GetData();
	}

	void CHotKeyUI::SetDisabledImage(LPCTSTR pStrImage)
	{
		m_sDisabledImage = pStrImage;
		Invalidate();
	}

	void CHotKeyUI::SetNativeBackgroundColor(DWORD dwBackgroundColor)
	{
		m_dwHotKeybkColor = dwBackgroundColor;
		m_bNativeBkColorCustom = true;
		if( m_pWindow != NULL ) {
			HWND hWnd = m_pWindow->GetHWND();
			if( hWnd != NULL && ::IsWindow(hWnd) )
				::InvalidateRect(hWnd, NULL, TRUE);
		}
	}

	DWORD CHotKeyUI::GetNativeBackgroundColor() const
	{
		if( m_bNativeBkColorCustom ) return m_dwHotKeybkColor;
		return GetBackgroundColor();
	}

	void CHotKeyUI::SetPos(RECT rc, bool bNeedInvalidate)
	{
		CControlUI::SetPos(rc, bNeedInvalidate);
		if( m_pWindow != NULL ) {
			RECT rcPos = m_pWindow->CalPos();
			::SetWindowPos(m_pWindow->GetHWND(), NULL, rcPos.left, rcPos.top, rcPos.right - rcPos.left, 
				rcPos.bottom - rcPos.top, SWP_NOZORDER | SWP_NOACTIVATE);        
		}
	}

	void CHotKeyUI::SetVisible(bool bVisible)
	{
		CControlUI::SetVisible(bVisible);
		if( !IsVisible() && m_pWindow != NULL ) m_pManager->SetFocus(NULL);
	}

	void CHotKeyUI::SetInternVisible(bool bVisible)
	{
		CLabelUI::SetInternVisible(bVisible);
		if( !IsVisible() && m_pWindow != NULL && m_pManager != NULL ) m_pManager->SetFocus(NULL);
	}

	SIZE CHotKeyUI::EstimateSize(SIZE szAvailable)
	{
		if( m_cxyFixed.cy == 0 ) return CDuiSize(m_cxyFixed.cx, m_pManager->GetFontInfo(GetFont())->tm.tmHeight + 6);
		return CControlUI::EstimateSize(szAvailable);
	}

	void CHotKeyUI::SetAttribute(LPCTSTR pstrName, LPCTSTR pstrValue)
	{
		if( _tcscmp(pstrName, _T("image")) == 0 ) SetImage(pstrValue);
		else if( _tcscmp(pstrName, _T("image-hover")) == 0 ) SetHoverImage(pstrValue);
		else if( _tcscmp(pstrName, _T("image-focus")) == 0 ) SetFocusImage(pstrValue);
		else if( _tcscmp(pstrName, _T("image-disabled")) == 0 ) SetDisabledImage(pstrValue);
		else if( _tcscmp(pstrName, _T("readonly")) == 0 || _tcscmp(pstrName, _T("read-only")) == 0 ) {
			SetReadOnly(_tcsicmp(pstrValue, _T("true")) == 0 || _tcscmp(pstrValue, _T("1")) == 0
				|| _tcsicmp(pstrValue, _T("yes")) == 0);
		}
		else if( _tcscmp(pstrName, _T("native-background-color")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetNativeBackgroundColor(clrColor);
		}
		else CLabelUI::SetAttribute(pstrName, pstrValue);
	}

	void CHotKeyUI::PaintStatusImage(IRenderContext& ctx)
	{
		if( IsFocused() ) m_uButtonState |= UISTATE_FOCUSED;
		else m_uButtonState &= ~ UISTATE_FOCUSED;
		if( !IsEnabled() ) m_uButtonState |= UISTATE_DISABLED;
		else m_uButtonState &= ~ UISTATE_DISABLED;

		if( (m_uButtonState & UISTATE_DISABLED) != 0 ) {
			if( !m_sDisabledImage.IsEmpty() ) {
				if( !DrawImage(ctx, m_sDisabledImage.GetData()) ) {}
				else return;
			}
		}
		else if( (m_uButtonState & UISTATE_FOCUSED) != 0 ) {
			if( !m_sFocusImage.IsEmpty() ) {
				if( !DrawImage(ctx, m_sFocusImage.GetData()) ) {}
				else return;
			}
		}
		else if( (m_uButtonState & UISTATE_HOT) != 0 ) {
			if( !m_sHoverImage.IsEmpty() ) {
				if( !DrawImage(ctx, m_sHoverImage.GetData()) ) {}
				else return;
			}
		}

		if( !m_sImage.IsEmpty() ) {
			if( !DrawImage(ctx, m_sImage.GetData()) ) {}
			else return;
		}
	}

	void CHotKeyUI::PaintText(IRenderContext& ctx)
	{
		if( m_dwColor == 0 ) m_dwColor = m_pManager->GetDefaultFontColor();
		if( m_dwDisabledColor == 0 ) m_dwDisabledColor = m_pManager->GetDefaultDisabledColor();
		if( m_sText.IsEmpty() ) return;
		CDuiString sText = m_sText;
		RECT rc = m_rcItem;
		rc.left += m_rcTextPadding.left;
		rc.right -= m_rcTextPadding.right;
		rc.top += m_rcTextPadding.top;
		rc.bottom -= m_rcTextPadding.bottom;
		DWORD dwColor = m_dwColor;
		if(!IsEnabled())dwColor = m_dwDisabledColor;

		ctx.DrawText(rc, sText.GetData(), GetAdjustColor(dwColor), m_iFont, DT_SINGLELINE | m_uTextStyle);
	}

	DWORD CHotKeyUI::GetHotKey() const
	{
		return (MAKEWORD(m_wVirtualKeyCode, m_wModifiers));
	}

	void CHotKeyUI::GetHotKey(WORD &wVirtualKeyCode, WORD &wModifiers) const
	{
		wVirtualKeyCode = m_wVirtualKeyCode;
		wModifiers = m_wModifiers;
	}

	void CHotKeyUI::SetHotKey(WORD wVirtualKeyCode, WORD wModifiers)
	{
		m_wVirtualKeyCode = wVirtualKeyCode;
		m_wModifiers = wModifiers;
		m_sText = FormatHotKeyName(wVirtualKeyCode, wModifiers);
		if( m_sText.IsEmpty() )
			m_sText = _T("无");
		if( m_pWindow != NULL )
			m_pWindow->SetHotKey(wVirtualKeyCode, wModifiers);
		Invalidate();
	}

	CDuiString CHotKeyUI::FormatHotKeyName(WORD wVirtualKeyCode, WORD wModifiers)
	{
		auto keyName = [](UINT vk, BOOL fExtended) -> CDuiString {
			UINT nScanCode = ::MapVirtualKeyEx(vk, 0, ::GetKeyboardLayout(0));
			switch( vk ) {
			case VK_INSERT:
			case VK_DELETE:
			case VK_HOME:
			case VK_END:
			case VK_NEXT:
			case VK_PRIOR:
			case VK_LEFT:
			case VK_RIGHT:
			case VK_UP:
			case VK_DOWN:
				nScanCode |= 0x100;
				break;
			}
			if( fExtended )
				nScanCode |= 0x01000000L;
			TCHAR szStr[MAX_PATH] = { 0 };
			::GetKeyNameText(nScanCode << 16, szStr, MAX_PATH);
			return CDuiString(szStr);
		};

		CDuiString strKeyName;
		if( wVirtualKeyCode == 0 && wModifiers == 0 )
			return strKeyName;

		const TCHAR szPlus[] = _T(" + ");
		if( wModifiers & HOTKEYF_WIN ) {
			strKeyName += _T("Win");
			strKeyName += szPlus;
		}
		if( wModifiers & HOTKEYF_CONTROL ) {
			strKeyName += keyName(VK_CONTROL, FALSE);
			strKeyName += szPlus;
		}
		if( wModifiers & HOTKEYF_SHIFT ) {
			strKeyName += keyName(VK_SHIFT, FALSE);
			strKeyName += szPlus;
		}
		if( wModifiers & HOTKEYF_ALT ) {
			strKeyName += keyName(VK_MENU, FALSE);
			strKeyName += szPlus;
		}
		if( wVirtualKeyCode != 0 )
			strKeyName += keyName(wVirtualKeyCode, (wModifiers & HOTKEYF_EXT) != 0);
		return strKeyName;
	}

	UINT CHotKeyUI::HotKeyToRegisterMods(WORD wHotKeyModifiers, bool bNoRepeat)
	{
		// HOTKEYF_* 与 MOD_* 位图不同，不可直接强转
		UINT mods = 0;
		if( wHotKeyModifiers & HOTKEYF_ALT )     mods |= MOD_ALT;
		if( wHotKeyModifiers & HOTKEYF_CONTROL ) mods |= MOD_CONTROL;
		if( wHotKeyModifiers & HOTKEYF_SHIFT )   mods |= MOD_SHIFT;
		if( wHotKeyModifiers & HOTKEYF_WIN )     mods |= MOD_WIN;
		if( bNoRepeat ) mods |= MOD_NOREPEAT;
		return mods;
	}

	WORD CHotKeyUI::RegisterModsToHotKey(UINT uRegisterMods)
	{
		WORD mods = 0;
		if( uRegisterMods & MOD_ALT )     mods |= HOTKEYF_ALT;
		if( uRegisterMods & MOD_CONTROL ) mods |= HOTKEYF_CONTROL;
		if( uRegisterMods & MOD_SHIFT )   mods |= HOTKEYF_SHIFT;
		if( uRegisterMods & MOD_WIN )     mods |= HOTKEYF_WIN;
		return mods;
	}

	WORD CHotKeyUI::HotKeyCompareMask(WORD wModifiers)
	{
		return (WORD)(wModifiers & (HOTKEYF_SHIFT | HOTKEYF_CONTROL | HOTKEYF_ALT | HOTKEYF_WIN));
	}

	bool CHotKeyUI::IsSameHotKey(WORD vk1, WORD mod1, WORD vk2, WORD mod2)
	{
		return vk1 == vk2 && HotKeyCompareMask(mod1) == HotKeyCompareMask(mod2);
	}

	bool CHotKeyUI::IsLetterOrDigitKey(WORD vk)
	{
		if( vk >= '0' && vk <= '9' ) return true;
		if( vk >= 'A' && vk <= 'Z' ) return true;
		if( vk >= 'a' && vk <= 'z' ) return true;
		if( vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9 ) return true;
		return false;
	}

	bool CHotKeyUI::IsBareLetterOrDigit(WORD vk, WORD mod)
	{
		return HotKeyCompareMask(mod) == 0 && IsLetterOrDigitKey(vk);
	}

	namespace {

		struct HotKeyConflictFindCtx
		{
			WORD vk;
			WORD mod;
			CControlUI* pExclude;
		};

		static WORD NormalizeVkLetter(WORD vk)
		{
			if( vk >= 'a' && vk <= 'z' )
				return (WORD)(vk - 'a' + 'A');
			return vk;
		}

		static bool ConflictsWithAltShortcut(WORD vk, WORD mod, TCHAR ch)
		{
			if( ch == 0 ) return false;
			if( CHotKeyUI::HotKeyCompareMask(mod) != HOTKEYF_ALT ) return false;
			TCHAR up = ch;
			if( up >= _T('a') && up <= _T('z') )
				up = (TCHAR)(up - _T('a') + _T('A'));
			return NormalizeVkLetter(vk) == (WORD)up;
		}

		static CDuiString DescribeConflictControl(CControlUI* p)
		{
			if( p == NULL ) return _T("其他控件");
			CDuiString s = p->GetText();
			if( !s.IsEmpty() ) return s;
			s = p->GetName();
			if( !s.IsEmpty() ) return s;
			return _T("其他控件");
		}

		static CControlUI* CALLBACK FindHotKeyConflictProc(CControlUI* pThis, LPVOID pData)
		{
			HotKeyConflictFindCtx* ctx = (HotKeyConflictFindCtx*)pData;
			if( pThis == NULL || ctx == NULL ) return NULL;
			if( pThis == ctx->pExclude ) return NULL;

			CButtonUI* pBtn = static_cast<CButtonUI*>(pThis->GetInterface(DUI_CTR_BUTTON));
			if( pBtn != NULL && pBtn->HasShortcutKey() ) {
				WORD vk = 0, mod = 0;
				pBtn->GetShortcutKey(vk, mod);
				if( CHotKeyUI::IsSameHotKey(vk, mod, ctx->vk, ctx->mod) )
					return pThis;
			}

			if( ConflictsWithAltShortcut(ctx->vk, ctx->mod, pThis->GetShortcut()) )
				return pThis;

			return NULL;
		}

	} // namespace

	CControlUI* CHotKeyUI::FindShortcutConflict(CPaintManagerUI* pm, WORD vk, WORD mod,
		CControlUI* pExclude, CDuiString* pConflictText)
	{
		if( pm == NULL ) return NULL;
		if( vk == 0 && HotKeyCompareMask(mod) == 0 ) return NULL;

		CControlUI* pRoot = pm->GetRoot();
		if( pRoot == NULL ) return NULL;

		HotKeyConflictFindCtx ctx = { vk, mod, pExclude };
		CControlUI* pHit = pRoot->FindControl(FindHotKeyConflictProc, &ctx, UIFIND_ALL);
		if( pHit != NULL && pConflictText != NULL ) {
			CDuiString who = DescribeConflictControl(pHit);
			CDuiString key = FormatHotKeyName(vk, mod);
			pConflictText->Format(_T("快捷键「%s」已被「%s」占用，设置无效。"),
				key.IsEmpty() ? _T("?") : key.GetData(),
				who.GetData());
		}
		return pHit;
	}

}// Duilib