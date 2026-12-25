#ifndef __UIBOOTSTRAPICONS_H__
#define __UIBOOTSTRAPICONS_H__

#pragma once

#include "UIIconEntry.h"

namespace DuiLib
{
	class UILIB_API BootstrapIcons
	{
	public:
		// 返回 UTF-8 SVG；找不到返回 NULL
		static const char* GetIcon(LPCTSTR name);
		/// 图标总数（枚举用）
		static int GetIconCount();
		/// 按下标取图标名（wchar*，属所有者数组，勿 free）；越界返回 NULL
		static const wchar_t* GetNameByIndex(int iIndex);
		/// 按下标取图标 SVG（UTF-8）；越界返回 NULL
		static const char* GetDataByIndex(int iIndex);
		/// 按图标名取其下标（与 GetNameByIndex 互逆）；找不到返回 -1
		static int GetIndexByName(LPCTSTR name);
		/// 全部条目（首次调用触发惰性解压）；供按数组遍历的调用方使用
		static const IconEntry* GetEntries();
	};
}

#endif
