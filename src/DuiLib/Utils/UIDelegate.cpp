#include "StdAfx.h"

namespace DuiLib {

CDelegateBase::CDelegateBase(void* pObject, void* pFn) 
{
    m_pObject = pObject;
    m_pFn = pFn; 
}

CDelegateBase::CDelegateBase(const CDelegateBase& rhs) 
{
    m_pObject = rhs.m_pObject;
    m_pFn = rhs.m_pFn; 
}

CDelegateBase::~CDelegateBase()
{

}

bool CDelegateBase::Equals(const CDelegateBase& rhs) const 
{    
    return m_pObject == rhs.m_pObject && GetFn() == rhs.GetFn();
}

bool CDelegateBase::operator() (void* param) 
{
    return Invoke(param); 
}

void* CDelegateBase::GetFn() const
{
    return m_pFn; 
}

void* CDelegateBase::GetObject() 
{
    return m_pObject; 
}

CEventSource::CEventSource() : m_nDispatchDepth(0), m_pDestroyed(NULL)
{
}

CEventSource::~CEventSource()
{
    if( m_pDestroyed != NULL ) *m_pDestroyed = true;
    for( int i = 0; i < m_aDelegates.GetSize(); i++ ) {
        CDelegateBase* pObject = static_cast<CDelegateBase*>(m_aDelegates[i]);
        if( pObject) delete pObject;
    }
    for( int i = 0; i < m_aGarbage.GetSize(); i++ ) {
        delete static_cast<CDelegateBase*>(m_aGarbage[i]);
    }
}

CEventSource::operator bool()
{
    for( int i = 0; i < m_aDelegates.GetSize(); i++ ) {
        if( m_aDelegates[i] != NULL ) return true;
    }
    return false;
}

void CEventSource::Discard(int iIndex)
{
    CDelegateBase* pObject = static_cast<CDelegateBase*>(m_aDelegates[iIndex]);
    if( pObject == NULL ) return;
    if( m_nDispatchDepth > 0 ) {
        m_aDelegates.SetAt(iIndex, NULL);
        m_aGarbage.Add(pObject);
    }
    else {
        delete pObject;
        m_aDelegates.Remove(iIndex);
    }
}

void CEventSource::Compact()
{
    for( int i = m_aDelegates.GetSize() - 1; i >= 0; i-- ) {
        if( m_aDelegates[i] == NULL ) m_aDelegates.Remove(i);
    }
    for( int i = 0; i < m_aGarbage.GetSize(); i++ ) {
        delete static_cast<CDelegateBase*>(m_aGarbage[i]);
    }
    m_aGarbage.Empty();
}

void CEventSource::operator+= (const CDelegateBase& d)
{ 
    for( int i = 0; i < m_aDelegates.GetSize(); i++ ) {
        CDelegateBase* pObject = static_cast<CDelegateBase*>(m_aDelegates[i]);
        if( pObject && pObject->Equals(d) ) return;
    }

    m_aDelegates.Add(d.Copy());
}

void CEventSource::operator+= (FnType pFn)
{ 
    (*this) += MakeDelegate(pFn);
}

void CEventSource::operator-= (const CDelegateBase& d) 
{
    for( int i = 0; i < m_aDelegates.GetSize(); i++ ) {
        CDelegateBase* pObject = static_cast<CDelegateBase*>(m_aDelegates[i]);
        if( pObject && pObject->Equals(d) ) {
            Discard(i);
            return;
        }
    }
}
void CEventSource::operator-= (FnType pFn)
{ 
    (*this) -= MakeDelegate(pFn);
}

bool CEventSource::operator() (void* param) 
{
    bool bDestroyed = false;
    bool* pOuterDestroyed = m_pDestroyed;
    m_pDestroyed = &bDestroyed;
    ++m_nDispatchDepth;

    bool bResult = true;
    // 本轮只调用开始时已注册的委托；回调里新加的下次再调用
    const int nCount = m_aDelegates.GetSize();
    for( int i = 0; i < nCount; i++ ) {
        CDelegateBase* pObject = static_cast<CDelegateBase*>(m_aDelegates[i]);
        if( pObject == NULL ) continue;
        const bool bContinue = (*pObject)(param);
        if( bDestroyed ) {
            // 宿主已析构，不能再碰任何成员
            if( pOuterDestroyed != NULL ) *pOuterDestroyed = true;
            return bContinue;
        }
        if( !bContinue ) {
            bResult = false;
            break;
        }
    }

    m_pDestroyed = pOuterDestroyed;
    if( --m_nDispatchDepth == 0 ) Compact();
    return bResult;
}
void CEventSource::Clear()
{
	for( int i = m_aDelegates.GetSize() - 1; i >= 0; i-- ) {
		Discard(i);
	}
	if( m_nDispatchDepth == 0 ) m_aDelegates.Empty();
}
} // namespace DuiLib
