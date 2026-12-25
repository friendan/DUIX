#ifndef __UIVIRTUALLIST_H__
#define __UIVIRTUALLIST_H__

#pragma once

namespace DuiLib
{
	class CEmptyUI;
	class CVirtualListUI;

	/// 虚拟列表数据回调：只按可见行取文案 / 可选自绘，避免为每行建控件。
	class IVirtualListCallback
	{
	public:
		virtual ~IVirtualListCallback() {}
		/// 默认绘制用的行文本（无表头列时）；可为 NULL
		virtual LPCTSTR GetItemText(CControlUI* pList, int iIndex) = 0;
		/// 有 ListHeader 列时按列取文本；iSubItem = 表头列下标（含隐藏列）
		virtual LPCTSTR GetSubItemText(CControlUI* pList, int iIndex, int iSubItem)
		{
			return iSubItem == 0 ? GetItemText(pList, iIndex) : NULL;
		}
		/// 返回 true 表示已自绘完整行（跳过默认背景+文字）
		virtual bool PaintItem(CControlUI* pList, IRenderContext& ctx, int iIndex, const RECT& rcItem, UINT uState)
		{
			return false;
		}
	};

	/// 固定行高虚拟列表：滚动范围 = count × height，仅绘制可视行。
	class UILIB_API CVirtualListUI : public CContainerUI
	{
		DECLARE_DUICONTROL(CVirtualListUI)
	public:
		CVirtualListUI();
		~CVirtualListUI();

		LPCTSTR GetClass() const;
		LPVOID GetInterface(LPCTSTR pstrName);
		UINT GetControlFlags() const;

		void SetItemCount(int nCount);
		int GetItemCount() const;

		void SetItemHeight(int nHeight);
		int GetItemHeight() const;

		void SetCallback(IVirtualListCallback* pCallback);
		IVirtualListCallback* GetCallback() const;

		void SetManager(CPaintManagerUI* pManager, CControlUI* pParent, bool bInit = true);

		void GetVisibleRange(int& iFirst, int& iLast) const;
		int HitTestItem(POINT pt) const;
		RECT GetItemRect(int iIndex) const;

		int GetCurSel() const;
		bool SelectItem(int iIndex, bool bTakeFocus = false);
		void EnsureVisible(int iIndex);

		int GetHoverIndex() const { return m_iHoverIndex; }

		void SetAttribute(LPCTSTR pstrName, LPCTSTR pstrValue);
		SIZE EstimateSize(SIZE szAvailable);
		void SetPos(RECT rc, bool bNeedInvalidate = true);
		void SetScrollPos(SIZE szPos, bool bMsg = true);
		void SetVisible(bool bVisible = true);
		void SetInternVisible(bool bVisible = true);
		bool DoPaint(IRenderContext& ctx, const RECT& rcPaint, CControlUI* pStopControl);
		void DoEvent(TEventUI& event);

		// 仅接受 ListHeader / ListHeaderItem（表头）；行不托管控件
		bool Add(CControlUI* pControl);
		bool AddAt(CControlUI* pControl, int iIndex);
		bool Remove(CControlUI* pControl);
		bool RemoveAt(int iIndex);
		void RemoveAll();

		CListHeaderUI* GetHeader() const { return m_pHeader; }
		/// 表头可见且有可见列时，行按列绘制
		int GetColumnCount() const { return m_nColumns; }
		RECT GetColumnRect(int iCol) const;

		/// 空态：嵌套 `<Empty>` 或 `empty-text`；0 行时盖在内容区上（不盖表头）
		void SetEmptyControl(CEmptyUI* pEmpty);
		CEmptyUI* GetEmptyControl() const { return m_pEmpty; }

		void SetShowColumnLine(bool bShow);
		bool IsShowColumnLine() const { return m_bShowColumnLine; }
		void SetHeaderShowColumnLine(bool bShow);
		bool IsHeaderShowColumnLine() const { return m_bShowHeaderColumnLine; }
		DWORD GetItemLineColor() const { return m_dwItemLineColor; }

	protected:
		RECT GetContentRect() const;
		RECT GetListClientRect() const;
		int GetScaledItemHeight() const;
		void LayoutHeader();
		void UpdateEmptyVisibility();
		void PaintEmptyState(IRenderContext& ctx, const RECT& rcPaint, CControlUI* pStopControl);
		void PaintItemDefault(IRenderContext& ctx, int iIndex, const RECT& rcItem, UINT uState);
		void PaintCellText(IRenderContext& ctx, LPCTSTR pText, RECT rcText, DWORD dwText, UINT uStyle);
		bool PaintItemsAndScrollBars(IRenderContext& ctx, const RECT& rcPaint, CControlUI* pStopControl);
		void UpdateHover(POINT pt);
		void SyncScrollLineSize();

	protected:
		int m_nItemCount;
		int m_nItemHeight;
		int m_iCurSel;
		int m_iHoverIndex;
		IVirtualListCallback* m_pCallback;

		int m_iItemFont;
		UINT m_uItemTextStyle;
		RECT m_rcItemPadding;
		DWORD m_dwItemColor;
		DWORD m_dwItemBackgroundColor;
		DWORD m_dwItemHoverColor;
		DWORD m_dwItemHoverBackgroundColor;
		DWORD m_dwItemSelectedColor;
		DWORD m_dwItemSelectedBackgroundColor;
		DWORD m_dwItemDisabledColor;
		DWORD m_dwItemDisabledBackgroundColor;
		DWORD m_dwItemLineColor;
		DWORD m_dwItemAlternateBackgroundColor;
		bool m_bAlternateBk;
		bool m_bShowRowLine;
		bool m_bShowHtml;

		CListHeaderUI* m_pHeader;
		CEmptyUI* m_pEmpty;
		CDuiString m_sEmptyText;
		int m_cyHeader;
		int m_cxColumns;
		int m_nColumns;
		RECT m_rcColumn[UILIST_MAX_COLUMNS];
		bool m_bShowColumnLine;
		bool m_bShowHeaderColumnLine;
	};
}

#endif // __UIVIRTUALLIST_H__
