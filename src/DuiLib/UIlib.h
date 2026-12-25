#ifdef UILIB_STATIC
#define UILIB_API 
#else
#if defined(UILIB_EXPORTS)
#	if defined(_MSC_VER)
#		define UILIB_API __declspec(dllexport)
#	else
#		define UILIB_API
#	endif
#else
#	if defined(_MSC_VER)
#		define UILIB_API __declspec(dllimport)
#	else
#		define UILIB_API 
#	endif
#endif
#endif
#define UILIB_COMDAT __declspec(selectany)

#pragma warning(disable:4505)
#pragma warning(disable:4251)
#pragma warning(disable:4189)
#pragma warning(disable:4121)
#pragma warning(disable:4100)

#if defined _M_IX86
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")
#elif defined _M_IA64
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='ia64' publicKeyToken='6595b64144ccf1df' language='*'\"")
#elif defined _M_X64
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='amd64' publicKeyToken='6595b64144ccf1df' language='*'\"")
#else
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <stddef.h>
#include <richedit.h>
#include <tchar.h>
#include <assert.h>
#include <crtdbg.h>
#include <malloc.h>
#include <comdef.h>
#include <gdiplus.h>

#include "Utils/Utils.h"
#include "Utils/UIZip.h"
#include "Utils/VersionHelpers.h"
#include "Core/UIMarkup.h"
#include "Utils/observer_impl_base.h"
#include "Utils/UIShadow.h"
#include "Utils/UIDelegate.h"
#include "Utils/DragDropImpl.h"
#include "Utils/TrayIcon.h"
#include "Utils/DPI.h"

#include "Core/UIDefine.h"
#include "Core/UIResourceManager.h"
#include "Core/IRenderContext.h"
#include "Core/IRenderDevice.h"
#include "Core/UIManager.h"
#include "Core/UIBase.h"
#include "Core/ControlFactory.h"
#include "Core/UIControl.h"
#include "Core/UIContainer.h"
#include "Core/UITheme.h"

#include "Core/UIDlgBuilder.h"
#include "Core/UIRender.h"
#include "Core/GdiRenderContext.h"
#include "Core/D2dRenderDevice.h"
#include "Utils/UIShape.h"
#include "Utils/WinImplBase.h"

#include "Layout/UILinearLayout.h"
#include "Layout/UIVerticalLayout.h"
#include "Layout/UIHorizontalLayout.h"
#include "Layout/UITileLayout.h"
#include "Layout/UITabLayout.h"
#include "Layout/UIChildLayout.h"
#include "Layout/UIFlowLayout.h"
#include "Layout/UISplitLayout.h"

#include "Control/UIList.h"
#include "Control/UIVirtualList.h"
#include "Control/UICombo.h"
#include "Control/UILookupEdit.h"
#include "Control/UIScrollBar.h"
#include "Control/UISpacer.h"
#include "Control/UIAccordion.h"
#include "Control/UICarousel.h"
#include "Control/UISvgBox.h"
#include "Control/UITabBar.h"
#include "Control/UITabButton.h"
#include "Control/UITitleBar.h"
#include "Icons/UIBootstrapIcons.h"
#include "Icons/UILucideIcons.h"
#include "Icons/UIIconParkIcons.h"
#include "Icons/UITablerIcons.h"
	#include "Icons/UIRemixIconIcons.h"
	#include "Icons/UIconLibrary.h"
#include "Control/UITreeView.h"

#include "Control/UILabel.h"
#include "Control/UIHyperLink.h"
#include "Control/UIText.h"
#include "Control/UIEdit.h"
#include "Control/UIEditBox.h"
#include "Control/UISpin.h"
#include "Control/UISegmented.h"
#include "Control/UIBadge.h"
#include "Control/UITransfer.h"
#include "Control/UIRate.h"
#include "Control/UIEmpty.h"
#include "Control/UISkeleton.h"
#include "Control/UIGifAnim.h"
#include "Control/UIGifAnimEx.h"

#include "Control/UIAnimation.h"
#include "Layout/UIAnimationTabLayout.h"
#include "Control/UIButton.h"
#include "Control/UIShapeButton.h"
#include "Control/UIOption.h"
#include "Control/UISwitch.h"
#include "Control/UIImage.h"
#include "Control/UIFontIcon.h"
#include "Control/UIAppIcon.h"
#include "Control/UIAppGrid.h"
#include "Control/UIToolCard.h"
#include "Control/UISidePanel.h"

#include "Control/UIProgress.h"
#include "Control/UISlider.h"

#include "Control/UIComboBox.h"
#include "Control/UIRichEdit.h"
#include "Control/UIDateTime.h"
#include "Control/UISteps.h"
#include "Control/UITimeline.h"
#include "Control/UIIPAddress.h"
#include "Control/UIIPAddressEx.h"

#include "Control/UIActiveX.h"
#include "Control/IWebBrowserEngine.h"
#include "Control/UIWebBrowser.h"
#include "Control/UIFlash.h"

#include "Control/UIMenu.h"
#include "Control/UIGroupBox.h"
#include "Control/UIRollText.h"
#include "Control/UIColorPalette.h"
	#include "Control/UIThemeSwitcher.h"
	#include "Control/UIconPicker.h"
#include "Control/UIListEx.h"
#include "Control/UIHotKey.h"
#include "Control/UIFadeButton.h"
#include "Control/UIRing.h"
#include "Control/UILoading.h"
#include "Control/UIPageControl.h"
#include "Control/UIToast.h"
#include "Control/UIModal.h"
#include "Control/UIMessageBox.h"
#include "Control/UIInputBox.h"
#include "Control/UIHotKeyBox.h"
#include "Control/UIHotKeyBinder.h"

#pragma comment( lib, "comctl32.lib" )
#pragma comment( lib, "GdiPlus.lib" )
#pragma comment( lib, "Imm32.lib" )
