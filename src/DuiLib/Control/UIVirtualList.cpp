#include "StdAfx.h"
#include "UIVirtualList.h"

namespace DuiLib
{
	IMPLEMENT_DUICONTROL(CVirtualListUI)

	CVirtualListUI::CVirtualListUI()
		: m_nItemCount(0)
		, m_nItemHeight(28)
		, m_iCurSel(-1)
		, m_iHoverIndex(-1)
		, m_pCallback(NULL)
		, m_iItemFont(-1)
		, m_uItemTextStyle(DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS)
		, m_dwItemColor(0x333333FF)
		, m_dwItemBackgroundColor(0)
		, m_dwItemHoverColor(0)
		, m_dwItemHoverBackgroundColor(0xE6F4FFFF)
		, m_dwItemSelectedColor(0)
		, m_dwItemSelectedBackgroundColor(0xBAE0FFFF)
		, m_dwItemDisabledColor(0xBFBFBFFF)
		, m_dwItemDisabledBackgroundColor(0)
		, m_dwItemLineColor(0xF0F0F0FF)
		, m_dwItemAlternateBackgroundColor(0xFAFAFAFF)
		, m_bAlternateBk(false)
		, m_bShowRowLine(false)
		, m_bShowHtml(false)
		, m_pHeader(NULL)
		, m_pEmpty(NULL)
		, m_cyHeader(0)
		, m_cxColumns(0)
		, m_nColumns(0)
		, m_bShowColumnLine(false)
		, m_bShowHeaderColumnLine(true)
	{
		::ZeroMemory(m_rcColumn, sizeof(m_rcColumn));
		m_rcItemPadding.left = 12;
		m_rcItemPadding.top = 0;
		m_rcItemPadding.right = 12;
		m_rcItemPadding.bottom = 0;
		SetScrollStepSize(m_nItemHeight);
	}

	CVirtualListUI::~CVirtualListUI()
	{
		m_pCallback = NULL;
	}

	void CVirtualListUI::SetManager(CPaintManagerUI* pManager, CControlUI* pParent, bool bInit)
	{
		CContainerUI::SetManager(pManager, pParent, bInit);
		if( bInit ) {
			const bool bHasCols = (m_pHeader != NULL && m_pHeader->GetCount() > 0);
			EnableScrollBar(true, bHasCols || m_pHorizontalScrollBar != NULL);
			SyncScrollLineSize();
		}
	}

	LPCTSTR CVirtualListUI::GetClass() const
	{
		return _T("VirtualListUI");
	}

	LPVOID CVirtualListUI::GetInterface(LPCTSTR pstrName)
	{
		if( _tcsicmp(pstrName, DUI_CTR_VIRTUALLIST) == 0 ) return static_cast<CVirtualListUI*>(this);
		return CContainerUI::GetInterface(pstrName);
	}

	UINT CVirtualListUI::GetControlFlags() const
	{
		if( !IsEnabled() ) return CControlUI::GetControlFlags();
		return UIFLAG_SETCURSOR | UIFLAG_TABSTOP;
	}

	void CVirtualListUI::SetItemCount(int nCount)
	{
		if( nCount < 0 ) nCount = 0;
		if( m_nItemCount == nCount ) return;
		m_nItemCount = nCount;
		if( m_iCurSel >= m_nItemCount ) m_iCurSel = m_nItemCount > 0 ? m_nItemCount - 1 : -1;
		if( m_iHoverIndex >= m_nItemCount ) m_iHoverIndex = -1;
		UpdateEmptyVisibility();
		NeedUpdate();
	}

	int CVirtualListUI::GetItemCount() const
	{
		return m_nItemCount;
	}

	void CVirtualListUI::SetItemHeight(int nHeight)
	{
		if( nHeight < 1 ) nHeight = 1;
		if( m_nItemHeight == nHeight ) return;
		m_nItemHeight = nHeight;
		SetScrollStepSize(m_nItemHeight);
		SyncScrollLineSize();
		NeedUpdate();
	}

	int CVirtualListUI::GetItemHeight() const
	{
		return m_nItemHeight;
	}

	void CVirtualListUI::SetCallback(IVirtualListCallback* pCallback)
	{
		m_pCallback = pCallback;
		Invalidate();
	}

	IVirtualListCallback* CVirtualListUI::GetCallback() const
	{
		return m_pCallback;
	}

	int CVirtualListUI::GetScaledItemHeight() const
	{
		int h = m_nItemHeight;
		if( m_pManager != NULL ) h = m_pManager->GetDPIObj()->Scale(h);
		return h > 1 ? h : 1;
	}

	void CVirtualListUI::SyncScrollLineSize()
	{
		if( m_pVerticalScrollBar != NULL )
			m_pVerticalScrollBar->SetLineSize(GetScaledItemHeight());
	}

	RECT CVirtualListUI::GetContentRect() const
	{
		RECT rc = m_rcItem;
		RECT rcPadding = GetPadding();
		rc.left += rcPadding.left;
		rc.top += rcPadding.top;
		rc.right -= rcPadding.right;
		rc.bottom -= rcPadding.bottom;
		if( m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible() )
			rc.right -= m_pVerticalScrollBar->GetFixedWidth();
		if( m_pHorizontalScrollBar && m_pHorizontalScrollBar->IsVisible() )
			rc.bottom -= m_pHorizontalScrollBar->GetFixedHeight();
		return rc;
	}

	RECT CVirtualListUI::GetListClientRect() const
	{
		RECT rc = GetContentRect();
		rc.top += m_cyHeader;
		if( rc.top > rc.bottom ) rc.top = rc.bottom;
		return rc;
	}

	RECT CVirtualListUI::GetColumnRect(int iCol) const
	{
		RECT rc = { 0, 0, 0, 0 };
		if( iCol < 0 || iCol >= m_nColumns ) return rc;
		return m_rcColumn[iCol];
	}

	void CVirtualListUI::SetShowColumnLine(bool bShow)
	{
		if( m_bShowColumnLine == bShow ) return;
		m_bShowColumnLine = bShow;
		Invalidate();
	}

	void CVirtualListUI::SetHeaderShowColumnLine(bool bShow)
	{
		if( m_bShowHeaderColumnLine == bShow ) return;
		m_bShowHeaderColumnLine = bShow;
		if( m_pHeader != NULL ) m_pHeader->Invalidate();
		Invalidate();
	}

	void CVirtualListUI::LayoutHeader()
	{
		m_nColumns = 0;
		if( m_pHeader == NULL || !m_pHeader->IsVisible() || m_pHeader->GetCount() == 0 ) return;

		RECT rc = GetContentRect();
		int cxClient = rc.right - rc.left;
		if( cxClient < 0 ) cxClient = 0;
		int cxHeader = m_cxColumns > cxClient ? m_cxColumns : cxClient;
		int xScroll = GetScrollPos().cx;
		RECT rcHeader = { rc.left - xScroll, rc.top, rc.left - xScroll + cxHeader, rc.top + m_cyHeader };
		m_pHeader->SetPos(rcHeader, false);

		m_nColumns = MIN(m_pHeader->GetCount(), UILIST_MAX_COLUMNS);
		for( int i = 0; i < m_nColumns; ++i ) {
			CControlUI* pCol = m_pHeader->GetItemAt(i);
			if( pCol == NULL || !pCol->IsVisible() || pCol->IsAbsolute() ) {
				::ZeroMemory(&m_rcColumn[i], sizeof(RECT));
				continue;
			}
			m_rcColumn[i] = pCol->GetPos();
		}
	}

	void CVirtualListUI::GetVisibleRange(int& iFirst, int& iLast) const
	{
		iFirst = 0;
		iLast = -1;
		if( m_nItemCount <= 0 ) return;

		RECT rc = GetListClientRect();
		int nItemH = GetScaledItemHeight();
		int nScroll = GetScrollPos().cy;
		int nClientH = rc.bottom - rc.top;
		if( nClientH < 0 ) nClientH = 0;

		iFirst = nScroll / nItemH;
		if( iFirst < 0 ) iFirst = 0;
		if( iFirst >= m_nItemCount ) iFirst = m_nItemCount - 1;

		iLast = (nScroll + nClientH) / nItemH;
		if( iLast >= m_nItemCount ) iLast = m_nItemCount - 1;
		if( iLast < iFirst ) iLast = iFirst;
	}

	RECT CVirtualListUI::GetItemRect(int iIndex) const
	{
		RECT rc = { 0, 0, 0, 0 };
		if( iIndex < 0 || iIndex >= m_nItemCount ) return rc;
		RECT rcClient = GetListClientRect();
		int nItemH = GetScaledItemHeight();
		SIZE szScroll = GetScrollPos();
		int nScroll = szScroll.cy;
		int cxClient = rcClient.right - rcClient.left;
		rc.left = rcClient.left;
		rc.right = rcClient.right;
		if( m_nColumns > 0 ) {
			rc.left -= szScroll.cx;
			rc.right = rc.left + (m_cxColumns > cxClient ? m_cxColumns : cxClient);
		}
		rc.top = rcClient.top - nScroll + iIndex * nItemH;
		rc.bottom = rc.top + nItemH;
		return rc;
	}

	int CVirtualListUI::HitTestItem(POINT pt) const
	{
		RECT rcClient = GetListClientRect();
		if( !::PtInRect(&rcClient, pt) ) return -1;
		if( m_nItemCount <= 0 ) return -1;
		int nItemH = GetScaledItemHeight();
		int nScroll = GetScrollPos().cy;
		int iIndex = (pt.y - rcClient.top + nScroll) / nItemH;
		if( iIndex < 0 || iIndex >= m_nItemCount ) return -1;
		return iIndex;
	}

	int CVirtualListUI::GetCurSel() const
	{
		return m_iCurSel;
	}

	bool CVirtualListUI::SelectItem(int iIndex, bool bTakeFocus)
	{
		if( iIndex < -1 ) iIndex = -1;
		if( iIndex >= m_nItemCount ) return false;
		if( m_iCurSel == iIndex ) {
			if( bTakeFocus && m_pManager ) m_pManager->SetFocus(this);
			return true;
		}
		m_iCurSel = iIndex;
		Invalidate();
		if( bTakeFocus && m_pManager ) m_pManager->SetFocus(this);
		if( m_pManager != NULL && iIndex >= 0 )
			m_pManager->SendNotify(this, DUI_MSGTYPE_ITEMSELECT, (WPARAM)iIndex);
		return true;
	}

	void CVirtualListUI::EnsureVisible(int iIndex)
	{
		if( iIndex < 0 || iIndex >= m_nItemCount ) return;
		RECT rcClient = GetListClientRect();
		int nClientH = rcClient.bottom - rcClient.top;
		if( nClientH <= 0 ) return;
		int nItemH = GetScaledItemHeight();
		int nScroll = GetScrollPos().cy;
		int nItemTop = iIndex * nItemH;
		int nItemBottom = nItemTop + nItemH;
		SIZE sz = GetScrollPos();
		if( nItemTop < nScroll )
			sz.cy = nItemTop;
		else if( nItemBottom > nScroll + nClientH )
			sz.cy = nItemBottom - nClientH;
		else
			return;
		SetScrollPos(sz);
	}

	void CVirtualListUI::SetEmptyControl(CEmptyUI* pEmpty)
	{
		if( m_pEmpty == pEmpty ) {
			UpdateEmptyVisibility();
			return;
		}
		if( m_pEmpty != NULL ) {
			CEmptyUI* pOld = m_pEmpty;
			m_pEmpty = NULL;
			CContainerUI::Remove(pOld);
		}
		m_pEmpty = pEmpty;
		if( m_pEmpty == NULL ) return;
		m_pEmpty->SetAbsolute(true);
		m_pEmpty->SetMouseEnabled(true);
		m_pEmpty->SetMouseChildEnabled(true);
		if( GetItemIndex(m_pEmpty) < 0 )
			CContainerUI::Add(m_pEmpty);
		UpdateEmptyVisibility();
		NeedUpdate();
	}

	SIZE CVirtualListUI::EstimateSize(SIZE szAvailable)
	{
		// 勿走 CContainerUI：否则会按表头估出固定高度（约 32），父 VBox 把它当死高，
		// 列表只占顶上一小条，下面大片空白是父容器。与 List/LinearLayout 一样：
		// 未设固定宽高时返回 0，由父布局拉伸填满。
		return CControlUI::EstimateSize(szAvailable);
	}

	void CVirtualListUI::UpdateEmptyVisibility()
	{
		if( m_pEmpty == NULL ) return;
		const bool bEmpty = (m_nItemCount <= 0);
		if( !bEmpty ) {
			if( m_pEmpty->IsVisible() ) m_pEmpty->SetVisible(false);
			return;
		}

		m_pEmpty->EnsureReady();
		m_pEmpty->SetVisible(true);
		// 解析期 Add 可能把 Empty 子项 InternVisible 打成 false；显示前整枝刷回并重新布局
		m_pEmpty->SetInternVisible(true);
		for( int i = 0; i < m_pEmpty->GetCount(); ++i ) {
			CControlUI* p = m_pEmpty->GetItemAt(i);
			if( p == NULL ) continue;
			p->SetVisible(true);
			p->SetInternVisible(true);
			CContainerUI* pBox = static_cast<CContainerUI*>(p->GetInterface(DUI_CTR_CONTAINER));
			if( pBox == NULL ) continue;
			for( int j = 0; j < pBox->GetCount(); ++j ) {
				CControlUI* c = pBox->GetItemAt(j);
				if( c == NULL ) continue;
				c->SetVisible(true);
				c->SetInternVisible(true);
			}
		}
		RECT rcBody = GetListClientRect();
		if( rcBody.right > rcBody.left && rcBody.bottom > rcBody.top )
			m_pEmpty->SetPos(rcBody, false);
	}

	void CVirtualListUI::SetVisible(bool bVisible)
	{
		CContainerUI::SetVisible(bVisible);
		if( bVisible ) UpdateEmptyVisibility();
	}

	void CVirtualListUI::SetInternVisible(bool bVisible)
	{
		CContainerUI::SetInternVisible(bVisible);
		if( bVisible ) UpdateEmptyVisibility();
	}

	void CVirtualListUI::PaintEmptyState(IRenderContext& ctx, const RECT& rcPaint, CControlUI* pStopControl)
	{
		RECT rcBody = GetListClientRect();
		if( rcBody.right <= rcBody.left || rcBody.bottom <= rcBody.top ) return;

		UpdateEmptyVisibility();
		if( m_pEmpty != NULL ) {
			// 内容区够高才显示插画；过矮时只留文字，避免 96px 图标把描述挤出裁剪区
			const int cyBody = rcBody.bottom - rcBody.top;
			m_pEmpty->SetShowImage(cyBody >= 140);
			if( m_pEmpty == pStopControl ) return;
			RECT rcHit = { 0 };
			if( ::IntersectRect(&rcHit, &rcPaint, &m_pEmpty->GetPos()) ) {
				if( !m_pEmpty->Paint(ctx, rcPaint, pStopControl) ) return;
				return;
			}
		}

		LPCTSTR text = m_sEmptyText.GetData();
		if( (text == NULL || text[0] == _T('\0')) && m_pEmpty != NULL )
			text = m_pEmpty->GetDescription();
		if( text == NULL || text[0] == _T('\0') ) text = _T("暂无数据");

		DWORD clr = m_dwItemDisabledColor != 0 ? m_dwItemDisabledColor : 0x8C8C8CFF;
		if( m_pManager != NULL ) {
			CThemeManager* tm = CThemeManager::GetInstance();
			if( tm != NULL && tm->IsEnabled() ) {
				CTheme* th = tm->GetCurrentTheme();
				if( th == NULL ) th = tm->FindTheme(tm->GetDefaultThemeId());
				if( th != NULL )
					clr = th->GetToken(_T("color-text-secondary"), clr);
			}
		}
		ctx.DrawText(rcBody, text, GetAdjustColor(clr), m_iItemFont,
			DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
	}

	bool CVirtualListUI::Add(CControlUI* pControl)
	{
		if( pControl == NULL ) return false;
		CEmptyUI* pEmpty = static_cast<CEmptyUI*>(pControl->GetInterface(DUI_CTR_EMPTY));
		if( pEmpty != NULL ) {
			SetEmptyControl(pEmpty);
			return true;
		}
		CListHeaderUI* pHeader = static_cast<CListHeaderUI*>(pControl->GetInterface(DUI_CTR_LISTHEADER));
		if( pHeader != NULL ) {
			if( m_pHeader == pHeader ) return true;
			if( m_pHeader != NULL ) CContainerUI::Remove(m_pHeader);
			m_pHeader = pHeader;
			if( !CContainerUI::AddAt(m_pHeader, 0) ) {
				m_pHeader = NULL;
				return false;
			}
			if( m_pManager != NULL && m_pHorizontalScrollBar == NULL ) EnableScrollBar(true, true);
			NeedUpdate();
			return true;
		}
		if( pControl->GetInterface(DUI_CTR_LISTHEADERITEM) != NULL ) {
			if( m_pHeader == NULL ) {
				CListHeaderUI* pNew = new CListHeaderUI;
				if( !Add(pNew) ) {
					delete pNew;
					return false;
				}
			}
			if( !m_pHeader->Add(pControl) ) return false;
			if( m_pManager != NULL && m_pHorizontalScrollBar == NULL ) EnableScrollBar(true, true);
			NeedUpdate();
			return true;
		}
		// 虚拟列表不托管行控件
		return false;
	}

	bool CVirtualListUI::AddAt(CControlUI* pControl, int /*iIndex*/)
	{
		return Add(pControl);
	}

	bool CVirtualListUI::Remove(CControlUI* pControl)
	{
		if( pControl != NULL && pControl == m_pEmpty ) {
			m_pEmpty = NULL;
			bool bOk = CContainerUI::Remove(pControl);
			UpdateEmptyVisibility();
			return bOk;
		}
		if( pControl != NULL && pControl == m_pHeader ) {
			m_pHeader = NULL;
			m_nColumns = 0;
			m_cyHeader = 0;
			m_cxColumns = 0;
		}
		return CContainerUI::Remove(pControl);
	}

	bool CVirtualListUI::RemoveAt(int iIndex)
	{
		CControlUI* pControl = GetItemAt(iIndex);
		if( pControl == NULL ) return false;
		return Remove(pControl);
	}

	void CVirtualListUI::RemoveAll()
	{
		m_pHeader = NULL;
		m_pEmpty = NULL;
		m_nColumns = 0;
		m_cyHeader = 0;
		m_cxColumns = 0;
		CContainerUI::RemoveAll();
	}

	void CVirtualListUI::SetPos(RECT rc, bool bNeedInvalidate)
	{
		CControlUI::SetPos(rc, bNeedInvalidate);

		rc = GetContentRect();

		m_cyHeader = 0;
		m_cxColumns = 0;
		m_nColumns = 0;
		if( m_pHeader != NULL && m_pHeader->IsVisible() && m_pHeader->GetCount() > 0 ) {
			SIZE szAvail = { rc.right - rc.left, rc.bottom - rc.top };
			if( szAvail.cx < 0 ) szAvail.cx = 0;
			if( szAvail.cy < 0 ) szAvail.cy = 0;
			SIZE szHdr = m_pHeader->EstimateSize(szAvail);
			m_cyHeader = szHdr.cy;
			if( m_cyHeader > szAvail.cy ) m_cyHeader = szAvail.cy;
			m_cxColumns = szHdr.cx;
			LayoutHeader();
			// 实际列宽合计（含拉伸列最小宽），决定水平滚动范围
			int xRight = 0;
			for( int i = 0; i < m_nColumns; ++i ) {
				if( m_rcColumn[i].right > xRight ) xRight = m_rcColumn[i].right;
			}
			if( m_nColumns > 0 ) {
				RECT rcHdr = m_pHeader->GetPos();
				int cxReal = xRight - rcHdr.left;
				if( cxReal > m_cxColumns ) {
					m_cxColumns = cxReal;
					LayoutHeader();
				}
			}
		}

		RECT rcBody = rc;
		rcBody.top += m_cyHeader;
		if( rcBody.top > rcBody.bottom ) rcBody.top = rcBody.bottom;

		int nItemH = GetScaledItemHeight();
		int cyRequired = (m_nItemCount > 0) ? (m_nItemCount * nItemH) : 0;
		int cxRequired = (m_nColumns > 0) ? m_cxColumns : 0;
		ProcessScrollBar(rcBody, cxRequired, cyRequired);
		SyncScrollLineSize();
		UpdateEmptyVisibility();
	}

	void CVirtualListUI::SetScrollPos(SIZE szPos, bool bMsg)
	{
		CContainerUI::SetScrollPos(szPos, bMsg);
		// 基类按滚动差平移全部子项；表头只随水平滚动，纵向固定在顶部
		LayoutHeader();
	}

	void CVirtualListUI::PaintItemDefault(IRenderContext& ctx, int iIndex, const RECT& rcItem, UINT uState)
	{
		DWORD dwBk = m_dwItemBackgroundColor;
		DWORD dwText = m_dwItemColor;
		bool bSelected = (uState & UISTATE_SELECTED) != 0;
		bool bHot = (uState & UISTATE_HOT) != 0;
		bool bDisabled = (uState & UISTATE_DISABLED) != 0;

		if( bDisabled ) {
			if( m_dwItemDisabledBackgroundColor != 0 ) dwBk = m_dwItemDisabledBackgroundColor;
			dwText = m_dwItemDisabledColor;
		}
		else if( bSelected ) {
			if( m_dwItemSelectedBackgroundColor != 0 ) dwBk = m_dwItemSelectedBackgroundColor;
			if( m_dwItemSelectedColor != 0 ) dwText = m_dwItemSelectedColor;
		}
		else if( bHot ) {
			if( m_dwItemHoverBackgroundColor != 0 ) dwBk = m_dwItemHoverBackgroundColor;
			if( m_dwItemHoverColor != 0 ) dwText = m_dwItemHoverColor;
		}
		else if( m_bAlternateBk && (iIndex % 2) == 1 ) {
			if( m_dwItemAlternateBackgroundColor != 0 )
				dwBk = m_dwItemAlternateBackgroundColor;
		}

		if( dwBk != 0 )
			ctx.DrawColor(rcItem, GetAdjustColor(dwBk));

		if( m_bShowRowLine && m_dwItemLineColor != 0 ) {
			RECT rcLine = { rcItem.left, rcItem.bottom - 1, rcItem.right, rcItem.bottom };
			ctx.DrawColor(rcLine, GetAdjustColor(m_dwItemLineColor));
		}

		RECT rcPad = m_rcItemPadding;
		if( m_pManager != NULL ) rcPad = m_pManager->GetDPIObj()->Scale(rcPad);

		if( m_nColumns > 0 ) {
			for( int i = 0; i < m_nColumns; ++i ) {
				const RECT& rcCol = m_rcColumn[i];
				if( rcCol.right <= rcCol.left ) continue;
				if( m_bShowColumnLine && m_dwItemLineColor != 0 ) {
					RECT rcLine = { rcCol.right - 1, rcItem.top, rcCol.right - 1, rcItem.bottom };
					ctx.DrawLine(rcLine, 1, GetAdjustColor(m_dwItemLineColor), PS_SOLID);
				}
				if( m_pCallback == NULL ) continue;
				LPCTSTR pCell = m_pCallback->GetSubItemText(this, iIndex, i);
				if( pCell == NULL || pCell[0] == _T('\0') ) continue;

				// 与 List 一致：列对齐跟表头 text-align，左右留白至少等于表头 padding
				int padL = rcPad.left, padR = rcPad.right;
				UINT uStyle = m_uItemTextStyle;
				CListHeaderItemUI* pHdrItem = static_cast<CListHeaderItemUI*>(
					m_pHeader->GetItemAt(i)->GetInterface(DUI_CTR_LISTHEADERITEM));
				if( pHdrItem != NULL ) {
					UINT uHdr = pHdrItem->GetTextStyle();
					uStyle &= ~(DT_LEFT | DT_CENTER | DT_RIGHT);
					if( (uHdr & DT_CENTER) != 0 ) uStyle |= DT_CENTER;
					else if( (uHdr & DT_RIGHT) != 0 ) uStyle |= DT_RIGHT;
					const bool bLeft = (uStyle & (DT_CENTER | DT_RIGHT)) == 0;
					const bool bRight = (uStyle & DT_RIGHT) != 0;
					CDuiBox hp = pHdrItem->GetPadding();
					RECT ht = pHdrItem->GetTextPadding();
					const int hL = hp.left + ht.left;
					const int hR = hp.right + ht.right;
					if( (bLeft || !bRight) && hL > padL ) padL = hL;
					if( (bRight || !bLeft) && hR > padR ) padR = hR;
				}
				RECT rcCell = { rcCol.left + padL, rcItem.top + rcPad.top, rcCol.right - padR, rcItem.bottom - rcPad.bottom };
				if( rcCell.right <= rcCell.left ) continue;
				PaintCellText(ctx, pCell, rcCell, dwText, uStyle);
			}
			return;
		}

		LPCTSTR pText = NULL;
		if( m_pCallback != NULL )
			pText = m_pCallback->GetItemText(this, iIndex);
		if( pText == NULL || pText[0] == _T('\0') ) return;

		RECT rcText = rcItem;
		rcText.left += rcPad.left;
		rcText.top += rcPad.top;
		rcText.right -= rcPad.right;
		rcText.bottom -= rcPad.bottom;
		PaintCellText(ctx, pText, rcText, dwText, m_uItemTextStyle);
	}

	void CVirtualListUI::PaintCellText(IRenderContext& ctx, LPCTSTR pText, RECT rcText, DWORD dwText, UINT uStyle)
	{
		if( m_bShowHtml ) {
			int nLinks = 0;
			ctx.DrawHtmlText(rcText, pText, GetAdjustColor(dwText), NULL, NULL, nLinks, m_iItemFont, uStyle);
		}
		else {
			ctx.DrawText(rcText, pText, GetAdjustColor(dwText), m_iItemFont, uStyle);
		}
	}

	bool CVirtualListUI::DoPaint(IRenderContext& ctx, const RECT& rcPaint, CControlUI* pStopControl)
	{
		RECT rcTemp = { 0 };
		if( !::IntersectRect(&rcTemp, &rcPaint, &m_rcItem) ) return true;

		SIZE cxyRound = GetBorderRadius();
		if( cxyRound.cx > 0 || cxyRound.cy > 0 ) {
			CRenderClipScope roundClip(ctx, rcTemp, m_rcItem, cxyRound.cx, cxyRound.cy);
			return PaintItemsAndScrollBars(ctx, rcPaint, pStopControl);
		}

		CRenderClipScope clip(ctx, rcTemp);
		return PaintItemsAndScrollBars(ctx, rcPaint, pStopControl);
	}

	bool CVirtualListUI::PaintItemsAndScrollBars(IRenderContext& ctx, const RECT& rcPaint, CControlUI* pStopControl)
	{
		CControlUI::DoPaint(ctx, rcPaint, pStopControl);

		// 表头可能被单独重排（如改列文字），行列位置以表头当前位置为准
		for( int i = 0; i < m_nColumns; ++i ) {
			CControlUI* pCol = m_pHeader->GetItemAt(i);
			if( pCol == NULL || !pCol->IsVisible() || pCol->IsAbsolute() )
				::ZeroMemory(&m_rcColumn[i], sizeof(RECT));
			else
				m_rcColumn[i] = pCol->GetPos();
		}

		RECT rcClient = GetListClientRect();
		RECT rcTemp = { 0 };
		if( ::IntersectRect(&rcTemp, &rcPaint, &rcClient) ) {
			CRenderClipScope childClip(ctx, rcTemp);
			int iFirst = 0, iLast = -1;
			GetVisibleRange(iFirst, iLast);
			for( int i = iFirst; i <= iLast; ++i ) {
				RECT rcItem = GetItemRect(i);
				if( !::IntersectRect(&rcTemp, &rcPaint, &rcItem) ) continue;

				UINT uState = 0;
				if( !IsEnabled() ) uState |= UISTATE_DISABLED;
				if( i == m_iCurSel ) uState |= UISTATE_SELECTED;
				if( i == m_iHoverIndex ) uState |= UISTATE_HOT;

				bool bCustom = false;
				if( m_pCallback != NULL )
					bCustom = m_pCallback->PaintItem(this, ctx, i, rcItem, uState);
				if( !bCustom )
					PaintItemDefault(ctx, i, rcItem, uState);
			}
		}

		if( m_nItemCount <= 0 )
			PaintEmptyState(ctx, rcPaint, pStopControl);

		if( m_nColumns > 0 && m_cyHeader > 0 ) {
			if( m_pHeader == pStopControl ) return false;
			RECT rcHeaderArea = GetContentRect();
			rcHeaderArea.bottom = rcHeaderArea.top + m_cyHeader;
			if( ::IntersectRect(&rcTemp, &rcPaint, &rcHeaderArea) ) {
				CRenderClipScope headerClip(ctx, rcTemp);
				if( !m_pHeader->Paint(ctx, rcPaint, pStopControl) ) return false;
			}
		}

		if( m_pVerticalScrollBar != NULL && m_pVerticalScrollBar->IsVisible() ) {
			if( m_pVerticalScrollBar == pStopControl ) return false;
			if( ::IntersectRect(&rcTemp, &rcPaint, &m_pVerticalScrollBar->GetPos()) ) {
				if( !m_pVerticalScrollBar->Paint(ctx, rcPaint, pStopControl) ) return false;
			}
		}
		if( m_pHorizontalScrollBar != NULL && m_pHorizontalScrollBar->IsVisible() ) {
			if( m_pHorizontalScrollBar == pStopControl ) return false;
			if( ::IntersectRect(&rcTemp, &rcPaint, &m_pHorizontalScrollBar->GetPos()) ) {
				if( !m_pHorizontalScrollBar->Paint(ctx, rcPaint, pStopControl) ) return false;
			}
		}
		return true;
	}

	void CVirtualListUI::UpdateHover(POINT pt)
	{
		int iHover = HitTestItem(pt);
		if( iHover == m_iHoverIndex ) return;
		m_iHoverIndex = iHover;
		Invalidate();
	}

	void CVirtualListUI::DoEvent(TEventUI& event)
	{
		if( !IsMouseEnabled() && event.Type > UIEVENT__MOUSEBEGIN && event.Type < UIEVENT__MOUSEEND ) {
			if( !BubbleEvent(event) ) CContainerUI::DoEvent(event);
			return;
		}

		if( event.Type == UIEVENT_SETCURSOR && IsEnabled() ) {
			::SetCursor(::LoadCursor(NULL, IDC_ARROW));
			return;
		}

		if( event.Type == UIEVENT_BUTTONDOWN || event.Type == UIEVENT_DBLCLICK ) {
			// 点在滚动条上：交给 ScrollBar（勿吞掉；配合 PreferClientHit 避免 action=title 变 HTCAPTION）
			if( m_pVerticalScrollBar != NULL && m_pVerticalScrollBar->IsVisible()
				&& ::PtInRect(&m_pVerticalScrollBar->GetPos(), event.ptMouse) ) {
				m_pVerticalScrollBar->DoEvent(event);
				return;
			}
			if( m_pHorizontalScrollBar != NULL && m_pHorizontalScrollBar->IsVisible()
				&& ::PtInRect(&m_pHorizontalScrollBar->GetPos(), event.ptMouse) ) {
				m_pHorizontalScrollBar->DoEvent(event);
				return;
			}
			if( ::PtInRect(&m_rcItem, event.ptMouse) && IsEnabled() ) {
				int iHit = HitTestItem(event.ptMouse);
				if( iHit >= 0 ) {
					SelectItem(iHit, true);
					if( m_pManager != NULL ) {
						if( event.Type == UIEVENT_DBLCLICK )
							m_pManager->SendNotify(this, DUI_MSGTYPE_ITEMACTIVATE, (WPARAM)iHit);
						else
							m_pManager->SendNotify(this, DUI_MSGTYPE_ITEMCLICK, (WPARAM)iHit);
					}
				}
			}
			return;
		}

		if( event.Type == UIEVENT_RBUTTONUP ) {
			if( ::PtInRect(&m_rcItem, event.ptMouse) && IsEnabled() ) {
				int iHit = HitTestItem(event.ptMouse);
				if( iHit >= 0 ) {
					SelectItem(iHit, true);
					if( m_pManager != NULL )
						m_pManager->SendNotify(this, DUI_MSGTYPE_ITEMRCLICK, (WPARAM)iHit);
				}
			}
			// 勿再落到 CONTEXTMENU→MENU：业务层若两种通知都弹菜单会 delete 半截 CMenuWnd（UAF）
			return;
		}

		if( event.Type == UIEVENT_CONTEXTMENU ) {
			if( IsContextMenuUsed() && m_pManager != NULL ) {
				int iHit = HitTestItem(event.ptMouse);
				if( iHit >= 0 )
					SelectItem(iHit, true);
				m_pManager->SendNotify(this, DUI_MSGTYPE_MENU, event.wParam, event.lParam);
			}
			return;
		}

		if( event.Type == UIEVENT_MOUSEMOVE ) {
			UpdateHover(event.ptMouse);
			return;
		}

		if( event.Type == UIEVENT_MOUSELEAVE ) {
			if( m_iHoverIndex != -1 ) {
				m_iHoverIndex = -1;
				Invalidate();
			}
			return;
		}

		if( event.Type == UIEVENT_SCROLLWHEEL ) {
			CContainerUI::DoEvent(event);
			POINT pt = event.ptMouse;
			UpdateHover(pt);
			return;
		}

		if( event.Type == UIEVENT_KEYDOWN && IsEnabled() ) {
			switch( event.chKey ) {
			case VK_UP:
				if( m_iCurSel > 0 ) {
					SelectItem(m_iCurSel - 1);
					EnsureVisible(m_iCurSel);
				}
				else if( m_iCurSel < 0 && m_nItemCount > 0 ) {
					SelectItem(0);
					EnsureVisible(0);
				}
				return;
			case VK_DOWN:
				if( m_iCurSel + 1 < m_nItemCount ) {
					SelectItem(m_iCurSel < 0 ? 0 : m_iCurSel + 1);
					EnsureVisible(m_iCurSel);
				}
				return;
			case VK_PRIOR:
				PageUp();
				if( m_nItemCount > 0 ) {
					int iFirst = 0, iLast = 0;
					GetVisibleRange(iFirst, iLast);
					SelectItem(iFirst);
				}
				return;
			case VK_NEXT:
				PageDown();
				if( m_nItemCount > 0 ) {
					int iFirst = 0, iLast = 0;
					GetVisibleRange(iFirst, iLast);
					SelectItem(iLast);
				}
				return;
			case VK_HOME:
				if( m_nItemCount > 0 ) {
					SelectItem(0);
					EnsureVisible(0);
				}
				return;
			case VK_END:
				if( m_nItemCount > 0 ) {
					SelectItem(m_nItemCount - 1);
					EnsureVisible(m_nItemCount - 1);
				}
				return;
			case VK_RETURN:
				if( m_iCurSel >= 0 && m_pManager != NULL )
					m_pManager->SendNotify(this, DUI_MSGTYPE_ITEMACTIVATE, (WPARAM)m_iCurSel);
				return;
			}
		}

		CContainerUI::DoEvent(event);
	}

	void CVirtualListUI::SetAttribute(LPCTSTR pstrName, LPCTSTR pstrValue)
	{
		if( _tcsicmp(pstrName, _T("item-count")) == 0 ) {
			SetItemCount(_ttoi(pstrValue));
		}
		else if( _tcsicmp(pstrName, _T("item-height")) == 0 ) {
			SetItemHeight(_ttoi(pstrValue));
		}
		else if( _tcsicmp(pstrName, _T("item-font")) == 0 ) {
			m_iItemFont = _ttoi(pstrValue);
			Invalidate();
		}
		else if( _tcsicmp(pstrName, _T("item-font-family")) == 0 || _tcsicmp(pstrName, _T("item-font-size")) == 0 ) {
			CDuiString sFamily;
			int nSize = 0;
			if( _tcsicmp(pstrName, _T("item-font-family")) == 0 ) sFamily = pstrValue ? pstrValue : _T("");
			else {
				LPTSTR pEnd = NULL;
				long v = _tcstol(pstrValue, &pEnd, 10);
				if( pEnd != pstrValue && v > 0 ) nSize = (int)v;
			}
			if( m_pManager != NULL ) {
				TFontInfo* pInfo = m_pManager->GetFontInfo(m_iItemFont);
				if( pInfo == NULL ) pInfo = m_pManager->GetDefaultFontInfo();
				if( pInfo != NULL ) {
					if( sFamily.IsEmpty() ) sFamily = pInfo->sFontName;
					if( nSize <= 0 ) nSize = pInfo->iSize;
				}
				if( sFamily.IsEmpty() ) sFamily = _T("Microsoft YaHei UI");
				if( nSize <= 0 ) nSize = 12;
				int id = m_pManager->EnsureFont(sFamily.GetData(), nSize, false, false, false, false);
				if( id >= 0 ) m_iItemFont = id;
				Invalidate();
			}
		}
		else if( _tcsicmp(pstrName, _T("item-text-align")) == 0 ) {
			if( _tcsicmp(pstrValue, _T("center")) == 0 )
				m_uItemTextStyle = (m_uItemTextStyle & ~(DT_LEFT | DT_RIGHT)) | DT_CENTER;
			else if( _tcsicmp(pstrValue, _T("right")) == 0 )
				m_uItemTextStyle = (m_uItemTextStyle & ~(DT_LEFT | DT_CENTER)) | DT_RIGHT;
			else
				m_uItemTextStyle = (m_uItemTextStyle & ~(DT_CENTER | DT_RIGHT)) | DT_LEFT;
			Invalidate();
		}
		else if( _tcsicmp(pstrName, _T("item-padding")) == 0 ) {
			RECT rc = { 0 };
			if( ParseCssBoxToRect(pstrValue, rc) ) {
				m_rcItemPadding = rc;
				Invalidate();
			}
		}
		else if( _tcsicmp(pstrName, _T("item-color")) == 0 ) {
			DWORD clr = 0;
			if( ParseColorString(pstrValue, clr) ) { m_dwItemColor = clr; Invalidate(); }
		}
		else if( _tcsicmp(pstrName, _T("item-background-color")) == 0 ) {
			DWORD clr = 0;
			if( ParseColorString(pstrValue, clr) ) { m_dwItemBackgroundColor = clr; Invalidate(); }
		}
		else if( _tcsicmp(pstrName, _T("item-color-hover")) == 0 ) {
			DWORD clr = 0;
			if( ParseColorString(pstrValue, clr) ) { m_dwItemHoverColor = clr; Invalidate(); }
		}
		else if( _tcsicmp(pstrName, _T("item-background-color-hover")) == 0 ) {
			DWORD clr = 0;
			if( ParseColorString(pstrValue, clr) ) { m_dwItemHoverBackgroundColor = clr; Invalidate(); }
		}
		else if( _tcsicmp(pstrName, _T("item-color-selected")) == 0 ) {
			DWORD clr = 0;
			if( ParseColorString(pstrValue, clr) ) { m_dwItemSelectedColor = clr; Invalidate(); }
		}
		else if( _tcsicmp(pstrName, _T("item-background-color-selected")) == 0 ) {
			DWORD clr = 0;
			if( ParseColorString(pstrValue, clr) ) { m_dwItemSelectedBackgroundColor = clr; Invalidate(); }
		}
		else if( _tcsicmp(pstrName, _T("item-color-disabled")) == 0 ) {
			DWORD clr = 0;
			if( ParseColorString(pstrValue, clr) ) { m_dwItemDisabledColor = clr; Invalidate(); }
		}
		else if( _tcsicmp(pstrName, _T("item-background-color-disabled")) == 0 ) {
			DWORD clr = 0;
			if( ParseColorString(pstrValue, clr) ) { m_dwItemDisabledBackgroundColor = clr; Invalidate(); }
		}
		else if( _tcsicmp(pstrName, _T("item-line-color")) == 0 ) {
			DWORD clr = 0;
			if( ParseColorString(pstrValue, clr) ) { m_dwItemLineColor = clr; Invalidate(); }
		}
		else if( _tcsicmp(pstrName, _T("item-show-row-line")) == 0 ) {
			AddCustomAttribute(_T("item-show-row-line"), pstrValue);
			m_bShowRowLine = (_tcsicmp(pstrValue, _T("true")) == 0);
			Invalidate();
		}
		else if( _tcsicmp(pstrName, _T("item-show-column-line")) == 0 ) {
			AddCustomAttribute(_T("item-show-column-line"), pstrValue);
			SetShowColumnLine(_tcsicmp(pstrValue, _T("true")) == 0);
		}
		else if( _tcsicmp(pstrName, _T("header-show-column-line")) == 0 ) {
			AddCustomAttribute(_T("header-show-column-line"), pstrValue);
			SetHeaderShowColumnLine(_tcsicmp(pstrValue, _T("true")) == 0);
		}
		else if( _tcsicmp(pstrName, _T("item-alternate-background")) == 0 ) {
			AddCustomAttribute(_T("item-alternate-background"), pstrValue);
			m_bAlternateBk = (_tcsicmp(pstrValue, _T("true")) == 0);
			Invalidate();
		}
		else if( _tcsicmp(pstrName, _T("item-alternate-background-color")) == 0 ) {
			DWORD clr = 0;
			if( ParseColorString(pstrValue, clr) ) {
				m_dwItemAlternateBackgroundColor = clr;
				if( clr != 0 ) m_bAlternateBk = true;
				Invalidate();
			}
		}
		else if( _tcsicmp(pstrName, _T("item-show-html")) == 0 ) {
			m_bShowHtml = (_tcsicmp(pstrValue, _T("true")) == 0);
			Invalidate();
		}
		else if( _tcsicmp(pstrName, _T("selected")) == 0 ) {
			SelectItem(_ttoi(pstrValue));
		}
		else if( _tcsicmp(pstrName, _T("empty-text")) == 0
			|| _tcsicmp(pstrName, _T("empty-description")) == 0 ) {
			m_sEmptyText = pstrValue ? pstrValue : _T("");
			if( m_pEmpty == NULL ) {
				CEmptyUI* pEmpty = new CEmptyUI;
				SetEmptyControl(pEmpty);
			}
			if( m_pEmpty != NULL ) m_pEmpty->SetDescription(m_sEmptyText.GetData());
			Invalidate();
		}
		else if( _tcsicmp(pstrName, _T("empty-image")) == 0 ) {
			if( m_pEmpty == NULL ) {
				CEmptyUI* pEmpty = new CEmptyUI;
				SetEmptyControl(pEmpty);
			}
			if( m_pEmpty != NULL ) m_pEmpty->SetImage(pstrValue);
		}
		else {
			CContainerUI::SetAttribute(pstrName, pstrValue);
		}
	}
}
