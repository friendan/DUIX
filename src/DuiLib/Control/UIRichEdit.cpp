#include "StdAfx.h"
#include "UIRichEdit.h"
#include <ole2.h>
#include <Imm.h>
#include <vector>
#pragma comment(lib, "Imm32.lib")
// These constants are for backward compatibility. They are the 
// sizes used for initialization and reset in RichEdit 1.0

namespace DuiLib {

#define ID_RICH_COPY			103
#define ID_RICH_PASTE			104
#define ID_RICH_SELECTALL		106

	const LONG cInitTextMax = (32 * 1024) - 1;

	enum { CARET_BLINK_TIMERID = 0xFFF0 };

	static UINT GetCaretBlinkInterval()
	{
		UINT u = ::GetCaretBlinkTime();
		return (u == 0) ? 530u : u;
	}

	struct RichEditTimerCtx
	{
		CRichEditUI* pSelf;
		UINT idTimer;
	};

	VOID CALLBACK RichEditQueueTimerProc(PVOID lpParameter, BOOLEAN /*TimerOrWaitFired*/)
	{
		RichEditTimerCtx* pCtx = static_cast<RichEditTimerCtx*>(lpParameter);
		if( pCtx == NULL || pCtx->pSelf == NULL ) return;
		CPaintManagerUI* pm = pCtx->pSelf->GetManager();
		if( pm == NULL ) return;
		HWND hWnd = pm->GetPaintWindow();
		if( hWnd == NULL || !::IsWindow(hWnd) ) return;
		::PostMessage(hWnd, UIMSG_RICHEDIT_TICK, (WPARAM)pCtx->pSelf, pCtx->idTimer);
	}

	struct CRichEditUI::RichEditQueueTimers
	{
		struct Entry
		{
			UINT idTimer;
			HANDLE hTimer;
			RichEditTimerCtx* pCtx;
		};
		std::vector<Entry> items;

		Entry* Find(UINT idTimer)
		{
			for( size_t i = 0; i < items.size(); ++i ) {
				if( items[i].idTimer == idTimer )
					return &items[i];
			}
			return NULL;
		}

		void StopEntry(Entry& e)
		{
			if( e.hTimer != NULL ) {
				::DeleteTimerQueueTimer(NULL, e.hTimer, INVALID_HANDLE_VALUE);
				e.hTimer = NULL;
			}
			if( e.pCtx != NULL ) {
				delete e.pCtx;
				e.pCtx = NULL;
			}
		}

		void Stop(UINT idTimer)
		{
			for( size_t i = 0; i < items.size(); ) {
				if( items[i].idTimer == idTimer ) {
					StopEntry(items[i]);
					items.erase(items.begin() + (ptrdiff_t)i);
				}
				else ++i;
			}
		}

		void StopAll()
		{
			for( size_t i = 0; i < items.size(); ++i )
				StopEntry(items[i]);
			items.clear();
		}
	};

	EXTERN_C const IID IID_ITextServices = { // 8d33f740-cf58-11ce-a89d-00aa006cadc5
		0x8d33f740,
		0xcf58,
		0x11ce,
		{0xa8, 0x9d, 0x00, 0xaa, 0x00, 0x6c, 0xad, 0xc5}
	};

	EXTERN_C const IID IID_ITextHost = { /* c5bdd8d0-d26e-11ce-a89e-00aa006cadc5 */
		0xc5bdd8d0,
		0xd26e,
		0x11ce,
		{0xa8, 0x9e, 0x00, 0xaa, 0x00, 0x6c, 0xad, 0xc5}
	};

#ifndef LY_PER_INCH
#define LY_PER_INCH 1440
#endif

#ifndef HIMETRIC_PER_INCH
#define HIMETRIC_PER_INCH 2540
#endif

#include <textserv.h>

	class CTxtWinHost : public ITextHost
	{
	public:
		CTxtWinHost();
		BOOL Init(CRichEditUI *re , const CREATESTRUCT *pcs);
		virtual ~CTxtWinHost();

		ITextServices* GetTextServices(void) { return pserv; }
		void SetClientRect(RECT *prc);
		RECT* GetClientRect() { return &rcClient; }
		BOOL IsWordWrap(void) { return fWordWrap; }
		void SetWordWrap(BOOL fWordWrap);
		BOOL IsReadOnly();
		void SetReadOnly(BOOL fReadOnly);

		void SetFont(HFONT hFont);
		void SetColor(DWORD dwColor);
		SIZEL* GetExtent();
		void SetExtent(SIZEL *psizelExtent);
		void LimitText(LONG nChars);
		BOOL IsCaptured();
		BOOL IsShowCaret();
		void NeedFreshCaret();
		INT GetCaretWidth();
		INT GetCaretHeight();
		void GetCaretPos(POINT* pt) const;

		BOOL GetAllowBeep();
		void SetAllowBeep(BOOL fAllowBeep);
		WORD GetDefaultAlign();
		void SetDefaultAlign(WORD wNewAlign);
		BOOL GetRichTextFlag();
		void SetRichTextFlag(BOOL fNew);
		LONG GetDefaultLeftIndent();
		void SetDefaultLeftIndent(LONG lNewIndent);
		BOOL SetSaveSelection(BOOL fSaveSelection);
		HRESULT OnTxInPlaceDeactivate();
		HRESULT OnTxInPlaceActivate(LPCRECT prcClient);
		BOOL GetActiveState(void) { return fInplaceActive; }
		BOOL DoSetCursor(RECT *prc, POINT *pt);
		void SetTransparent(BOOL fTransparent);
		void GetControlRect(LPRECT prc);
		LONG SetAccelPos(LONG laccelpos);
		WCHAR SetPasswordChar(WCHAR chPasswordChar);
		void SetDisabled(BOOL fOn);
		LONG SetSelBarWidth(LONG lSelBarWidth);
		BOOL GetTimerState();

		void SetCharFormat(CHARFORMAT2W &c);
		void SetParaFormat(PARAFORMAT2 &p);

		// -----------------------------
		//	IUnknown interface
		// -----------------------------
		virtual HRESULT _stdcall QueryInterface(REFIID riid, void **ppvObject);
		virtual ULONG _stdcall AddRef(void);
		virtual ULONG _stdcall Release(void);

		// -----------------------------
		//	ITextHost interface
		// -----------------------------
		virtual HDC TxGetDC();
		virtual INT TxReleaseDC(HDC hdc);
		virtual BOOL TxShowScrollBar(INT fnBar, BOOL fShow);
		virtual BOOL TxEnableScrollBar (INT fuSBFlags, INT fuArrowflags);
		virtual BOOL TxSetScrollRange(INT fnBar, LONG nMinPos, INT nMaxPos, BOOL fRedraw);
		virtual BOOL TxSetScrollPos (INT fnBar, INT nPos, BOOL fRedraw);
		virtual void TxInvalidateRect(LPCRECT prc, BOOL fMode);
		virtual void TxViewChange(BOOL fUpdate);
		virtual BOOL TxCreateCaret(HBITMAP hbmp, INT xWidth, INT yHeight);
		virtual BOOL TxShowCaret(BOOL fShow);
		virtual BOOL TxSetCaretPos(INT x, INT y);
		virtual BOOL TxSetTimer(UINT idTimer, UINT uTimeout);
		virtual void TxKillTimer(UINT idTimer);
		virtual void TxScrollWindowEx (INT dx, INT dy, LPCRECT lprcScroll, LPCRECT lprcClip, HRGN hrgnUpdate, LPRECT lprcUpdate, UINT fuScroll);
		virtual void TxSetCapture(BOOL fCapture);
		virtual void TxSetFocus();
		virtual void TxSetCursor(HCURSOR hcur, BOOL fText);
		virtual BOOL TxScreenToClient (LPPOINT lppt);
		virtual BOOL TxClientToScreen (LPPOINT lppt);
		virtual HRESULT TxActivate( LONG * plOldState );
		virtual HRESULT TxDeactivate( LONG lNewState );
		virtual HRESULT TxGetClientRect(LPRECT prc);
		virtual HRESULT TxGetViewInset(LPRECT prc);
		virtual HRESULT TxGetCharFormat(const CHARFORMATW **ppCF );
		virtual HRESULT TxGetParaFormat(const PARAFORMAT **ppPF);
		virtual COLORREF TxGetSysColor(int nIndex);
		virtual HRESULT TxGetBackStyle(TXTBACKSTYLE *pstyle);
		virtual HRESULT TxGetMaxLength(DWORD *plength);
		virtual HRESULT TxGetScrollBars(DWORD *pdwScrollBar);
		virtual HRESULT TxGetPasswordChar(TCHAR *pch);
		virtual HRESULT TxGetAcceleratorPos(LONG *pcp);
		virtual HRESULT TxGetExtent(LPSIZEL lpExtent);
		virtual HRESULT OnTxCharFormatChange (const CHARFORMATW * pcf);
		virtual HRESULT OnTxParaFormatChange (const PARAFORMAT * ppf);
		virtual HRESULT TxGetPropertyBits(DWORD dwMask, DWORD *pdwBits);
		virtual HRESULT TxNotify(DWORD iNotify, void *pv);
		virtual HIMC TxImmGetContext(void);
		virtual void TxImmReleaseContext(HIMC himc);
		virtual HRESULT TxGetSelectionBarWidth (LONG *lSelBarWidth);

	private:
		CRichEditUI *m_re;
		ULONG	cRefs;					// Reference Count
		ITextServices	*pserv;		    // pointer to Text Services object
		// Properties

		DWORD		dwStyle;				// style bits

		unsigned	fEnableAutoWordSel	:1;	// enable Word style auto word selection?
		unsigned	fWordWrap			:1;	// Whether control should word wrap
		unsigned	fAllowBeep			:1;	// Whether beep is allowed
		unsigned	fRich				:1;	// Whether control is rich text
		unsigned	fSaveSelection		:1;	// Whether to save the selection when inactive
		unsigned	fInplaceActive		:1; // Whether control is inplace active
		unsigned	fTransparent		:1; // Whether control is transparent
		unsigned	fTimer				:1;	// A timer is set
		unsigned    fCaptured           :1;
		unsigned    fShowCaret          :1;
		unsigned    fNeedFreshCaret     :1; // 修正改变大小后点击其他位置原来光标不能消除的问题

		INT         iCaretWidth;
		INT         iCaretHeight;
		INT         iCaretX;
		INT         iCaretY;
		INT         iCaretLastWidth;
		INT         iCaretLastHeight;
		LONG		lSelBarWidth;			// Width of the selection bar
		LONG  		cchTextMost;			// maximum text size
		RECT		rcClient;				// Client Rect for this control
		SIZEL		sizelExtent;			// Extent array
		CHARFORMAT2W cf;					// Default character format
		PARAFORMAT2	pf;					    // Default paragraph format
		LONG		laccelpos;				// Accelerator position
		WCHAR		chPasswordChar;		    // Password character
	};

	// Convert Pixels on the X axis to Himetric
	LONG DXtoHimetricX(LONG dx, LONG xPerInch)
	{
		return (LONG) MulDiv(dx, HIMETRIC_PER_INCH, xPerInch);
	}

	// Convert Pixels on the Y axis to Himetric
	LONG DYtoHimetricY(LONG dy, LONG yPerInch)
	{
		return (LONG) MulDiv(dy, HIMETRIC_PER_INCH, yPerInch);
	}

	// GDI/RichEdit 只用 COLORREF（无 alpha）。主题次要字色常是半透明白（如 #FFFFFFA6），
	// 若直接丢 A 会变成纯白，多行 ClearType 强制不透明后更刺眼。先按控件底色合成不透明色。
	DWORD ResolveRichEditBlendBackground(CRichEditUI* re)
	{
		for( CControlUI* p = re; p != NULL; p = p->GetParent() ) {
			const DWORD bg = p->GetBackgroundColor();
			if( bg != 0 && DuiColorA(bg) >= 0xF0 )
				return bg;
		}
		if( re != NULL && re->GetManager() != NULL ) {
			const DWORD win = re->GetManager()->GetWindowBackgroundColor();
			if( win != 0 ) return win;
		}
		return 0xFFFFFFFF;
	}

	DWORD ResolveRichEditSelectionColor(CRichEditUI* re)
	{
		CThemeManager* tm = CThemeManager::GetInstance();
		if( tm != NULL ) {
			CTheme* th = tm->GetCurrentTheme();
			if( th == NULL ) th = tm->FindTheme(tm->GetDefaultThemeId());
			if( th != NULL ) {
				DWORD c = 0;
				if( th->TryGetToken(_T("color-selection"), c) && c != 0 )
					return DuiColorSetA(c, 0xA0);
			}
		}
		COLORREF cr = ::GetSysColor(COLOR_HIGHLIGHT);
		return DuiColorFromRGB(GetRValue(cr), GetGValue(cr), GetBValue(cr), 0xA0);
	}

	void PaintReadonlySelectionBg(IRenderContext& ctx, CRichEditUI* re, const RECT& rcText)
	{
		if( re == NULL ) return;
		long a = 0, b = 0;
		re->GetSel(a, b);
		if( a == b ) return;
		const long len = re->GetTextLength(GTL_DEFAULT);
		if( b < 0 || b > len ) b = len;
		if( a < 0 ) a = 0;
		if( a > b ) {
			const long t = a; a = b; b = t;
		}
		if( a >= b ) return;

		const DWORD selBg = re->GetAdjustColor(ResolveRichEditSelectionColor(re));
		// 全选：铺满正文区（与 DWrite 行高一致，避免切 TxDraw 导致换行跳动）
		if( a == 0 && b >= len ) {
			ctx.DrawColor(rcText, selBg);
			return;
		}

		int lineH = 18;
		if( re->GetManager() != NULL ) {
			TFontInfo* fi = re->GetManager()->GetFontInfo(re->GetFont());
			if( fi == NULL ) fi = re->GetManager()->GetDefaultFontInfo();
			if( fi != NULL ) {
				lineH = fi->tm.tmHeight + fi->tm.tmExternalLeading;
				if( lineH < 14 ) lineH = 14;
			}
		}

		const long line0 = re->LineFromChar(a);
		const long line1 = re->LineFromChar(b > a ? b - 1 : a);
		for( long line = line0; line <= line1; ++line ) {
			const int iLineStart = re->LineIndex((int)line);
			if( iLineStart < 0 ) continue;
			const int cch = re->LineLength(iLineStart);
			const int iLineEnd = iLineStart + (cch > 0 ? cch : 0);
			long sel0 = a > iLineStart ? a : iLineStart;
			long sel1 = b < iLineEnd ? b : iLineEnd;
			if( sel0 >= sel1 ) {
				// 空行也给一条细高亮
				if( line == line0 || line == line1 ) {
					CDuiPoint p = re->PosFromChar((UINT)iLineStart);
					RECT rc = { rcText.left, p.y, rcText.right, p.y + lineH };
					if( rc.bottom > rcText.bottom ) rc.bottom = rcText.bottom;
					if( rc.top < rcText.bottom && rc.bottom > rcText.top )
						ctx.DrawColor(rc, selBg);
				}
				continue;
			}
			CDuiPoint p0 = re->PosFromChar((UINT)sel0);
			CDuiPoint p1 = re->PosFromChar((UINT)sel1);
			RECT rc = { p0.x, p0.y, (line < line1) ? rcText.right : p1.x, p0.y + lineH };
			if( line > line0 ) rc.left = rcText.left;
			if( rc.right < rc.left + 4 ) rc.right = rc.left + 4;
			if( rc.right > rcText.right ) rc.right = rcText.right;
			if( rc.bottom > rcText.bottom ) rc.bottom = rcText.bottom;
			if( rc.top < rcText.bottom && rc.bottom > rcText.top )
				ctx.DrawColor(rc, selBg);
		}
	}

	DWORD SolidifyRichEditTextColor(CRichEditUI* re, DWORD dwColor)
	{
		const BYTE a = DuiColorA(dwColor);
		if( a >= 0xF8 )
			return DuiColorFromRGB(DuiColorR(dwColor), DuiColorG(dwColor), DuiColorB(dwColor), 0xFF);

		const DWORD bg = ResolveRichEditBlendBackground(re);
		const int ia = 255 - (int)a;
		const BYTE r = (BYTE)((DuiColorR(dwColor) * (int)a + DuiColorR(bg) * ia) / 255);
		const BYTE g = (BYTE)((DuiColorG(dwColor) * (int)a + DuiColorG(bg) * ia) / 255);
		const BYTE b = (BYTE)((DuiColorB(dwColor) * (int)a + DuiColorB(bg) * ia) / 255);
		return DuiColorFromRGB(r, g, b, 0xFF);
	}

	HRESULT InitDefaultCharFormat(CRichEditUI* re, CHARFORMAT2W* pcf, HFONT hfont) 
	{
		memset(pcf, 0, sizeof(CHARFORMAT2W));
		if(hfont == NULL) {
			hfont = re->GetManager()->GetFont(re->GetFont());
		}
		LOGFONT lf;
		::GetObject(hfont, sizeof(LOGFONT), &lf);

		DWORD dwColor = re->GetColor();
		if( dwColor == 0 && re->GetManager() != NULL )
			dwColor = re->GetManager()->GetDefaultFontColor();
		dwColor = SolidifyRichEditTextColor(re, dwColor);
		if(re->GetManager()->IsLayered()) {
			CRenderEngine::CheckAlphaColor(dwColor);
		}
		pcf->cbSize = sizeof(CHARFORMAT2W);
		pcf->crTextColor = DuiColorToCOLORREF(dwColor);
		LONG yPixPerInch = GetDeviceCaps(re->GetManager()->GetPaintDC(), LOGPIXELSY);
		pcf->yHeight = -lf.lfHeight * LY_PER_INCH / yPixPerInch;
		pcf->yOffset = 0;
		pcf->dwEffects = 0;
		pcf->dwMask = CFM_SIZE | CFM_OFFSET | CFM_FACE | CFM_CHARSET | CFM_COLOR | CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE;
		if(lf.lfWeight >= FW_BOLD)
			pcf->dwEffects |= CFE_BOLD;
		if(lf.lfItalic)
			pcf->dwEffects |= CFE_ITALIC;
		if(lf.lfUnderline)
			pcf->dwEffects |= CFE_UNDERLINE;
		pcf->bCharSet = lf.lfCharSet;
		pcf->bPitchAndFamily = lf.lfPitchAndFamily;
#ifdef _UNICODE
		_tcscpy(pcf->szFaceName, lf.lfFaceName);
#else
		//need to thunk pcf->szFaceName to a standard char string.in this case it's easy because our thunk is also our copy
		MultiByteToWideChar(CP_ACP, 0, lf.lfFaceName, LF_FACESIZE, pcf->szFaceName, LF_FACESIZE) ;
#endif

		return S_OK;
	}

	HRESULT InitDefaultParaFormat(CRichEditUI* re, PARAFORMAT2* ppf) 
	{	
		memset(ppf, 0, sizeof(PARAFORMAT2));
		ppf->cbSize = sizeof(PARAFORMAT2);
		ppf->dwMask = PFM_ALL;
		ppf->wAlignment = PFA_LEFT;
		ppf->cTabCount = 1;
		ppf->rgxTabs[0] = lDefaultTab;

		return S_OK;
	}

	HRESULT CreateHost(CRichEditUI *re, const CREATESTRUCT *pcs, CTxtWinHost **pptec)
	{
		HRESULT hr = E_FAIL;
		CTxtWinHost *phost = new CTxtWinHost();
		if(phost) {
			if (phost->Init(re, pcs)) {
				*pptec = phost;
				hr = S_OK;
			}
		}

		if (FAILED(hr)) {
			delete phost;
		}

		return TRUE;
	}

	CTxtWinHost::CTxtWinHost() : m_re(NULL)
	{
		::ZeroMemory(&cRefs, (size_t)((char*)this + sizeof(CTxtWinHost) - (char*)&cRefs));
		cchTextMost = cInitTextMax;
		laccelpos = -1;
	}

	CTxtWinHost::~CTxtWinHost()
	{
		pserv->OnTxInPlaceDeactivate();
		pserv->Release();
	}

	////////////////////// Create/Init/Destruct Commands ///////////////////////

	BOOL CTxtWinHost::Init(CRichEditUI *re, const CREATESTRUCT *pcs)
	{
		IUnknown *pUnk = NULL;
		HRESULT hr;

		m_re = re;
		// Initialize Reference count
		cRefs = 1;

		// Create and cache CHARFORMAT for this control
		if(FAILED(InitDefaultCharFormat(re, &cf, NULL)))
			return FALSE;

		// Create and cache PARAFORMAT for this control
		if(FAILED(InitDefaultParaFormat(re, &pf)))
			return FALSE;

		// edit controls created without a window are multiline by default
		// so that paragraph formats can be
		dwStyle = ES_MULTILINE;

		// edit controls are rich by default
		fRich = re->IsRich();

		cchTextMost = re->GetLimitText();

		if (pcs )
		{
			dwStyle = pcs->style;

			if ( !(dwStyle & (ES_AUTOHSCROLL | WS_HSCROLL)) )
			{
				fWordWrap = TRUE;
			}
		}

		if( !(dwStyle & ES_LEFT) )
		{
			if(dwStyle & ES_CENTER)
				pf.wAlignment = PFA_CENTER;
			else if(dwStyle & ES_RIGHT)
				pf.wAlignment = PFA_RIGHT;
		}

		fInplaceActive = TRUE;

		PCreateTextServices TextServicesProc = NULL;
#ifdef _UNICODE		
		HMODULE hmod = LoadLibrary(_T("Msftedit.dll"));
#else
		HMODULE hmod = LoadLibrary(_T("Riched20.dll"));
#endif
		if (hmod) {
			TextServicesProc = (PCreateTextServices)GetProcAddress(hmod,"CreateTextServices");
		}
		if (TextServicesProc != NULL) {
			hr = TextServicesProc(NULL, this, &pUnk);
		}

		hr = pUnk->QueryInterface(IID_ITextServices,(void **)&pserv);

		// Whether the previous call succeeded or failed we are done
		// with the private interface.
		pUnk->Release();

		if(FAILED(hr))
		{
			return FALSE;
		}

		// Set window text
		if(pcs && pcs->lpszName)
		{
#ifdef _UNICODE		
			if(FAILED(pserv->TxSetText((TCHAR *)pcs->lpszName)))
				return FALSE;
#else
			size_t iLen = _tcslen(pcs->lpszName);
			LPWSTR lpText = new WCHAR[iLen + 1];
			::ZeroMemory(lpText, (iLen + 1) * sizeof(WCHAR));
			::MultiByteToWideChar(CP_ACP, 0, pcs->lpszName, -1, (LPWSTR)lpText, iLen) ;
			if(FAILED(pserv->TxSetText((LPWSTR)lpText))) {
				delete[] lpText;
				return FALSE;
			}
			delete[] lpText;
#endif
		}

		return TRUE;
	}

	/////////////////////////////////  IUnknown ////////////////////////////////


	HRESULT CTxtWinHost::QueryInterface(REFIID riid, void **ppvObject)
	{
		HRESULT hr = E_NOINTERFACE;
		*ppvObject = NULL;

		if (IsEqualIID(riid, IID_IUnknown) 
			|| IsEqualIID(riid, IID_ITextHost)) 
		{
			AddRef();
			*ppvObject = (ITextHost *) this;
			hr = S_OK;
		}

		return hr;
	}

	ULONG CTxtWinHost::AddRef(void)
	{
		return ++cRefs;
	}

	ULONG CTxtWinHost::Release(void)
	{
		ULONG c_Refs = --cRefs;

		if (c_Refs == 0)
		{
			delete this;
		}

		return c_Refs;
	}

	/////////////////////////////////  Far East Support  //////////////////////////////////////

	HIMC CTxtWinHost::TxImmGetContext(void)
	{
		// 无窗 RichEdit：返回 ImmGetContext(paint) 会导致 Text Services 走 IMM 路径后
		// WM_CHAR 被吃掉（数字/英文也输不进）。保持 NULL，由 MessageHandler 钉候选窗。
		return NULL;
	}

	void CTxtWinHost::TxImmReleaseContext(HIMC /*himc*/)
	{
	}

	//////////////////////////// ITextHost Interface  ////////////////////////////

	HDC CTxtWinHost::TxGetDC()
	{
		return m_re->GetManager()->GetPaintDC();
	}

	int CTxtWinHost::TxReleaseDC(HDC hdc)
	{
		return 1;
	}

	BOOL CTxtWinHost::TxShowScrollBar(INT fnBar, BOOL fShow)
	{
		CScrollBarUI* pVerticalScrollBar = m_re->GetVerticalScrollBar();
		CScrollBarUI* pHorizontalScrollBar = m_re->GetHorizontalScrollBar();
		if( fnBar == SB_VERT && pVerticalScrollBar ) {
			dwStyle |= ES_AUTOVSCROLL;
			pserv->OnTxPropertyBitsChange(TXTBIT_SCROLLBARCHANGE, dwStyle);
			pVerticalScrollBar->SetVisible(fShow == TRUE);
		}
		else if( fnBar == SB_HORZ && pHorizontalScrollBar ) {
			dwStyle |= ES_AUTOHSCROLL;
			pserv->OnTxPropertyBitsChange(TXTBIT_SCROLLBARCHANGE, dwStyle);
			pHorizontalScrollBar->SetVisible(fShow == TRUE);
		}
		else if( fnBar == SB_BOTH ) {
			dwStyle |= ES_AUTOVSCROLL | ES_AUTOHSCROLL;
			pserv->OnTxPropertyBitsChange(TXTBIT_SCROLLBARCHANGE, dwStyle);
			if( pVerticalScrollBar ) pVerticalScrollBar->SetVisible(fShow == TRUE);
			if( pHorizontalScrollBar ) pHorizontalScrollBar->SetVisible(fShow == TRUE);
		}
		return TRUE;
	}

	BOOL CTxtWinHost::TxEnableScrollBar (INT fuSBFlags, INT fuArrowflags)
	{
		if( fuSBFlags == SB_VERT ) {
			dwStyle |= ES_AUTOVSCROLL | WS_VSCROLL;
			if(pserv) pserv->OnTxPropertyBitsChange(TXTBIT_SCROLLBARCHANGE, dwStyle);

			m_re->EnableScrollBar(true, m_re->GetHorizontalScrollBar() != NULL);
			m_re->GetVerticalScrollBar()->SetVisible(fuArrowflags != ESB_DISABLE_BOTH);
		}
		else if( fuSBFlags == SB_HORZ ) {
			dwStyle |= ES_AUTOHSCROLL | WS_VSCROLL;
			if(pserv) pserv->OnTxPropertyBitsChange(TXTBIT_SCROLLBARCHANGE, dwStyle);

			m_re->EnableScrollBar(m_re->GetVerticalScrollBar() != NULL, true);
			m_re->GetHorizontalScrollBar()->SetVisible(fuArrowflags != ESB_DISABLE_BOTH);
		}
		else if( fuSBFlags == SB_BOTH ) {
			dwStyle |= ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL | ES_AUTOHSCROLL;
			if(pserv) pserv->OnTxPropertyBitsChange(TXTBIT_SCROLLBARCHANGE, dwStyle);

			m_re->EnableScrollBar(true, true);
			m_re->GetVerticalScrollBar()->SetVisible(fuArrowflags != ESB_DISABLE_BOTH);
			m_re->GetHorizontalScrollBar()->SetVisible(fuArrowflags != ESB_DISABLE_BOTH);
		}
		return TRUE;
	}

	BOOL CTxtWinHost::TxSetScrollRange(INT fnBar, LONG nMinPos, INT nMaxPos, BOOL fRedraw)
	{
		CScrollBarUI* pVerticalScrollBar = m_re->GetVerticalScrollBar();
		CScrollBarUI* pHorizontalScrollBar = m_re->GetHorizontalScrollBar();
		if( fnBar == SB_VERT && pVerticalScrollBar ) {
			if( nMaxPos - nMinPos - rcClient.bottom + rcClient.top <= 0 ) {
				pVerticalScrollBar->SetVisible(false);
			}
			else {
				pVerticalScrollBar->SetVisible(true);
				pVerticalScrollBar->SetScrollRange(nMaxPos - nMinPos - rcClient.bottom + rcClient.top);
			}
		}
		else if( fnBar == SB_HORZ && pHorizontalScrollBar ) {
			if( nMaxPos - nMinPos - rcClient.right + rcClient.left <= 0 ) {
				pHorizontalScrollBar->SetVisible(false);
			}
			else {
				pHorizontalScrollBar->SetVisible(true);
				pHorizontalScrollBar->SetScrollRange(nMaxPos - nMinPos - rcClient.right + rcClient.left);
			}   
		}
		return TRUE;
	}

	BOOL CTxtWinHost::TxSetScrollPos (INT fnBar, INT nPos, BOOL fRedraw)
	{
		CScrollBarUI* pVerticalScrollBar = m_re->GetVerticalScrollBar();
		CScrollBarUI* pHorizontalScrollBar = m_re->GetHorizontalScrollBar();
		if( fnBar == SB_VERT && pVerticalScrollBar ) {
			pVerticalScrollBar->SetScrollPos(nPos);
		}
		else if( fnBar == SB_HORZ && pHorizontalScrollBar ) {
			pHorizontalScrollBar->SetScrollPos(nPos);
		}
		return TRUE;
	}

	void CTxtWinHost::TxInvalidateRect(LPCRECT prc, BOOL fMode)
	{
		if( prc == NULL ) {
			m_re->Invalidate();
			return;
		}
		RECT rc = *prc;
		m_re->GetManager()->Invalidate(rc);
		// 局部脏区在 D2D+不透明底色下常把字擦掉却补不全；顺带标脏整控件
		m_re->Invalidate();
	}

	void CTxtWinHost::TxViewChange(BOOL fUpdate) 
	{
		if( m_re->OnTxViewChanged() ) m_re->Invalidate();
	}

	BOOL CTxtWinHost::TxCreateCaret(HBITMAP hbmp, INT xWidth, INT yHeight)
	{
		(void)hbmp;
		iCaretWidth = xWidth;
		iCaretHeight = yHeight;
		// 勿在父 HWND 上 CreateCaret：会与 WC_EDIT 子窗争用系统 caret
		return TRUE;
	}

	BOOL CTxtWinHost::TxShowCaret(BOOL fShow)
	{
		if( m_re != NULL && m_re->IsReadOnly() )
			fShow = FALSE;
		fShowCaret = fShow;
		if( m_re != NULL && m_re->IsFocused() )
			m_re->Invalidate();
		return TRUE;
	}

	BOOL CTxtWinHost::TxSetCaretPos(INT x, INT y)
	{
		if( m_re != NULL && m_re->GetManager() != NULL ) {
			RECT rcCaret = { iCaretX, iCaretY, iCaretX + iCaretLastWidth, iCaretY + iCaretLastHeight };
			m_re->GetManager()->Invalidate(rcCaret);
		}
		fNeedFreshCaret = FALSE;
		iCaretLastWidth = iCaretWidth;
		iCaretLastHeight = iCaretHeight;
		iCaretX = x;
		iCaretY = y;
		if( m_re != NULL && m_re->GetManager() != NULL ) {
			RECT rcCaret = { iCaretX, iCaretY, iCaretX + iCaretWidth, iCaretY + iCaretHeight };
			m_re->GetManager()->Invalidate(rcCaret);
		}
		return TRUE;
	}

	BOOL CTxtWinHost::TxSetTimer(UINT idTimer, UINT uTimeout)
	{
		fTimer = TRUE;
		// 插入符闪烁由 host CARET_BLINK_TIMERID 自管；引擎 TxSetTimer 仅应答
		(void)idTimer;
		(void)uTimeout;
		return TRUE;
	}

	void CTxtWinHost::TxKillTimer(UINT idTimer)
	{
		fTimer = FALSE;
		(void)idTimer;
	}

	void CTxtWinHost::TxScrollWindowEx (INT dx, INT dy, LPCRECT lprcScroll,	LPCRECT lprcClip,	HRGN hrgnUpdate, LPRECT lprcUpdate,	UINT fuScroll)	
	{
		return;
	}

	void CTxtWinHost::TxSetCapture(BOOL fCapture)
	{
		if (fCapture) m_re->GetManager()->SetCapture();
		else m_re->GetManager()->ReleaseCapture();
		fCaptured = fCapture;
	}

	void CTxtWinHost::TxSetFocus()
	{
		m_re->SetFocus();
	}

	void CTxtWinHost::TxSetCursor(HCURSOR hcur,	BOOL fText)
	{
		::SetCursor(hcur);
	}

	BOOL CTxtWinHost::TxScreenToClient(LPPOINT lppt)
	{
		return ::ScreenToClient(m_re->GetManager()->GetPaintWindow(), lppt);	
	}

	BOOL CTxtWinHost::TxClientToScreen(LPPOINT lppt)
	{
		return ::ClientToScreen(m_re->GetManager()->GetPaintWindow(), lppt);
	}

	HRESULT CTxtWinHost::TxActivate(LONG *plOldState)
	{
		return S_OK;
	}

	HRESULT CTxtWinHost::TxDeactivate(LONG lNewState)
	{
		return S_OK;
	}

	HRESULT CTxtWinHost::TxGetClientRect(LPRECT prc)
	{
		*prc = rcClient;
		GetControlRect(prc);
		return NOERROR;
	}

	HRESULT CTxtWinHost::TxGetViewInset(LPRECT prc) 
	{
		prc->left = prc->right = prc->top = prc->bottom = 0;
		return NOERROR;	
	}

	HRESULT CTxtWinHost::TxGetCharFormat(const CHARFORMATW **ppCF)
	{
		*ppCF = &cf;
		return NOERROR;
	}

	HRESULT CTxtWinHost::TxGetParaFormat(const PARAFORMAT **ppPF)
	{
		*ppPF = &pf;
		return NOERROR;
	}

	COLORREF CTxtWinHost::TxGetSysColor(int nIndex) 
	{
		return ::GetSysColor(nIndex);
	}

	HRESULT CTxtWinHost::TxGetBackStyle(TXTBACKSTYLE *pstyle)
	{
		*pstyle = !fTransparent ? TXTBACK_OPAQUE : TXTBACK_TRANSPARENT;
		return NOERROR;
	}

	HRESULT CTxtWinHost::TxGetMaxLength(DWORD *pLength)
	{
		*pLength = cchTextMost;
		return NOERROR;
	}

	HRESULT CTxtWinHost::TxGetScrollBars(DWORD *pdwScrollBar)
	{
		*pdwScrollBar =  dwStyle & (WS_VSCROLL | WS_HSCROLL | ES_AUTOVSCROLL | 
			ES_AUTOHSCROLL | ES_DISABLENOSCROLL);

		return NOERROR;
	}

	HRESULT CTxtWinHost::TxGetPasswordChar(TCHAR *pch)
	{
#ifdef _UNICODE
		*pch = chPasswordChar;
#else
		::WideCharToMultiByte(CP_ACP, 0, &chPasswordChar, 1, pch, 1, NULL, NULL) ;
#endif
		return NOERROR;
	}

	HRESULT CTxtWinHost::TxGetAcceleratorPos(LONG *pcp)
	{
		*pcp = laccelpos;
		return S_OK;
	} 										   

	HRESULT CTxtWinHost::OnTxCharFormatChange(const CHARFORMATW *pcf)
	{
		return S_OK;
	}

	HRESULT CTxtWinHost::OnTxParaFormatChange(const PARAFORMAT *ppf)
	{
		return S_OK;
	}

	HRESULT CTxtWinHost::TxGetPropertyBits(DWORD dwMask, DWORD *pdwBits) 
	{
		DWORD dwProperties = 0;

		if (fRich)
		{
			dwProperties = TXTBIT_RICHTEXT;
		}

		if (dwStyle & ES_MULTILINE)
		{
			dwProperties |= TXTBIT_MULTILINE;
		}

		if (dwStyle & ES_READONLY)
		{
			dwProperties |= TXTBIT_READONLY;
		}

		if (dwStyle & ES_PASSWORD)
		{
			dwProperties |= TXTBIT_USEPASSWORD;
		}

		if (!(dwStyle & ES_NOHIDESEL))
		{
			dwProperties |= TXTBIT_HIDESELECTION;
		}

		if (fEnableAutoWordSel)
		{
			dwProperties |= TXTBIT_AUTOWORDSEL;
		}

		if (fWordWrap)
		{
			dwProperties |= TXTBIT_WORDWRAP;
		}

		if (fAllowBeep)
		{
			dwProperties |= TXTBIT_ALLOWBEEP;
		}

		if (fSaveSelection)
		{
			dwProperties |= TXTBIT_SAVESELECTION;
		}

		*pdwBits = dwProperties & dwMask; 
		return NOERROR;
	}


	HRESULT CTxtWinHost::TxNotify(DWORD iNotify, void *pv)
	{
		if( iNotify == EN_REQUESTRESIZE ) {
			RECT rc;
			REQRESIZE *preqsz = (REQRESIZE *)pv;
			GetControlRect(&rc);
			rc.bottom = rc.top + preqsz->rc.bottom;
			rc.right  = rc.left + preqsz->rc.right;
			SetClientRect(&rc);
			return S_OK;
		}
		m_re->OnTxNotify(iNotify, pv);
		return S_OK;
	}

	HRESULT CTxtWinHost::TxGetExtent(LPSIZEL lpExtent)
	{
		*lpExtent = sizelExtent;
		return S_OK;
	}

	HRESULT	CTxtWinHost::TxGetSelectionBarWidth (LONG *plSelBarWidth)
	{
		*plSelBarWidth = lSelBarWidth;
		return S_OK;
	}

	void CTxtWinHost::SetWordWrap(BOOL _fWordWrap)
	{
		fWordWrap = _fWordWrap;
		pserv->OnTxPropertyBitsChange(TXTBIT_WORDWRAP, fWordWrap ? TXTBIT_WORDWRAP : 0);
	}

	BOOL CTxtWinHost::IsReadOnly()
	{
		return (dwStyle & ES_READONLY) != 0;
	}

	void CTxtWinHost::SetReadOnly(BOOL fReadOnly)
	{
		if (fReadOnly)
		{
			dwStyle |= ES_READONLY;
		}
		else
		{
			dwStyle &= ~ES_READONLY;
		}

		pserv->OnTxPropertyBitsChange(TXTBIT_READONLY, 
			fReadOnly ? TXTBIT_READONLY : 0);
	}

	void CTxtWinHost::SetFont(HFONT hFont) 
	{
		if( hFont == NULL ) return;
		LOGFONT lf;
		::GetObject(hFont, sizeof(LOGFONT), &lf);
		LONG yPixPerInch = ::GetDeviceCaps(m_re->GetManager()->GetPaintDC(), LOGPIXELSY);
		cf.yHeight = -lf.lfHeight * LY_PER_INCH / yPixPerInch;
		if(lf.lfWeight >= FW_BOLD) cf.dwEffects |= CFE_BOLD;
		else cf.dwEffects &= ~CFE_BOLD;
		if(lf.lfItalic) cf.dwEffects |= CFE_ITALIC;
		else cf.dwEffects &= ~CFE_ITALIC;
		if(lf.lfUnderline) cf.dwEffects |= CFE_UNDERLINE;
		else cf.dwEffects &= ~CFE_UNDERLINE;
		cf.bCharSet = lf.lfCharSet;
		cf.bPitchAndFamily = lf.lfPitchAndFamily;
#ifdef _UNICODE
		_tcscpy(cf.szFaceName, lf.lfFaceName);
#else
		//need to thunk pcf->szFaceName to a standard char string.in this case it's easy because our thunk is also our copy
		MultiByteToWideChar(CP_ACP, 0, lf.lfFaceName, LF_FACESIZE, cf.szFaceName, LF_FACESIZE) ;
#endif

		pserv->OnTxPropertyBitsChange(TXTBIT_CHARFORMATCHANGE, 
			TXTBIT_CHARFORMATCHANGE);
	}

	void CTxtWinHost::SetColor(DWORD dwColor)
	{
		const COLORREF cr = DuiColorToCOLORREF(SolidifyRichEditTextColor(m_re, dwColor));
		// DoPaint 每帧都会调用；格式变更通知会让引擎回调失效，颜色不变时必须跳过，否则重绘死循环
		if( cr == cf.crTextColor ) return;
		cf.crTextColor = cr;
		pserv->OnTxPropertyBitsChange(TXTBIT_CHARFORMATCHANGE, 
			TXTBIT_CHARFORMATCHANGE);
	}

	SIZEL* CTxtWinHost::GetExtent() 
	{
		return &sizelExtent;
	}

	void CTxtWinHost::SetExtent(SIZEL *psizelExtent) 
	{ 
		sizelExtent = *psizelExtent; 
		pserv->OnTxPropertyBitsChange(TXTBIT_EXTENTCHANGE, TXTBIT_EXTENTCHANGE);
	}

	void CTxtWinHost::LimitText(LONG nChars)
	{
		cchTextMost = nChars;
		if( cchTextMost <= 0 ) cchTextMost = cInitTextMax;
		pserv->OnTxPropertyBitsChange(TXTBIT_MAXLENGTHCHANGE, TXTBIT_MAXLENGTHCHANGE);
	}

	BOOL CTxtWinHost::IsCaptured()
	{
		return fCaptured;
	}

	BOOL CTxtWinHost::IsShowCaret()
	{
		return fShowCaret;
	}

	void CTxtWinHost::NeedFreshCaret()
	{
		fNeedFreshCaret = TRUE;
	}

	INT CTxtWinHost::GetCaretWidth()
	{
		return iCaretWidth;
	}

	INT CTxtWinHost::GetCaretHeight()
	{
		return iCaretHeight;
	}

	void CTxtWinHost::GetCaretPos(POINT* pt) const
	{
		if( pt != NULL ) {
			pt->x = iCaretX;
			pt->y = iCaretY;
		}
	}

	BOOL CTxtWinHost::GetAllowBeep()
	{
		return fAllowBeep;
	}

	void CTxtWinHost::SetAllowBeep(BOOL fAllowBeep)
	{
		this->fAllowBeep = fAllowBeep;

		pserv->OnTxPropertyBitsChange(TXTBIT_ALLOWBEEP, 
			fAllowBeep ? TXTBIT_ALLOWBEEP : 0);
	}

	WORD CTxtWinHost::GetDefaultAlign()
	{
		return pf.wAlignment;
	}

	void CTxtWinHost::SetDefaultAlign(WORD wNewAlign)
	{
		pf.wAlignment = wNewAlign;

		// Notify control of property change
		pserv->OnTxPropertyBitsChange(TXTBIT_PARAFORMATCHANGE, 0);
	}

	BOOL CTxtWinHost::GetRichTextFlag()
	{
		return fRich;
	}

	void CTxtWinHost::SetRichTextFlag(BOOL fNew)
	{
		fRich = fNew;

		pserv->OnTxPropertyBitsChange(TXTBIT_RICHTEXT, 
			fNew ? TXTBIT_RICHTEXT : 0);
	}

	LONG CTxtWinHost::GetDefaultLeftIndent()
	{
		return pf.dxOffset;
	}

	void CTxtWinHost::SetDefaultLeftIndent(LONG lNewIndent)
	{
		pf.dxOffset = lNewIndent;

		pserv->OnTxPropertyBitsChange(TXTBIT_PARAFORMATCHANGE, 0);
	}

	void CTxtWinHost::SetClientRect(RECT *prc) 
	{
		rcClient = *prc;

		LONG xPerInch = ::GetDeviceCaps(m_re->GetManager()->GetPaintDC(), LOGPIXELSX); 
		LONG yPerInch =	::GetDeviceCaps(m_re->GetManager()->GetPaintDC(), LOGPIXELSY); 
		sizelExtent.cx = DXtoHimetricX(rcClient.right - rcClient.left, xPerInch);
		sizelExtent.cy = DYtoHimetricY(rcClient.bottom - rcClient.top, yPerInch);

		pserv->OnTxPropertyBitsChange(TXTBIT_VIEWINSETCHANGE, TXTBIT_VIEWINSETCHANGE);
	}

	BOOL CTxtWinHost::SetSaveSelection(BOOL f_SaveSelection)
	{
		BOOL fResult = f_SaveSelection;

		fSaveSelection = f_SaveSelection;

		// notify text services of property change
		pserv->OnTxPropertyBitsChange(TXTBIT_SAVESELECTION, 
			fSaveSelection ? TXTBIT_SAVESELECTION : 0);

		return fResult;		
	}

	HRESULT	CTxtWinHost::OnTxInPlaceDeactivate()
	{
		HRESULT hr = pserv->OnTxInPlaceDeactivate();

		if (SUCCEEDED(hr))
		{
			fInplaceActive = FALSE;
		}

		return hr;
	}

	HRESULT	CTxtWinHost::OnTxInPlaceActivate(LPCRECT prcClient)
	{
		fInplaceActive = TRUE;

		HRESULT hr = pserv->OnTxInPlaceActivate(prcClient);

		if (FAILED(hr))
		{
			fInplaceActive = FALSE;
		}

		return hr;
	}

	BOOL CTxtWinHost::DoSetCursor(RECT *prc, POINT *pt)
	{
		RECT rc = prc ? *prc : rcClient;

		// Is this in our rectangle?
		if (PtInRect(&rc, *pt))
		{
			RECT *prcClient = (!fInplaceActive || prc) ? &rc : NULL;
			pserv->OnTxSetCursor(DVASPECT_CONTENT,	-1, NULL, NULL,  m_re->GetManager()->GetPaintDC(),
				NULL, prcClient, pt->x, pt->y);

			return TRUE;
		}

		return FALSE;
	}

	void CTxtWinHost::GetControlRect(LPRECT prc)
	{
		prc->top = rcClient.top;
		prc->bottom = rcClient.bottom;
		prc->left = rcClient.left;
		prc->right = rcClient.right;
	}

	void CTxtWinHost::SetTransparent(BOOL f_Transparent)
	{
		fTransparent = f_Transparent;

		// notify text services of property change
		pserv->OnTxPropertyBitsChange(TXTBIT_BACKSTYLECHANGE, 0);
	}

	LONG CTxtWinHost::SetAccelPos(LONG l_accelpos)
	{
		LONG laccelposOld = l_accelpos;

		laccelpos = l_accelpos;

		// notify text services of property change
		pserv->OnTxPropertyBitsChange(TXTBIT_SHOWACCELERATOR, 0);

		return laccelposOld;
	}

	WCHAR CTxtWinHost::SetPasswordChar(WCHAR ch_PasswordChar)
	{
		WCHAR chOldPasswordChar = chPasswordChar;

		chPasswordChar = ch_PasswordChar;

		// notify text services of property change
		pserv->OnTxPropertyBitsChange(TXTBIT_USEPASSWORD, 
			(chPasswordChar != 0) ? TXTBIT_USEPASSWORD : 0);

		return chOldPasswordChar;
	}

	void CTxtWinHost::SetDisabled(BOOL fOn)
	{
		cf.dwMask	 |= CFM_COLOR | CFM_DISABLED;
		cf.dwEffects |= CFE_AUTOCOLOR | CFE_DISABLED;

		if( !fOn )
		{
			cf.dwEffects &= ~CFE_DISABLED;
		}

		pserv->OnTxPropertyBitsChange(TXTBIT_CHARFORMATCHANGE, 
			TXTBIT_CHARFORMATCHANGE);
	}

	LONG CTxtWinHost::SetSelBarWidth(LONG l_SelBarWidth)
	{
		LONG lOldSelBarWidth = lSelBarWidth;

		lSelBarWidth = l_SelBarWidth;

		if (lSelBarWidth)
		{
			dwStyle |= ES_SELECTIONBAR;
		}
		else
		{
			dwStyle &= (~ES_SELECTIONBAR);
		}

		pserv->OnTxPropertyBitsChange(TXTBIT_SELBARCHANGE, TXTBIT_SELBARCHANGE);

		return lOldSelBarWidth;
	}

	BOOL CTxtWinHost::GetTimerState()
	{
		return fTimer;
	}

	void CTxtWinHost::SetCharFormat(CHARFORMAT2W &c)
	{
		cf = c;
	}

	void CTxtWinHost::SetParaFormat(PARAFORMAT2 &p)
	{
		pf = p;
	}

	/////////////////////////////////////////////////////////////////////////////////////
	//
	//
	IMPLEMENT_DUICONTROL(CRichEditUI)
		CRichEditUI::CRichEditUI() : m_pTwh(NULL), m_bVScrollBarFixing(false), m_bWantTab(true), m_bWantReturn(true), 
		m_bWantCtrlReturn(true), m_bTransparent(true), m_bRich(true), m_bReadOnly(false), m_bWordWrap(false), m_dwColor(0), m_iFont(-1), 
		m_iLimitText(cInitTextMax), m_lTwhStyle(ES_MULTILINE), m_bDrawCaret(true), m_bInited(false), m_chLeadByte(0),m_uButtonState(0),
		m_dwPlaceholderColor(0xBAC0C5FF), m_uPlaceholderAlign(DT_SINGLELINE | DT_LEFT),
		m_pQueueTimers(NULL)
	{
#ifndef _UNICODE
		m_fAccumulateDBC =true;
#else
		m_fAccumulateDBC= false;
#endif
		m_pQueueTimers = new RichEditQueueTimers();
		::ZeroMemory(&m_rcTextPadding, sizeof(m_rcTextPadding));
		// 默认右键：全选 / 复制 / 粘贴；menu="false" 可关
		SetContextMenuUsed(true);
	}

	CRichEditUI::~CRichEditUI()
	{
		StopAllQueueTimers();
		if( m_pQueueTimers != NULL ) {
			delete m_pQueueTimers;
			m_pQueueTimers = NULL;
		}
		// 无窗口 RichEdit 的 WM_COPY/Ctrl+C 会把依赖本控件的 OLE 数据挂到剪贴板；
		// 关窗释放 ITextServices 前若不 Flush，易卡死或整进程退出。
		::OleFlushClipboard();
		if( m_pTwh ) {
			m_pTwh->Release();
			m_pManager->RemoveMessageFilter(this);
		}
	}

	LPCTSTR CRichEditUI::GetClass() const
	{
		return _T("RichEditUI");
	}

	LPVOID CRichEditUI::GetInterface(LPCTSTR pstrName)
	{
		if( _tcscmp(pstrName, DUI_CTR_RICHEDIT) == 0 ) return static_cast<CRichEditUI*>(this);
		return CContainerUI::GetInterface(pstrName);
	}

	bool CRichEditUI::StartQueueTimer(UINT idTimer, UINT uElapse)
	{
		if( uElapse == 0 ) uElapse = 530;
		if( m_pQueueTimers == NULL || m_pManager == NULL ) {
			return false;
		}
		StopQueueTimer(idTimer);
		RichEditTimerCtx* pCtx = new RichEditTimerCtx;
		pCtx->pSelf = this;
		pCtx->idTimer = idTimer;
		HANDLE hTimer = NULL;
		if( !::CreateTimerQueueTimer(&hTimer, NULL, RichEditQueueTimerProc,
			reinterpret_cast<PVOID>(pCtx), uElapse, uElapse, WT_EXECUTEDEFAULT) ) {
			delete pCtx;
			return false;
		}
		RichEditQueueTimers::Entry e;
		e.idTimer = idTimer;
		e.hTimer = hTimer;
		e.pCtx = pCtx;
		m_pQueueTimers->items.push_back(e);
		return true;
	}

	void CRichEditUI::StopQueueTimer(UINT idTimer)
	{
		if( m_pQueueTimers != NULL )
			m_pQueueTimers->Stop(idTimer);
	}

	void CRichEditUI::StopAllQueueTimers()
	{
		if( m_pQueueTimers != NULL )
			m_pQueueTimers->StopAll();
	}

	void CRichEditUI::StartCaretBlinkTimer()
	{
		if( IsReadOnly() ) {
			m_bDrawCaret = false;
			return;
		}
		m_bDrawCaret = true;
		StartQueueTimer(CARET_BLINK_TIMERID, GetCaretBlinkInterval());
	}

	void CRichEditUI::OnQueueTimerTick(UINT idTimer)
	{
		if( !IsFocused() ) return;
		if( idTimer == CARET_BLINK_TIMERID ) {
			if( IsReadOnly() ) {
				m_bDrawCaret = false;
				return;
			}
			m_bDrawCaret = !m_bDrawCaret;
			Invalidate();
			return;
		}
		if( m_pTwh != NULL )
			m_pTwh->GetTextServices()->TxSendMessage(WM_TIMER, idTimer, idTimer, 0);
	}

	UINT CRichEditUI::GetControlFlags() const
	{
		if( !IsEnabled() ) return CControlUI::GetControlFlags();

		return UIFLAG_SETCURSOR | UIFLAG_TABSTOP;
	}

	void CRichEditUI::SetEnabled(bool bEnabled)
	{
		CContainerUI::SetEnabled(bEnabled);
		if(m_pTwh) {
			if(IsEnabled()) {
				m_pTwh->SetColor(GetColor());
			}
			else {
				m_pTwh->SetColor (m_pManager->GetDefaultDisabledColor());
			}
		}
	}

	bool CRichEditUI::IsMultiLine()
	{
		return (m_lTwhStyle & ES_MULTILINE) == ES_MULTILINE;
	}

	void CRichEditUI::SetMultiLine(bool bMultiLine)
	{
		if(!bMultiLine) m_lTwhStyle &= ~ES_MULTILINE;
		else  m_lTwhStyle |= ES_MULTILINE;
	}

	bool CRichEditUI::IsWantTab()
	{
		return m_bWantTab;
	}

	void CRichEditUI::SetWantTab(bool bWantTab)
	{
		m_bWantTab = bWantTab;
	}

	bool CRichEditUI::IsWantReturn()
	{
		return m_bWantReturn;
	}

	void CRichEditUI::SetWantReturn(bool bWantReturn)
	{
		m_bWantReturn = bWantReturn;
	}

	bool CRichEditUI::IsWantCtrlReturn()
	{
		return m_bWantCtrlReturn;
	}

	void CRichEditUI::SetWantCtrlReturn(bool bWantCtrlReturn)
	{
		m_bWantCtrlReturn = bWantCtrlReturn;
	}

	bool CRichEditUI::IsTransparent()
	{
		return m_bTransparent;
	}

	void CRichEditUI::SetTransparent(bool bTransparent)
	{
		m_bTransparent = bTransparent;
		if( m_pTwh ) m_pTwh->SetTransparent(bTransparent);
	}

	bool CRichEditUI::IsRich()
	{
		return m_bRich;
	}

	void CRichEditUI::SetRich(bool bRich)
	{
		m_bRich = bRich;
		if( m_pTwh ) m_pTwh->SetRichTextFlag(bRich);
	}

	bool CRichEditUI::IsReadOnly()
	{
		return m_bReadOnly;
	}

	void CRichEditUI::SetReadOnly(bool bReadOnly)
	{
		m_bReadOnly = bReadOnly;
		if( bReadOnly )
			m_lTwhStyle |= ES_READONLY | ES_NOHIDESEL; // 失焦仍显示选区（右键全选可见）
		else
			m_lTwhStyle &= ~ES_READONLY;
		if( m_pTwh ) m_pTwh->SetReadOnly(bReadOnly);
	}

	bool CRichEditUI::IsWordWrap()
	{
		return m_bWordWrap;
	}

	void CRichEditUI::SetWordWrap(bool bWordWrap)
	{
		m_bWordWrap = bWordWrap;
		if( m_pTwh ) m_pTwh->SetWordWrap(bWordWrap);
	}

	int CRichEditUI::GetFont()
	{
		return m_iFont;
	}

	void CRichEditUI::SetFont(int index)
	{
		m_iFont = index;
		if( m_pTwh ) {
			m_pTwh->SetFont(GetManager()->GetFont(m_iFont));
		}
	}

	void CRichEditUI::SetFont(LPCTSTR pStrFontName, int nSize, bool bBold, bool bUnderline, bool bItalic)
	{
		if( pStrFontName == NULL || *pStrFontName == _T('\0') ) return;
		// 优先进字体表：DoInit 前也能记住，Init 后按 m_iFont 应用
		if( m_pManager != NULL ) {
			int id = m_pManager->EnsureFont(pStrFontName, nSize, bBold, bUnderline, bItalic, false);
			if( id >= 0 ) {
				SetFont(id);
				return;
			}
		}
		if( m_pTwh ) {
			LOGFONT lf = { 0 };
			::GetObject(::GetStockObject(DEFAULT_GUI_FONT), sizeof(LOGFONT), &lf);
			_tcsncpy(lf.lfFaceName, pStrFontName, LF_FACESIZE);
			lf.lfFaceName[LF_FACESIZE - 1] = _T('\0');
			lf.lfCharSet = DEFAULT_CHARSET;
			lf.lfHeight = -nSize;
			if( bBold ) lf.lfWeight = FW_BOLD;
			if( bUnderline ) lf.lfUnderline = TRUE;
			if( bItalic ) lf.lfItalic = TRUE;
			HFONT hFont = ::CreateFontIndirect(&lf);
			if( hFont == NULL ) return;
			m_pTwh->SetFont(hFont);
			::DeleteObject(hFont);
		}
	}

	LONG CRichEditUI::GetWinStyle()
	{
		return m_lTwhStyle;
	}

	void CRichEditUI::SetWinStyle(LONG lStyle)
	{
		m_lTwhStyle = lStyle;
	}

	DWORD CRichEditUI::GetColor()
	{
		return m_dwColor;
	}

	void CRichEditUI::SetColor(DWORD dwColor)
	{
		m_dwColor = dwColor;
		if( m_pTwh ) {
			m_pTwh->SetColor(dwColor);
		}
	}

	int CRichEditUI::GetLimitText()
	{
		return m_iLimitText;
	}

	void CRichEditUI::SetLimitText(int iChars)
	{
		m_iLimitText = iChars;
		if( m_pTwh ) {
			m_pTwh->LimitText(m_iLimitText);
		}
	}

	long CRichEditUI::GetTextLength(DWORD dwFlags) const
	{
		GETTEXTLENGTHEX textLenEx;
		textLenEx.flags = dwFlags;
#ifdef _UNICODE
		textLenEx.codepage = 1200;
#else
		textLenEx.codepage = CP_ACP;
#endif
		LRESULT lResult = 0;
		TxSendMessage(EM_GETTEXTLENGTHEX, (WPARAM)&textLenEx, 0, &lResult);
		return (long)lResult;
	}

	CDuiString CRichEditUI::GetText() const
	{
		if( m_pTwh == NULL ) return m_sText;
		long lLen = GetTextLength(GTL_DEFAULT);
		if( lLen < 0 ) lLen = 0;
		LPTSTR lpText = NULL;
		GETTEXTEX gt;
		gt.flags = GT_DEFAULT;
#ifdef _UNICODE
		gt.cb = sizeof(TCHAR) * (lLen + 1) ;
		gt.codepage = 1200;
		lpText = new TCHAR[lLen + 1];
		::ZeroMemory(lpText, (lLen + 1) * sizeof(TCHAR));
#else
		gt.cb = sizeof(TCHAR) * lLen * 2 + 1;
		gt.codepage = CP_ACP;
		lpText = new TCHAR[lLen * 2 + 1];
		::ZeroMemory(lpText, (lLen * 2 + 1) * sizeof(TCHAR));
#endif
		gt.lpDefaultChar = NULL;
		gt.lpUsedDefChar = NULL;
		TxSendMessage(EM_GETTEXTEX, (WPARAM)&gt, (LPARAM)lpText, 0);
		CDuiString sText(lpText);
		delete[] lpText;
		return sText;
	}

	void CRichEditUI::SetText(LPCTSTR pstrText)
	{
		m_sText = pstrText ? pstrText : _T("");
		if( !m_pTwh ) return;
		// TxSetText：只读时 EM_REPLACESEL 会失败；创建时也走这条路径
#ifdef _UNICODE
		m_pTwh->GetTextServices()->TxSetText(m_sText.GetData());
#else
		{
			int iLen = MultiByteToWideChar(CP_ACP, 0, m_sText.GetData(), -1, NULL, 0);
			if( iLen > 0 ) {
				LPWSTR lpText = new WCHAR[iLen];
				MultiByteToWideChar(CP_ACP, 0, m_sText.GetData(), -1, lpText, iLen);
				m_pTwh->GetTextServices()->TxSetText(lpText);
				delete[] lpText;
			}
			else {
				m_pTwh->GetTextServices()->TxSetText(L"");
			}
		}
#endif
		// TxSetText 后按当前颜色刷新默认格式，避免只读/主题下仍用创建时的旧色
		{
			DWORD dwColor = m_dwColor;
			if( dwColor == 0 && m_pManager != NULL )
				dwColor = m_pManager->GetDefaultFontColor();
			if( dwColor != 0 )
				m_pTwh->SetColor(dwColor);
		}
		SetModify(false);
		Invalidate();
	}

	bool CRichEditUI::IsModify() const
	{ 
		if( !m_pTwh ) return false;
		LRESULT lResult;
		TxSendMessage(EM_GETMODIFY, 0, 0, &lResult);
		return (BOOL)lResult == TRUE;
	}

	void CRichEditUI::SetModify(bool bModified) const
	{ 
		TxSendMessage(EM_SETMODIFY, bModified, 0, 0);
	}

	void CRichEditUI::GetSel(CHARRANGE &cr) const
	{ 
		TxSendMessage(EM_EXGETSEL, 0, (LPARAM)&cr, 0); 
	}

	void CRichEditUI::GetSel(long& nStartChar, long& nEndChar) const
	{
		CHARRANGE cr;
		TxSendMessage(EM_EXGETSEL, 0, (LPARAM)&cr, 0); 
		nStartChar = cr.cpMin;
		nEndChar = cr.cpMax;
	}

	int CRichEditUI::SetSel(CHARRANGE &cr)
	{ 
		LRESULT lResult;
		TxSendMessage(EM_EXSETSEL, 0, (LPARAM)&cr, &lResult); 
		return (int)lResult;
	}

	int CRichEditUI::SetSel(long nStartChar, long nEndChar)
	{
		CHARRANGE cr;
		cr.cpMin = nStartChar;
		cr.cpMax = nEndChar;
		LRESULT lResult;
		TxSendMessage(EM_EXSETSEL, 0, (LPARAM)&cr, &lResult); 
		return (int)lResult;
	}

	void CRichEditUI::ReplaceSel(LPCTSTR lpszNewText, bool bCanUndo)
	{
#ifdef _UNICODE		
		TxSendMessage(EM_REPLACESEL, (WPARAM) bCanUndo, (LPARAM)lpszNewText, 0); 
#else
		int iLen = _tcslen(lpszNewText);
		LPWSTR lpText = new WCHAR[iLen + 1];
		::ZeroMemory(lpText, (iLen + 1) * sizeof(WCHAR));
		::MultiByteToWideChar(CP_ACP, 0, lpszNewText, -1, (LPWSTR)lpText, iLen) ;
		TxSendMessage(EM_REPLACESEL, (WPARAM) bCanUndo, (LPARAM)lpText, 0); 
		delete[] lpText;
#endif
	}

	void CRichEditUI::ReplaceSelW(LPCWSTR lpszNewText, bool bCanUndo)
	{
		TxSendMessage(EM_REPLACESEL, (WPARAM) bCanUndo, (LPARAM)lpszNewText, 0); 
	}

	CDuiString CRichEditUI::GetSelText() const
	{
		if( !m_pTwh ) return CDuiString();
		CHARRANGE cr;
		cr.cpMin = cr.cpMax = 0;
		TxSendMessage(EM_EXGETSEL, 0, (LPARAM)&cr, 0);
		LPWSTR lpText = NULL;
		lpText = new WCHAR[cr.cpMax - cr.cpMin + 1];
		::ZeroMemory(lpText, (cr.cpMax - cr.cpMin + 1) * sizeof(WCHAR));
		TxSendMessage(EM_GETSELTEXT, 0, (LPARAM)lpText, 0);
		CDuiString sText;
		sText = (LPCWSTR)lpText;
		delete[] lpText;
		return sText;
	}

	int CRichEditUI::SetSelAll()
	{
		const int n = SetSel(0, -1);
		// 只读 DWrite 路径依赖选区状态切换绘制；强制刷新以显示高亮
		Invalidate();
		return n;
	}

	int CRichEditUI::SetSelNone()
	{
		return SetSel(-1, 0);
	}

	bool CRichEditUI::GetZoom(int& nNum, int& nDen) const
	{
		LRESULT lResult;
		TxSendMessage(EM_GETZOOM, (WPARAM)&nNum, (LPARAM)&nDen, &lResult);
		return (BOOL)lResult == TRUE;
	}

	bool CRichEditUI::SetZoom(int nNum, int nDen)
	{
		if (nNum < 0 || nNum > 64) return false;
		if (nDen < 0 || nDen > 64) return false;
		LRESULT lResult;
		TxSendMessage(EM_SETZOOM, nNum, nDen, &lResult);
		return (BOOL)lResult == TRUE;
	}

	bool CRichEditUI::SetZoomOff()
	{
		LRESULT lResult;
		TxSendMessage(EM_SETZOOM, 0, 0, &lResult);
		return (BOOL)lResult == TRUE;
	}

	WORD CRichEditUI::GetSelectionType() const
	{
		LRESULT lResult;
		TxSendMessage(EM_SELECTIONTYPE, 0, 0, &lResult);
		return (WORD)lResult;
	}

	bool CRichEditUI::GetAutoURLDetect() const
	{
		LRESULT lResult;
		TxSendMessage(EM_GETAUTOURLDETECT, 0, 0, &lResult);
		return (BOOL)lResult == TRUE;
	}

	bool CRichEditUI::SetAutoURLDetect(bool bAutoDetect)
	{
		LRESULT lResult;
		TxSendMessage(EM_AUTOURLDETECT, bAutoDetect, 0, &lResult);
		return (BOOL)lResult == FALSE;
	}

	DWORD CRichEditUI::GetEventMask() const
	{
		LRESULT lResult;
		TxSendMessage(EM_GETEVENTMASK, 0, 0, &lResult);
		return (DWORD)lResult;
	}

	DWORD CRichEditUI::SetEventMask(DWORD dwEventMask)
	{
		LRESULT lResult;
		TxSendMessage(EM_SETEVENTMASK, 0, dwEventMask, &lResult);
		return (DWORD)lResult;
	}

	CDuiString CRichEditUI::GetTextRange(long nStartChar, long nEndChar) const
	{
		TEXTRANGEW tr = {};
		tr.chrg.cpMin = nStartChar;
		tr.chrg.cpMax = nEndChar;
		LPWSTR lpText = NULL;
		lpText = new WCHAR[nEndChar - nStartChar + 1];
		::ZeroMemory(lpText, (nEndChar - nStartChar + 1) * sizeof(WCHAR));
		tr.lpstrText = lpText;
		TxSendMessage(EM_GETTEXTRANGE, 0, (LPARAM)&tr, 0);
		CDuiString sText;
		sText = (LPCWSTR)lpText;
		delete[] lpText;
		return sText;
	}

	void CRichEditUI::HideSelection(bool bHide, bool bChangeStyle)
	{
		TxSendMessage(EM_HIDESELECTION, bHide, bChangeStyle, 0);
	}

	void CRichEditUI::ScrollCaret()
	{
		TxSendMessage(EM_SCROLLCARET, 0, 0, 0);
	}

	int CRichEditUI::InsertText(long nInsertAfterChar, LPCTSTR lpstrText, bool bCanUndo)
	{
		int nRet = SetSel(nInsertAfterChar, nInsertAfterChar);
		ReplaceSel(lpstrText, bCanUndo);
		return nRet;
	}

	int CRichEditUI::AppendText(LPCTSTR lpstrText, bool bCanUndo)
	{
		int nRet = SetSel(-1, -1);
		ReplaceSel(lpstrText, bCanUndo);
		return nRet;
	}

	DWORD CRichEditUI::GetDefaultCharFormat(CHARFORMAT2 &cf) const
	{
		cf.cbSize = sizeof(CHARFORMAT2);
		LRESULT lResult;
		TxSendMessage(EM_GETCHARFORMAT, 0, (LPARAM)&cf, &lResult);
		return (DWORD)lResult;
	}

	bool CRichEditUI::SetDefaultCharFormat(CHARFORMAT2 &cf)
	{
		if( !m_pTwh ) return false;
		cf.cbSize = sizeof(CHARFORMAT2);
		LRESULT lResult;
		TxSendMessage(EM_SETCHARFORMAT, 0, (LPARAM)&cf, &lResult);
		if( (BOOL)lResult == TRUE ) {
			CHARFORMAT2W cfw;
			cfw.cbSize = sizeof(CHARFORMAT2W);
			TxSendMessage(EM_GETCHARFORMAT, 1, (LPARAM)&cfw, 0);
			m_pTwh->SetCharFormat(cfw);
			return true;
		}
		return false;
	}

	DWORD CRichEditUI::GetSelectionCharFormat(CHARFORMAT2 &cf) const
	{
		cf.cbSize = sizeof(CHARFORMAT2);
		LRESULT lResult;
		TxSendMessage(EM_GETCHARFORMAT, 1, (LPARAM)&cf, &lResult);
		return (DWORD)lResult;
	}

	bool CRichEditUI::SetSelectionCharFormat(CHARFORMAT2 &cf)
	{
		if( !m_pTwh ) return false;
		cf.cbSize = sizeof(CHARFORMAT2);
		LRESULT lResult;
		TxSendMessage(EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf, &lResult);
		return (BOOL)lResult == TRUE;
	}

	bool CRichEditUI::SetWordCharFormat(CHARFORMAT2 &cf)
	{
		if( !m_pTwh ) return false;
		cf.cbSize = sizeof(CHARFORMAT2);
		LRESULT lResult;
		TxSendMessage(EM_SETCHARFORMAT, SCF_SELECTION|SCF_WORD, (LPARAM)&cf, &lResult); 
		return (BOOL)lResult == TRUE;
	}

	DWORD CRichEditUI::GetParaFormat(PARAFORMAT2 &pf) const
	{
		pf.cbSize = sizeof(PARAFORMAT2);
		LRESULT lResult;
		TxSendMessage(EM_GETPARAFORMAT, 0, (LPARAM)&pf, &lResult);
		return (DWORD)lResult;
	}

	bool CRichEditUI::SetParaFormat(PARAFORMAT2 &pf)
	{
		if( !m_pTwh ) return false;
		pf.cbSize = sizeof(PARAFORMAT2);
		LRESULT lResult;
		TxSendMessage(EM_SETPARAFORMAT, 0, (LPARAM)&pf, &lResult);
		if( (BOOL)lResult == TRUE ) {
			m_pTwh->SetParaFormat(pf);
			return true;
		}
		return false;
	}

	bool CRichEditUI::CanUndo()
	{
		if( !m_pTwh ) return false;
		LRESULT lResult;
		TxSendMessage(EM_CANUNDO, 0, 0, &lResult);
		return (BOOL)lResult == TRUE; 
	}

	bool CRichEditUI::CanRedo()
	{
		if( !m_pTwh ) return false;
		LRESULT lResult;
		TxSendMessage(EM_CANREDO, 0, 0, &lResult);
		return (BOOL)lResult == TRUE; 
	}

	bool CRichEditUI::CanPaste()
	{
		if( !m_pTwh ) return false;
		LRESULT lResult;
		TxSendMessage(EM_CANPASTE, 0, 0, &lResult);
		return (BOOL)lResult == TRUE; 
	}
	bool CRichEditUI::Redo()
	{ 
		if( !m_pTwh ) return false;
		LRESULT lResult;
		TxSendMessage(EM_REDO, 0, 0, &lResult);
		return (BOOL)lResult == TRUE; 
	}

	bool CRichEditUI::Undo()
	{ 
		if( !m_pTwh ) return false;
		LRESULT lResult;
		TxSendMessage(EM_UNDO, 0, 0, &lResult);
		return (BOOL)lResult == TRUE; 
	}

	void CRichEditUI::Clear()
	{ 
		TxSendMessage(WM_CLEAR, 0, 0, 0); 
	}

	void CRichEditUI::Copy()
	{
		// 不用 WM_COPY：其 OLE 延迟渲染绑定 ITextServices，关窗会卡/崩。
		CDuiString text = GetSelText();
		if( text.IsEmpty() ) return;
		HWND hWnd = (m_pManager != NULL) ? m_pManager->GetPaintWindow() : NULL;
		if( !::OpenClipboard(hWnd) ) return;
		::EmptyClipboard();
		size_t nBytes = (size_t)(text.GetLength() + 1) * sizeof(TCHAR);
		HGLOBAL hMem = ::GlobalAlloc(GMEM_MOVEABLE, nBytes);
		if( hMem ) {
			void* p = ::GlobalLock(hMem);
			if( p ) {
				::memcpy(p, text.GetData(), nBytes);
				::GlobalUnlock(hMem);
#ifdef _UNICODE
				if( !::SetClipboardData(CF_UNICODETEXT, hMem) )
					::GlobalFree(hMem);
#else
				if( !::SetClipboardData(CF_TEXT, hMem) )
					::GlobalFree(hMem);
#endif
			}
			else {
				::GlobalFree(hMem);
			}
		}
		::CloseClipboard();
	}

	void CRichEditUI::Cut()
	{
		Copy();
		if( !IsReadOnly() ) Clear();
	}

	void CRichEditUI::Paste()
	{ 
		TxSendMessage(WM_PASTE, 0, 0, 0); 
	}

	int CRichEditUI::GetLineCount() const
	{ 
		if( !m_pTwh ) return 0;
		LRESULT lResult;
		TxSendMessage(EM_GETLINECOUNT, 0, 0, &lResult);
		return (int)lResult; 
	}

	CDuiString CRichEditUI::GetLine(int nIndex, int nMaxLength) const
	{
		LPWSTR lpText = NULL;
		lpText = new WCHAR[nMaxLength + 1];
		::ZeroMemory(lpText, (nMaxLength + 1) * sizeof(WCHAR));
		*(LPWORD)lpText = (WORD)nMaxLength;
		TxSendMessage(EM_GETLINE, nIndex, (LPARAM)lpText, 0);
		CDuiString sText;
		sText = (LPCWSTR)lpText;
		delete[] lpText;
		return sText;
	}

	int CRichEditUI::LineIndex(int nLine) const
	{
		LRESULT lResult;
		TxSendMessage(EM_LINEINDEX, nLine, 0, &lResult);
		return (int)lResult;
	}

	int CRichEditUI::LineLength(int nLine) const
	{
		LRESULT lResult;
		TxSendMessage(EM_LINELENGTH, nLine, 0, &lResult);
		return (int)lResult;
	}

	bool CRichEditUI::LineScroll(int nLines, int nChars)
	{
		LRESULT lResult;
		TxSendMessage(EM_LINESCROLL, nChars, nLines, &lResult);
		return (BOOL)lResult == TRUE;
	}

	CDuiPoint CRichEditUI::GetCharPos(long lChar) const
	{ 
		CDuiPoint pt; 
		TxSendMessage(EM_POSFROMCHAR, (WPARAM)&pt, (LPARAM)lChar, 0); 
		return pt;
	}

	long CRichEditUI::LineFromChar(long nIndex) const
	{ 
		if( !m_pTwh ) return 0L;
		LRESULT lResult;
		TxSendMessage(EM_EXLINEFROMCHAR, 0, nIndex, &lResult);
		return (long)lResult;
	}

	CDuiPoint CRichEditUI::PosFromChar(UINT nChar) const
	{ 
		POINTL pt; 
		TxSendMessage(EM_POSFROMCHAR, (WPARAM)&pt, nChar, 0); 
		return CDuiPoint(pt.x, pt.y); 
	}

	int CRichEditUI::CharFromPos(CDuiPoint pt) const
	{ 
		POINTL ptl = {pt.x, pt.y}; 
		if( !m_pTwh ) return 0;
		LRESULT lResult;
		TxSendMessage(EM_CHARFROMPOS, 0, (LPARAM)&ptl, &lResult);
		return (int)lResult; 
	}

	void CRichEditUI::EmptyUndoBuffer()
	{ 
		TxSendMessage(EM_EMPTYUNDOBUFFER, 0, 0, 0); 
	}

	UINT CRichEditUI::SetUndoLimit(UINT nLimit)
	{ 
		if( !m_pTwh ) return 0;
		LRESULT lResult;
		TxSendMessage(EM_SETUNDOLIMIT, (WPARAM) nLimit, 0, &lResult);
		return (UINT)lResult; 
	}

	long CRichEditUI::StreamIn(int nFormat, EDITSTREAM &es)
	{ 
		if( !m_pTwh ) return 0L;
		LRESULT lResult;
		TxSendMessage(EM_STREAMIN, nFormat, (LPARAM)&es, &lResult);
		return (long)lResult;
	}

	long CRichEditUI::StreamOut(int nFormat, EDITSTREAM &es)
	{ 
		if( !m_pTwh ) return 0L;
		LRESULT lResult;
		TxSendMessage(EM_STREAMOUT, nFormat, (LPARAM)&es, &lResult);
		return (long)lResult; 
	}

	void CRichEditUI::SetAccumulateDBCMode( bool bDBCMode )
	{
		m_fAccumulateDBC = bDBCMode;
	}

	bool CRichEditUI::IsAccumulateDBCMode()
	{
		return m_fAccumulateDBC;
	}

	void CRichEditUI::DoInit()
	{
		if(m_bInited)
			return ;

		CREATESTRUCT cs;
		cs.style = m_lTwhStyle;
		cs.x = 0;
		cs.y = 0;
		cs.cy = 0;
		cs.cx = 0;
		cs.lpszName = m_sText.GetData();
		CreateHost(this, &cs, &m_pTwh);
		if( m_pTwh ) {
			if( m_bTransparent ) m_pTwh->SetTransparent(TRUE);
			LRESULT lResult;
			m_pTwh->GetTextServices()->TxSendMessage(EM_SETLANGOPTIONS, 0, 0, &lResult);
			m_pTwh->GetTextServices()->TxSendMessage(EM_SETEVENTMASK, 0,
				ENM_DROPFILES | ENM_LINK | ENM_CHANGE | ENM_SELCHANGE, &lResult);
			m_pTwh->OnTxInPlaceActivate(NULL);
			m_pManager->AddMessageFilter(this);
			// 插入符闪烁：聚焦时 host 开 CARET_BLINK_TIMERID TimerQueue（引擎 TxSetTimer 仅应答）
			// 属性可能在 DoInit 前已写入成员：补应用到 host
			if( m_iFont >= 0 )
				m_pTwh->SetFont(m_pManager->GetFont(m_iFont));
			if( !m_bEnabled ) {
				m_pTwh->SetColor(m_pManager->GetDefaultDisabledColor());
			}
			else if( m_dwColor != 0 ) {
				m_pTwh->SetColor(m_dwColor);
			}
			else {
				m_pTwh->SetColor(m_pManager->GetDefaultFontColor());
			}
			m_pTwh->SetWordWrap(m_bWordWrap);
			m_pTwh->SetReadOnly(m_bReadOnly);
			if( m_iLimitText > 0 )
				m_pTwh->LimitText(m_iLimitText);
		}

		m_bInited= true;
	}

	HRESULT CRichEditUI::TxSendMessage(UINT msg, WPARAM wparam, LPARAM lparam, LRESULT *plresult) const
	{
		// 调用方普遍用未初始化的 lResult 接结果；未创建文本服务或提前返回时须给确定值
		if( plresult != NULL ) *plresult = 0;
		if( m_pTwh ) {
			if( msg == WM_KEYDOWN && wparam == VK_RETURN ) {
				if( !m_bWantReturn || (::GetKeyState(VK_CONTROL) < 0 && !m_bWantCtrlReturn) ) {
					if( m_pManager != NULL ) m_pManager->SendNotify((CControlUI*)this, DUI_MSGTYPE_RETURN);
					return S_OK;
				}
			}
			return m_pTwh->GetTextServices()->TxSendMessage(msg, wparam, lparam, plresult);
		}
		return S_FALSE;
	}

	IDropTarget* CRichEditUI::GetTxDropTarget()
	{
		IDropTarget *pdt = NULL;
		if( m_pTwh == NULL ) return NULL;
		if( m_pTwh->GetTextServices()->TxGetDropTarget(&pdt) == NOERROR ) return pdt;
		return NULL;
	}

	bool CRichEditUI::OnTxViewChanged()
	{
		return true;
	}

	bool CRichEditUI::SetDropAcceptFile(bool bAccept) 
	{
		LRESULT lResult;
		TxSendMessage(EM_SETEVENTMASK, 0,ENM_DROPFILES|ENM_LINK, // ENM_CHANGE| ENM_CORRECTTEXT | ENM_DRAGDROPDONE | ENM_DROPFILES | ENM_IMECHANGE | ENM_LINK | ENM_OBJECTPOSITIONS | ENM_PROTECTED | ENM_REQUESTRESIZE | ENM_SCROLL | ENM_SELCHANGE | ENM_UPDATE,
			&lResult);
		return (BOOL)lResult == FALSE;
	}

	void CRichEditUI::OnTxNotify(DWORD iNotify, void *pv)
	{
		switch(iNotify)
		{ 
		case EN_CHANGE:
			{
				Invalidate();
				GetManager()->SendNotify(this, DUI_MSGTYPE_TEXTCHANGED);
				break;
			}
		case EN_SELCHANGE:
			{
				Invalidate();
				break;
			}
		case EN_DROPFILES:   
		case EN_MSGFILTER:   
		case EN_OLEOPFAILED:   
		case EN_PROTECTED:   
		case EN_SAVECLIPBOARD:   
		case EN_STOPNOUNDO:   
		case EN_LINK:   
		case EN_OBJECTPOSITIONS:   
		case EN_DRAGDROPDONE:   
			{
				if(pv)                        // Fill out NMHDR portion of pv   
				{   
					LONG nId =  GetWindowLong(this->GetManager()->GetPaintWindow(), GWL_ID);   
					NMHDR  *phdr = (NMHDR *)pv;   
					phdr->hwndFrom = this->GetManager()->GetPaintWindow();   
					phdr->idFrom = nId;   
					phdr->code = iNotify;  

					if(SendMessage(this->GetManager()->GetPaintWindow(), WM_NOTIFY, (WPARAM) nId, (LPARAM) pv))   
					{   
						//hr = S_FALSE;   
					}   
				}    
			}
			break;
		}
	}

    CDuiSize CRichEditUI::GetNaturalSize(LONG width, LONG height)
    {
        if (width < 0)
        {
            width = 0;
        }
        if (height < 0)
        {
            height = 0;
        }
        CDuiSize sz(0, 0);
        LONG lWidth = width;
        LONG lHeight = height;
        SIZEL szExtent = { -1, -1 };

        if (m_pTwh)
        {
            m_pTwh->GetTextServices()->TxGetNaturalSize(
                DVASPECT_CONTENT,
                m_pManager->GetPaintDC(),
                NULL,
                NULL,
                TXTNS_FITTOCONTENT,
                &szExtent,
                &lWidth,
                &lHeight);
        }
        sz.cx = (int)lWidth;
        sz.cy = (int)lHeight;
        return sz;
    }
	// 多行非rich格式的richedit有一个滚动条bug，在最后一行是空行时，LineDown和SetScrollPos无法滚动到最后
	// 引入iPos就是为了修正这个bug
	void CRichEditUI::SetScrollPos(SIZE szPos, bool bMsg)
	{
		int cx = 0;
		int cy = 0;
		if( m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible() ) {
			int iLastScrollPos = m_pVerticalScrollBar->GetScrollPos();
			m_pVerticalScrollBar->SetScrollPos(szPos.cy);
			cy = m_pVerticalScrollBar->GetScrollPos() - iLastScrollPos;
		}
		if( m_pHorizontalScrollBar && m_pHorizontalScrollBar->IsVisible() ) {
			int iLastScrollPos = m_pHorizontalScrollBar->GetScrollPos();
			m_pHorizontalScrollBar->SetScrollPos(szPos.cx);
			cx = m_pHorizontalScrollBar->GetScrollPos() - iLastScrollPos;
		}
		if( cx == 0 && cy == 0 )
			return;
		// WM_VSCROLL/HSCROLL 的 SB_THUMBPOSITION 高字只有 16 位；抓包详情等长文本
		// 拖滑块时位置会截断，表现为滚动条动了内容不变。EM_SETSCROLLPOS 支持 32 位。
		POINT pt = {};
		pt.x = (m_pHorizontalScrollBar && m_pHorizontalScrollBar->IsVisible())
			? m_pHorizontalScrollBar->GetScrollPos() : 0;
		pt.y = (m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible())
			? m_pVerticalScrollBar->GetScrollPos() : 0;
		LRESULT lr = 0;
		if( FAILED(TxSendMessage(EM_SETSCROLLPOS, 0, (LPARAM)&pt, &lr)) ) {
			if( cy != 0 ) {
				int iPos = 0;
				if( m_pTwh && !m_bRich && m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible() )
					iPos = m_pVerticalScrollBar->GetScrollPos();
				WPARAM wParam = MAKEWPARAM(SB_THUMBPOSITION, m_pVerticalScrollBar->GetScrollPos() & 0xFFFF);
				TxSendMessage(WM_VSCROLL, wParam, 0L, 0);
				if( m_pTwh && !m_bRich && m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible() ) {
					if( cy > 0 && m_pVerticalScrollBar->GetScrollPos() <= iPos )
						m_pVerticalScrollBar->SetScrollPos(iPos);
				}
			}
			if( cx != 0 ) {
				WPARAM wParam = MAKEWPARAM(SB_THUMBPOSITION, m_pHorizontalScrollBar->GetScrollPos() & 0xFFFF);
				TxSendMessage(WM_HSCROLL, wParam, 0L, 0);
			}
		}
		// 只读走 DWrite 自绘，必须 Invalidate，否则只动滑块不重画
		Invalidate();
	}

	void CRichEditUI::LineUp()
	{
		TxSendMessage(WM_VSCROLL, SB_LINEUP, 0L, 0);
	}

	void CRichEditUI::LineDown()
	{
		int iPos = 0;
		if( m_pTwh && !m_bRich && m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible() ) 
			iPos = m_pVerticalScrollBar->GetScrollPos();
		TxSendMessage(WM_VSCROLL, SB_LINEDOWN, 0L, 0);
		if( m_pTwh && !m_bRich && m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible() ) {
			if( m_pVerticalScrollBar->GetScrollPos() <= iPos )
				m_pVerticalScrollBar->SetScrollPos(m_pVerticalScrollBar->GetScrollRange());
		}
	}

	void CRichEditUI::PageUp()
	{
		TxSendMessage(WM_VSCROLL, SB_PAGEUP, 0L, 0);
	}

	void CRichEditUI::PageDown()
	{
		TxSendMessage(WM_VSCROLL, SB_PAGEDOWN, 0L, 0);
	}

	void CRichEditUI::HomeUp()
	{
		TxSendMessage(WM_VSCROLL, SB_TOP, 0L, 0);
	}

	void CRichEditUI::EndDown()
	{
		TxSendMessage(WM_VSCROLL, SB_BOTTOM, 0L, 0);
	}

	void CRichEditUI::LineLeft()
	{
		TxSendMessage(WM_HSCROLL, SB_LINELEFT, 0L, 0);
	}

	void CRichEditUI::LineRight()
	{
		TxSendMessage(WM_HSCROLL, SB_LINERIGHT, 0L, 0);
	}

	void CRichEditUI::PageLeft()
	{
		TxSendMessage(WM_HSCROLL, SB_PAGELEFT, 0L, 0);
	}

	void CRichEditUI::PageRight()
	{
		TxSendMessage(WM_HSCROLL, SB_PAGERIGHT, 0L, 0);
	}

	void CRichEditUI::HomeLeft()
	{
		TxSendMessage(WM_HSCROLL, SB_LEFT, 0L, 0);
	}

	void CRichEditUI::EndRight()
	{
		TxSendMessage(WM_HSCROLL, SB_RIGHT, 0L, 0);
	}

	void CRichEditUI::DoEvent(TEventUI& event)
	{
		if( !IsMouseEnabled() && event.Type > UIEVENT__MOUSEBEGIN && event.Type < UIEVENT__MOUSEEND ) {
			if( !BubbleEvent(event) ) CControlUI::DoEvent(event);
			return;
		}

		if( event.Type == UIEVENT_SETCURSOR && IsEnabled() )
		{
			if( m_pTwh && m_pTwh->DoSetCursor(NULL, &event.ptMouse) ) {
				return;
			}
		}
		else if( event.Type == UIEVENT_WINDOWSIZE ) {
			if( m_pTwh ) m_pTwh->NeedFreshCaret();
		}
		else if( event.Type == UIEVENT_SETFOCUS ) {
			if( m_pTwh ) {
				m_pTwh->OnTxInPlaceActivate(NULL);
				m_pTwh->GetTextServices()->TxSendMessage(WM_SETFOCUS, 0, 0, 0);
			}
			m_bFocused = true;
			// 仅保证 HWND 焦点在 paint（WebView CompHost 拖选后常抢走键盘焦点）
			if( m_pManager != NULL ) {
				HWND hPaint = m_pManager->GetPaintWindow();
				if( hPaint != NULL && ::GetFocus() != hPaint )
					::SetFocus(hPaint);
			}
			if( !IsReadOnly() )
				StartCaretBlinkTimer();
			else {
				m_bDrawCaret = false;
				if( m_pTwh ) m_pTwh->TxShowCaret(FALSE);
			}
			Invalidate();
			return;
		}
		if( event.Type == UIEVENT_KILLFOCUS )  {
			StopAllQueueTimers();
			m_bDrawCaret = false;
			if( m_pTwh ) {
				m_pTwh->OnTxInPlaceActivate(NULL);
				m_pTwh->GetTextServices()->TxSendMessage(WM_KILLFOCUS, 0, 0, 0);
			}
			m_bFocused = false;
			Invalidate();
			return;
		}
		if( event.Type == UIEVENT_SCROLLWHEEL ) {
			if( (event.wKeyState & MK_CONTROL) != 0  ) {
				return;
			}
		}
		if( event.Type == UIEVENT_BUTTONDOWN || event.Type == UIEVENT_DBLCLICK ) 
		{
			return;
		}
		if( event.Type == UIEVENT_MOUSEMOVE ) 
		{
			return;
		}

		if( event.Type == UIEVENT_MOUSEENTER ) 
		{
			return;
		}
		if( event.Type == UIEVENT_BUTTONUP ) 
		{
			return;
		}
		if( event.Type > UIEVENT__KEYBEGIN && event.Type < UIEVENT__KEYEND )
		{
			return;
		}
		CContainerUI::DoEvent(event);
	}

	SIZE CRichEditUI::EstimateSize(SIZE szAvailable)
	{
		// 与 VBox/HBox 一致：未设宽高时返回 0，由父布局拉伸。
		// 勿走 CContainerUI::EstimateSize（会按子项/空内容测固有尺寸，导致无法撑满剩余高度）。
		return CControlUI::EstimateSize(szAvailable);
	}

	void CRichEditUI::SetPos(RECT rc, bool bNeedInvalidate)
	{
		CControlUI::SetPos(rc, bNeedInvalidate);
		rc = m_rcItem;

		// padding 只扣一次：得到内容区；text-padding 再缩文字区。勿把 padding 算两遍（矮控件会变成空矩形，文字看不见）。
		RECT rcPadding = GetPadding();
		rc.left += rcPadding.left;
		rc.top += rcPadding.top;
		rc.right -= rcPadding.right;
		rc.bottom -= rcPadding.bottom;
		if( rc.right < rc.left ) rc.right = rc.left;
		if( rc.bottom < rc.top ) rc.bottom = rc.top;

		RECT rcScrollView = rc;
		bool bVScrollBarVisiable = false;
		if( m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible() ) {
			bVScrollBarVisiable = true;
			rc.top -= m_pVerticalScrollBar->GetScrollPos();
			rc.bottom -= m_pVerticalScrollBar->GetScrollPos();
			rc.bottom += m_pVerticalScrollBar->GetScrollRange();
			rc.right -= m_pVerticalScrollBar->GetFixedWidth();
			rcScrollView.right -= m_pVerticalScrollBar->GetFixedWidth();
		}
		if( m_pHorizontalScrollBar && m_pHorizontalScrollBar->IsVisible() ) {
			rc.left -= m_pHorizontalScrollBar->GetScrollPos();
			rc.right -= m_pHorizontalScrollBar->GetScrollPos();
			rc.right += m_pHorizontalScrollBar->GetScrollRange();
			rc.bottom -= m_pHorizontalScrollBar->GetFixedHeight();
			rcScrollView.bottom -= m_pHorizontalScrollBar->GetFixedHeight();
		}
		if( rcScrollView.right < rcScrollView.left ) rcScrollView.right = rcScrollView.left;
		if( rcScrollView.bottom < rcScrollView.top ) rcScrollView.bottom = rcScrollView.top;

		if( m_pTwh != NULL ) {
			RECT rcTextPadding = GetTextPadding();
			RECT rcScrollTextView = rcScrollView;
			rcScrollTextView.left += rcTextPadding.left;
			rcScrollTextView.right -= rcTextPadding.right;
			rcScrollTextView.top += rcTextPadding.top;
			rcScrollTextView.bottom -= rcTextPadding.bottom;
			if( rcScrollTextView.right < rcScrollTextView.left ) rcScrollTextView.right = rcScrollTextView.left;
			if( rcScrollTextView.bottom < rcScrollTextView.top ) rcScrollTextView.bottom = rcScrollTextView.top;

			RECT rcText = rc;
			rcText.left += rcTextPadding.left;
			rcText.right -= rcTextPadding.right;
			rcText.top += rcTextPadding.top;
			rcText.bottom -= rcTextPadding.bottom;
			if( rcText.right < rcText.left ) rcText.right = rcText.left;
			if( rcText.bottom < rcText.top ) rcText.bottom = rcText.top;

			m_pTwh->SetClientRect(&rcScrollTextView);

			if( bVScrollBarVisiable && (!m_pVerticalScrollBar->IsVisible() || m_bVScrollBarFixing) ) {
				LONG lWidth = rcText.right - rcText.left + m_pVerticalScrollBar->GetFixedWidth();
				LONG lHeight = 0;
				SIZEL szExtent = { -1, -1 };
				m_pTwh->GetTextServices()->TxGetNaturalSize(
					DVASPECT_CONTENT, 
					GetManager()->GetPaintDC(), 
					NULL,
					NULL,
					TXTNS_FITTOCONTENT,
					&szExtent,
					&lWidth,
					&lHeight);
				if( lHeight > rcText.bottom - rcText.top ) {
					m_pVerticalScrollBar->SetVisible(true);
					m_pVerticalScrollBar->SetScrollPos(0);
					m_bVScrollBarFixing = true;
				}
				else {
					if( m_bVScrollBarFixing ) {
						m_pVerticalScrollBar->SetVisible(false);
						m_bVScrollBarFixing = false;
					}
				}
			}
		}

		if( m_pVerticalScrollBar != NULL && m_pVerticalScrollBar->IsVisible() ) {
			RECT rcScrollBarPos = { rcScrollView.right, rcScrollView.top, 
				rcScrollView.right + m_pVerticalScrollBar->GetFixedWidth(), rcScrollView.bottom};
			m_pVerticalScrollBar->SetPos(rcScrollBarPos, false);
		}
		if( m_pHorizontalScrollBar != NULL && m_pHorizontalScrollBar->IsVisible() ) {
			RECT rcScrollBarPos = { rcScrollView.left, rcScrollView.bottom, rcScrollView.right, 
				rcScrollView.bottom + m_pHorizontalScrollBar->GetFixedHeight()};
			m_pHorizontalScrollBar->SetPos(rcScrollBarPos, false);
		}

		for( int it = 0; it < m_items.GetSize(); it++ ) {
			CControlUI* pControl = static_cast<CControlUI*>(m_items[it]);
			if( !pControl->IsVisible() ) continue;
			if( pControl->IsAbsolute() ) {
				SetAbsolutePos(it);
			}
			else {
				SIZE sz = { rc.right - rc.left, rc.bottom - rc.top };
				if( sz.cx < pControl->GetMinWidth() ) sz.cx = pControl->GetMinWidth();
				if( sz.cx > pControl->GetMaxWidth() ) sz.cx = pControl->GetMaxWidth();
				if( sz.cy < pControl->GetMinHeight() ) sz.cy = pControl->GetMinHeight();
				if( sz.cy > pControl->GetMaxHeight() ) sz.cy = pControl->GetMaxHeight();
				RECT rcCtrl = { rc.left, rc.top, rc.left + sz.cx, rc.top + sz.cy };
				pControl->SetPos(rcCtrl, false);
			}
		}
	}

	void CRichEditUI::Move(SIZE szOffset, bool bNeedInvalidate)
	{
		CContainerUI::Move(szOffset, bNeedInvalidate);
		if( m_pTwh != NULL ) {
			RECT rc = m_rcItem;
			RECT rcPadding = GetPadding();
			rc.left += rcPadding.left;
			rc.top += rcPadding.top;
			rc.right -= rcPadding.right;
			rc.bottom -= rcPadding.bottom;

			if( m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible() ) rc.right -= m_pVerticalScrollBar->GetFixedWidth();
			if( m_pHorizontalScrollBar && m_pHorizontalScrollBar->IsVisible() ) rc.bottom -= m_pHorizontalScrollBar->GetFixedHeight();
			m_pTwh->SetClientRect(&rc);
		}
	}

	bool CRichEditUI::DoPaint(IRenderContext& ctx, const RECT& rcPaint, CControlUI* pStopControl)
	{
		RECT rcTemp = { 0 };
		if( !::IntersectRect(&rcTemp, &rcPaint, &m_rcItem) ) return true;

		CRenderClipScope clip(ctx, rcTemp);
		CControlUI::DoPaint(ctx, rcPaint, pStopControl);

		if( m_pTwh ) {
			DWORD dwColor = m_dwColor;
			if( dwColor == 0 && m_pManager != NULL )
				dwColor = m_pManager->GetDefaultFontColor();
			// 可编辑才同步 CHARFORMAT；只读用 DWrite 画原始半透明色，避免 Solidify 成刺眼纯白
			if( dwColor != 0 && !IsReadOnly() )
				m_pTwh->SetColor(dwColor);

			RECT rc;
			m_pTwh->GetControlRect(&rc);
			const int nW = rc.right - rc.left;
			const int nH = rc.bottom - rc.top;
			if( nW > 0 && nH > 0 ) {
				long nSelStart = 0, nSelEnd = 0;
				GetSel(nSelStart, nSelEnd);
				const bool bHasSel = (nSelStart != nSelEnd);
				// 只读始终 DWrite：选区只铺高亮底，勿切 TxDraw（换行算法不同会导致行数跳动）
				if( IsReadOnly() ) {
					if( bHasSel )
						PaintReadonlySelectionBg(ctx, this, rc);
					DWORD clr = GetAdjustColor(dwColor != 0 ? dwColor :
						(m_pManager != NULL ? m_pManager->GetDefaultFontColor() : 0x000000FF));
					// DWrite 画全文时必须按滚动条偏移，否则滑块动了内容仍钉在顶部
					RECT rcView = rc;
					RECT rcText = rc;
					if( m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible() ) {
						const int cy = m_pVerticalScrollBar->GetScrollPos();
						const int range = m_pVerticalScrollBar->GetScrollRange();
						rcText.top -= cy;
						rcText.bottom = rcText.top + (rc.bottom - rc.top) + range;
					}
					if( m_pHorizontalScrollBar && m_pHorizontalScrollBar->IsVisible() ) {
						const int cx = m_pHorizontalScrollBar->GetScrollPos();
						const int range = m_pHorizontalScrollBar->GetScrollRange();
						rcText.left -= cx;
						rcText.right = rcText.left + (rc.right - rc.left) + range;
					}
					CRenderClipScope textClip(ctx, rcView);
					CDuiString sText = GetText();
					ctx.DrawText(rcText, sText.IsEmpty() ? _T(" ") : sText.GetData(), clr, m_iFont,
						DT_LEFT | DT_TOP | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX | DT_EXPANDTABS);
				}
				else {
					if( dwColor != 0 )
						m_pTwh->SetColor(dwColor);
					ctx.ReleaseNativeDC();
					HDC hDC = ctx.GetGdiPaintDC();
					if( hDC != NULL ) {
						int nSave = ::SaveDC(hDC);
						::IntersectClipRect(hDC, rcTemp.left, rcTemp.top, rcTemp.right, rcTemp.bottom);
						::SetBkMode(hDC, TRANSPARENT);
						m_pTwh->GetTextServices()->TxDraw(
							DVASPECT_CONTENT, 0, NULL, NULL, hDC, NULL,
							(RECTL*)&rc, NULL, (RECT*)&rcTemp, NULL, NULL, 0);
						::RestoreDC(hDC, nSave);
					}
					else {
						DWORD clr = GetAdjustColor(SolidifyRichEditTextColor(this, dwColor != 0 ? dwColor :
							(m_pManager != NULL ? m_pManager->GetDefaultFontColor() : 0x000000FF)));
						RECT rcText = rc;
						CDuiString sText = GetText();
						ctx.DrawText(rcText, sText.IsEmpty() ? _T(" ") : sText.GetData(), clr, m_iFont,
							DT_LEFT | DT_TOP | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX | DT_EXPANDTABS);
					}
				}
			}
			if( m_bVScrollBarFixing ) {
				LONG lWidth = rc.right - rc.left + m_pVerticalScrollBar->GetFixedWidth();
				LONG lHeight = 0;
				SIZEL szExtent = { -1, -1 };
				m_pTwh->GetTextServices()->TxGetNaturalSize(
					DVASPECT_CONTENT, 
					GetManager()->GetPaintDC(), 
					NULL,
					NULL,
					TXTNS_FITTOCONTENT,
					&szExtent,
					&lWidth,
					&lHeight);
				if( lHeight <= rc.bottom - rc.top ) {
					NeedUpdate();
				}
			}
		}

		if( m_items.GetSize() > 0 ) {
			RECT rc = m_rcItem;
			RECT rcPadding = GetPadding();
			rc.left += rcPadding.left;
			rc.top += rcPadding.top;
			rc.right -= rcPadding.right;
			rc.bottom -= rcPadding.bottom;
			if( m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible() ) rc.right -= m_pVerticalScrollBar->GetFixedWidth();
			if( m_pHorizontalScrollBar && m_pHorizontalScrollBar->IsVisible() ) rc.bottom -= m_pHorizontalScrollBar->GetFixedHeight();

			if( !::IntersectRect(&rcTemp, &rcPaint, &rc) ) {
				for( int it = 0; it < m_items.GetSize(); it++ ) {
					CControlUI* pControl = static_cast<CControlUI*>(m_items[it]);
					if( pControl == pStopControl ) return false;
					if( !pControl->IsVisible() ) continue;
					if( !::IntersectRect(&rcTemp, &rcPaint, &pControl->GetPos()) ) continue;
					if( pControl->IsAbsolute() ) {
						if( !::IntersectRect(&rcTemp, &m_rcItem, &pControl->GetPos()) ) continue;
						if( !pControl->Paint(ctx, rcPaint, pStopControl) ) return false;
					}
				}
			}
			else {
				CRenderClipScope childClip(ctx, rcTemp);
				for( int it = 0; it < m_items.GetSize(); it++ ) {
					CControlUI* pControl = static_cast<CControlUI*>(m_items[it]);
					if( pControl == pStopControl ) return false;
					if( !pControl->IsVisible() ) continue;
					if( !::IntersectRect(&rcTemp, &rcPaint, &pControl->GetPos()) ) continue;
					if( pControl->IsAbsolute() ) {
						if( !::IntersectRect(&rcTemp, &m_rcItem, &pControl->GetPos()) ) continue;
						ctx.SuspendClip();
						if( !pControl->Paint(ctx, rcPaint, pStopControl) ) return false;
						ctx.ResumeClip();
					}
					else {
						if( !::IntersectRect(&rcTemp, &rc, &pControl->GetPos()) ) continue;
						if( !pControl->Paint(ctx, rcPaint, pStopControl) ) return false;
					}
				}
			}
		}

		if( !IsReadOnly() && IsFocused() && m_pTwh && m_pTwh->IsShowCaret() && m_bDrawCaret ) {
			POINT ptCaret = { 0 };
			m_pTwh->GetCaretPos(&ptCaret);
			if( ::PtInRect(&m_rcItem, ptCaret) ) {
				RECT rcCaret = { ptCaret.x, ptCaret.y, ptCaret.x, ptCaret.y + m_pTwh->GetCaretHeight() };
				DWORD dwColor = GetColor();
				if( dwColor == 0 && m_pManager != NULL )
					dwColor = m_pManager->GetDefaultFontColor();
				ctx.DrawLine(rcCaret, m_pTwh->GetCaretWidth(), GetAdjustColor(dwColor));
			}
		}

		if( m_pVerticalScrollBar != NULL ) {
			if( m_pVerticalScrollBar == pStopControl ) return false;
			if (m_pVerticalScrollBar->IsVisible()) {
				if( ::IntersectRect(&rcTemp, &rcPaint, &m_pVerticalScrollBar->GetPos()) ) {
					if( !m_pVerticalScrollBar->Paint(ctx, rcPaint, pStopControl) ) return false;
				}
			}
		}

		if( m_pHorizontalScrollBar != NULL ) {
			if( m_pHorizontalScrollBar == pStopControl ) return false;
			if (m_pHorizontalScrollBar->IsVisible()) {
				if( ::IntersectRect(&rcTemp, &rcPaint, &m_pHorizontalScrollBar->GetPos()) ) {
					if( !m_pHorizontalScrollBar->Paint(ctx, rcPaint, pStopControl) ) return false;
				}
			}
		}
		// 绘制提示文字
		CDuiString sDrawText = GetText();
		if(sDrawText.IsEmpty() && !m_bFocused) {
			DWORD dwColor = GetPlaceholderColor();
			CDuiString sPlaceholder = GetPlaceholder();
			RECT rc = m_rcItem;
			RECT rcPadding = GetPadding();
			RECT rcTextPadding = GetTextPadding();
			rc.left += rcPadding.left + rcTextPadding.left;
			rc.right -= rcPadding.right + rcTextPadding.right;
			rc.top += rcPadding.top + rcTextPadding.top;
			rc.bottom -= rcPadding.bottom + rcTextPadding.bottom;
			UINT uTextAlign = GetPlaceholderAlign();
			if(IsMultiLine()) uTextAlign |= DT_TOP;
			else uTextAlign |= DT_VCENTER;
			ctx.DrawText(rc, sPlaceholder.GetData(), GetAdjustColor(dwColor), m_iFont, uTextAlign);
		}
		return true;
	}

	LPCTSTR CRichEditUI::GetImage()
	{
		return m_sImage.GetData();
	}

	void CRichEditUI::SetImage(LPCTSTR pStrImage)
	{
		m_sImage = pStrImage;
		Invalidate();
	}

	LPCTSTR CRichEditUI::GetHoverImage()
	{
		return m_sHoverImage.GetData();
	}

	void CRichEditUI::SetHoverImage(LPCTSTR pStrImage)
	{
		m_sHoverImage = pStrImage;
		Invalidate();
	}

	LPCTSTR CRichEditUI::GetFocusImage()
	{
		return m_sFocusImage.GetData();
	}

	void CRichEditUI::SetFocusImage(LPCTSTR pStrImage)
	{
		m_sFocusImage = pStrImage;
		Invalidate();
	}

	LPCTSTR CRichEditUI::GetDisabledImage()
	{
		return m_sDisabledImage.GetData();
	}

	void CRichEditUI::SetDisabledImage(LPCTSTR pStrImage)
	{
		m_sDisabledImage = pStrImage;
		Invalidate();
	}

	RECT CRichEditUI::GetTextPadding() const
	{
		RECT rcTextPadding = m_rcTextPadding;
		if(m_pManager) m_pManager->GetDPIObj()->Scale(&rcTextPadding);
		return rcTextPadding;
	}

	void CRichEditUI::SetTextPadding(RECT rc)
	{
		m_rcTextPadding = rc;
		Invalidate();
	}

	void CRichEditUI::SetPlaceholder( LPCTSTR pStrPlaceholder )
	{
		m_sPlaceholder	= pStrPlaceholder;
		Invalidate();
	}

	LPCTSTR CRichEditUI::GetPlaceholder()
	{
		return m_sPlaceholder.GetData();
	}

	void CRichEditUI::SetPlaceholderColor( LPCTSTR pStrColor )
	{
		DWORD clrColor = 0;
		if( ParseColorString(pStrColor, clrColor) ) {
			m_dwPlaceholderColor = clrColor;
			Invalidate();
		}
	}

	DWORD CRichEditUI::GetPlaceholderColor()
	{
		return m_dwPlaceholderColor;
	}

	void CRichEditUI::SetPlaceholderAlign(UINT uAlign)
	{
		m_uPlaceholderAlign = uAlign;
		if(GetText().IsEmpty()) Invalidate();
	}

	UINT CRichEditUI::GetPlaceholderAlign()
	{
		return m_uPlaceholderAlign;
	}

	void CRichEditUI::PaintStatusImage(IRenderContext& ctx)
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
		else if( (m_uButtonState & UISTATE_HOT ) != 0 ) {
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

	void CRichEditUI::SetAttribute(LPCTSTR pstrName, LPCTSTR pstrValue)
	{
		if( _tcsicmp(pstrName, _T("overflow")) == 0 ) {
			bool bX = false, bY = false;
			if( ParseCssOverflowShorthand(pstrValue, bX, bY) ) {
				if( bY ) {
					m_lTwhStyle |= ES_DISABLENOSCROLL | WS_VSCROLL;
					if( m_pTwh ) m_pTwh->TxEnableScrollBar(SB_VERT, ESB_ENABLE_BOTH);
				}
				if( bX ) {
					m_lTwhStyle |= ES_DISABLENOSCROLL | WS_HSCROLL;
					if( m_pTwh ) m_pTwh->TxEnableScrollBar(SB_HORZ, ESB_ENABLE_BOTH);
				}
			}
		}
		else if( _tcsicmp(pstrName, _T("overflow-y")) == 0 ) {
			bool bEnable = false;
			if( ParseCssOverflowEnablesScroll(pstrValue, bEnable) && bEnable ) {
				m_lTwhStyle |= ES_DISABLENOSCROLL | WS_VSCROLL;
				if( m_pTwh ) m_pTwh->TxEnableScrollBar(SB_VERT, ESB_ENABLE_BOTH);
			}
		}
		else if( _tcsicmp(pstrName, _T("overflow-x")) == 0 ) {
			bool bEnable = false;
			if( ParseCssOverflowEnablesScroll(pstrValue, bEnable) && bEnable ) {
				m_lTwhStyle |= ES_DISABLENOSCROLL | WS_HSCROLL;
				if( m_pTwh ) m_pTwh->TxEnableScrollBar(SB_HORZ, ESB_ENABLE_BOTH);
			}
		}
		else if( _tcscmp(pstrName, _T("v-scrollbar")) == 0
			|| _tcsicmp(pstrName, _T("vscrollbar")) == 0 ) {
			if( _tcscmp(pstrValue, _T("true")) == 0 ) m_lTwhStyle |= ES_DISABLENOSCROLL | WS_VSCROLL;
			if(m_pTwh) m_pTwh->TxEnableScrollBar(SB_VERT, ESB_ENABLE_BOTH);
		}
		if( _tcscmp(pstrName, _T("auto-vscroll")) == 0 ) {
			if( _tcscmp(pstrValue, _T("true")) == 0 ) m_lTwhStyle |= ES_AUTOVSCROLL;
			if(m_pTwh) m_pTwh->TxShowScrollBar(SB_VERT, true);
		}
		else if( _tcscmp(pstrName, _T("h-scrollbar")) == 0
			|| _tcsicmp(pstrName, _T("hscrollbar")) == 0 ) {
			if( _tcscmp(pstrValue, _T("true")) == 0 ) m_lTwhStyle |= ES_DISABLENOSCROLL | WS_HSCROLL;
			if(m_pTwh) m_pTwh->TxEnableScrollBar(SB_HORZ, ESB_ENABLE_BOTH);
		}
		if( _tcscmp(pstrName, _T("auto-hscroll")) == 0 ) {
			if( _tcscmp(pstrValue, _T("true")) == 0 ) m_lTwhStyle |= ES_AUTOHSCROLL;
			if(m_pTwh) m_pTwh->TxShowScrollBar(SB_HORZ, true);
		}
		else if( _tcsicmp(pstrName, _T("multiline")) == 0 ) {
			SetMultiLine(_tcscmp(pstrValue, _T("true")) == 0);
		}
		else if( _tcscmp(pstrName, _T("want-tab")) == 0 ) {
			SetWantTab(_tcscmp(pstrValue, _T("true")) == 0);
		}
		else if( _tcscmp(pstrName, _T("want-return")) == 0 ) {
			SetWantReturn(_tcscmp(pstrValue, _T("true")) == 0);
		}
		else if( _tcscmp(pstrName, _T("want-ctrl-return")) == 0 ) {
			SetWantCtrlReturn(_tcscmp(pstrValue, _T("true")) == 0);
		}
		else if( _tcscmp(pstrName, _T("transparent")) == 0 ) {
			SetTransparent(_tcscmp(pstrValue, _T("true")) == 0);
		}
		else if( _tcscmp(pstrName, _T("rich")) == 0 ) {
			SetRich(_tcscmp(pstrValue, _T("true")) == 0);
		}
		else if( _tcscmp(pstrName, _T("readonly")) == 0 ) {
			if( _tcscmp(pstrValue, _T("true")) == 0 ) { 
				m_lTwhStyle |= ES_READONLY | ES_NOHIDESEL;
				m_bReadOnly = true; 
			}
		}
		else if( _tcsicmp(pstrName, _T("nohidesel")) == 0
			|| _tcsicmp(pstrName, _T("no-hide-sel")) == 0 ) {
			if( _tcscmp(pstrValue, _T("true")) == 0 )
				m_lTwhStyle |= ES_NOHIDESEL;
			else
				m_lTwhStyle &= ~ES_NOHIDESEL;
		}
		else if( _tcscmp(pstrName, _T("password")) == 0 ) {
			if( _tcscmp(pstrValue, _T("true")) == 0 ) m_lTwhStyle |= ES_PASSWORD;
		}
		else if( _tcscmp(pstrName, _T("text-align")) == 0 ) {
			if( _tcsstr(pstrValue, _T("left")) != NULL ) {
				m_lTwhStyle &= ~(ES_CENTER | ES_RIGHT);
				m_lTwhStyle |= ES_LEFT;
			}
			if( _tcsstr(pstrValue, _T("center")) != NULL ) {
				m_lTwhStyle &= ~(ES_LEFT | ES_RIGHT);
				m_lTwhStyle |= ES_CENTER;
			}
			if( _tcsstr(pstrValue, _T("right")) != NULL ) {
				m_lTwhStyle &= ~(ES_LEFT | ES_CENTER);
				m_lTwhStyle |= ES_RIGHT;
			}
		}
		else if( _tcsicmp(pstrName, _T("font-family")) == 0 ) {
			CDuiString sFamily = pstrValue ? pstrValue : _T("");
			int nSize = 12;
			if( m_pManager != NULL ) {
				TFontInfo* pInfo = m_pManager->GetFontInfo(m_iFont);
				if( pInfo == NULL ) pInfo = m_pManager->GetDefaultFontInfo();
				if( pInfo != NULL ) nSize = pInfo->iSize;
				if( sFamily.IsEmpty() && pInfo != NULL ) sFamily = pInfo->sFontName;
				if( !sFamily.IsEmpty() ) {
					int id = m_pManager->EnsureFont(sFamily.GetData(), nSize, false, false, false, false);
					if( id >= 0 ) SetFont(id);
				}
			}
			else if( !sFamily.IsEmpty() ) SetFont(sFamily.GetData(), nSize, false, false, false);
		}
		else if( _tcsicmp(pstrName, _T("font-size")) == 0 ) {
			LPTSTR pEnd = NULL;
			long v = _tcstol(pstrValue, &pEnd, 10);
			if( pEnd != pstrValue && v > 0 ) {
				CDuiString sFamily = _T("Microsoft YaHei UI");
				if( m_pManager != NULL ) {
					TFontInfo* pInfo = m_pManager->GetFontInfo(m_iFont);
					if( pInfo == NULL ) pInfo = m_pManager->GetDefaultFontInfo();
					if( pInfo != NULL ) sFamily = pInfo->sFontName;
					int id = m_pManager->EnsureFont(sFamily.GetData(), (int)v, false, false, false, false);
					if( id >= 0 ) SetFont(id);
				}
				else SetFont(sFamily.GetData(), (int)v, false, false, false);
			}
		}
		else if( _tcscmp(pstrName, _T("color")) == 0 ) {
			// 与 CControlUI 一致：记录 var()，主题热切换 / chrome 才不会盖掉
			if( pstrValue != NULL && _tcsnicmp(pstrValue, _T("var("), 4) == 0 ) {
				CDuiString key;
				key.Format(_T("_tvar:%s"), pstrName);
				AddCustomAttribute(key.GetData(), pstrValue);
			}
			DWORD clrColor = 0;
			if( ParseColorString(pstrValue, clrColor) ) SetColor(clrColor);
		}
		else if( _tcsicmp(pstrName, _T("maxlength")) == 0 ) SetLimitText(_ttoi(pstrValue));
		else if( _tcsicmp(pstrName, _T("image")) == 0 ) SetImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("image-hover")) == 0 ) SetHoverImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("image-focus")) == 0 ) SetFocusImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("image-disabled")) == 0 ) SetDisabledImage(pstrValue);
		else if( _tcsicmp(pstrName, _T("placeholder")) == 0 ) SetPlaceholder(pstrValue);
		else if( _tcsicmp(pstrName, _T("placeholder-color")) == 0 ) SetPlaceholderColor(pstrValue);
		else if( _tcsicmp(pstrName, _T("placeholder-align")) == 0 ) {
			if( _tcsstr(pstrValue, _T("left")) != NULL ) {
				m_uPlaceholderAlign = DT_SINGLELINE | DT_LEFT;
			}
			if( _tcsstr(pstrValue, _T("center")) != NULL ) {
				m_uPlaceholderAlign = DT_SINGLELINE | DT_CENTER;
			}
			if( _tcsstr(pstrValue, _T("right")) != NULL ) {
				m_uPlaceholderAlign = DT_SINGLELINE | DT_RIGHT;
			}
		}
		else if( _tcsicmp(pstrName, _T("value")) == 0 || _tcsicmp(pstrName, _T("text")) == 0 ) SetText(pstrValue);
		else CContainerUI::SetAttribute(pstrName, pstrValue);
	}

	LRESULT CRichEditUI::MessageHandler(UINT uMsg, WPARAM wParam, LPARAM lParam, bool& bHandled)
	{
		if( !IsVisible() || !IsEnabled() ) return 0;
		if( !IsMouseEnabled() && uMsg >= WM_MOUSEFIRST && uMsg <= WM_MOUSELAST ) return 0;
		if( uMsg == WM_MOUSEWHEEL && (LOWORD(wParam) & MK_CONTROL) == 0 ) return 0;

		bool bWasHandled = true;
		if( uMsg == WM_IME_STARTCOMPOSITION || uMsg == WM_IME_COMPOSITION ) {
			// 只钉拼写/候选窗位置，不吞消息：无 HWND RichEdit 仍靠 DefWindowProc
			// → WM_CHAR/WM_IME_CHAR 上字；若在此 TxSendMessage 并 bHandled，会挡掉上字。
			if( IsFocused() && m_pTwh != NULL && GetManager() != NULL ) {
				HWND hPaint = GetManager()->GetPaintWindow();
				HIMC hImc = ::ImmGetContext(hPaint);
				if( hImc != NULL ) {
					POINT pt = { 0 };
					m_pTwh->GetCaretPos(&pt);
					if( !::PtInRect(&m_rcItem, pt) ) {
						pt.x = m_rcItem.left + 2;
						pt.y = m_rcItem.top + 2;
					}
					COMPOSITIONFORM cf = {};
					cf.dwStyle = CFS_POINT;
					cf.ptCurrentPos = pt;
					::ImmSetCompositionWindow(hImc, &cf);
					CANDIDATEFORM cand = {};
					cand.dwIndex = 0;
					cand.dwStyle = CFS_CANDIDATEPOS;
					cand.ptCurrentPos = pt;
					::ImmSetCandidateWindow(hImc, &cand);
					HFONT hFont = GetManager()->GetFont(GetFont());
					if( hFont == NULL )
						hFont = GetManager()->GetDefaultFontInfo()->hFont;
					if( hFont != NULL ) {
						LOGFONT lf = {};
						if( ::GetObject(hFont, sizeof(lf), &lf) != 0 )
							::ImmSetCompositionFont(hImc, &lf);
					}
					::ImmReleaseContext(hPaint, hImc);
				}
			}
			return 0;
		}
		else if( (uMsg >= WM_MOUSEFIRST && uMsg <= WM_MOUSELAST) || uMsg == WM_SETCURSOR ) {
			if( !m_pTwh->IsCaptured() ) {
				switch (uMsg) {
				case WM_LBUTTONDOWN:
				case WM_LBUTTONUP:
				case WM_LBUTTONDBLCLK:
				case WM_RBUTTONDOWN:
				case WM_RBUTTONUP:
				case WM_MOUSEMOVE:
					{
						POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
						CControlUI* pHover = GetManager()->FindControl(pt);
						if(pHover != this) {
							bWasHandled = false;
							return 0;
						}
						else {
							break;
						}
					}
					break;
				}
			}
			// Mouse message only go when captured or inside rect
			DWORD dwHitResult = m_pTwh->IsCaptured() ? HITRESULT_HIT : HITRESULT_OUTSIDE;
			if( dwHitResult == HITRESULT_OUTSIDE ) {
				RECT rc;
				m_pTwh->GetControlRect(&rc);

				POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
				if( uMsg == WM_SETCURSOR ) {
					::GetCursorPos(&pt);
					::ScreenToClient(GetManager()->GetPaintWindow(), &pt);
				}
				else if( uMsg == WM_MOUSEWHEEL ) ::ScreenToClient(GetManager()->GetPaintWindow(), &pt);

				if( ::PtInRect(&rc, pt) && !GetManager()->IsCaptured() ) dwHitResult = HITRESULT_HIT;
			}
			if( dwHitResult != HITRESULT_HIT ) return 0;
			if( uMsg == WM_SETCURSOR || uMsg == WM_MOUSEMOVE ) bWasHandled = false;
			else if( uMsg == WM_LBUTTONDOWN || uMsg == WM_LBUTTONDBLCLK || uMsg == WM_RBUTTONDOWN ) {
				if (!GetManager()->IsNoActivate()) ::SetFocus(GetManager()->GetPaintWindow());
				SetFocus();
			}
		}
#ifdef _UNICODE
		else if( (uMsg >= WM_KEYFIRST && uMsg <= WM_KEYLAST) || uMsg == WM_IME_CHAR ) {
#else
		else if( (uMsg >= WM_KEYFIRST && uMsg <= WM_KEYLAST) || uMsg == WM_CHAR || uMsg == WM_IME_CHAR ) {
#endif
			if( !IsFocused() ) return 0;
		}
		else if( uMsg == WM_CONTEXTMENU ) {
			// 默认内置右键菜单；menu / contextmenu="false" 关闭
			if(!IsContextMenuUsed()) {
				bWasHandled = false;
				return 0;
			}
			POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
			HWND hPaint = GetManager()->GetPaintWindow();
			// Shift+F10 等键盘菜单：lParam 为 (-1,-1)，贴在控件中心
			if( lParam == (LPARAM)-1 || (pt.x == -1 && pt.y == -1) ) {
				RECT rc = m_rcItem;
				pt.x = (rc.left + rc.right) / 2;
				pt.y = (rc.top + rc.bottom) / 2;
			}
			else {
				::ScreenToClient(hPaint, &pt);
				CControlUI* pHover = GetManager()->FindControl(pt);
				if(pHover != this) {
					bWasHandled = false;
					return 0;
				}
			}
			HMENU hPopMenu = ::CreatePopupMenu();
			::AppendMenu(hPopMenu, MF_STRING, ID_RICH_SELECTALL, _T("全选(&A)"));
			::AppendMenu(hPopMenu, MF_STRING, ID_RICH_COPY, _T("复制(&C)"));
			::AppendMenu(hPopMenu, MF_STRING, ID_RICH_PASTE, _T("粘贴(&V)"));

			UINT uSel = (GetSelectionType() != SEL_EMPTY) ? 0 : MF_GRAYED;
			UINT uPaste = (!IsReadOnly() && CanPaste()) ? 0 : MF_GRAYED;
			::EnableMenuItem(hPopMenu, ID_RICH_COPY, MF_BYCOMMAND | uSel);
			::EnableMenuItem(hPopMenu, ID_RICH_PASTE, MF_BYCOMMAND | uPaste);

			::ClientToScreen(hPaint, &pt);
			// TPM_RETURNCMD：直接拿命令，避免 WM_COMMAND(lParam=0) 被 UIManager 丢掉
			UINT uCmd = (UINT)::TrackPopupMenu(hPopMenu,
				TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD,
				pt.x, pt.y, 0, hPaint, NULL);
			::DestroyMenu(hPopMenu);
			switch( uCmd ) {
			case ID_RICH_SELECTALL: SetSelAll(); break;
			case ID_RICH_COPY: Copy(); break;
			case ID_RICH_PASTE: if( !IsReadOnly() ) Paste(); break;
			default: break;
			}
			bHandled = true;
			return 0;
		}
		else
		{
			switch( uMsg ) {
			case WM_HELP:
				bWasHandled = false;
				break;
			default:
				return 0;
			}
		}
		if(WM_CHAR == uMsg)
		{
#ifndef _UNICODE
			// check if we are waiting for 2 consecutive WM_CHAR messages
			if ( IsAccumulateDBCMode() )
			{
				if ( (GetKeyState(VK_KANA) & 0x1) )
				{
					// turn off accumulate mode
					SetAccumulateDBCMode ( false );
					m_chLeadByte = 0;
				}
				else
				{
					if ( !m_chLeadByte )
					{
						// This is the first WM_CHAR message, 
						// accumulate it if this is a LeadByte.  Otherwise, fall thru to
						// regular WM_CHAR processing.
						if ( IsDBCSLeadByte ( (WORD)wParam ) )
						{
							// save the Lead Byte and don't process this message
							m_chLeadByte = (WORD)wParam << 8 ;

							//TCHAR a = (WORD)wParam << 8 ;
							return 0;
						}
					}
					else
					{
						// This is the second WM_CHAR message,
						// combine the current byte with previous byte.
						// This DBC will be handled as WM_IME_CHAR.
						wParam |= m_chLeadByte;
						uMsg = WM_IME_CHAR;

						// setup to accumulate more WM_CHAR
						m_chLeadByte = 0; 
					}
				}
			}
#endif
		}
		LRESULT lResult = 0;
		HRESULT Hr = TxSendMessage(uMsg, wParam, lParam, &lResult);
		if( Hr == S_OK ) bHandled = bWasHandled;
		else if( (uMsg >= WM_KEYFIRST && uMsg <= WM_KEYLAST) || uMsg == WM_CHAR || uMsg == WM_IME_CHAR )
			bHandled = bWasHandled;
		else if( uMsg >= WM_MOUSEFIRST && uMsg <= WM_MOUSELAST ) {
			if( m_pTwh->IsCaptured() ) bHandled = bWasHandled;
		}
		// 键鼠改内容后确保刷新（部分环境 TxInvalidate 局部脏区在 D2D 下不可见）
		if( bHandled && (
			uMsg == WM_CHAR || uMsg == WM_IME_CHAR ||
			uMsg == WM_KEYDOWN || uMsg == WM_PASTE || uMsg == WM_CUT || uMsg == WM_CLEAR ||
			uMsg == WM_LBUTTONDOWN || uMsg == WM_LBUTTONDBLCLK ) )
		{
			Invalidate();
		}
		return lResult;
	}

	void DuiLib_RichEditOnQueueTick(CRichEditUI* pEdit, UINT idTimer)
	{
		if( pEdit != NULL )
			pEdit->OnQueueTimerTick(idTimer);
	}

} // namespace DuiLib
