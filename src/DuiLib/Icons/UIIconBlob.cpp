#include "StdAfx.h"
#include "UIIconBlob.h"
#include "zlib.h"

namespace DuiLib
{
	CIconBlobStore::CIconBlobStore()
		: m_bLoaded(false)
	{
	}

	CIconBlobStore::~CIconBlobStore()
	{
	}

	bool CIconBlobStore::Load(const wchar_t* const* ppNames,
		const unsigned int* pOffsets,
		const unsigned char* pBlob,
		unsigned int nBlobSize,
		unsigned int nUnpackedSize,
		int nCount)
	{
		if( m_bLoaded ) return true;
		if( ppNames == NULL || pOffsets == NULL || pBlob == NULL ) return false;
		if( nBlobSize == 0 || nUnpackedSize == 0 || nCount <= 0 ) return false;

		m_vUnpacked.clear();
		m_vEntries.clear();
		m_vUnpacked.resize((size_t)nUnpackedSize);

		z_stream strm;
		::memset(&strm, 0, sizeof(strm));
		strm.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(pBlob));
		strm.avail_in = (uInt)nBlobSize;
		strm.next_out = reinterpret_cast<Bytef*>(&m_vUnpacked[0]);
		strm.avail_out = (uInt)nUnpackedSize;

		// 生成器写的是 raw deflate（.NET DeflateStream），无 zlib 头：windowBits 取负
		if( ::inflateInit2(&strm, -15) != Z_OK ) {
			m_vUnpacked.clear();
			return false;
		}
		const int rc = ::inflate(&strm, Z_FINISH);
		::inflateEnd(&strm);
		if( rc != Z_STREAM_END || strm.total_out != (uLong)nUnpackedSize ) {
			m_vUnpacked.clear();
			return false;
		}

		m_vEntries.resize((size_t)nCount);
		for( int i = 0; i < nCount; ++i ) {
			m_vEntries[(size_t)i].name = ppNames[i];
			const unsigned int off = pOffsets[i];
			m_vEntries[(size_t)i].data = (off < nUnpackedSize) ? (&m_vUnpacked[(size_t)off]) : NULL;
		}
		m_bLoaded = true;
		return true;
	}

	const char* CIconBlobStore::GetIcon(LPCTSTR name) const
	{
		if( name == NULL || *name == _T('\0') ) return NULL;
		const int n = (int)m_vEntries.size();
		for( int i = 0; i < n; ++i ) {
			const wchar_t* pName = m_vEntries[(size_t)i].name;
			if( pName != NULL && ::_tcscmp(name, pName) == 0 )
				return m_vEntries[(size_t)i].data;
		}
		return NULL;
	}

	const char* CIconBlobStore::GetDataByIndex(int iIndex) const
	{
		if( iIndex < 0 || iIndex >= (int)m_vEntries.size() ) return NULL;
		return m_vEntries[(size_t)iIndex].data;
	}

	const wchar_t* CIconBlobStore::GetNameByIndex(int iIndex) const
	{
		if( iIndex < 0 || iIndex >= (int)m_vEntries.size() ) return NULL;
		return m_vEntries[(size_t)iIndex].name;
	}

	int CIconBlobStore::GetIndexByName(LPCTSTR name) const
	{
		if( name == NULL || *name == _T('\0') ) return -1;
		const int n = (int)m_vEntries.size();
		for( int i = 0; i < n; ++i ) {
			const wchar_t* pName = m_vEntries[(size_t)i].name;
			if( pName != NULL && ::_tcscmp(name, pName) == 0 ) return i;
		}
		return -1;
	}
}
