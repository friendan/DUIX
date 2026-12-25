#include "StdAfx.h"
#include "UILucideIcons.h"
#include "UIIconBlob.h"
#include "LucideIconsIconsData.h"

namespace DuiLib
{
	namespace
	{
		// 惰性解压：首次访问时一次性展开整库 SVG 到常驻缓冲；此后纯内存查找。
		CIconBlobStore& Store()
		{
			static CIconBlobStore s_store;
			static const bool s_ok = s_store.Load(
				g_lucideIconsIconsNames,
				g_lucideIconsIconsOffsets,
				g_lucideIconsIconsBlob,
				g_lucideIconsIconsBlobSize,
				g_lucideIconsIconsUnpackedSize,
				g_lucideIconsIconCount);
			(void)s_ok;
			return s_store;
		}
	}

	const char* LucideIcons::GetIcon(LPCTSTR name) { return Store().GetIcon(name); }

	int LucideIcons::GetIconCount() { return g_lucideIconsIconCount; }

	const wchar_t* LucideIcons::GetNameByIndex(int iIndex) { return Store().GetNameByIndex(iIndex); }

	const char* LucideIcons::GetDataByIndex(int iIndex) { return Store().GetDataByIndex(iIndex); }

	int LucideIcons::GetIndexByName(LPCTSTR name) { return Store().GetIndexByName(name); }

	const IconEntry* LucideIcons::GetEntries() { return Store().GetEntries(); }
}
