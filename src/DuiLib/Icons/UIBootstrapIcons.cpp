#include "StdAfx.h"
#include "UIBootstrapIcons.h"
#include "UIIconBlob.h"
#include "BootstrapIconsData.h"

namespace DuiLib
{
	namespace
	{
		// 惰性解压：首次访问时一次性展开整库 SVG 到常驻缓冲；此后纯内存查找。
		// 静态局部变量初始化自 C++11 起线程安全，故两个 static 顺序执行即可。
		CIconBlobStore& Store()
		{
			static CIconBlobStore s_store;
			static const bool s_ok = s_store.Load(
				g_bootstrapIconsNames,
				g_bootstrapIconsOffsets,
				g_bootstrapIconsBlob,
				g_bootstrapIconsBlobSize,
				g_bootstrapIconsUnpackedSize,
				g_bootstrapIconCount);
			(void)s_ok;
			return s_store;
		}
	}

	const char* BootstrapIcons::GetIcon(LPCTSTR name) { return Store().GetIcon(name); }

	int BootstrapIcons::GetIconCount() { return g_bootstrapIconCount; }

	const wchar_t* BootstrapIcons::GetNameByIndex(int iIndex) { return Store().GetNameByIndex(iIndex); }

	const char* BootstrapIcons::GetDataByIndex(int iIndex) { return Store().GetDataByIndex(iIndex); }

	int BootstrapIcons::GetIndexByName(LPCTSTR name) { return Store().GetIndexByName(name); }

	const IconEntry* BootstrapIcons::GetEntries() { return Store().GetEntries(); }
}
