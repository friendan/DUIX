#include "StdAfx.h"
#include "UIRemixIconIcons.h"
#include "UIIconBlob.h"
#include "RemixIconIconsData.h"

namespace DuiLib
{
	namespace
	{
		// 惰性解压：首次访问时一次性展开整库 SVG 到常驻缓冲；此后纯内存查找。
		CIconBlobStore& Store()
		{
			static CIconBlobStore s_store;
			static const bool s_ok = s_store.Load(
				g_remixIconIconsNames,
				g_remixIconIconsOffsets,
				g_remixIconIconsBlob,
				g_remixIconIconsBlobSize,
				g_remixIconIconsUnpackedSize,
				g_remixIconIconCount);
			(void)s_ok;
			return s_store;
		}
	}

	const char* RemixIconIcons::GetIcon(LPCTSTR name) { return Store().GetIcon(name); }

	int RemixIconIcons::GetIconCount() { return g_remixIconIconCount; }

	const wchar_t* RemixIconIcons::GetNameByIndex(int iIndex) { return Store().GetNameByIndex(iIndex); }

	const char* RemixIconIcons::GetDataByIndex(int iIndex) { return Store().GetDataByIndex(iIndex); }

	int RemixIconIcons::GetIndexByName(LPCTSTR name) { return Store().GetIndexByName(name); }

	const IconEntry* RemixIconIcons::GetEntries() { return Store().GetEntries(); }
}
