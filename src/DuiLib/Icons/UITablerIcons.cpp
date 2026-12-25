#include "StdAfx.h"
#include "UITablerIcons.h"
#include "UIIconBlob.h"
#include "TablerOutlineIconsData.h"
#include "TablerFilledIconsData.h"

namespace DuiLib
{
	namespace
	{
		// 两套库各自惰性解压：只在真正用到时展开，避免启动即占用内存。
		CIconBlobStore& OutlineStore()
		{
			static CIconBlobStore s_store;
			static const bool s_ok = s_store.Load(
				g_tablerOutlineIconsNames,
				g_tablerOutlineIconsOffsets,
				g_tablerOutlineIconsBlob,
				g_tablerOutlineIconsBlobSize,
				g_tablerOutlineIconsUnpackedSize,
				g_tablerOutlineIconCount);
			(void)s_ok;
			return s_store;
		}

		CIconBlobStore& FilledStore()
		{
			static CIconBlobStore s_store;
			static const bool s_ok = s_store.Load(
				g_tablerFilledIconsNames,
				g_tablerFilledIconsOffsets,
				g_tablerFilledIconsBlob,
				g_tablerFilledIconsBlobSize,
				g_tablerFilledIconsUnpackedSize,
				g_tablerFilledIconCount);
			(void)s_ok;
			return s_store;
		}
	}

	const char* TablerOutlineIcons::GetIcon(LPCTSTR name) { return OutlineStore().GetIcon(name); }
	int TablerOutlineIcons::GetIconCount() { return g_tablerOutlineIconCount; }
	const wchar_t* TablerOutlineIcons::GetNameByIndex(int iIndex) { return OutlineStore().GetNameByIndex(iIndex); }
	const char* TablerOutlineIcons::GetDataByIndex(int iIndex) { return OutlineStore().GetDataByIndex(iIndex); }
	int TablerOutlineIcons::GetIndexByName(LPCTSTR name) { return OutlineStore().GetIndexByName(name); }
	const IconEntry* TablerOutlineIcons::GetEntries() { return OutlineStore().GetEntries(); }

	const char* TablerFilledIcons::GetIcon(LPCTSTR name) { return FilledStore().GetIcon(name); }
	int TablerFilledIcons::GetIconCount() { return g_tablerFilledIconCount; }
	const wchar_t* TablerFilledIcons::GetNameByIndex(int iIndex) { return FilledStore().GetNameByIndex(iIndex); }
	const char* TablerFilledIcons::GetDataByIndex(int iIndex) { return FilledStore().GetDataByIndex(iIndex); }
	int TablerFilledIcons::GetIndexByName(LPCTSTR name) { return FilledStore().GetIndexByName(name); }
	const IconEntry* TablerFilledIcons::GetEntries() { return FilledStore().GetEntries(); }
}
