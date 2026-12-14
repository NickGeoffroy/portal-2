#pragma once
#include "../itemVMFExport.h"

class CItemCatapult;
class CEditorUIPanel;

// Item and UI probes replace the action constructors and factory at link time.
// Only these test doubles may use the vtable slot to record an action ID.
class IEditorAction
{
	friend class CActionFactory;
protected:
	unsigned m_action[3];
};

class CActionFactory
{
public:
	static CActionFactory *Get();
	void AddAction( IEditorAction *action );
	unsigned char history[140];
	bool m_bIgnoreNewActions, m_bMarkUndoAtFrameEnd;
	unsigned char padding[2];
};
static_assert( sizeof( CActionFactory ) == 144, "Unexpected Win32 undo manager layout" );

class CAddObject : public IEditorAction
{
	unsigned m_data[12];
public:
	CAddObject( bool add, CEditorItemBase *item );
};

class CPlaceConnection : public IEditorAction
{
	unsigned m_data[4];
public:
	CPlaceConnection( CEditorItemConnection *connection, bool add );
};

class CSetConnectionVisibility : public IEditorAction
{
	unsigned m_data[3];
public:
	CSetConnectionVisibility( CEditorItemBase *, ConnectionVisibility_t );
};

class CToggleUIItem : public IEditorAction
{
	void (*m_callback)( CEditorUIPanel * );
public:
	explicit CToggleUIItem( void (*callback)( CEditorUIPanel * ) );
};
static_assert( sizeof( CSetConnectionVisibility ) == 24 && sizeof( CToggleUIItem ) == 16, "Win32 menu actions" );

class CAdjustCatapultHeight : public IEditorAction
{
	unsigned m_data[3];
public:
	CAdjustCatapultHeight( CItemCatapult *plate, float previous, float height );
};

class CSetItemProperty : public IEditorAction
{
	unsigned m_data[10];
public:
	CSetItemProperty( CEditorItemBase *item, ItemPropertyType_t property, QString value );
};

class CMoveObject : public IEditorAction
{
	unsigned m_data[20];
public:
	CMoveObject( CEditorItemBase *item, bool callOnMove );
	void SetStartData();
	bool SetEndData();
};

static_assert( sizeof( CMoveObject ) == 92 && sizeof( CAddObject ) == 60 && sizeof( CPlaceConnection ) == 28 &&
	sizeof( CAdjustCatapultHeight ) == 24 && sizeof( CSetItemProperty ) == 52, "Unexpected Win32 action layout" );
