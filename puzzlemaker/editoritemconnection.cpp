#include "editoritemconnection.h"

CEditorItemConnection::CEditorItemConnection()
	: m_pSender( nullptr ), m_pReceiver( nullptr ), m_Type( CONNECTION_STANDARD ), m_bMarkedAsDeleted( false )
{
}

CEditorItemConnection::~CEditorItemConnection() = default;

CEditorItemBase *CEditorItemConnection::GetSender() const { return m_pSender; }
CEditorItemBase *CEditorItemConnection::GetReceiver() const { return m_pReceiver; }
void CEditorItemConnection::SetSender( CEditorItemBase *sender ) { m_pSender = sender; }
void CEditorItemConnection::SetReceiver( CEditorItemBase *receiver ) { m_pReceiver = receiver; }
ConnectionType_t CEditorItemConnection::GetType() const { return m_Type; }
void CEditorItemConnection::SetType( ConnectionType_t type ) { m_Type = type; }
void CEditorItemConnection::MarkAsDeleted( bool deleted ) { m_bMarkedAsDeleted = deleted; }

// Base connections carry endpoints. Derived classes handle drawing and export.
void CEditorItemConnection::OnUpdate() {}
bool CEditorItemConnection::ShouldFrameUpdate() const { return false; }
void CEditorItemConnection::FrameUpdate() {}
void CEditorItemConnection::Render() {}
void CEditorItemConnection::Export( ExportLimitData_t &, QString * ) {}
