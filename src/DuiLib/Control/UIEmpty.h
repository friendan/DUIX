#ifndef __UIEMPTY_H__
#define __UIEMPTY_H__

#pragma once

namespace DuiLib
{
	/// 空状态：居中插画 + 描述 + 可选操作区（子控件）。
	class UILIB_API CEmptyUI : public CVerticalLayoutUI
	{
		DECLARE_DUICONTROL(CEmptyUI)
	public:
		CEmptyUI();
		~CEmptyUI();

		LPCTSTR GetClass() const override;
		LPVOID GetInterface(LPCTSTR pstrName) override;

		void SetDescription(LPCTSTR pstr);
		LPCTSTR GetDescription() const;
		void SetImage(LPCTSTR pstr);
		LPCTSTR GetImage() const;
		void SetImageSize(SIZE sz);
		SIZE GetImageSize() const;
		void SetShowImage(bool b);
		bool IsShowImage() const;
		void SetDescriptionColor(DWORD dwColor);

		void SetAttribute(LPCTSTR pstrName, LPCTSTR pstrValue) override;
		void DoInit() override;
		bool DoPaint(IRenderContext& ctx, const RECT& rcPaint, CControlUI* pStopControl) override;
		/// 供 List / VirtualList 在显示空态前强制建好图标与描述子项
		void EnsureReady() { EnsureBuilt(); }

	protected:
		void OnDescendantRemoving(CControlUI* pControl) override;
		int ScaleValue(int v) const;
		void EnsureBuilt();
		void SyncDescriptionColorFromTheme();
		void PaintDefaultIllustration(IRenderContext& ctx, const RECT& rc);

	protected:
		bool m_bBuilt;
		bool m_bShowImage;
		/// true：描述色跟随 `color-text-secondary`；显式 color / description-color 后为 false
		bool m_bDescColorAuto;
		CDuiString m_sDescription;
		DWORD m_dwDescColor;
		CDuiString m_sImage;
		SIZE m_szImage;
		CControlUI* m_pImageHost;
		CLabelUI* m_pDesc;
		CHorizontalLayoutUI* m_pExtra;
	};
}

#endif // __UIEMPTY_H__
