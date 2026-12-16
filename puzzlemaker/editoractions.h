#pragma once
#include "itemVMFExport.h"
#include "tier1/utllinkedlist.h"

class CItemCatapult;
class CEditorUIPanel;
class CEditorItemConnectionAntLine;
class CBatchActions;
enum ActionType_t { ACTION_DEFAULT, DEFAULT_BATCH, EXTRUSION_BATCH };

// The retained viewport constructs these classes directly. Preserve the Win32
// virtual slots, sizes and batch back-pointers used to cancel a drag in place.
class IEditorAction
{
public:
	virtual ~IEditorAction() {}
	virtual void Do() = 0;
	virtual void Undo() = 0;
	virtual QString GetName() = 0;
	virtual ActionType_t GetType() { return ACTION_DEFAULT; }
	virtual void SetBatch( CBatchActions *batch, int index ) { m_batch = batch; m_index = index; }
	virtual bool SubstantialAction() const = 0;
	virtual void DeleteDeletedData() = 0;
	virtual bool IsSelection() const { return false; }
protected:
	CBatchActions *m_batch = nullptr;
	int m_index = -1;
};

template <typename T> class QList : public CUtlLinkedList<T> {};

class CActionFactory
{
public:
	CActionFactory();
	~CActionFactory();
	static CActionFactory *Get();
	void AddAction( IEditorAction * );
	void SetUndoStackSize( int );
	void ClearData();
	void MarkUndoPointNow();
	void FrameUpdate();
	void UndoActions();
	void RedoActions();
	void Undo_Extrusion();
	bool AbortPending();
	void DebugPrintStack();

private:
	friend class CVoxelTestChamber;
	friend class CEditorItemFactory;
	friend class CQP2EditorViewport;
	typedef QList<IEditorAction *> Stack;
	void ClearStack( Stack & );
	void CleanUpTempActions();
	void BeginBatch( ActionType_t );
	void EndBatch( bool clearRedo );
	void AddUndoAction( IEditorAction * );
	void CommitAction( IEditorAction *, bool clearRedo );
	void Replay( Stack &from, Stack &to, bool forward );
	static CActionFactory *m_pActionFactory;
	CUtlVector<CBatchActions *> m_pending;
	Stack m_tempUndo, m_tempRedo, m_undo, m_redo;
	friend class CQP2EditorMainWindow;
	CQP2EditorMainWindow *m_window;
	int m_limit;
public:
	bool m_bIgnoreNewActions, m_bMarkUndoAtFrameEnd;
};

class CBatchActions : public IEditorAction
{
public:
	explicit CBatchActions( ActionType_t type );
	~CBatchActions() override;
	void AddAction( IEditorAction * );
	IEditorAction *GetActionAtIndex( int );
	void RemoveActionAtIndex( int );
	int Count() const { return m_actions.Count(); }
	ActionType_t GetType() override { return m_type; }
	bool IsSelection() const override { return m_selection; }
	void Do() override;
	void Undo() override;
	QString GetName() override;
	bool SubstantialAction() const override;
	void DeleteDeletedData() override {}
private:
	friend class CEditorItemFactory;
	CUtlVector<IEditorAction *> m_actions;
	bool m_selection;
	ActionType_t m_type;
};

class CAddObject : public IEditorAction
{
public:
	CAddObject( bool add, const QString &, const IntVector3D &, const IntVector3D & );
	CAddObject( bool add, CEditorItemBase * );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CAddObject" ); }
	bool SubstantialAction() const override;
	void DeleteDeletedData() override;
private:
	void AddObject();
	void RemoveObject();
	QString m_type;
	IntVector3D m_pos, m_angles;
	CEditorItemBase *m_item;
	bool m_add;
};

class CMoveObject : public IEditorAction
{
public:
	CMoveObject( CEditorItemBase *, bool callOnMove );
	void SetStartData();
	bool SetEndData();
	bool SetEndData( const IntVector3D &, const QVector3D &, const IntVector3D & );
	void Do() override;
	void Undo() override;
	QString GetName() override;
	bool SubstantialAction() const override;
	void DeleteDeletedData() override {}
private:
	void Apply( bool forward );
	CEditorItemBase *m_item;
	IntVector3D m_startAngles, m_endAngles, m_startPos;
	QVector3D m_startLocal;
	IntVector3D m_endPos;
	QVector3D m_endLocal;
	bool m_hasStart, m_hasEnd, m_callOnMove;
};

class CPlaceConnection : public IEditorAction
{
public:
	CPlaceConnection( CEditorItemConnection *, bool add );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CPlaceConnection" ); }
	bool SubstantialAction() const override { return true; }
	void DeleteDeletedData() override;
private:
	void PlaceConnection();
	void RemoveConnection();
	CEditorItemBase *m_sender, *m_receiver;
	CEditorItemConnection *m_link;
	bool m_add;
};

class CSetSolid : public IEditorAction
{
public:
	CSetSolid( bool, const IntVector3D & );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CSetSolid" ); }
	bool SubstantialAction() const override { return true; }
	void DeleteDeletedData() override {}
private:
	void Apply( bool );
	bool m_solid;
	IntVector3D m_pos;
};

class CSetPortalable : public IEditorAction
{
public:
	CSetPortalable( bool, const IntVector3D &, Orientation_t );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CSetPortalable" ); }
	bool SubstantialAction() const override;
	void DeleteDeletedData() override {}
private:
	void Apply( bool );
	bool m_portalable;
	IntVector3D m_pos;
	Orientation_t m_side;
	bool m_changed;
};

class CSetChamberSize : public IEditorAction
{
public:
	explicit CSetChamberSize( const IntVector3D & );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CSetChamberSize" ); }
	bool SubstantialAction() const override { return true; }
	void DeleteDeletedData() override {}
private:
	IntVector3D m_delta;
};

class CSelectItem : public IEditorAction
{
public:
	CSelectItem( CEditorItemBase *, SelectState_t );
	bool IsSelection() const override { return true; }
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CSelectItem" ); }
	bool SubstantialAction() const override;
	void DeleteDeletedData() override {}
private:
	void Apply( SelectState_t from, SelectState_t to );
	CEditorItemBase *m_item;
	SelectState_t m_before, m_after;
};

class CMoveCarat : public IEditorAction
{
public:
	CMoveCarat( const CaratData_t &, const CaratData_t &, const CaratData_t &, const CaratData_t & );
	bool IsSelection() const override { return true; }
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CMoveCarat" ); }
	bool SubstantialAction() const override;
	void DeleteDeletedData() override {}
private:
	CaratData_t m_oldStart, m_oldCurrent, m_start, m_current;
};

class CMoveCamera : public IEditorAction
{
public:
	CMoveCamera( const QVector3D &, const QVector3D & );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CMoveWorld" ); }
	bool SubstantialAction() const override;
	void DeleteDeletedData() override {}
private:
	QVector3D m_before, m_after;
};

class CSetItemProperty : public IEditorAction
{
public:
	CSetItemProperty( CEditorItemBase *, ItemPropertyType_t, QString );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CSetItemProperty" ); }
	bool SubstantialAction() const override;
	void DeleteDeletedData() override {}
private:
	CEditorItemBase *m_item;
	ItemPropertyType_t m_property;
	QString m_before, m_after;
};

class CTransmuteItem : public IEditorAction
{
public:
	CTransmuteItem( CEditorItemBase *, QString );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CTransmuteItem" ); }
	bool SubstantialAction() const override;
	void DeleteDeletedData() override {}
private:
	CEditorItemBase *m_item;
	QString m_before, m_after;
};

class CSetConfig : public IEditorAction
{
public:
	CSetConfig( CEditorItemBase *, int );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CSetConfig" ); }
	bool SubstantialAction() const override;
	void DeleteDeletedData() override {}
private:
	CEditorItemBase *m_item;
	int m_before, m_after;
};

class CMoveAntLine : public IEditorAction
{
public:
	CMoveAntLine( CEditorItemConnectionAntLine *, const IntVector3D & );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CMoveConnection" ); }
	bool SubstantialAction() const override { return true; }
	void DeleteDeletedData() override {}
private:
	CEditorItemConnectionAntLine *m_line;
	IntVector3D m_offset;
};

class CSetConnectionVisibility : public IEditorAction
{
public:
	CSetConnectionVisibility( CEditorItemBase *, ConnectionVisibility_t );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CSetConnectionVisibility" ); }
	bool SubstantialAction() const override;
	void DeleteDeletedData() override {}
private:
	void Apply( ConnectionVisibility_t );
	CEditorItemBase *m_item;
	ConnectionVisibility_t m_before, m_after;
};

class CAdjustCatapultHeight : public IEditorAction
{
public:
	CAdjustCatapultHeight( CItemCatapult *, float, float );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CAdjustCatapultHeight" ); }
	bool SubstantialAction() const override;
	void DeleteDeletedData() override {}
private:
	CItemCatapult *m_plate;
	float m_before, m_after;
};

class CToggleUIItem : public IEditorAction
{
public:
	explicit CToggleUIItem( void (*callback)( CEditorUIPanel * ) );
	void Do() override;
	void Undo() override;
	QString GetName() override { return QString( "CToggleUIItem" ); }
	bool SubstantialAction() const override { return true; }
	void DeleteDeletedData() override {}
private:
	void (*m_callback)( CEditorUIPanel * );
};

static_assert( sizeof( IEditorAction ) == 12 && sizeof( CActionFactory ) == 144, "Win32 undo manager layout" );
static_assert( sizeof( CBatchActions ) == 40, "Win32 CBatchActions layout" );
static_assert( sizeof( CAddObject ) == 60, "Win32 CAddObject layout" );
static_assert( sizeof( CMoveObject ) == 92, "Win32 CMoveObject layout" );
static_assert( sizeof( CPlaceConnection ) == 28, "Win32 CPlaceConnection layout" );
static_assert( sizeof( CSetSolid ) == 28, "Win32 CSetSolid layout" );
static_assert( sizeof( CSetPortalable ) == 36, "Win32 CSetPortalable layout" );
static_assert( sizeof( CSetChamberSize ) == 24, "Win32 CSetChamberSize layout" );
static_assert( sizeof( CSelectItem ) == 24, "Win32 CSelectItem layout" );
static_assert( sizeof( CMoveCarat ) == 76, "Win32 CMoveCarat layout" );
static_assert( sizeof( CMoveCamera ) == 36, "Win32 CMoveCamera layout" );
static_assert( sizeof( CSetItemProperty ) == 52, "Win32 CSetItemProperty layout" );
static_assert( sizeof( CTransmuteItem ) == 48, "Win32 CTransmuteItem layout" );
static_assert( sizeof( CSetConfig ) == 24, "Win32 CSetConfig layout" );
static_assert( sizeof( CMoveAntLine ) == 28, "Win32 CMoveAntLine layout" );
static_assert( sizeof( CSetConnectionVisibility ) == 24, "Win32 CSetConnectionVisibility layout" );
static_assert( sizeof( CAdjustCatapultHeight ) == 24, "Win32 CAdjustCatapultHeight layout" );
static_assert( sizeof( CToggleUIItem ) == 16, "Win32 CToggleUIItem layout" );
