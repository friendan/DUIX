#ifndef __UITABLERICONS_H__
#define __UITABLERICONS_H__

#pragma once

#include "UIIconEntry.h"

namespace DuiLib
{
	class UILIB_API TablerOutlineIcons
	{
	public:
		static const char* GetIcon(LPCTSTR name);
		static int GetIconCount();
		static const wchar_t* GetNameByIndex(int iIndex);
		static const char* GetDataByIndex(int iIndex);
		/// 按图标名取其下标（与 GetNameByIndex 互逆）；找不到返回 -1
		static int GetIndexByName(LPCTSTR name);
		/// 全部条目（首次调用触发惰性解压）；供按数组遍历的调用方使用
		static const IconEntry* GetEntries();
	};

	class UILIB_API TablerFilledIcons
	{
	public:
		static const char* GetIcon(LPCTSTR name);
		static int GetIconCount();
		static const wchar_t* GetNameByIndex(int iIndex);
		static const char* GetDataByIndex(int iIndex);
		/// 按图标名取其下标（与 GetNameByIndex 互逆）；找不到返回 -1
		static int GetIndexByName(LPCTSTR name);
		/// 全部条目（首次调用触发惰性解压）；供按数组遍历的调用方使用
		static const IconEntry* GetEntries();
	};
}

#endif
