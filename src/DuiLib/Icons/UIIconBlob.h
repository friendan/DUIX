#ifndef __UIICONBLOB_H__
#define __UIICONBLOB_H__

#pragma once

#include "UIIconEntry.h"
#include <vector>

namespace DuiLib
{
	/// 压缩图标数据的惰性解压存储。
	///
	/// 背景：图标 SVG 总量极大（6 套约 10.2 MB），但文本重复度极高，deflate 后可压到约 17%。
	/// 数据生成器把每套库的每条 SVG 以 '\0' 结尾拼接，整体 deflate(raw) 压缩，
	/// 另存名称表与偏移表。exe 里只保留压缩体与索引，SVG 原文不再占用 .rdata。
	///
	/// 本类负责首次访问时一次性解压到常驻缓冲，再按偏移切出 IconEntry 视图
	/// （data 指向缓冲内部，零拷贝）。之后 GetIcon / GetDataByIndex 都走内存查找。
	/// 缓冲与条目表均随本对象常驻，因此返回的指针在对象生命周期内有效。
	class UILIB_API CIconBlobStore
	{
	public:
		CIconBlobStore();
		~CIconBlobStore();

		/// 解压并构建条目表。数据符号由各库传入。已加载时直接返回 true（幂等）。
		/// 失败返回 false，此时 GetCount() 为 0，各查询接口均返回 NULL/-1。
		bool Load(const wchar_t* const* ppNames,
			const unsigned int* pOffsets,
			const unsigned char* pBlob,
			unsigned int nBlobSize,
			unsigned int nUnpackedSize,
			int nCount);

		bool IsLoaded() const { return m_bLoaded; }
		int GetCount() const { return (int)m_vEntries.size(); }
		/// 条目数组首地址；未加载或空时为 NULL。供按数组遍历的调用方（如图标浏览器）使用。
		const IconEntry* GetEntries() const { return m_vEntries.empty() ? NULL : &m_vEntries[0]; }

		/// 按图标名取 SVG（UTF-8）；找不到返回 NULL。
		const char* GetIcon(LPCTSTR name) const;
		/// 按下标取 SVG（UTF-8）；越界返回 NULL。
		const char* GetDataByIndex(int iIndex) const;
		/// 按下标取图标名（属本对象数组，勿 free）；越界返回 NULL。
		const wchar_t* GetNameByIndex(int iIndex) const;
		/// 按图标名取下标；找不到返回 -1。
		int GetIndexByName(LPCTSTR name) const;

	private:
		CIconBlobStore(const CIconBlobStore&);
		CIconBlobStore& operator=(const CIconBlobStore&);

		std::vector<char> m_vUnpacked;      // 解压后的 UTF-8 拼接体（每条以 '\0' 结尾）
		std::vector<IconEntry> m_vEntries;  // 指向 m_vUnpacked 内部的视图，不拥有内存
		bool m_bLoaded;
	};
}

#endif // __UIICONBLOB_H__
