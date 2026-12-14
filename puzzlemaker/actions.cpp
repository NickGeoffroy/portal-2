#include "editoractions.h"
#include "editoritemconnectionantline.h"
#include "itemcatapulttarget.h"
#include <math.h>

CQP2EditorMainWindow *GetMainWindow();

static bool Moved( const QVector3D &a, const QVector3D &b )
{
	for ( int i = 0; i < 3; ++i )
		if ( fabsf( a.v[i] - b.v[i] ) > 0.01f ) return true;
	return false;
}

CBatchActions::CBatchActions( ActionType_t type ) : m_selection( true ), m_type( type ) {}
CBatchActions::~CBatchActions()
{
	while ( Count() ) RemoveActionAtIndex( Count() - 1 );
}

void CBatchActions::AddAction( IEditorAction *action )
{
	m_selection &= action->IsSelection();
	action->SetBatch( this, m_actions.AddToTail( action ) );
}

IEditorAction *CBatchActions::GetActionAtIndex( int index )
{
	return m_actions.IsValidIndex( index ) ? m_actions[index] : nullptr;
}

void CBatchActions::RemoveActionAtIndex( int index )
{
	if ( !m_actions.IsValidIndex( index ) ) return;
	delete m_actions[index];
	m_actions.Remove( index );
	for ( int i = index; i < Count(); ++i ) m_actions[i]->SetBatch( this, i );
}

void CBatchActions::Do()
{
	for ( int i = 0, count = Count(); i < count; ++i ) m_actions[i]->Do();
}

void CBatchActions::Undo()
{
	for ( int i = Count() - 1; i >= 0; --i ) m_actions[i]->Undo();
}

QString CBatchActions::GetName()
{
	return QString( m_type == EXTRUSION_BATCH ? "EXTRUSION_BATCH" : "DEFAULT_BATCH" );
}

bool CBatchActions::SubstantialAction() const { return Count() != 0; }

CAddObject::CAddObject( bool add, const QString &type, const IntVector3D &pos, const IntVector3D &angles ) :
	m_type( type ), m_pos( pos ), m_angles( angles ), m_item( nullptr ), m_add( add ) {}

CAddObject::CAddObject( bool add, CEditorItemBase *item ) : m_item( item ), m_add( add )
{
	if ( item )
	{
		m_type = item->m_pItemData->m_strType;
		m_pos = item->GetVoxelPos();
		m_angles = item->GetAngles();
	}
}

void CAddObject::AddObject()
{
	if ( m_item ) g_ItemManager.MarkItemNotDeleted( m_item );
	else if ( m_pos == IntVector3D( -1, -1, -1 ) )
	{
		const auto &size = g_TestChamber.m_ivChamberSize;
		m_item = g_ItemManager.CreateItem( m_type, IntVector3D( size.x()/2, size.y()/2, size.z()/2 ), m_angles );
	}
	else if ( g_TestChamber.IsPositionInBound( m_pos ) )
		m_item = g_ItemManager.CreateItem( m_type, m_pos, m_angles );
}

void CAddObject::RemoveObject()
{
	if ( m_item ) g_ItemManager.MarkItemDeleted( m_item );
}

void CAddObject::Do()
{
	if ( m_add ) AddObject(); else RemoveObject();
	g_TestChamber.AntLineNeedsUpdate();
}

void CAddObject::Undo()
{
	if ( m_add ) RemoveObject(); else AddObject();
	g_TestChamber.AntLineNeedsUpdate();
}

bool CAddObject::SubstantialAction() const { return m_add || ( m_item && !m_item->IsMarkedAsDeleted() ); }

void CAddObject::DeleteDeletedData()
{
	if ( m_item && m_item->IsMarkedAsDeleted() )
	{
		g_ItemManager.DeleteItem( m_item, true );
		m_item = nullptr;
	}
}

CMoveObject::CMoveObject( CEditorItemBase *item, bool callOnMove ) :
	m_item( item ), m_startLocal{}, m_endLocal{}, m_hasStart( false ), m_hasEnd( false ), m_callOnMove( callOnMove )
{
	SetStartData();
}

void CMoveObject::SetStartData()
{
	if ( !m_item ) return;
	m_startPos = m_item->GetVoxelPos();
	m_startLocal = m_item->GetLocalPos();
	m_startAngles = m_item->GetAngles();
	m_hasStart = true;
}

bool CMoveObject::SetEndData()
{
	return m_item && SetEndData( m_item->GetVoxelPos(), m_item->GetLocalPos(), m_item->GetAngles() );
}

bool CMoveObject::SetEndData( const IntVector3D &pos, const QVector3D &local, const IntVector3D &angles )
{
	if ( !m_item ) return false;
	m_endPos = pos;
	m_endLocal = local;
	m_endAngles = angles;
	m_hasEnd = true;
	if ( SubstantialAction() ) return true;
	// A drag may already belong to a batch when the cursor returns to the
	// original position. Removing it destroys this action.
	if ( m_batch ) m_batch->RemoveActionAtIndex( m_index );
	return false;
}

bool CMoveObject::SubstantialAction() const
{
	return m_startAngles != m_endAngles || m_startPos != m_endPos || Moved( m_startLocal, m_endLocal );
}

void CMoveObject::Apply( bool forward )
{
	if ( !m_item ) return;
	const auto &pos = forward ? m_endPos : m_startPos;
	const auto &local = forward ? m_endLocal : m_startLocal;
	const auto &angles = forward ? m_endAngles : m_startAngles;
	m_item->SetPos( pos, local );
	m_item->SetAngles( angles );
	if ( m_callOnMove )
		m_item->OnMoved( forward ? m_startPos : m_endPos, forward ? m_startLocal : m_endLocal,
			forward ? m_startAngles : m_endAngles, pos, local, angles );
	g_TestChamber.AntLineNeedsUpdate();
}

void CMoveObject::Do() { Apply( true ); }
void CMoveObject::Undo() { Apply( false ); }
QString CMoveObject::GetName()
{
	QString name( "CMoveObject: " );
	if ( m_item && m_item->m_pItemData ) name += m_item->m_pItemData->m_strType;
	return name;
}

CPlaceConnection::CPlaceConnection( CEditorItemConnection *link, bool add ) :
	m_sender( link->GetSender() ), m_receiver( link->GetReceiver() ), m_link( link ), m_add( add ) {}

void CPlaceConnection::PlaceConnection()
{
	if ( m_sender && m_receiver && m_link ) g_ItemManager.MarkConnectionNotDeleted( m_link );
}

void CPlaceConnection::RemoveConnection()
{
	if ( m_link ) g_ItemManager.MarkConnectionDeleted( m_link );
}

void CPlaceConnection::Do() { if ( m_add ) PlaceConnection(); else RemoveConnection(); }
void CPlaceConnection::Undo() { if ( m_add ) RemoveConnection(); else PlaceConnection(); }

void CPlaceConnection::DeleteDeletedData()
{
	if ( m_link && m_link->IsMarkedAsDeleted() )
	{
		g_ItemManager.DeleteConnection( m_link );
		m_link = nullptr;
	}
}

CSetSolid::CSetSolid( bool solid, const IntVector3D &pos ) : m_solid( solid ), m_pos( pos ) {}
void CSetSolid::Apply( bool value )
{
	g_TestChamber.SetSolid( m_pos, value );
	g_ItemManager.m_bWorldChanged = true;
}
void CSetSolid::Do() { Apply( m_solid ); }
void CSetSolid::Undo() { Apply( !m_solid ); }

CSetPortalable::CSetPortalable( bool value, const IntVector3D &pos, Orientation_t side ) :
	m_portalable( value ), m_pos( pos ), m_side( side ), m_changed( g_TestChamber.IsPortalableSide( pos, side ) != value ) {}
void CSetPortalable::Apply( bool value )
{
	g_TestChamber.SetPortalable( m_pos, m_side, value );
	if ( auto *item = g_ItemManager.GetFirstItemAt( m_pos, IntVector3D() ) ) item->OnPortalabilityChanged();
}
void CSetPortalable::Do() { Apply( m_portalable ); }
void CSetPortalable::Undo() { Apply( !m_portalable ); }
bool CSetPortalable::SubstantialAction() const { return m_changed; }

CSetChamberSize::CSetChamberSize( const IntVector3D &size ) : m_delta( size - g_TestChamber.m_ivChamberSize ) {}
void CSetChamberSize::Do() { g_TestChamber.SetChamberSize( g_TestChamber.m_ivChamberSize + m_delta ); }
void CSetChamberSize::Undo() { g_TestChamber.SetChamberSize( g_TestChamber.m_ivChamberSize - m_delta ); }

CSelectItem::CSelectItem( CEditorItemBase *item, SelectState_t state ) :
	m_item( item ), m_before( item ? item->GetSelectState() : SELECT_STATE_UNSELECTED ), m_after( state ) {}
void CSelectItem::Apply( SelectState_t from, SelectState_t to )
{
	if ( !m_item ) return;
	m_item->SetSelectState( to );
	if ( to == SELECT_STATE_SOLE_SELECTION ) g_ItemManager.m_pSelectedItem = m_item;
	else if ( from == SELECT_STATE_SOLE_SELECTION ) g_ItemManager.m_pSelectedItem = nullptr;
}
void CSelectItem::Do() { Apply( m_before, m_after ); }
void CSelectItem::Undo() { Apply( m_after, m_before ); }
bool CSelectItem::SubstantialAction() const { return m_item && m_before != m_after; }

CMoveCarat::CMoveCarat( const CaratData_t &oldStart, const CaratData_t &oldCurrent,
	const CaratData_t &start, const CaratData_t &current ) :
	m_oldStart( oldStart ), m_oldCurrent( oldCurrent ), m_start( start ), m_current( current ) {}
void CMoveCarat::Do()
{
	g_TestChamber.m_carat.SetStartCarat( m_start );
	g_TestChamber.m_carat.SetCurrentCarat( m_current );
}
void CMoveCarat::Undo()
{
	g_TestChamber.m_carat.SetStartCarat( m_oldStart );
	g_TestChamber.m_carat.SetCurrentCarat( m_oldCurrent );
}
bool CMoveCarat::SubstantialAction() const
{
	return m_oldStart.m_ivVoxelPos != m_start.m_ivVoxelPos || m_oldStart.m_planeSide != m_start.m_planeSide ||
		m_oldCurrent.m_ivVoxelPos != m_current.m_ivVoxelPos || m_oldCurrent.m_planeSide != m_current.m_planeSide;
}

CMoveCamera::CMoveCamera( const QVector3D &before, const QVector3D &after ) : m_before( before ), m_after( after ) {}
void CMoveCamera::Do() { GetMainWindow()->m_pViewport->m_camera.MovePivot( m_after ); }
void CMoveCamera::Undo() { GetMainWindow()->m_pViewport->m_camera.MovePivot( m_before ); }
bool CMoveCamera::SubstantialAction() const { return Moved( m_before, m_after ); }

CSetItemProperty::CSetItemProperty( CEditorItemBase *item, ItemPropertyType_t property, QString value ) :
	m_item( item ), m_property( property ), m_before( item->GetPropertyValue( property ) ), m_after( value ) {}
void CSetItemProperty::Do() { m_item->SetPropertyValue( m_property, m_after, true ); }
void CSetItemProperty::Undo() { m_item->SetPropertyValue( m_property, m_before, true ); }
bool CSetItemProperty::SubstantialAction() const { return !( m_before == m_after ); }

CTransmuteItem::CTransmuteItem( CEditorItemBase *item, QString type ) :
	m_item( item ), m_before( item->m_pItemData->m_strType ), m_after( type ) {}
void CTransmuteItem::Do() { g_ItemManager.Transmute( m_item, m_after ); }
void CTransmuteItem::Undo() { g_ItemManager.Transmute( m_item, m_before ); }
bool CTransmuteItem::SubstantialAction() const { return !( m_before == m_after ); }

CSetConfig::CSetConfig( CEditorItemBase *item, int config ) : m_item( item ), m_before( item->m_nConfig ), m_after( config ) {}
void CSetConfig::Do() { m_item->SetConfigAction( m_after ); }
void CSetConfig::Undo() { m_item->SetConfigAction( m_before ); }
bool CSetConfig::SubstantialAction() const { return m_before != m_after; }

CMoveAntLine::CMoveAntLine( CEditorItemConnectionAntLine *line, const IntVector3D &offset ) :
	m_line( line ), m_offset( offset ) {}
void CMoveAntLine::Do() { m_line->OnWorldMoved( m_offset ); }
void CMoveAntLine::Undo() { m_line->OnWorldMoved( -m_offset ); }

CSetConnectionVisibility::CSetConnectionVisibility( CEditorItemBase *item, ConnectionVisibility_t value ) :
	m_item( item ), m_before( item->GetConnectionVisibility() ), m_after( value ) {}
void CSetConnectionVisibility::Apply( ConnectionVisibility_t value )
{
	m_item->SetConnectionVisibility( value );
	g_TestChamber.AntLineNeedsUpdate();
}
void CSetConnectionVisibility::Do() { Apply( m_after ); }
void CSetConnectionVisibility::Undo() { Apply( m_before ); }
bool CSetConnectionVisibility::SubstantialAction() const { return m_before != m_after; }

CAdjustCatapultHeight::CAdjustCatapultHeight( CItemCatapult *plate, float before, float after ) :
	m_plate( plate ), m_before( before ), m_after( after ) {}
void CAdjustCatapultHeight::Do() { m_plate->AdjustCatapultWithHeight( &m_after ); }
void CAdjustCatapultHeight::Undo() { m_plate->AdjustCatapultWithHeight( &m_before ); }
bool CAdjustCatapultHeight::SubstantialAction() const { return fabsf( m_before - m_after ) > 0.01f; }

CToggleUIItem::CToggleUIItem( void (*callback)( CEditorUIPanel * ) ) : m_callback( callback ) {}
void CToggleUIItem::Do() { if ( m_callback ) m_callback( nullptr ); }
void CToggleUIItem::Undo() { Do(); }
