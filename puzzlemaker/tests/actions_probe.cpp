#include "../editoractions.h"
#include "../editoritemconnectionantline.h"
#include "../itemcatapulttarget.h"
#include "item_base_probe.h"

// Link the actual action objects and history manager, replacing their editor
// dependencies with observable sinks shared by both comparison executables.
CCarat::CCarat() : m_start{}, m_current{} {}
void CCarat::SetStartCarat( const CaratData_t &v ) { m_start = v; }
void CCarat::SetCurrentCarat( const CaratData_t &v ) { m_current = v; }
const CaratData_t &CCarat::GetStartCarat() { return m_start; }
const CaratData_t &CCarat::GetCurrentCarat() { return m_current; }

#include "chamber_fixture.h"
CEditorItemFactory g_ItemManager;
// This headless probe supplies its own window without linking the editor UI.
void CQP2EditorMainWindow::closeEvent( QEvent * ) {}
static CQP2EditorMainWindow window;
#include "viewport_fixture.h"
static CQP2EditorViewport viewport;
static CEditorItemBase item;
static QString property( "6" );
static bool deleted, portalable;
static ConnectionVisibility_t visibility;

void PrintTab( int depth, const QString &name ) { printf( "stack %d %s\n", depth, name.Get() ); }
CQP2EditorMainWindow *GetMainWindow() { return &window; }
void Camera_t::MovePivot( const QVector3D &v )
{
	printf( "pivot %d %.3f %.3f %.3f\n", this == &viewport.m_camera, v.v[0], v.v[1], v.v[2] );
}
void CVoxelTestChamber::MarkAllDirty() { puts( "dirty" ); }
void CVoxelTestChamber::AntLineNeedsUpdate() { puts( "lines" ); }
void CVoxelTestChamber::SetSolid( const IntVector3D &p, bool value ) { printf( "solid %d %d\n", p.x(), value ); }
void CVoxelTestChamber::SetPortalable( const IntVector3D &p, Orientation_t side, bool value )
{
	printf( "portal %d %d %d\n", p.y(), side, value );
	portalable = value;
}
bool CVoxelTestChamber::IsPortalableSide( const IntVector3D &, Orientation_t ) { return portalable; }
void CVoxelTestChamber::SetChamberSize( const IntVector3D &p )
{
	printf( "resize %d %d %d\n", p.x(), p.y(), p.z() );
	m_ivChamberSize = p;
}
bool CVoxelTestChamber::IsPositionInBound( const IntVector3D &p ) { return p.x() >= 0 && p.x() < 12; }
CEditorItemBase *CEditorItemFactory::GetFirstItemAt( const IntVector3D &, const IntVector3D & ) const { return &item; }
CEditorItemBase *CEditorItemFactory::CreateItem( const QString &type, const IntVector3D &p, const IntVector3D &ang )
{
	printf( "create %s %d %d %d %d\n", type.Get(), p.x(), p.y(), p.z(), ang.y() );
	deleted = false;
	return &item;
}
void CEditorItemFactory::MarkItemDeleted( CEditorItemBase * ) { deleted = true; puts( "remove" ); }
void CEditorItemFactory::MarkItemNotDeleted( CEditorItemBase * ) { deleted = false; puts( "restore" ); }
bool CEditorItemFactory::DeleteItem( CEditorItemBase *, bool force ) { printf( "destroy %d\n", force ); return true; }
void CEditorItemFactory::DeleteConnection( CEditorItemConnection * ) { puts( "destroy link" ); }
bool CEditorItemFactory::MarkConnectionDeleted( CEditorItemConnection *c )
{
	c->MarkAsDeleted( true ); puts( "unlink" ); return true;
}
bool CEditorItemFactory::MarkConnectionNotDeleted( CEditorItemConnection *c )
{
	c->MarkAsDeleted( false ); puts( "link" ); return true;
}
void CEditorItemFactory::Transmute( CEditorItemBase *, const QString &value ) { printf( "type %s\n", value.Get() ); }

unsigned CEditorItemBase::GetID() const { return m_ID; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
const QVector3D &CEditorItemBase::GetLocalPos() const { return m_vecLocalPos; }
bool CEditorItemBase::IsMarkedAsDeleted() const { return deleted; }
void CEditorItemBase::SetPos( const IntVector3D &pos, const QVector3D &local )
{
	m_ivVoxelPos = pos;
	m_vecLocalPos = local;
	printf( "pos %d %d %d %.3f\n", pos.x(), pos.y(), pos.z(), local.v[0] );
}
void CEditorItemBase::SetAngles( const IntVector3D &v ) { m_ivAng = v; printf( "angle %d\n", v.y() ); }
SelectState_t CEditorItemBase::GetSelectState() const { return m_selectState; }
void CEditorItemBase::SetSelectState( SelectState_t state ) { m_selectState = state; printf( "select %d\n", state ); }
void CEditorItemBase::SetConfigAction( int value ) { m_nConfig = value; printf( "config %d\n", value ); }
ConnectionVisibility_t CEditorItemBase::GetConnectionVisibility() const { return visibility; }
void CEditorItemBase::SetConnectionVisibility( ConnectionVisibility_t v ) { visibility = v; printf( "visibility %d\n", v ); }
QString CEditorItemBase::GetPropertyValue( ItemPropertyType_t ) const { return property; }
void CEditorItemBase::SetPropertyValue( ItemPropertyType_t type, const QString &value, bool notify )
{
	property = value;
	printf( "set %d %s %d\n", type, value.Get(), notify );
}

CEditorItemConnectionAntLine::CEditorItemConnectionAntLine() = default;
CEditorItemConnectionAntLine::~CEditorItemConnectionAntLine() = default;
void CEditorItemConnectionAntLine::OnUpdate() { abort(); }
bool CEditorItemConnectionAntLine::ShouldFrameUpdate() const { abort(); return {}; }
void CEditorItemConnectionAntLine::FrameUpdate() { abort(); }
void CEditorItemConnectionAntLine::Render() { abort(); }
void CEditorItemConnectionAntLine::Export( ExportLimitData_t &, QString * ) { abort(); }
void CEditorItemConnectionAntLine::OnWorldMoved( const IntVector3D &v ) { printf( "offset %d %d %d\n", v.x(), v.y(), v.z() ); }
CItemCatapult::CItemCatapult() = default;
CItemCatapult::~CItemCatapult() = default;
void CItemCatapult::AdjustCatapultWithHeight( float *h ) { printf( "height %.3f\n", *h ); }
void CItemCatapult::CopyItemData( const CEditorItemBase * ) { abort(); }
bool CItemCatapult::IsFullyFormed() const { abort(); return {}; }
CEditorItemBase *CItemCatapult::GetPartner() { abort(); return {}; }
void CItemCatapult::AddOutput( CEditorItemConnection * ) { abort(); }
void CItemCatapult::Validate() { abort(); }
void CItemCatapult::OnDeleted() { abort(); }
void CItemCatapult::OnMoveStart() { abort(); }
void CItemCatapult::OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &, const IntVector3D &, const QVector3D &, const IntVector3D & ) { abort(); }
void CItemCatapult::OnMoveEnd() { abort(); }
void CItemCatapult::OnUpdate() { abort(); }
void CItemCatapult::OnWorldChanged() { abort(); }
void CItemCatapult::OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) { abort(); }
void CItemCatapult::SaveExtraData( CKeyValues * ) const { abort(); }
void CItemCatapult::LoadExtraData( CKeyValues * ) { abort(); }
void CItemCatapult::RenderTranslucent() { abort(); }
void CItemCatapult::RenderGhost() { abort(); }
void CItemCatapult::Export( ExportLimitData_t &, QString * ) { abort(); }

static void Toggle( CEditorUIPanel *p ) { printf( "toggle %d\n", p == nullptr ); }

static void State()
{
	printf( "state %s %d %d %d %d %d %d %d\n", property.Get(), item.m_nConfig, item.m_selectState,
		g_ItemManager.m_pSelectedItem == &item, g_ItemManager.m_bItemsNeedUpdating, g_ItemManager.m_bWorldChanged,
		g_TestChamber.m_carat.GetStartCarat().m_planeSide, g_TestChamber.m_carat.GetCurrentCarat().m_planeSide );
	g_ItemManager.m_bItemsNeedUpdating = false;
	g_ItemManager.m_bWorldChanged = false;
}

static void Exercise( IEditorAction *a )
{
	printf( "action %s %d %d %d\n", a->GetName().Get(), a->GetType(), a->IsSelection(), a->SubstantialAction() );
	if ( a->SubstantialAction() )
	{
		a->Do(); State();
		a->Undo(); State();
	}
	a->DeleteDeletedData();
	delete a;
}

static int TestLimit()
{
	CActionFactory f;
	f.Undo_Extrusion();
	f.SetUndoStackSize( 2 );
	for ( int i = 1; i <= 4; ++i )
	{
		f.AddAction( new CSetConfig( &item, i ) );
		f.MarkUndoPointNow();
	}
	for ( int i = 0; i < 4; ++i ) f.UndoActions();
	if ( item.m_nConfig != 2 ) return 1;
	f.RedoActions();
	f.RedoActions();
	f.SetUndoStackSize( 0 );
	f.UndoActions();
	f.UndoActions();
	return item.m_nConfig != 3;
}

int main( int argc, char **argv )
{
	if ( argc == 2 && !strcmp( argv[1], "-limits" ) ) return TestLimit();
	window.m_pViewport = &viewport;
	CEditorItemFactory::ItemData data{};
	data.m_strType = QString( "timer" );
	item.m_pItemData = &data;
	IntVector3D pos( 1, 2, 3 ), ang( 0, 90, 0 );
	g_TestChamber.m_ivChamberSize = IntVector3D( 11, 12, 13 );
	CaratData_t a = { pos, 1 }, b = { ang, 2 }, c = { pos, 3 };
	CEditorItemConnectionAntLine link;
	link.SetSender( &item );
	link.SetReceiver( &item );
	CItemCatapult plate;
	Exercise( new CAddObject( true, data.m_strType, IntVector3D( -1, -1, -1 ), ang ) );
	Exercise( new CAddObject( true, data.m_strType, pos, ang ) );
	Exercise( new CAddObject( true, data.m_strType, IntVector3D( 99, 2, 3 ), ang ) );
	Exercise( new CAddObject( false, &item ) );
	deleted = false;
	Exercise( new CAddObject( false, &item ) );
	Exercise( new CPlaceConnection( &link, true ) );
	Exercise( new CPlaceConnection( &link, false ) );
	Exercise( new CSelectItem( &item, SELECT_STATE_SOLE_SELECTION ) );
	Exercise( new CSelectItem( nullptr, SELECT_STATE_HOVER ) );
	Exercise( new CMoveCarat( a, b, a, b ) );
	Exercise( new CMoveCarat( a, b, c, a ) );
	Exercise( new CSetSolid( true, pos ) );
	Exercise( new CSetPortalable( false, pos, ORIENTATION_X_NEG ) );
	Exercise( new CSetPortalable( true, pos, ORIENTATION_Z_NEG ) );
	Exercise( new CSetChamberSize( pos ) );
	Exercise( new CSetItemProperty( &item, ITEM_PROPERTY_TIMER_DELAY, QString( "7" ) ) );
	Exercise( new CTransmuteItem( &item, QString( "relay" ) ) );
	Exercise( new CSetConfig( &item, 9 ) );
	Exercise( new CMoveAntLine( &link, pos ) );
	Exercise( new CSetConnectionVisibility( &item, CONNECTION_VISIBILITY_NONE ) );
	Exercise( new CToggleUIItem( Toggle ) );
	Exercise( new CToggleUIItem( nullptr ) );
	const float distances[] = { 0.0f, 0.009f, 0.01f, -0.011f, 2.0f };
	for ( float f : distances )
	{
		QVector3D local = { f, 0, 0 };
		Exercise( new CAdjustCatapultHeight( &plate, 0, f ) );
		Exercise( new CMoveCamera( QVector3D{}, local ) );
		auto *move = new CMoveObject( &item, true );
		printf( "end %d\n", move->SetEndData( IntVector3D(), local, IntVector3D() ) );
		Exercise( move );
	}
	auto *move = new CMoveObject( &item, false );
	move->SetStartData();
	move->SetEndData( pos, QVector3D{}, ang );
	Exercise( move );
	CBatchActions batch( DEFAULT_BATCH );
	auto *drag = new CMoveObject( &item, true );
	batch.AddAction( drag );
	bool kept = drag->SetEndData();
	printf( "cancel %d %d %d\n", kept, batch.Count(), batch.GetActionAtIndex( 0 ) == nullptr );

	auto *h = CActionFactory::Get();
	h->ClearData();
	h->UndoActions();
	h->RedoActions();
	h->AddAction( nullptr );
	h->AddAction( new CSetConfig( &item, 0 ) );
	h->AddAction( new CSelectItem( &item, SELECT_STATE_SOLE_SELECTION ) );
	h->m_bMarkUndoAtFrameEnd = true;
	h->FrameUpdate();
	h->FrameUpdate();
	h->UndoActions(); State();
	h->RedoActions(); State();
	h->AddAction( new CSetConfig( &item, 4 ) );
	h->AddAction( new CSetConfig( &item, 5 ) );
	h->AddAction( new CSetItemProperty( &item, ITEM_PROPERTY_TIMER_DELAY, QString( "8" ) ) );
	h->DebugPrintStack();
	h->MarkUndoPointNow();
	h->UndoActions(); State();
	h->AddAction( new CSelectItem( &item, SELECT_STATE_ONE_OF_MANY ) );
	h->MarkUndoPointNow();
	h->UndoActions(); State();
	h->RedoActions(); State();
	h->RedoActions(); State();
	h->UndoActions();
	h->AddAction( new CSetConfig( &item, 7 ) );
	h->MarkUndoPointNow();
	h->RedoActions(); State();
	g_ItemManager.m_bDisableItemsNeedUpdating = true;
	h->UndoActions(); State();
	h->UndoActions(); State();
	h->RedoActions(); State();
	h->RedoActions(); State();
	h->m_bIgnoreNewActions = true;
	h->AddAction( new CToggleUIItem( Toggle ) );
	h->m_bIgnoreNewActions = false;
	h->AddAction( new CSetConfig( &item, 8 ) );
	auto *extrusion = new CBatchActions( EXTRUSION_BATCH );
	extrusion->AddAction( new CSetSolid( true, pos ) );
	h->AddAction( extrusion );
	h->AddAction( new CSetConfig( &item, 10 ) );
	h->DebugPrintStack();
	h->Undo_Extrusion(); State();
	printf( "abort %d\n", h->AbortPending() );
	printf( "empty %d\n", h->AbortPending() );
	State();
	h->ClearData();
	return 0;
}
