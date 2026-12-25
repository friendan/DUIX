#include "StdAfx.h"
#include "UIIconParkIcons.h"
#include "UIIconBlob.h"
#include "IconParkIconsData.h"

namespace DuiLib
{
	namespace
	{
		// 惰性解压：首次访问时一次性展开整库 SVG 到常驻缓冲；此后纯内存查找。
		CIconBlobStore& Store()
		{
			static CIconBlobStore s_store;
			static const bool s_ok = s_store.Load(
				g_iconParkIconsNames,
				g_iconParkIconsOffsets,
				g_iconParkIconsBlob,
				g_iconParkIconsBlobSize,
				g_iconParkIconsUnpackedSize,
				g_iconParkIconCount);
			(void)s_ok;
			return s_store;
		}
	}

	const char* IconParkIcons::GetIcon(LPCTSTR name) { return Store().GetIcon(name); }

	int IconParkIcons::GetIconCount() { return g_iconParkIconCount; }

	const wchar_t* IconParkIcons::GetNameByIndex(int iIndex) { return Store().GetNameByIndex(iIndex); }

	const char* IconParkIcons::GetDataByIndex(int iIndex) { return Store().GetDataByIndex(iIndex); }

	int IconParkIcons::GetIndexByName(LPCTSTR name) { return Store().GetIndexByName(name); }

	const IconEntry* IconParkIcons::GetEntries() { return Store().GetEntries(); }
}
