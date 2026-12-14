#include "editoractions.h"

void PrintTab( int depth, const QString &text );

CActionFactory *CActionFactory::m_pActionFactory = nullptr;
CActionFactory::CActionFactory() : m_window( nullptr ), m_limit( 1000 ),
	m_bIgnoreNewActions( false ), m_bMarkUndoAtFrameEnd( false ) {}

CActionFactory::~CActionFactory()
{
	ClearData();
	if ( m_pActionFactory == this ) m_pActionFactory = nullptr;
}

CActionFactory *CActionFactory::Get()
{
	if ( !m_pActionFactory ) m_pActionFactory = new CActionFactory;
	return m_pActionFactory;
}

void CActionFactory::ClearStack( Stack &stack )
{
	while ( stack.Count() )
	{
		auto *action = stack[stack.Tail()];
		stack.Remove( stack.Tail() );
		action->DeleteDeletedData();
		delete action;
	}
}

void CActionFactory::CleanUpTempActions()
{
	ClearStack( m_tempUndo );
	ClearStack( m_tempRedo );
}

void CActionFactory::ClearData()
{
	ClearStack( m_undo );
	ClearStack( m_redo );
	CleanUpTempActions();
	m_pending.PurgeAndDeleteElements();
}

void CActionFactory::BeginBatch( ActionType_t type )
{
	m_pending.AddToTail( new CBatchActions( type ) );
}

void CActionFactory::EndBatch( bool clearRedo )
{
	if ( !m_pending.Count() ) return;
	auto *batch = m_pending.Tail();
	m_pending.RemoveMultipleFromTail( 1 );
	if ( m_pending.Count() ) m_pending.Tail()->AddAction( batch );
	else if ( batch->Count() ) CommitAction( batch, clearRedo );
	else delete batch;
}

void CActionFactory::MarkUndoPointNow()
{
	while ( m_pending.Count() ) EndBatch( true );
	BeginBatch( DEFAULT_BATCH );
}

void CActionFactory::FrameUpdate()
{
	if ( !m_bMarkUndoAtFrameEnd ) return;
	m_bMarkUndoAtFrameEnd = false;
	MarkUndoPointNow();
}

void CActionFactory::AddAction( IEditorAction *action )
{
	if ( !action ) return;
	if ( action->SubstantialAction() )
	{
		// Nested changes triggered by replay still take effect, but cannot
		// record a second copy of themselves in the history.
		action->Do();
		if ( !m_bIgnoreNewActions )
		{
			if ( !m_pending.Count() ) BeginBatch( DEFAULT_BATCH );
			m_pending.Tail()->AddAction( action );
			return;
		}
	}
	delete action;
}

void CActionFactory::SetUndoStackSize( int size )
{
	// Trim only populated entries. The linked list uses 16-bit indices.
	m_limit = size < 1 ? 1 : ( size > 65534 ? 65534 : size );
	while ( m_undo.Count() > m_limit )
	{
		delete m_undo[m_undo.Head()];
		m_undo.Remove( m_undo.Head() );
	}
}

void CActionFactory::AddUndoAction( IEditorAction *action )
{
	if ( m_undo.Count() >= m_limit )
	{
		delete m_undo[m_undo.Head()];
		m_undo.Remove( m_undo.Head() );
	}
	m_undo.AddToTail( action );
}

void CActionFactory::CommitAction( IEditorAction *action, bool clearRedo )
{
	// Selection changes stay provisional until the next chamber edit.
	if ( action->IsSelection() )
	{
		m_tempUndo.AddToTail( action );
		return;
	}
	while ( m_tempUndo.Count() )
	{
		AddUndoAction( m_tempUndo[m_tempUndo.Head()] );
		m_tempUndo.Remove( m_tempUndo.Head() );
	}
	AddUndoAction( action );
	g_TestChamber.MarkAllDirty();
	if ( clearRedo ) ClearStack( m_redo );
}

void CActionFactory::Replay( Stack &from, Stack &to, bool forward )
{
	if ( !from.Count() ) return;
	m_bIgnoreNewActions = true;
	auto *action = from[from.Tail()];
	from.Remove( from.Tail() );
	if ( forward ) action->Do(); else action->Undo();
	if ( &to == &m_undo ) AddUndoAction( action );
	else to.AddToTail( action );
	if ( !action->IsSelection() ) g_TestChamber.MarkAllDirty();
	if ( !g_ItemManager.m_bDisableItemsNeedUpdating ) g_ItemManager.m_bItemsNeedUpdating = true;
	m_bIgnoreNewActions = false;
}

void CActionFactory::UndoActions()
{
	if ( m_tempUndo.Count() ) Replay( m_tempUndo, m_tempRedo, false );
	else Replay( m_undo, m_redo, false );
}

void CActionFactory::RedoActions()
{
	if ( m_redo.Count() )
	{
		CleanUpTempActions();
		Replay( m_redo, m_undo, true );
	}
	else Replay( m_tempRedo, m_tempUndo, true );
}

bool CActionFactory::AbortPending()
{
	m_bIgnoreNewActions = true;
	bool changed = false;
	while ( m_pending.Count() )
	{
		auto *batch = m_pending.Tail();
		m_pending.RemoveMultipleFromTail( 1 );
		changed |= batch->SubstantialAction();
		batch->Undo();
		delete batch;
	}
	m_bIgnoreNewActions = false;
	return changed;
}

void CActionFactory::Undo_Extrusion()
{
	if ( !m_pending.Count() ) return;
	m_bIgnoreNewActions = true;
	auto *batch = m_pending.Tail();
	for ( int i = batch->Count() - 1; i >= 0; --i )
	{
		auto *action = batch->GetActionAtIndex( i );
		bool extrusion = action->GetType() == EXTRUSION_BATCH;
		action->Undo();
		batch->RemoveActionAtIndex( i );
		if ( extrusion ) break;
	}
	m_bIgnoreNewActions = false;
}

void PrintAction( IEditorAction *action, int depth )
{
	PrintTab( depth, action->GetName() );
	if ( auto *batch = dynamic_cast<CBatchActions *>( action ) )
	{
		PrintTab( depth, QString( "{" ) );
		for ( int i = 0; i < batch->Count(); ++i )
			PrintAction( batch->GetActionAtIndex( i ), depth + 1 );
		PrintTab( depth, QString( "}" ) );
	}
}

void CActionFactory::DebugPrintStack()
{
	for ( int i = 0; i < m_pending.Count(); ++i ) PrintAction( m_pending[i], i );
}
