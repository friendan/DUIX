#ifndef __UIANIMATIONTABLAYOUT_H__
#define __UIANIMATIONTABLAYOUT_H__

namespace DuiLib
{
	class UILIB_API CAnimationTabLayoutUI : public CTabLayoutUI, public CUIAnimation
	{
		DECLARE_DUICONTROL(CAnimationTabLayoutUI)
	public:
		CAnimationTabLayoutUI();

		LPCTSTR GetClass() const override;
		LPVOID GetInterface(LPCTSTR pstrName) override;

		bool SelectItem( int iIndex ) override;
		void AnimationSwitch();
		void DoEvent(TEventUI& event) override;
		void OnTimer( int nTimerID );

		void OnAnimationStart(INT nAnimationID, BOOL bFirstLoop) override {}
		void OnAnimationStep(INT nTotalFrame, INT nCurFrame, INT nAnimationID) override;
		void OnAnimationStop(INT nAnimationID) override;

		void SetAttribute(LPCTSTR pstrName, LPCTSTR pstrValue) override;

	protected:
		void OnDescendantRemoving(CControlUI* pControl) override;

	protected:
		bool m_bIsVerticalDirection;
		int m_nPositiveDirection;
		RECT m_rcCurPos;
		RECT m_rcItemOld;
		CControlUI* m_pCurrentControl;
		bool m_bControlVisibleFlag;
		enum
		{
			TAB_ANIMATION_ID = 1,

			TAB_ANIMATION_ELLAPSE = 10,
			TAB_ANIMATION_FRAME_COUNT = 15,
		};
	};
}
#endif // __UIANIMATIONTABLAYOUT_H__