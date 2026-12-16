#include "../editoractions.h"
#include "../editoritemconnectionantline.h"
#include "../itemcatapulttarget.h"
#include "item_base_probe.h"
#include "viewport_fixture.h"
#include "chamber_fixture.h"

static int checks, failures, selected, disconnects, submitted;
static bool embedded, deleted, removable, haveItem;
static CQP2EditorViewport viewport;
static CEditorItemBase item;
CEditorItemFactory g_ItemManager;
static CUtlVector<IEditorAction *> history;

static void Check( bool ok, int line )
{
	++checks;
	if ( !ok && ++failures <= 8 ) printf( "Chamber edit mismatch at line %d\n", line );
}
#define CHECK( value ) Check( ( value ), __LINE__ )

// Run the actual action objects synchronously and keep a reversible history.
CActionFactory::CActionFactory() = default;
CActionFactory::~CActionFactory() = default;
CActionFactory *CActionFactory::Get() { static CActionFactory factory; return &factory; }
void CActionFactory::AddAction( IEditorAction *action )
{
	++submitted;
	if ( !action->SubstantialAction() ) { delete action; return; }
	action->Do();
	history.AddToTail( action );
}
static void Rewind()
{
	while ( history.Count() )
	{
		IEditorAction *action = history.Tail();
		history.RemoveMultipleFromTail( 1 );
		action->Undo();
		delete action;
	}
	submitted = 0;
}

CQP2EditorViewport *GetViewport() { return &viewport; }
void CQP2EditorViewport::MarkVoxelDataDirty() { m_voxelDataDirty = true; }
void CVoxelTestChamber::AntLineNeedsUpdate() {}
void CEditorItemFactory::SelectItemsInCarat() { CHECK( g_TestChamber.IsSelectingEverything() ); ++selected; }
bool CEditorItemFactory::CheckIfItemEmbeds( int, int, int ) const { return embedded; }
void CEditorItemFactory::GetItemsAt( const IntVector3D &, QVector<CEditorItemBase *> *out ) const
{
	if ( haveItem ) out->AddToTail( &item );
}
CEditorItemBase *CEditorItemFactory::GetFirstItemAt( const IntVector3D &, const IntVector3D & ) const { return nullptr; }
CEditorItemBase *CEditorItemFactory::CreateItem( const QString &, const IntVector3D &, const IntVector3D & ) { abort(); return nullptr; }
void CEditorItemFactory::MarkItemDeleted( CEditorItemBase *p ) { CHECK( p == &item ); deleted = true; }
void CEditorItemFactory::MarkItemNotDeleted( CEditorItemBase *p ) { CHECK( p == &item ); deleted = false; }
bool CEditorItemFactory::DeleteItem( CEditorItemBase *, bool ) { abort(); return false; }
unsigned CEditorItemBase::GetID() const { return m_ID; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
const IntVector3D &CEditorItemBase::GetUp() const { return m_ivUp; }
bool CEditorItemBase::IsDeletable() const { return removable; }
bool CEditorItemBase::IsMarkedAsDeleted() const { return deleted; }
void CEditorItemBase::DeleteAllConnectionsOfType( const ConnectionType_t &type )
{
	CHECK( deleted && type == CONNECTION_TYPE_ANY );
	++disconnects;
}

// Other entry points in actions.obj and utils.obj must stay idle.
double g_flCurTime;
void Camera_t::MovePivot( const QVector3D & ) { abort(); }
void CEditorItemConnectionAntLine::OnWorldMoved( const IntVector3D & ) { abort(); }
void CItemCatapult::AdjustCatapultWithHeight( float * ) { abort(); }
CEditorItemBase *CEditorItemConnection::GetSender() const { abort(); return nullptr; }
CEditorItemBase *CEditorItemConnection::GetReceiver() const { abort(); return nullptr; }
ConnectionType_t CEditorItemConnection::GetType() const { abort(); return {}; }
void CEditorItemFactory::DeleteConnection( CEditorItemConnection * ) { abort(); }
bool CEditorItemFactory::MarkConnectionDeleted( CEditorItemConnection * ) { abort(); return false; }
bool CEditorItemFactory::MarkConnectionNotDeleted( CEditorItemConnection * ) { abort(); return false; }
void CEditorItemFactory::Transmute( CEditorItemBase *, const QString & ) { abort(); }
CEditorItemConnection *CEditorItemFactory::ConnectionExists( CEditorItemBase *, CEditorItemBase * ) { abort(); return nullptr; }
const QVector<CEditorItemConnection *> &CEditorItemBase::GetInputs() const { abort(); return m_Inputs; }
const QVector<CEditorItemConnection *> &CEditorItemBase::GetOutputs() const { abort(); return m_Outputs; }
bool CEditorItemBase::CanTakeInputs( bool ) { abort(); return false; }
bool CEditorItemBase::CanGiveOutputs( bool ) { abort(); return false; }
const QVector3D &CEditorItemBase::GetLocalPos() const { return m_vecLocalPos; }
void CEditorItemBase::SetPos( const IntVector3D &pos, const QVector3D &local )
{
	m_ivVoxelPos = pos;
	m_vecLocalPos = local;
}
void CEditorItemBase::SetAngles( const IntVector3D &angles ) { m_ivAng = angles; }
SelectState_t CEditorItemBase::GetSelectState() const { abort(); return {}; }
void CEditorItemBase::SetSelectState( SelectState_t ) { abort(); }
void CEditorItemBase::SetConfigAction( int ) { abort(); }
ConnectionVisibility_t CEditorItemBase::GetConnectionVisibility() const { abort(); return {}; }
void CEditorItemBase::SetConnectionVisibility( ConnectionVisibility_t ) { abort(); }
QString CEditorItemBase::GetPropertyValue( ItemPropertyType_t ) const { abort(); return {}; }
void CEditorItemBase::SetPropertyValue( ItemPropertyType_t, const QString &, bool ) { abort(); }

static const IntVector3D origin( 0, 0, 0 ), center( 2, 2, 2 );
static const IntVector3D directions[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };

static void ResetGrid( CVoxelTestChamber &c )
{
	Rewind();
	c.SetChamberSize( IntVector3D( 5, 5, 5 ) );
	for ( int x = 0; x <= 5; ++x )
	for ( int y = 0; y <= 5; ++y )
	for ( int z = 0; z <= 5; ++z )
		c.voxels[x][y][z] = VoxelData_t{};
	c.m_carat.SetStartCarat( { center, ORIENTATION_Z_POS } );
	c.m_carat.SetCurrentCarat( { center, ORIENTATION_Z_POS } );
}

static void Selection( CVoxelTestChamber &c )
{
	ResetGrid( c );
	c.SetSelectionAllVolume();
	CHECK( selected == 1 && c.IsSelectingEverything() );
	Rewind();
	CHECK( c.m_carat.IsSurfaceSelection() && c.IsAtCurrentCarat( center ) );
	c.ShiftCarat( directions[0] );
	CHECK( c.IsAtCurrentCarat( center + directions[0] ) && c.m_carat.IsSurfaceSelection() );
	Rewind();

	c.SetSelectionSurfacePortalable( true );
	c.SetSelectionSurfacePortalable( true );
	CHECK( submitted == 1 && c.IsPortalableSide( center, ORIENTATION_Z_POS ) );
	c.SetSelectionSurfacePortalableInvert();
	CHECK( submitted == 2 && !c.IsPortalableSide( center, ORIENTATION_Z_POS ) );
	Rewind();
	c.MoveCarat( center, ORIENTATION_X_POS, center + directions[0], ORIENTATION_X_NEG );
	c.SetSelectionVolumePortalable( true );
	CHECK( submitted == 12 && c.SelectionPortalabilityFactor( true ) == 1 );
	c.SetSelectionVolumePortalableInvert();
	// The shared interior face was inverted twice, once from each cell.
	CHECK( submitted == 24 && c.SelectionPortalabilityFactor( true ) == 2.0f / 12 );
	CHECK( c.IsPortalableSide( center, ORIENTATION_X_NEG ) );
	Rewind();
	CHECK( c.SelectionPortalabilityFactor( true ) == 0 && c.IsAtCurrentCarat( center ) );
}

static void Items( CVoxelTestChamber &c )
{
	ResetGrid( c );
	CEditorItemFactory::ItemData data{};
	data.m_strType = QString( "timer" );
	item.m_pItemData = &data;
	haveItem = true;
	c.SetVoxelTo( center, false, true );
	CHECK( !deleted && submitted == 0 );
	removable = true;
	item.m_ivUp = directions[0];
	c.SetVoxelTo( center, false, true );
	CHECK( !deleted && submitted == 0 );
	item.m_ivUp = directions[2];
	c.SetSelectionTo( center, center, true, true, true );
	CHECK( deleted && disconnects == 1 && !c.IsSolid( center ) );
	Rewind();
	CHECK( !deleted );
	haveItem = false;
	item.m_pItemData = nullptr;
	c.SetSelectionTo( origin, IntVector3D( 0, 4, 4 ), true, false, false );
	CHECK( submitted == 25 && c.IsSideAllSolid( ORIENTATION_X_POS ) && !c.IsSideAllSolid( ORIENTATION_X_NEG ) );
	CHECK( c.IsValidSolid( origin ) && c.ShouldExportVoxel( 0, 0, 0 ) );
	embedded = true;
	CHECK( !c.ShouldExportVoxel( 0, 0, 0 ) );
	embedded = false;
	CHECK( c.ShouldCopyVoxel( origin ) && !c.ShouldCopyVoxel( center ) );
	Rewind();
	CHECK( !c.IsValidSolid( origin ) && !c.IsSolid( origin ) );
}

static void Copies( CVoxelTestChamber &c )
{
	for ( int i = 0; i < 6; ++i )
	{
		ResetGrid( c );
		const IntVector3D &delta = directions[i];
		const IntVector3D step = directions[i % 3];
		const Orientation_t side = Orientation_t( i );
		c.SetSolid( center, true );
		c.CopyVolume( center - step, center + step, delta );
		CHECK( c.IsSolid( center + delta ) && !c.IsSolid( center ) && !c.IsSolid( center + delta + delta ) );
		Rewind();
		CHECK( c.IsSolid( center ) && !c.IsSolid( center + delta ) );

		c.SetSolid( center, false );
		c.SetPortalable( center, side, true );
		c.PreservePortalability( center, center + delta, side );
		CHECK( submitted == 5 && c.IsPortalableSide( center + delta, side ) );
		for ( int j = 0; j < 6; ++j )
			if ( i % 3 != j % 3 ) CHECK( c.IsPortalableSide( center, Orientation_t( j ) ) );
		Rewind();
		CHECK( c.IsPortalableSide( center, side ) && !c.IsPortalableSide( center + delta, side ) );

		const int edge = ( i + 1 ) % 3;
		c.SetSolid( center - delta - directions[edge], true );
		c.SetPortalable( center - directions[edge], side, true );
		c.PreservePortalability( center, center - delta, side );
		CHECK( c.IsPortalableSide( center - delta, Orientation_t( edge ) ) );
	}
}

static void Floods( CVoxelTestChamber &c )
{
	ResetGrid( c );
	for ( int y = 0; y < 5; ++y )
	for ( int z = 0; z < 5; ++z )
		c.SetSolid( IntVector3D( 2, y, z ), true );
	g_ItemManager.m_bItemsNeedUpdating = false;
	g_ItemManager.m_bDisableItemsNeedUpdating = true;
	c.FloodFillGoo( origin );
	CHECK( !g_ItemManager.m_bItemsNeedUpdating && c.GetVoxel( origin ).m_gooState == GOO_TOP );
	g_ItemManager.m_bDisableItemsNeedUpdating = false;
	c.FloodFillGoo( IntVector3D( 1, 2, 2 ) );
	CHECK( g_ItemManager.m_bItemsNeedUpdating );
	for ( int x = 0; x < 5; ++x )
	for ( int y = 0; y < 5; ++y )
	for ( int z = 0; z < 5; ++z )
	{
		const auto expected = x >= 2 || z > 2 ? GOO_NONE : z == 2 ? GOO_TOP : GOO_FILLED;
		CHECK( c.voxels[x][y][z].m_gooState == expected );
	}
	for ( int i = 0; i < 6; ++i )
	{
		ResetGrid( c );
		const IntVector3D step = directions[( i + 1 ) % 3];
		const IntVector3D wall = center - directions[i];
		c.m_carat.SetStartCarat( { center, i } );
		c.m_carat.SetCurrentCarat( { center, i } );
		c.FloodFillSurfaceSelection();
		CHECK( !submitted );
		c.SetSolid( wall, true );
		c.SetSolid( wall + step, true );
		c.SetSolid( wall - step - step, true );
		c.FloodFillSurfaceSelection();
		CHECK( submitted == 1 && c.m_carat.GetMins() == center && c.m_carat.GetMaxs() == center + step );
		CHECK( c.m_carat.GetCurrentCarat().m_planeSide == i );
	}
}

#include "chamber_extrusion.h"

int main()
{
	Selection( g_TestChamber );
	Items( g_TestChamber );
	Copies( g_TestChamber );
	Floods( g_TestChamber );
	Extrusions( g_TestChamber );
	Rewind();
	printf( "Chamber editing checks %d, failures %d\n", checks, failures );
	return failures != 0;
}
