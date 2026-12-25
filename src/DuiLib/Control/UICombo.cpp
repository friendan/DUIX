#include "StdAfx.h"

namespace DuiLib {

	/////////////////////////////////////////////////////////////////////////////////////
	//
	//

	class CComboWnd : public CWindowWnd, public INotifyUI
	{
	public:
		void Init(CComboUI* pOwner);
		LPCTSTR GetWindowClassName() const override;
		void OnFinalMessage(HWND hWnd) override;

		LRESULT HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) override;
		void Notify(TNotifyUI& msg) override;

		void EnsureVisible(int iIndex);
		void Scroll(int dx, int dy);
		void DetachAndDestroy();

#if(_WIN32_WINNT >= 0x0501)
		UINT GetClassStyle() const override;
#endif
		bool IsHitItem(POINT ptMouse);
	public:
		CPaintManagerUI m_pm;
		CComboUI* m_pOwner;
		CVerticalLayoutUI* m_pLayout;
		int m_iOldSel;
		bool m_bHitItem;
	};

	void CComboWnd::Notify(TNotifyUI& msg)
	{
		if (msg.sType == _T("windowinit"))
		{
			EnsureVisible(m_iOldSel);
		}
		else if(msg.sType == _T("click") && msg.pSender != NULL && m_pOwner != NULL) {
			// 测试代码
			CDuiString sName = msg.pSender->GetName();
			CControlUI* pCtrl = msg.pSender;
			while(pCtrl != NULL) {
				IListItemUI* pListItem = (IListItemUI*)pCtrl->GetInterface(DUI_CTR_LISTITEM);
				if(pListItem != NULL ) {
					break;
				}
				pCtrl = pCtrl->GetParent();
			}
			if( m_pOwner->GetManager() != NULL ) m_pOwner->GetManager()->SendNotify(msg.pSender, DUI_MSGTYPE_CLICK, 0, 0);
		}
	}

	void CComboWnd::Init(CComboUI* pOwner)
	{
		m_bHitItem = false;
		m_pOwner = pOwner;
		m_pLayout = NULL;
		m_iOldSel = m_pOwner->GetCurSel();

		// Position the popup window in absolute space
		SIZE szDrop = m_pOwner->GetDropBoxSize();
		RECT rcPadding = m_pOwner->GetDropBoxPadding();
		RECT rcOwner = pOwner->GetPos();
		RECT rc = rcOwner;
		rc.top = rc.bottom;		// 父窗口left、bottom位置作为弹出窗口起点
		rc.bottom = rc.top + szDrop.cy;	// 计算弹出窗口高度
		if( szDrop.cx > 0 ) rc.right = rc.left + szDrop.cx;	// 计算弹出窗口宽度

		SIZE szAvailable = { rc.right - rc.left, rc.bottom - rc.top };
		int cyFixed = rcPadding.top;
		for( int it = 0; it < pOwner->GetCount(); it++ ) {
			CControlUI* pControl = static_cast<CControlUI*>(pOwner->GetItemAt(it));
			if( !pControl->IsVisible() ) continue;
			SIZE sz = pControl->EstimateSize(szAvailable);
			cyFixed += sz.cy;
		}
		cyFixed += 4;
		rc.bottom = rc.top + MIN(cyFixed, szDrop.cy);

		::MapWindowRect(pOwner->GetManager()->GetPaintWindow(), HWND_DESKTOP, &rc);

		MONITORINFO oMonitor = {};
		oMonitor.cbSize = sizeof(oMonitor);
		::GetMonitorInfo(::MonitorFromWindow(*this, MONITOR_DEFAULTTOPRIMARY), &oMonitor);
		CDuiRect rcWork = oMonitor.rcWork;
		if( rc.bottom > rcWork.bottom ) {
			rc.left = rcOwner.left;
			rc.right = rcOwner.right;
			if( szDrop.cx > 0 ) rc.right = rc.left + szDrop.cx;
			rc.top = rcOwner.top - MIN(cyFixed, szDrop.cy);
			rc.bottom = rcOwner.top;
			::MapWindowRect(pOwner->GetManager()->GetPaintWindow(), HWND_DESKTOP, &rc);
		}

		Create(pOwner->GetManager()->GetPaintWindow(), NULL, WS_POPUP, WS_EX_TOOLWINDOW, rc);
		// HACK: Don't deselect the parent's caption
		HWND hWndParent = m_hWnd;
		while( ::GetParent(hWndParent) != NULL ) hWndParent = ::GetParent(hWndParent);
		::ShowWindow(m_hWnd, SW_SHOW);
		::SendMessage(hWndParent, WM_NCACTIVATE, TRUE, 0L);
	}

	LPCTSTR CComboWnd::GetWindowClassName() const
	{
		return _T("ComboWnd");
	}

	void CComboWnd::OnFinalMessage(HWND hWnd)
	{
		if( m_pOwner != NULL ) {
			m_pOwner->m_pWindow = NULL;
			m_pOwner->m_uButtonState &= ~ UISTATE_PUSHED;
			m_pOwner->Invalidate();
		}
		DeleteSelf();
	}

	void CComboWnd::DetachAndDestroy()
	{
		m_pOwner = NULL;
		// 列表项归 Combo 所有，这里只摘引用（m_pLayout 的 AutoDestroy 为 false）
		if( m_pLayout != NULL ) m_pLayout->RemoveAll();
		if( ::IsWindow(m_hWnd) )
			::DestroyWindow(m_hWnd); // 同步 OnFinalMessage → DeleteSelf
		else
			DeleteSelf();
	}

	bool CComboWnd::IsHitItem(POINT ptMouse)
	{
		CControlUI* pControl = m_pm.FindControl(ptMouse);
		if(pControl != NULL) {
			LPVOID pInterface = pControl->GetInterface(DUI_CTR_SCROLLBAR);
			if(pInterface) return false;

			while(pControl != NULL) {
				IListItemUI* pListItem = (IListItemUI*)pControl->GetInterface(DUI_CTR_LISTITEM);
				if(pListItem != NULL ) {
					return true;
				}
				pControl = pControl->GetParent();
			}
		}
		
		return false;
	}

	LRESULT CComboWnd::HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam)
	{
		if( m_pOwner == NULL ) {
			// 已与 Combo 脱离，只走默认处理直到销毁
			return CWindowWnd::HandleMessage(uMsg, wParam, lParam);
		}
		if( uMsg == WM_CREATE ) {
			m_pm.SetForceUseSharedRes(true);
			m_pm.Init(m_hWnd);
			m_pm.SetLayered(true);
			// The trick is to add the items to the new container. Their owner gets
			// reassigned by this operation - which is why it is important to reassign
			// the items back to the righfull owner/manager when the window closes.
			m_pLayout = new CVerticalLayoutUI;
			m_pLayout->SetManager(&m_pm, NULL, true);
			LPCTSTR pDefaultAttributes = m_pOwner->GetManager()->GetDefaultAttributeList(_T("VerticalLayout"));
			if( pDefaultAttributes ) {
				m_pLayout->ApplyAttributeList(pDefaultAttributes);
			}
			m_pLayout->SetPadding(CDuiBox(1));
			DWORD dropBg = 0xFFFFFFFF;
			DWORD dropBd = 0xC6C7D2FF;
			CThemeManager* tm = CThemeManager::GetInstance();
			if( tm != NULL ) {
				CTheme* th = tm->GetCurrentTheme();
				if( th == NULL ) th = tm->FindTheme(tm->GetDefaultThemeId());
				if( th != NULL ) {
					dropBg = th->GetToken(_T("color-control-bg"), th->GetToken(_T("color-bg"), dropBg));
					dropBd = th->GetToken(_T("color-control-border"), th->GetToken(_T("color-border"), dropBd));
				}
			}
			m_pLayout->SetBackgroundColor(dropBg);
			m_pLayout->SetBorderColor(dropBd);
			m_pLayout->SetBorderWidth(1);
			m_pLayout->SetAutoDestroy(false);
			m_pLayout->EnableScrollBar();
			m_pLayout->ApplyAttributeList(m_pOwner->GetDropBoxAttributeList().GetData());
			for( int i = 0; i < m_pOwner->GetCount(); i++ ) {
				m_pLayout->Add(static_cast<CControlUI*>(m_pOwner->GetItemAt(i)));
			}
			CShadowUI *pShadow = m_pOwner->GetManager()->GetShadow();
			pShadow->CopyShadow(m_pm.GetShadow());
			m_pm.GetShadow()->ShowShadow(m_pOwner->IsShowShadow());
			m_pm.AttachDialog(m_pLayout);
			m_pm.AddNotifier(this);
			return 0;
		}
		else if( uMsg == WM_CLOSE ) {
			m_pOwner->SetManager(m_pOwner->GetManager(), m_pOwner->GetParent(), false);
			RECT rcNull = { 0 };
			for( int i = 0; i < m_pOwner->GetCount(); i++ ) static_cast<CControlUI*>(m_pOwner->GetItemAt(i))->SetPos(rcNull);
			m_pOwner->SetFocus();
		}
		else if( uMsg == WM_LBUTTONDOWN ) {
			POINT pt = { 0 };
			::GetCursorPos(&pt);
			::ScreenToClient(m_pm.GetPaintWindow(), &pt);
			m_bHitItem = IsHitItem(pt);
		}
		else if( uMsg == WM_LBUTTONUP ) {
			POINT pt = { 0 };
			::GetCursorPos(&pt);
			::ScreenToClient(m_pm.GetPaintWindow(), &pt);
			if(m_bHitItem && IsHitItem(pt)) {
				PostMessage(WM_KILLFOCUS);
			}
			m_bHitItem = false;
		}
		else if( uMsg == WM_KEYDOWN ) {
			switch( wParam ) {
			case VK_ESCAPE:
				m_pOwner->SelectItem(m_iOldSel, true);
				EnsureVisible(m_iOldSel);
				if( m_pOwner == NULL ) return 0;
			case VK_RETURN:
				PostMessage(WM_KILLFOCUS);
				break;
			default:
				TEventUI event;
				event.Type = UIEVENT_KEYDOWN;
				event.chKey = (TCHAR)wParam;
				m_pOwner->DoEvent(event);
				if( m_pOwner != NULL ) EnsureVisible(m_pOwner->GetCurSel());
				return 0;
			}
		}
		else if( uMsg == WM_MOUSEWHEEL ) {
			int zDelta = (int) (short) HIWORD(wParam);
			TEventUI event = { 0 };
			event.Type = UIEVENT_SCROLLWHEEL;
			event.wParam = MAKELPARAM(zDelta < 0 ? SB_LINEDOWN : SB_LINEUP, 0);
			event.lParam = lParam;
			event.dwTimestamp = ::GetTickCount();
			if(m_pOwner->GetScrollSelect()) {
				m_pOwner->DoEvent(event);
				if( m_pOwner != NULL ) EnsureVisible(m_pOwner->GetCurSel());
				return 0;
			}
			else {
				m_pLayout->DoEvent(event);
				return 0;
			}
		}
		else if( uMsg == WM_KILLFOCUS ) {
			if( m_hWnd != (HWND) wParam ) PostMessage(WM_CLOSE);
		}

		LRESULT lRes = 0;
		if( m_pm.MessageHandler(uMsg, wParam, lParam, lRes) ) return lRes;
		return CWindowWnd::HandleMessage(uMsg, wParam, lParam);
	}

	void CComboWnd::EnsureVisible(int iIndex)
	{
		if( m_pOwner == NULL || m_pLayout == NULL ) return;
		if( m_pOwner->GetCurSel() < 0 ) return;
		m_pLayout->FindSelectable(m_pOwner->GetCurSel(), false);
		CControlUI* pItem = m_pLayout->GetItemAt(iIndex);
		if( pItem == NULL ) return;
		RECT rcItem = pItem->GetPos();
		RECT rcList = m_pLayout->GetPos();
		CScrollBarUI* pHorizontalScrollBar = m_pLayout->GetHorizontalScrollBar();
		if( pHorizontalScrollBar && pHorizontalScrollBar->IsVisible() ) rcList.bottom -= pHorizontalScrollBar->GetFixedHeight();
		if( rcItem.top >= rcList.top && rcItem.bottom < rcList.bottom ) return;
		int dx = 0;
		if( rcItem.top < rcList.top ) dx = rcItem.top - rcList.top;
		if( rcItem.bottom > rcList.bottom ) dx = rcItem.bottom - rcList.bottom;
		Scroll(0, dx);
	}

	void CComboWnd::Scroll(int dx, int dy)
	{
		if( dx == 0 && dy == 0 ) return;
		SIZE sz = m_pLayout->GetScrollPos();
		m_pLayout->SetScrollPos(CDuiSize(sz.cx + dx, sz.cy + dy));
	}

#if(_WIN32_WINNT >= 0x0501)
	UINT CComboWnd::GetClassStyle() const
	{
		return __super::GetClassStyle();
		if(m_pOwner->IsShowShadow()) {
			return __super::GetClassStyle();

		}
		else {
			return __super::GetClassStyle() | CS_DROPSHADOW;
		}
	}
#endif
	////////////////////////////////////////////////////////
	IMPLEMENT_DUICONTROL(CComboUI)

	CComboUI::CComboUI() : m_pWindow(NULL)
		, m_iCurSel(-1)
		, m_dwColor(0)
		, m_dwDisabledColor(0)
		, m_iFont(-1)
		, m_uTextStyle(DT_CENTER | DT_VCENTER | DT_SINGLELINE)
		, m_bShowHtml(false)
		, m_bShowShadow(false)
		, m_uButtonState(0)
		, m_bScrollSelect(true)
		, m_bShowArrow(true)
		, m_bAutoWidth(false)
		, m_pArrowIcon(NULL)
	{
		m_szDropBox = CDuiSize(0, 150);
		// 默认文字边距左右对称；倒三角另占 GetArrowReserve()
		m_rcTextPadding = { 6, 0, 6, 0 };     // RECT: left, top, right, bottom
		::ZeroMemory(&m_rcDropBoxPadding, sizeof(m_rcDropBoxPadding));
		SetCursor(DUI_HAND);

		m_ListInfo.nColumns = 0;
		m_ListInfo.nFont = -1;
		m_ListInfo.uTextStyle = DT_VCENTER;
		m_ListInfo.dwColor = 0x000000FF;
		m_ListInfo.dwBackgroundColor = 0;
		m_ListInfo.bAlternateBk = false;
		m_ListInfo.dwAlternateBackgroundColor = 0;
		m_ListInfo.dwSelectedColor = 0x000000FF;
		m_ListInfo.dwSelectedBackgroundColor = 0xC1E3FFFF;
		m_ListInfo.dwHoverColor = 0x000000FF;
		m_ListInfo.dwHoverBackgroundColor = 0xE9F5FFFF;
		m_ListInfo.dwDisabledColor = 0xCCCCCCFF;
		m_ListInfo.dwDisabledBackgroundColor = 0xFFFFFFFF;
		m_ListInfo.dwLineColor = 0;
		m_ListInfo.bShowHtml = false;
		m_ListInfo.bMultiExpandable = false;
		m_ListInfo.rcTextPadding = { 6, 0, 6, 0 };   // RECT: left, top, right, bottom
		::ZeroMemory(&m_ListInfo.rcColumn, sizeof(m_ListInfo.rcColumn));

		m_pCompareFunc = NULL;
		m_compareData = NULL;
	}

	CComboUI::~CComboUI()
	{
		DestroyDropWindow();
		if( m_pArrowIcon != NULL ) {
			delete m_pArrowIcon;
			m_pArrowIcon = NULL;
		}
	}

	LPCTSTR CComboUI::GetClass() const
	{
		return _T("ComboUI");
	}

	LPVOID CComboUI::GetInterface(LPCTSTR pstrName)
	{
		if( _tcsicmp(pstrName, DUI_CTR_COMBO) == 0 ) return static_cast<CComboUI*>(this);
		if( _tcsicmp(pstrName, _T("IListOwner")) == 0 ) return static_cast<IListOwnerUI*>(this);
		return CContainerUI::GetInterface(pstrName);
	}

	UINT CComboUI::GetControlFlags() const
	{
		return UIFLAG_TABSTOP | UIFLAG_SETCURSOR;
	}

	void CComboUI::DoInit()
	{
	}

	void CComboUI::SetManager(CPaintManagerUI* pManager, CControlUI* pParent, bool bInit)
	{
		CContainerUI::SetManager(pManager, pParent, bInit);
		if( m_pArrowIcon != NULL )
			m_pArrowIcon->SetManager(pManager, this, bInit);
	}

	void CComboUI::EnsureArrowIcon()
	{
		if( m_pArrowIcon != NULL ) return;
		m_pArrowIcon = new CSvgBoxUI;
		m_pArrowIcon->SetMouseEnabled(false);
		m_pArrowIcon->SetAttribute(_T("lucide"), _T("chevron-down"));
		if( m_pManager != NULL )
			m_pArrowIcon->SetManager(m_pManager, this, false);
	}

	UINT CComboUI::GetListType()
	{
		return LT_COMBO;
	}

	TListInfoUI* CComboUI::GetListInfo()
	{
		return &m_ListInfo;
	}

	int CComboUI::GetCurSel() const
	{
		return m_iCurSel;
	}

	bool CComboUI::SelectItem(int iIndex, bool bTakeFocus)
	{
		if( iIndex == m_iCurSel ) return true;
		int iOldSel = m_iCurSel;
		if( m_iCurSel >= 0 ) {
			CControlUI* pControl = static_cast<CControlUI*>(m_items[m_iCurSel]);
			if( !pControl ) return false;
			IListItemUI* pListItem = static_cast<IListItemUI*>(pControl->GetInterface(_T("ListItem")));
			if( pListItem != NULL ) pListItem->Select(false);
			m_iCurSel = -1;
		}
		if( iIndex < 0 ) return false;
		if( m_items.GetSize() == 0 ) return false;
		if( iIndex >= m_items.GetSize() ) iIndex = m_items.GetSize() - 1;
		CControlUI* pControl = static_cast<CControlUI*>(m_items[iIndex]);
		if( !pControl || !pControl->IsEnabled() ) return false;
		IListItemUI* pListItem = static_cast<IListItemUI*>(pControl->GetInterface(_T("ListItem")));
		if( pListItem == NULL ) return false;
		m_iCurSel = iIndex;
		if( m_pWindow != NULL || bTakeFocus ) pControl->SetFocus();
		pListItem->Select(true);
		if( m_pManager != NULL ) m_pManager->SendNotify(this, DUI_MSGTYPE_ITEMSELECT, m_iCurSel, iOldSel);
		Invalidate();
		if( m_bAutoWidth ) NeedParentUpdate();

		return true;
	}

	bool CComboUI::SelectMultiItem(int iIndex, bool bTakeFocus)
	{
		return SelectItem(iIndex, bTakeFocus);
	}
	
	bool CComboUI::UnSelectItem(int iIndex, bool bOthers)
	{
		return false;
	}
		
	bool CComboUI::SetItemIndex(CControlUI* pControl, int iIndex)
	{
		int iOrginIndex = GetItemIndex(pControl);
		if( iOrginIndex == -1 ) return false;
		if( iOrginIndex == iIndex ) return true;

		IListItemUI* pSelectedListItem = NULL;
		if( m_iCurSel >= 0 ) pSelectedListItem = 
			static_cast<IListItemUI*>(GetItemAt(m_iCurSel)->GetInterface(_T("ListItem")));
		if( !CContainerUI::SetItemIndex(pControl, iIndex) ) return false;
		int iMinIndex = min(iOrginIndex, iIndex);
		int iMaxIndex = max(iOrginIndex, iIndex);
		for(int i = iMinIndex; i < iMaxIndex + 1; ++i) {
			CControlUI* p = GetItemAt(i);
			IListItemUI* pListItem = static_cast<IListItemUI*>(p->GetInterface(_T("ListItem")));
			if( pListItem != NULL ) {
				pListItem->SetIndex(i);
			}
		}
		if( m_iCurSel >= 0 && pSelectedListItem != NULL ) m_iCurSel = pSelectedListItem->GetIndex();
		return true;
	}

	bool CComboUI::Add(CControlUI* pControl)
	{
		IListItemUI* pListItem = static_cast<IListItemUI*>(pControl->GetInterface(_T("ListItem")));
		if( pListItem != NULL ) 
		{
			pListItem->SetOwner(this);
			pListItem->SetIndex(m_items.GetSize());
		}
		const bool ok = CContainerUI::Add(pControl);
		if( ok && m_bAutoWidth ) NeedParentUpdate();
		return ok;
	}

	bool CComboUI::AddAt(CControlUI* pControl, int iIndex)
	{
		if (!CContainerUI::AddAt(pControl, iIndex)) return false;

		// The list items should know about us
		IListItemUI* pListItem = static_cast<IListItemUI*>(pControl->GetInterface(_T("ListItem")));
		if( pListItem != NULL ) {
			pListItem->SetOwner(this);
			pListItem->SetIndex(iIndex);
		}

		for(int i = iIndex + 1; i < GetCount(); ++i) {
			CControlUI* p = GetItemAt(i);
			pListItem = static_cast<IListItemUI*>(p->GetInterface(_T("ListItem")));
			if( pListItem != NULL ) {
				pListItem->SetIndex(i);
			}
		}
		if( m_iCurSel >= iIndex ) m_iCurSel += 1;
		return true;
	}

	bool CComboUI::Remove(CControlUI* pControl)
	{
		int iIndex = GetItemIndex(pControl);
		if (iIndex == -1) return false;

		DestroyDropWindow();
		if (!CContainerUI::RemoveAt(iIndex)) return false;

		for(int i = iIndex; i < GetCount(); ++i) {
			CControlUI* p = GetItemAt(i);
			IListItemUI* pListItem = static_cast<IListItemUI*>(p->GetInterface(_T("ListItem")));
			if( pListItem != NULL ) {
				pListItem->SetIndex(i);
			}
		}

		if( iIndex == m_iCurSel && m_iCurSel >= 0 ) {
			int iSel = m_iCurSel;
			m_iCurSel = -1;
			SelectItem(FindSelectable(iSel, false));
		}
		else if( iIndex < m_iCurSel ) m_iCurSel -= 1;
		return true;
	}

	bool CComboUI::RemoveAt(int iIndex)
	{
		if (GetItemAt(iIndex) == NULL) return false;
		DestroyDropWindow();
		if (!CContainerUI::RemoveAt(iIndex)) return false;

		for(int i = iIndex; i < GetCount(); ++i) {
			CControlUI* p = GetItemAt(i);
			IListItemUI* pListItem = static_cast<IListItemUI*>(p->GetInterface(_T("ListItem")));
			if( pListItem != NULL ) pListItem->SetIndex(i);
		}

		if( iIndex == m_iCurSel && m_iCurSel >= 0 ) {
			int iSel = m_iCurSel;
			m_iCurSel = -1;
			SelectItem(FindSelectable(iSel, false));
		}
		else if( iIndex < m_iCurSel ) m_iCurSel -= 1;
		return true;
	}

	void CComboUI::RemoveAll()
	{
		DestroyDropWindow();
		m_iCurSel = -1;
		CContainerUI::RemoveAll();
	}

	void CComboUI::DoEvent(TEventUI& event)
	{
		if( !IsMouseEnabled() && event.Type > UIEVENT__MOUSEBEGIN && event.Type < UIEVENT__MOUSEEND ) {
			if( !BubbleEvent(event) ) CContainerUI::DoEvent(event);
			return;
		}

		if( event.Type == UIEVENT_SETFOCUS ) 
		{
			Invalidate();
		}
		if( event.Type == UIEVENT_KILLFOCUS ) 
		{
			Invalidate();
		}
		if( event.Type == UIEVENT_BUTTONDOWN )
		{
			if( IsEnabled() ) {
				Activate();
				m_uButtonState |= UISTATE_PUSHED | UISTATE_CAPTURED;
			}
			return;
		}
		if( event.Type == UIEVENT_BUTTONUP )
		{
			if( (m_uButtonState & UISTATE_CAPTURED) != 0 ) {
				m_uButtonState &= ~ UISTATE_CAPTURED;
				Invalidate();
			}
			return;
		}
		if( event.Type == UIEVENT_MOUSEMOVE )
		{
			return;
		}
		if( event.Type == UIEVENT_KEYDOWN )
		{
			if (!IsKeyboardEnabled())
			{
				return;
			}
			switch( event.chKey ) {
			case VK_F4:
				Activate();
				return;
			case VK_UP:
				SelectItem(FindSelectable(m_iCurSel - 1, false));
				return;
			case VK_DOWN:
				SelectItem(FindSelectable(m_iCurSel + 1, true));
				return;
			case VK_PRIOR:
				SelectItem(FindSelectable(m_iCurSel - 1, false));
				return;
			case VK_NEXT:
				SelectItem(FindSelectable(m_iCurSel + 1, true));
				return;
			case VK_HOME:
				SelectItem(FindSelectable(0, false));
				return;
			case VK_END:
				SelectItem(FindSelectable(GetCount() - 1, true));
				return;
			}
		}
		if( event.Type == UIEVENT_SCROLLWHEEL )
		{
			if(GetScrollSelect()) {
				bool bDownward = LOWORD(event.wParam) == SB_LINEDOWN;
				SelectItem(FindSelectable(m_iCurSel + (bDownward ? 1 : -1), bDownward));
			}
			return;
		}
		if( event.Type == UIEVENT_CONTEXTMENU )
		{
			return;
		}
		if( event.Type == UIEVENT_MOUSEENTER )
		{
			if( ::PtInRect(&m_rcItem, event.ptMouse ) ) {
				if( (m_uButtonState & UISTATE_HOT) == 0  )
					m_uButtonState |= UISTATE_HOT;
				Invalidate();
			}
			return;
		}
		if( event.Type == UIEVENT_MOUSELEAVE )
		{
			if( (m_uButtonState & UISTATE_HOT) != 0 ) {
				m_uButtonState &= ~UISTATE_HOT;
				Invalidate();
			}
			return;
		}
		CControlUI::DoEvent(event);
	}

	SIZE CComboUI::EstimateSize(SIZE szAvailable)
	{
		SIZE sz = CControlUI::EstimateSize(szAvailable);
		if( m_cxyFixed.cy == 0 && m_pManager != NULL )
			sz.cy = m_pManager->GetDefaultFontInfo()->tm.tmHeight + 12;
		if( m_bAutoWidth )
			sz.cx = CalcAutoWidth();
		return sz;
	}

	int CComboUI::GetArrowReserve() const
	{
		if( !m_bShowArrow ) return 0;
		if( !m_sImage.IsEmpty() ) return 0;
		int n = 14;
		if( m_pManager != NULL ) n = m_pManager->GetDPIObj()->Scale(n);
		return n;
	}

	int CComboUI::CalcAutoWidth() const
	{
		int maxW = 0;
		if( m_pManager != NULL ) {
			for( int i = 0; i < m_items.GetSize(); ++i ) {
				CControlUI* pControl = static_cast<CControlUI*>(m_items[i]);
				if( pControl == NULL || !pControl->IsVisible() ) continue;
				CDuiString sText = pControl->GetText();
				SIZE szText = RenderMeasureTextSize(const_cast<CPaintManagerUI*>(m_pManager),
					sText.GetData(), m_iFont, DT_SINGLELINE | DT_CALCRECT);
				int w = szText.cx;
				CListLabelElementUI* pLabel = static_cast<CListLabelElementUI*>(
					pControl->GetInterface(DUI_CTR_LISTLABELELEMENT));
				if( pLabel != NULL && pLabel->HasIcon() ) {
					int icon = pLabel->GetIconSize();
					if( icon <= 0 ) icon = 16;
					icon = m_pManager->GetDPIObj()->Scale(icon);
					w += icon + m_pManager->GetDPIObj()->Scale(6);
				}
				if( w > maxW ) maxW = w;
			}
		}
		RECT rcPad = GetPadding();
		RECT rcTextPad = GetTextPadding();
		int nExtra = m_pManager != NULL ? m_pManager->GetDPIObj()->Scale(4) : 4;
		return maxW + rcPad.left + rcPad.right + rcTextPad.left + rcTextPad.right
			+ GetArrowReserve() + nExtra;
	}

	void CComboUI::SetShowArrow(bool bShow)
	{
		if( m_bShowArrow == bShow ) return;
		m_bShowArrow = bShow;
		Invalidate();
		if( m_bAutoWidth ) NeedParentUpdate();
	}

	void CComboUI::SetAutoWidth(bool bAuto)
	{
		if( m_bAutoWidth == bAuto ) return;
		m_bAutoWidth = bAuto;
		NeedParentUpdate();
	}

	bool CComboUI::Activate()
	{
		if( !CControlUI::Activate() ) return false;
		if( m_pManager != NULL ) m_pManager->SendNotify(this, DUI_MSGTYPE_PREDROPDOWN);
		if( m_pWindow ) return true;
		m_pWindow = new CComboWnd();
		ASSERT(m_pWindow);
		m_pWindow->Init(this);
		if( m_pManager != NULL ) m_pManager->SendNotify(this, DUI_MSGTYPE_DROPDOWN);
		Invalidate();
		return true;
	}

	void CComboUI::DestroyDropWindow()
	{
		if( m_pWindow == NULL ) return;
		CComboWnd* pWnd = m_pWindow;
		m_pWindow = NULL;
		m_uButtonState &= ~UISTATE_PUSHED;
		// 列表项此刻挂在下拉窗的 PM 上，先还回来，否则它们析构时会访问已销毁的 PM
		SetManager(m_pManager, m_pParent, false);
		RECT rcNull = { 0 };
		for( int i = 0; i < m_items.GetSize(); i++ ) static_cast<CControlUI*>(m_items[i])->SetPos(rcNull, false);
		pWnd->DetachAndDestroy();
	}

	void CComboUI::SyncOpenDropShell()
	{
		if( m_pWindow == NULL || m_pWindow->m_pLayout == NULL ) return;
		DWORD dropBg = 0xFFFFFFFF;
		DWORD dropBd = 0xC6C7D2FF;
		CThemeManager* tm = CThemeManager::GetInstance();
		if( tm != NULL ) {
			CTheme* th = tm->GetCurrentTheme();
			if( th == NULL ) th = tm->FindTheme(tm->GetDefaultThemeId());
			if( th != NULL ) {
				dropBg = th->GetToken(_T("color-control-bg"), th->GetToken(_T("color-bg"), dropBg));
				dropBd = th->GetToken(_T("color-control-border"), th->GetToken(_T("color-border"), dropBd));
			}
		}
		m_pWindow->m_pLayout->SetBackgroundColor(dropBg);
		m_pWindow->m_pLayout->SetBorderColor(dropBd);
		m_pWindow->m_pLayout->Invalidate();
		m_pWindow->m_pm.NeedUpdate();
	}

	CDuiString CComboUI::GetText() const
	{
		if( m_iCurSel < 0 ) return CControlUI::GetText();

		CControlUI* pControl = static_cast<CControlUI*>(m_items[m_iCurSel]);
		return pControl->GetText();
	}

	void CComboUI::SetEnabled(bool bEnable)
	{
		CContainerUI::SetEnabled(bEnable);
		if( !IsEnabled() ) m_uButtonState = 0;
	}

	CDuiString CComboUI::GetDropBoxAttributeList()
	{
		return m_sDropBoxAttributes;
	}

	void CComboUI::SetDropBoxAttributeList(LPCTSTR pstrList)
	{
		m_sDropBoxAttributes = pstrList;
	}

	SIZE CComboUI::GetDropBoxSize() const
	{
		return m_szDropBox;
	}

	void CComboUI::SetDropBoxSize(SIZE szDropBox)
	{
		m_szDropBox = szDropBox;
	}

	RECT CComboUI::GetDropBoxPadding() const
	{
		return m_rcDropBoxPadding;
	}

	void CComboUI::SetDropBoxPadding(RECT rcDropBoxPadding)
	{
		m_rcDropBoxPadding = rcDropBoxPadding;
	}
	void CComboUI::SetTextStyle(UINT uStyle)
	{
		m_uTextStyle = uStyle;
		Invalidate();
	}

	UINT CComboUI::GetTextStyle() const
	{
		return m_uTextStyle;
	}

	void CComboUI::SetColor(DWORD dwColor)
	{
		m_dwColor = dwColor;
		Invalidate();
	}

	DWORD CComboUI::GetColor() const
	{
		return m_dwColor;
	}

	void CComboUI::SetDisabledColor(DWORD dwColor)
	{
		m_dwDisabledColor = dwColor;
		Invalidate();
	}

	DWORD CComboUI::GetDisabledColor() const
	{
		return m_dwDisabledColor;
	}

	void CComboUI::SetFont(int index)
	{
		m_iFont = index;
		Invalidate();
	}

	int CComboUI::GetFont() const
	{
		return m_iFont;
	}

	RECT CComboUI::GetTextPadding() const
	{
		RECT rcTextPadding = m_rcTextPadding;
		if(m_pManager != NULL) m_pManager->GetDPIObj()->Scale(&rcTextPadding);
		return rcTextPadding;
	}

	void CComboUI::SetTextPadding(RECT rc)
	{
		m_rcTextPadding = rc;
		Invalidate();
	}

	bool CComboUI::IsShowHtml()
	{
		return m_bShowHtml;
	}

	void CComboUI::SetShowHtml(bool bShowHtml)
	{
		if( m_bShowHtml == bShowHtml ) return;

		m_bShowHtml = bShowHtml;
		Invalidate();
	}

	bool CComboUI::IsShowShadow()
	{
		return m_bShowShadow;
	}

	void CComboUI::SetShowShadow(bool bShow)
	{
		if( m_bShowShadow == bShow ) return;

		m_bShowShadow = bShow;
		Invalidate();
	}

	LPCTSTR CComboUI::GetImage() const
	{
		return m_sImage.GetData();
	}

	void CComboUI::SetImage(LPCTSTR pStrImage)
	{
		m_sImage = pStrImage;
		Invalidate();
	}

	LPCTSTR CComboUI::GetHoverImage() const
	{
		return m_sHoverImage.GetData();
	}

	void CComboUI::SetHoverImage(LPCTSTR pStrImage)
	{
		m_sHoverImage = pStrImage;
		Invalidate();
	}

	LPCTSTR CComboUI::GetActiveImage() const
	{
		return m_sActiveImage.GetData();
	}

	void CComboUI::SetActiveImage(LPCTSTR pStrImage)
	{
		m_sActiveImage = pStrImage;
		Invalidate();
	}

	LPCTSTR CComboUI::GetFocusImage() const
	{
		return m_sFocusImage.GetData();
	}

	void CComboUI::SetFocusImage(LPCTSTR pStrImage)
	{
		m_sFocusImage = pStrImage;
		Invalidate();
	}

	LPCTSTR CComboUI::GetDisabledImage() const
	{
		return m_sDisabledImage.GetData();
	}

	void CComboUI::SetDisabledImage(LPCTSTR pStrImage)
	{
		m_sDisabledImage = pStrImage;
		Invalidate();
	}

	bool CComboUI::GetScrollSelect()
	{
		return m_bScrollSelect;
	}

	void CComboUI::SetScrollSelect(bool bScrollSelect)
	{
		m_bScrollSelect = bScrollSelect;
	}

	void CComboUI::SetItemFont(int index)
	{
		m_ListInfo.nFont = index;
		Invalidate();
	}

	void CComboUI::SetItemTextStyle(UINT uStyle)
	{
		m_ListInfo.uTextStyle = uStyle;
		Invalidate();
	}

	RECT CComboUI::GetItemTextPadding() const
	{
		return m_ListInfo.rcTextPadding;
	}

	void CComboUI::SetItemTextPadding(RECT rc)
	{
		m_ListInfo.rcTextPadding = rc;
		Invalidate();
	}

	void CComboUI::SetItemColor(DWORD dwColor)
	{
		m_ListInfo.dwColor = dwColor;
		Invalidate();
	}

	void CComboUI::SetItemBackgroundColor(DWORD dwBackgroundColor)
	{
		m_ListInfo.dwBackgroundColor = dwBackgroundColor;
	}

	void CComboUI::SetItemBkImage(LPCTSTR pStrImage)
	{
		m_ListInfo.sBkImage = pStrImage;
	}

	DWORD CComboUI::GetItemColor() const
	{
		return m_ListInfo.dwColor;
	}

	DWORD CComboUI::GetItemBackgroundColor() const
	{
		return m_ListInfo.dwBackgroundColor;
	}

	LPCTSTR CComboUI::GetItemBkImage() const
	{
		return m_ListInfo.sBkImage.GetData();
	}

	bool CComboUI::IsAlternateBk() const
	{
		return m_ListInfo.bAlternateBk;
	}

	void CComboUI::SetAlternateBk(bool bAlternateBk)
	{
		m_ListInfo.bAlternateBk = bAlternateBk;
	}

	DWORD CComboUI::GetAlternateBkColor() const
	{
		return m_ListInfo.dwAlternateBackgroundColor;
	}

	void CComboUI::SetAlternateBkColor(DWORD dwColor)
	{
		m_ListInfo.dwAlternateBackgroundColor = dwColor;
	}

	void CComboUI::SetSelectedItemColor(DWORD dwColor)
	{
		m_ListInfo.dwSelectedColor = dwColor;
	}

	void CComboUI::SetSelectedItemBackgroundColor(DWORD dwBackgroundColor)
	{
		m_ListInfo.dwSelectedBackgroundColor = dwBackgroundColor;
	}

	void CComboUI::SetSelectedItemImage(LPCTSTR pStrImage)
	{
		m_ListInfo.sSelectedImage = pStrImage;
	}

	DWORD CComboUI::GetSelectedItemColor() const
	{
		return m_ListInfo.dwSelectedColor;
	}

	DWORD CComboUI::GetSelectedItemBackgroundColor() const
	{
		return m_ListInfo.dwSelectedBackgroundColor;
	}

	LPCTSTR CComboUI::GetSelectedItemImage() const
	{
		return m_ListInfo.sSelectedImage.GetData();
	}

	void CComboUI::SetHoverItemColor(DWORD dwColor)
	{
		m_ListInfo.dwHoverColor = dwColor;
	}

	void CComboUI::SetHoverItemBackgroundColor(DWORD dwBackgroundColor)
	{
		m_ListInfo.dwHoverBackgroundColor = dwBackgroundColor;
	}

	void CComboUI::SetHoverItemImage(LPCTSTR pStrImage)
	{
		m_ListInfo.sHoverImage = pStrImage;
	}

	DWORD CComboUI::GetHoverItemColor() const
	{
		return m_ListInfo.dwHoverColor;
	}
	DWORD CComboUI::GetHoverItemBackgroundColor() const
	{
		return m_ListInfo.dwHoverBackgroundColor;
	}

	LPCTSTR CComboUI::GetHoverItemImage() const
	{
		return m_ListInfo.sHoverImage.GetData();
	}

	void CComboUI::SetDisabledItemColor(DWORD dwColor)
	{
		m_ListInfo.dwDisabledColor = dwColor;
	}

	void CComboUI::SetDisabledItemBackgroundColor(DWORD dwBackgroundColor)
	{
		m_ListInfo.dwDisabledBackgroundColor = dwBackgroundColor;
	}

	void CComboUI::SetDisabledItemImage(LPCTSTR pStrImage)
	{
		m_ListInfo.sDisabledImage = pStrImage;
	}

	DWORD CComboUI::GetDisabledItemColor() const
	{
		return m_ListInfo.dwDisabledColor;
	}

	DWORD CComboUI::GetDisabledItemBackgroundColor() const
	{
		return m_ListInfo.dwDisabledBackgroundColor;
	}

	LPCTSTR CComboUI::GetDisabledItemImage() const
	{
		return m_ListInfo.sDisabledImage.GetData();
	}

	DWORD CComboUI::GetItemLineColor() const
	{
		return m_ListInfo.dwLineColor;
	}

	void CComboUI::SetItemLineColor(DWORD dwLineColor)
	{
		m_ListInfo.dwLineColor = dwLineColor;
	}

	bool CComboUI::IsItemShowHtml()
	{
		return m_ListInfo.bShowHtml;
	}

	void CComboUI::SetItemShowHtml(bool bShowHtml)
	{
		if( m_ListInfo.bShowHtml == bShowHtml ) return;

		m_ListInfo.bShowHtml = bShowHtml;
		Invalidate();
	}

	void CComboUI::SetPos(RECT rc, bool bNeedInvalidate)
	{
		if(!::EqualRect(&rc, &m_rcItem)) {
			// 隐藏下拉窗口
			if(m_pWindow && ::IsWindow(m_pWindow->GetHWND())) m_pWindow->Close();
			// 所有元素大小置为0
			RECT rcNull = { 0 };
			for( int i = 0; i < m_items.GetSize(); i++ ) static_cast<CControlUI*>(m_items[i])->SetPos(rcNull);
			// 调整位置
			CControlUI::SetPos(rc, bNeedInvalidate);
		}
	}

	void CComboUI::Move(SIZE szOffset, bool bNeedInvalidate)
	{
		CControlUI::Move(szOffset, bNeedInvalidate);
	}
	void CComboUI::SetAttribute(LPCTSTR pstrName, LPCTSTR pstrValue)
	{
		if( _tcsicmp(pstrName, _T("text-align")) == 0 ) {
			if( _tcsstr(pstrValue, _T("left")) != NULL ) {
				m_uTextStyle &= ~(DT_CENTER | DT_RIGHT | DT_SINGLELINE);
				m_uTextStyle |= DT_LEFT;
			}
			if( _tcsstr(pstrValue, _T("center")) != NULL ) {
				m_uTextStyle &= ~(DT_LEFT | DT_RIGHT );
				m_uTextStyle |= DT_CENTER;
			}
			if( _tcsstr(pstrValue, _T("right")) != NULL ) {
				m_uTextStyle &= ~(DT_LEFT | DT_CENTER | DT_SINGLELINE);
				m_uTextStyle |= DT_RIGHT;
			}
		}
		else if( _tcsicmp(pstrName, _T("vertical-align")) == 0 ) {
			if( _tcsstr(pstrValue, _T("top")) != NULL ) {
				m_uTextStyle &= ~(DT_BOTTOM | DT_VCENTER);
				m_uTextStyle |= (DT_TOP | DT_SINGLELINE);
			}
			if( _tcsstr(pstrValue, _T("vcenter")) != NULL || _tcsstr(pstrValue, _T("middle")) != NULL ) {
				m_uTextStyle &= ~(DT_TOP | DT_BOTTOM );            
				m_uTextStyle |= (DT_VCENTER | DT_SINGLELINE);
			}
			if( _tcsstr(pstrValue, _T("bottom")) != NULL ) {
				m_uTextStyle &= ~(DT_TOP | DT_VCENTER);
				m_uTextStyle |= (DT_BOTTOM | DT_SINGLELINE);
			}
		}
		else if( _tcsicmp(pstrName, _T("text-overflow")) == 0 ) {
			if( _tcsicmp(pstrValue, _T("ellipsis")) == 0 ) m_uTextStyle |= DT_END_ELLIPSIS;
			else m_uTextStyle &= ~DT_END_ELLIPSIS;
		}   
		else if( _tcsicmp(pstrName, _T("word-break")) == 0 ) {
			if( _tcsicmp(pstrValue, _T("break-word")) == 0 || _tcsicmp(pstrValue, _T("break-all")) == 0 ) {
				m_uTextStyle &= ~DT_SINGLELINE;
				m_uTextStyle |= DT_WORDBREAK | DT_EDITCONTROL;
			}
			else {
				m_uTextStyle &= ~DT_WORDBREAK & ~DT_EDITCONTROL;
				m_uTextStyle |= DT_SINGLELINE;
			}
		}    
		else if( _tcsicmp(pstrName, _T("font-family")) == 0 || _tcsicmp(pstrName, _T("font-size")) == 0 ) {
			// Combo 无独立 CSS 字体缓存；单属性时用当前/默认字体补齐另一半
			CDuiString sFamily;
			int nSize = 0;
			if( _tcsicmp(pstrName, _T("font-family")) == 0 ) sFamily = pstrValue ? pstrValue : _T("");
			else {
				LPTSTR pEnd = NULL;
				long v = _tcstol(pstrValue, &pEnd, 10);
				if( pEnd != pstrValue && v > 0 ) nSize = (int)v;
			}
			if( m_pManager != NULL ) {
				TFontInfo* pInfo = m_pManager->GetFontInfo(m_iFont);
				if( pInfo == NULL ) pInfo = m_pManager->GetDefaultFontInfo();
				if( pInfo != NULL ) {
					if( sFamily.IsEmpty() ) sFamily = pInfo->sFontName;
					if( nSize <= 0 ) nSize = pInfo->iSize;
				}
				if( sFamily.IsEmpty() ) sFamily = _T("Microsoft YaHei UI");
				if( nSize <= 0 ) nSize = 12;
				int id = m_pManager->EnsureFont(sFamily.GetData(), nSize, false, false, false, false);
				if( id >= 0 ) SetFont(id);
			}
		}
		else if( _tcsicmp(pstrName, _T("color")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetColor(clrColor);
		}
		else if( _tcsicmp(pstrName, _T("color-disabled")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetDisabledColor(clrColor);
		}
		else if( _tcsicmp(pstrName, _T("showhtml")) == 0 ) SetShowHtml(_tcsicmp(pstrValue, _T("true")) == 0);
		else if( _tcsicmp(pstrName, _T("drop-shadow")) == 0 ) SetShowShadow(_tcsicmp(pstrValue, _T("true")) == 0);
		else if( _tcsicmp(pstrName, _T("image")) == 0 ) SetImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("image-hover")) == 0 ) SetHoverImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("image-active")) == 0 ) SetActiveImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("image-focus")) == 0 ) SetFocusImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("image-disabled")) == 0 ) SetDisabledImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("scroll-select")) == 0 ) SetScrollSelect(_tcsicmp(pstrValue, _T("true")) == 0);
		else if( _tcsicmp(pstrName, _T("show-arrow")) == 0 ) SetShowArrow(_tcsicmp(pstrValue, _T("true")) == 0);
		else if( _tcsicmp(pstrName, _T("auto-width")) == 0 ) SetAutoWidth(_tcsicmp(pstrValue, _T("true")) == 0);
		else if( _tcsicmp(pstrName, _T("drop-box")) == 0 ) SetDropBoxAttributeList(pstrValue);
		else if( _tcsicmp(pstrName, _T("drop-box-size")) == 0)
		{
			SIZE szDropBoxSize = { 0 };
			LPTSTR pstr = NULL;
			szDropBoxSize.cx = _tcstol(pstrValue, &pstr, 10);  ASSERT(pstr);    
			szDropBoxSize.cy = _tcstol(pstr + 1, &pstr, 10);    ASSERT(pstr);    
			SetDropBoxSize(szDropBoxSize);
		}
		else if( _tcsicmp(pstrName, _T("drop-box-padding")) == 0 ) {
			RECT rcDropBoxPadding = { 0 };
			if( ParseCssBoxToRect(pstrValue, rcDropBoxPadding) )
				SetDropBoxPadding(rcDropBoxPadding);
		}
		else if( _tcsicmp(pstrName, _T("item-font-family")) == 0 || _tcsicmp(pstrName, _T("item-font-size")) == 0 || _tcsicmp(pstrName, _T("item-font-weight")) == 0 ) {
			if( m_pManager == NULL ) { /* skip */ }
			else {
				CDuiString sFamily;
				int nSize = 0;
				bool bBold = false;
				TFontInfo* pInfo = m_pManager->GetFontInfo(m_ListInfo.nFont);
				if( pInfo == NULL ) pInfo = m_pManager->GetDefaultFontInfo();
				if( pInfo != NULL ) {
					sFamily = pInfo->sFontName;
					nSize = pInfo->iSize;
					bBold = pInfo->bBold;
				}
				if( _tcsicmp(pstrName, _T("item-font-family")) == 0 ) sFamily = pstrValue ? pstrValue : _T("");
				else if( _tcsicmp(pstrName, _T("item-font-size")) == 0 ) {
					LPTSTR pEnd = NULL;
					long v = _tcstol(pstrValue, &pEnd, 10);
					if( pEnd != pstrValue && v > 0 ) nSize = (int)v;
				}
				else if( !ParseCssFontWeightBold(pstrValue, bBold) ) {
					bBold = false;
				}
				if( sFamily.IsEmpty() ) sFamily = _T("Microsoft YaHei UI");
				if( nSize <= 0 ) nSize = 12;
				int id = m_pManager->EnsureFont(sFamily.GetData(), nSize, bBold, false, false, false);
				if( id >= 0 ) SetItemFont(id);
			}
		}
		else if( _tcsicmp(pstrName, _T("item-text-align")) == 0 ) {
			if( _tcsstr(pstrValue, _T("left")) != NULL ) {
				m_ListInfo.uTextStyle &= ~(DT_CENTER | DT_RIGHT);
				m_ListInfo.uTextStyle |= DT_LEFT;
			}
			if( _tcsstr(pstrValue, _T("center")) != NULL ) {
				m_ListInfo.uTextStyle &= ~(DT_LEFT | DT_RIGHT);
				m_ListInfo.uTextStyle |= DT_CENTER;
			}
			if( _tcsstr(pstrValue, _T("right")) != NULL ) {
				m_ListInfo.uTextStyle &= ~(DT_LEFT | DT_CENTER);
				m_ListInfo.uTextStyle |= DT_RIGHT;
			}
		}
		else if( _tcsicmp(pstrName, _T("item-vertical-align")) == 0 ) {
			if( _tcsstr(pstrValue, _T("top")) != NULL ) {
				m_ListInfo.uTextStyle &= ~(DT_VCENTER | DT_BOTTOM);
				m_ListInfo.uTextStyle |= DT_TOP;
			}
			if( _tcsstr(pstrValue, _T("vcenter")) != NULL || _tcsstr(pstrValue, _T("middle")) != NULL ) {
				m_ListInfo.uTextStyle &= ~(DT_TOP | DT_BOTTOM | DT_WORDBREAK);
				m_ListInfo.uTextStyle |= DT_VCENTER | DT_SINGLELINE;
			}
			if( _tcsstr(pstrValue, _T("bottom")) != NULL ) {
				m_ListInfo.uTextStyle &= ~(DT_TOP | DT_VCENTER);
				m_ListInfo.uTextStyle |= DT_BOTTOM;
			}
		}
		else if( _tcsicmp(pstrName, _T("item-text-overflow")) == 0 ) {
			if( _tcsicmp(pstrValue, _T("ellipsis")) == 0 ) m_ListInfo.uTextStyle |= DT_END_ELLIPSIS;
			else m_ListInfo.uTextStyle &= ~DT_END_ELLIPSIS;
		}   
		else if( _tcsicmp(pstrName, _T("item-padding")) == 0 ) {
			RECT rcTextPadding = { 0 };
			if( ParseCssBoxToRect(pstrValue, rcTextPadding) )
				SetItemTextPadding(rcTextPadding);
		}
		else if( _tcsicmp(pstrName, _T("item-color")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetItemColor(clrColor);
		}
		else if( _tcsicmp(pstrName, _T("item-background-color")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetItemBackgroundColor(clrColor);
		}
		else if( _tcsicmp(pstrName, _T("item-background-image")) == 0 ) SetItemBkImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("item-alternate-background")) == 0 ) SetAlternateBk(_tcsicmp(pstrValue, _T("true")) == 0);
		else if( _tcsicmp(pstrName, _T("item-alternate-background-color")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetAlternateBkColor(clrColor);
			if( clrColor != 0 ) SetAlternateBk(true);
		}
		else if( _tcsicmp(pstrName, _T("item-color-selected")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetSelectedItemColor(clrColor);
		}
		else if( _tcsicmp(pstrName, _T("item-background-color-selected")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetSelectedItemBackgroundColor(clrColor);
		}
		else if( _tcsicmp(pstrName, _T("item-image-selected")) == 0 ) SetSelectedItemImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("item-color-hover")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetHoverItemColor(clrColor);
		}
		else if( _tcsicmp(pstrName, _T("item-background-color-hover")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetHoverItemBackgroundColor(clrColor);
		}
		else if( _tcsicmp(pstrName, _T("item-image-hover")) == 0 ) SetHoverItemImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("item-color-disabled")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetDisabledItemColor(clrColor);
		}
		else if( _tcsicmp(pstrName, _T("item-background-color-disabled")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetDisabledItemBackgroundColor(clrColor);
		}
		else if( _tcsicmp(pstrName, _T("item-image-disabled")) == 0 ) SetDisabledItemImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("item-line-color")) == 0 ) {
			DWORD clrColor = 0;
			if( !ParseColorString(pstrValue, clrColor) ) clrColor = 0;
			SetItemLineColor(clrColor);
		}
		else if( _tcsicmp(pstrName, _T("item-show-html")) == 0 ) SetItemShowHtml(_tcsicmp(pstrValue, _T("true")) == 0);
		else CContainerUI::SetAttribute(pstrName, pstrValue);
	}

	bool CComboUI::DoPaint(IRenderContext& ctx, const RECT& rcPaint, CControlUI* pStopControl)
	{
		return CControlUI::DoPaint(ctx, rcPaint, pStopControl);
	}

	void CComboUI::PaintStatusImage(IRenderContext& ctx)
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
		else if( (m_uButtonState & UISTATE_PUSHED) != 0 ) {
			if( !m_sActiveImage.IsEmpty() ) {
				if( !DrawImage(ctx, m_sActiveImage.GetData()) ) {}
				else return;
			}
		}
		else if( (m_uButtonState & UISTATE_HOT) != 0 ) {
			if( !m_sHoverImage.IsEmpty() ) {
				if( !DrawImage(ctx, m_sHoverImage.GetData()) ) {}
				else return;
			}
		}
		else if( (m_uButtonState & UISTATE_FOCUSED) != 0 ) {
			if( !m_sFocusImage.IsEmpty() ) {
				if( !DrawImage(ctx, m_sFocusImage.GetData()) ) {}
				else return;
			}
		}

		if( !m_sImage.IsEmpty() ) {
			if( !DrawImage(ctx, m_sImage.GetData()) ) {}
			else return;
		}

		// 无自定义状态图时用内置 lucide chevron-down
		if( m_bShowArrow ) {
			RECT rcPad = GetPadding();
			int aw = GetArrowReserve();
			if( aw <= 0 ) aw = (m_pManager != NULL) ? m_pManager->GetDPIObj()->Scale(14) : 14;
			RECT rcArrow = m_rcItem;
			rcArrow.right -= rcPad.right;
			rcArrow.left = rcArrow.right - aw;
			if( rcArrow.left < m_rcItem.left + rcPad.left )
				rcArrow.left = m_rcItem.left + rcPad.left;
			// 图标略小于热区，垂直居中
			int icon = (m_pManager != NULL) ? m_pManager->GetDPIObj()->Scale(12) : 12;
			if( icon > aw ) icon = aw;
			int ix = (rcArrow.left + rcArrow.right - icon) / 2;
			int iy = (rcArrow.top + rcArrow.bottom - icon) / 2;
			RECT rcIcon = { ix, iy, ix + icon, iy + icon };

			DWORD dwColor = IsEnabled() ? m_dwColor : m_dwDisabledColor;
			if( dwColor == 0 && m_pManager != NULL )
				dwColor = IsEnabled() ? m_pManager->GetDefaultFontColor()
					: m_pManager->GetDefaultDisabledColor();

			EnsureArrowIcon();
			if( m_pArrowIcon != NULL ) {
				m_pArrowIcon->SetEnabled(IsEnabled());
				m_pArrowIcon->SetColor(GetAdjustColor(dwColor), false);
				m_pArrowIcon->SetHoverColor(0, false);
				m_pArrowIcon->SetActiveColor(0, false);
				m_pArrowIcon->SetDisabledColor(0, false);
				m_pArrowIcon->SetPos(rcIcon, false);
				m_pArrowIcon->PaintIcon(ctx, m_rcPaint);
			}
		}
	}

	void CComboUI::PaintText(IRenderContext& ctx)
	{
		if( m_dwColor == 0 ) m_dwColor = m_pManager->GetDefaultFontColor();
		if( m_dwDisabledColor == 0 ) m_dwDisabledColor = m_pManager->GetDefaultDisabledColor();

		RECT rc = m_rcItem;
		RECT rcPad = GetPadding();
		RECT rcTextPad = GetTextPadding();
		rc.left += rcPad.left + rcTextPad.left;
		rc.right -= rcPad.right + rcTextPad.right + GetArrowReserve();
		rc.top += rcPad.top + rcTextPad.top;
		rc.bottom -= rcPad.bottom + rcTextPad.bottom;

		DWORD clrColor = IsEnabled() ? m_dwColor : m_dwDisabledColor;

		// 选中项为 ListLabel 且带图标时：闭合态一并绘制（与下拉项一致）
		if( m_iCurSel >= 0 ) {
			CControlUI* pSel = GetItemAt(m_iCurSel);
			CListLabelElementUI* pLabel = (pSel != NULL)
				? static_cast<CListLabelElementUI*>(pSel->GetInterface(DUI_CTR_LISTLABELELEMENT))
				: NULL;
			if( pLabel != NULL && pLabel->HasIcon() ) {
				UINT uStyle = m_uTextStyle;
				if( (uStyle & (DT_VCENTER | DT_BOTTOM | DT_TOP)) == 0 )
					uStyle |= DT_VCENTER;
				pLabel->PaintIconAndText(ctx, rc, m_rcPaint, clrColor, m_iFont, uStyle, m_bShowHtml);
				return;
			}
		}

		CDuiString sText = GetText();
		if( sText.IsEmpty() ) return;

		int nLinks = 0;
		if( m_bShowHtml )
			ctx.DrawHtmlText(rc, sText.GetData(), GetAdjustColor(clrColor), NULL, NULL, nLinks, m_iFont, m_uTextStyle);
		else
			ctx.DrawText(rc, sText.GetData(), GetAdjustColor(clrColor), m_iFont, m_uTextStyle);
	}

	BOOL CComboUI::SortItems(PULVCompareFunc pfnCompare, UINT_PTR dwData)
	{
		if (!pfnCompare)
			return FALSE;
		m_pCompareFunc = pfnCompare;
		m_compareData = dwData;

		CControlUI* pSel = GetItemAt(m_iCurSel);
		qsort_s(m_items.GetData(), m_items.GetSize(), sizeof(CControlUI*), CComboUI::ItemComareFunc, this);
		ReindexAfterSort(pSel);
		return TRUE;
	}

	void CComboUI::ReindexAfterSort(CControlUI* pSel)
	{
		// 选中项跟着控件走：只改下标，不重发 ITEMSELECT
		m_iCurSel = -1;
		for (int i = 0; i < m_items.GetSize(); ++i)
		{
			CControlUI* pControl = static_cast<CControlUI*>(m_items[i]);
			IListItemUI* pItem = (IListItemUI*)(pControl->GetInterface(TEXT("ListItem")));
			if (pItem) pItem->SetIndex(i);
			if (pControl == pSel) m_iCurSel = i;
		}

		if (m_pManager)
		{
			SetPos(GetPos());
			Invalidate();
		}
	}

	static int __cdecl ComareFunc(void* pvlocale, const void* item1, const void* item2)
	{
		CComboUI* pThis = (CComboUI*)pvlocale;

		if (!pThis || !item1 || !item2)
			return 0;

		CControlUI* pControl1 = *(CControlUI**)item1;
		CControlUI* pControl2 = *(CControlUI**)item2;
		if (!pControl1 || !pControl2)
		{
			return 0;
		}
		return pControl1->GetText().Compare(pControl2->GetText().GetData());
	}

	void CComboUI::SortItems()
	{
		CControlUI* pSel = GetItemAt(m_iCurSel);
		qsort_s(m_items.GetData(), m_items.GetSize(), sizeof(CControlUI*), ComareFunc, this);
		ReindexAfterSort(pSel);
	}

	int __cdecl CComboUI::ItemComareFunc(void* pvlocale, const void* item1, const void* item2)
	{
		CComboUI* pThis = (CComboUI*)pvlocale;
		if (!pThis || !item1 || !item2)
			return 0;
		return pThis->ItemComareFunc(item1, item2);
	}

	int __cdecl CComboUI::ItemComareFunc(const void* item1, const void* item2)
	{
		if (!m_pCompareFunc)
		{
			return 0;
		}
		CControlUI* pControl1 = *(CControlUI**)item1;
		CControlUI* pControl2 = *(CControlUI**)item2;
		return m_pCompareFunc((UINT_PTR)pControl1, (UINT_PTR)pControl2, m_compareData);
	}
} // namespace DuiLib
