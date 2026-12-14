#pragma once
#include "tier1/utlstring.h"

class CEditorItemBase;
class QString;
struct ExportLimitData_t;

enum ConnectionType_t
{
	INVALID_CONNECTION_TYPE = -1,
	CONNECTION_STANDARD,
	CONNECTION_CATAPULT_TARGET,
	CONNECTION_BOX_DROPPER,
	CONNECTION_PAINT_DROPPER,
	CONNECTION_HAZARD,
	CONNECTION_HAZARD_MODEL,
	CONNECTION_HAZARD_BRUSH,
	CONNECTION_BARRIER_ANCHOR_TO_EXTENT,
	CONNECTION_TBEAM_POLARITY,
	CONNECTION_TYPE_COUNT,
	CONNECTION_TYPE_ANY
};

class CEditorItemConnection
{
public:
	CEditorItemConnection();
	~CEditorItemConnection();

	CEditorItemBase *GetSender() const;
	void SetSender( CEditorItemBase *sender );
	CEditorItemBase *GetReceiver() const;
	void SetReceiver( CEditorItemBase *receiver );
	ConnectionType_t GetType() const;
	void SetType( ConnectionType_t type );
	void MarkAsDeleted( bool deleted );
	bool IsMarkedAsDeleted() const { return m_bMarkedAsDeleted; }

	virtual void OnUpdate();
	virtual bool ShouldFrameUpdate() const;
	virtual void FrameUpdate();
	virtual void Render();
	virtual void Export( ExportLimitData_t &limits, QString *output );

private:
	CEditorItemBase *m_pSender;
	CEditorItemBase *m_pReceiver;
	ConnectionType_t m_Type;
	CUtlString m_strName;
	bool m_bMarkedAsDeleted;
};

static_assert( sizeof( CEditorItemConnection ) == 36, "Expected 32-bit editor connection layout" );
