#include "drawing_trace.h"
#include "item_base_probe.h"
#include "../itemcatapulttarget.h"
#include "../editorevents.h"
#include <new>

static CQP2EditorViewport *viewport;
static bool invalid, vertical, drawSelection, surface;
static CEditorItemBase *sender;
static CEditorItemConnection *link;
static void Event( int id ) { Word( id ); Word( viewport->m_iEnabledGeometryTypes ); }

CEditorItemFactory g_ItemManager;
CCarat::CCarat() = default;
bool CCarat::IsSurfaceSelection() { return surface; }
QPoint::QPoint( int x, int y ) : m_x( x ), m_y( y ) {}
int QPoint::x() const { return m_x; }
int QPoint::y() const { return m_y; }

unsigned CEditorItemBase::GetID() const { return m_ID; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
const IntVector3D &CEditorItemBase::GetForward() const { return m_ivForward; }
const IntVector3D &CEditorItemBase::GetUp() const { return m_ivUp; }
const QVector3D &CEditorItemBase::GetLocalPos() const { return m_vecLocalPos; }
QVector3D GetVoxelCenter( const IntVector3D &p ) { return p.ToQVector3D() + QVector3D( 0.5f, 0.5f, 0.5f ); }

class HandleItem : public CEditorItemBase
{
public:
	HandleType_t type = HANDLE_NONE;
	HandleType_t GetHandleType() const override { return type; }
	void RenderIcons() override { Event( 21 ); Word( m_ID ); }
};

class Connection : public CEditorItemConnection
{
public:
	void Render() override { Event( 22 ); }
};

CEditorItemConnection *GetConnectionTypeItems( const CEditorItemBase *, CEditorItemBase **from,
	CEditorItemBase **to, ConnectionType_t type )
{
	valid &= from && !to && type == CONNECTION_CATAPULT_TARGET;
	*from = sender;
	return sender ? link : nullptr;
}
bool CEditorItemBase::GetInvalidFlag( InvalidItemState_t state ) const
{
	valid &= state == INVALID_POSITION_NOT_ALLIGNED;
	return invalid;
}
bool CQP2EditorViewport::IsExtrudableDirection( const QVector3D &d ) const
{
	valid &= !d.x() && !d.y() && d.z() == 1;
	return vertical;
}

// A connected plate supplies a fixed world-space handle position.
CItemCatapult::CItemCatapult() = default;
CItemCatapult::~CItemCatapult() = default;
QVector3D CItemCatapult::GetCatapultHandlePosition() { return QVector3D( 7.25f, 3.75f, 8 ); }
#define UNUSED_PLATE( method ) void CItemCatapult::method { UnexpectedViewportCall(); }
UNUSED_PLATE( CopyItemData( const CEditorItemBase * ) )
UNUSED_PLATE( AddOutput( CEditorItemConnection * ) )
UNUSED_PLATE( Validate() )
UNUSED_PLATE( OnDeleted() )
UNUSED_PLATE( OnMoveStart() )
UNUSED_PLATE( OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
	const IntVector3D &, const QVector3D &, const IntVector3D & ) )
UNUSED_PLATE( OnMoveEnd() )
UNUSED_PLATE( OnUpdate() )
UNUSED_PLATE( OnWorldChanged() )
UNUSED_PLATE( OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) )
UNUSED_PLATE( SaveExtraData( CKeyValues * ) const )
UNUSED_PLATE( LoadExtraData( CKeyValues * ) )
UNUSED_PLATE( RenderTranslucent() )
UNUSED_PLATE( RenderGhost() )
UNUSED_PLATE( Export( ExportLimitData_t &, QString * ) )
#undef UNUSED_PLATE
bool CItemCatapult::IsFullyFormed() const { UnexpectedViewportCall(); }
CEditorItemBase *CItemCatapult::GetPartner() { UnexpectedViewportCall(); }

void CQP2EditorViewport::DrawDisplayListModel( ModelHandle_t model, const QColor &c, const QVector3D &p,
	const IntVector3D &angles, unsigned name, unsigned id, int sequence, float cycle )
{
	Event( 23 ); Word( model.nRenderModel ); Word( model.nSelectModel ); Word( model.nTexture );
	Word( c.rgba ); Point( p ); Cell( angles ); Word( name ); Word( id ); Word( sequence ); Number( cycle );
}
void CQP2EditorViewport::DrawHandleSelection4Way( const QVector3D &p, const IntVector3D &a ) { Event( 24 ); Point( p ); Cell( a ); }
void CQP2EditorViewport::DrawHandleSelection5Way( const QVector3D &p, const IntVector3D &a ) { Event( 25 ); Point( p ); Cell( a ); }
void CQP2EditorViewport::DrawHandleSelection6Way( const QVector3D &p, const IntVector3D &a ) { Event( 26 ); Point( p ); Cell( a ); }
void CQP2EditorViewport::DrawHandleSelection36Way( const QVector3D &p, const IntVector3D &a ) { Event( 27 ); Point( p ); Cell( a ); }

void glDepthFunc( int mode ) { Event( 28 ); Word( mode ); }
void DrawAxes( const QVector3D &, const IntVector3D &, const IntVector3D &, const IntVector3D & ) { UnexpectedViewportCall(); }
void CVoxelTestChamber::UpdateVoxelCachedData() { Event( 29 ); }
void CVoxelTestChamber::RenderGooSurfaces() { Event( 30 ); }
void CVoxelTestChamber::RenderAntLineMap() { Event( 31 ); }
void CQP2EditorViewport::DrawDropShadowsSoft() { Event( 32 ); }
void CQP2EditorViewport::EnableFog( bool items ) { Event( 33 ); Word( items ); }
void CQP2EditorViewport::DrawOpaqueVoxels() { Event( 34 ); }
void CQP2EditorViewport::DrawVoxelDecorators() { Event( 35 ); }
void CQP2EditorViewport::DrawSelectionResizeHandles( bool hidden ) { Event( 36 ); Word( hidden ); }
bool CQP2EditorViewport::ShouldDrawCarat() { Event( 37 ); return drawSelection; }
void CQP2EditorViewport::DrawCaratSelectionMesh() { Event( 38 ); }
void CQP2EditorViewport::DrawCaratSurface() { Event( 39 ); }
void CQP2EditorViewport::DrawCaratVolume() { Event( 40 ); }
void CQP2EditorViewport::DrawCarat()
{
	if ( !ShouldDrawCarat() ) return;
	if ( m_iEnabledGeometryTypes & 32 ) DrawCaratSelectionMesh();
	else if ( surface ) DrawCaratSurface();
	else if ( g_nOpState != VWPT_DRAG_ITEM_HANDLE ) DrawCaratVolume();
}
void CQP2EditorViewport::DrawExtrusionHint() { Event( 41 ); }
void CQP2EditorViewport::DrawExtrusionCollisionHint() { Event( 42 ); }
void CQP2EditorViewport::DrawDisplayListModelScreenSpace( unsigned model, unsigned texture, const QPoint &p )
{
	Event( 43 ); Word( model ); Word( texture ); Word( p.x() ); Word( p.y() );
}
void CEditorItemBase::Render() { Event( 44 ); Word( m_ID ); }
void CEditorItemBase::RenderDebugInfo() { Event( 45 ); Word( m_ID ); }
static QVector<CEditorItemBase *> sceneItems;
void CEditorItemFactory::GetBackToFrontSortedItems( QVector<CEditorItemBase *> &out )
{
	Event( 46 ); out.RemoveAll();
	for ( int i = sceneItems.Count() - 1; i >= 0; --i ) out.AddToTail( sceneItems[i] );
}
CEditorItemBase *CEditorItemFactory::GetSelectedItem() { Event( 47 ); return sceneItems.Count() ? sceneItems[0] : nullptr; }
int CEditorItemFactory::ConnectionCount() const { return 3; }
CEditorItemConnection *CEditorItemFactory::GetConnectionAtIndex( int index ) const
{
	Event( 48 ); Word( index );
	return index == 1 ? link : nullptr;
}

void CQP2EditorViewport::EnableGeometry( GeometryTypeFlag_t flags ) { m_iEnabledGeometryTypes |= m_allowedGeometry & flags; }
void CQP2EditorViewport::DisableGeometry( GeometryTypeFlag_t flags ) { m_iEnabledGeometryTypes &= ~flags; }
void CQP2EditorViewport::StartRenderPass( RenderPass_t pass )
{
	const unsigned masks[] = { 15, 17, 33, 65, 1 };
	Event( 49 ); Word( pass );
	m_renderPass = pass;
	m_allowedGeometry = masks[pass];
	m_iEnabledGeometryTypes |= m_allowedGeometry & ~7u;
	matrices += 3;
}
void CQP2EditorViewport::EndRenderPass()
{
	glMatrixMode( MATERIAL_PROJECTION ); glPopMatrix();
	glMatrixMode( MATERIAL_VIEW ); glPopMatrix();
	glMatrixMode( MATERIAL_MODEL ); glPopMatrix();
	m_iEnabledGeometryTypes &= ~( m_allowedGeometry & ~7u );
	m_currentCamera = nullptr;
	m_renderPass = RenderPass_t( -1 );
	m_allowedGeometry = 0;
}

struct EditorServiceProbe
{
	static void Run()
	{
		CQP2EditorViewport view{};
		viewport = &view;
		ModelHandle_t *models[] = { &view.gripSphere, &view.gripDiamond, &view.gripSquare, &view.gripArrow,
			&view.rotationGrip, &view.rotation, &view.rotation45, &view.position4Way, &view.handle5Way,
			&view.handle6Way, &view.grip6Way, &view.gripResize };
		for ( unsigned i = 0; i < 12; ++i ) *models[i] = { i + 1, i + 20, i + 40 };
		HandleItem item, other;
		item.m_ID = 17;
		other.m_ID = 29;
		item.m_ivVoxelPos = IntVector3D( 1, 2, 4 );
		item.m_ivAng = IntVector3D( 15, 30, 45 );
		item.m_vFacingOffset = QVector3D( 2.25f, -3.75f, 65.5f );
		item.m_ivUp = IntVector3D( 0, -1, 0 );
		item.m_ivForward = IntVector3D( 1, 0, 0 );
		Connection connection;
		link = &connection;
		CItemCatapult plate;
		const float facing[] = { -1, -0.15f, -0.125f, -0.101f, -0.1f, 0, 1 };
		const QVector3D positions[] = { {0,0,0}, {0.01f,-0.01f,0.01f}, {0,0.011f,0}, {0,0.125f,0}, {0.3f,-0.5f,0.1f} };
		const unsigned passes[] = { 0, 1, 2, 4, 8, 32, 33, 36, 64 };
		// Win32 command traces in HandleType_t order, followed by an unknown type.
		const unsigned handles[] = { 0x811c9dc5, 0x43b024a5, 0x715e6485, 0x5c3886c5,
			0x11e71605, 0x08b98dc5, 0x5cd999e7, 0x811c9dc5 };
		for ( int i = 0; i <= 7; ++i )
		{
			item.type = HandleType_t( i );
			for ( unsigned pass : passes )
			for ( int op = 0; op < 19; ++op )
			for ( int mode = 0; mode < 4; ++mode )
			{
				g_nOpState = ViewportOperationState_t( op );
				view.m_iEnabledGeometryTypes = pass;
				view.m_shiftHeld = ( mode & 1 ) != 0;
				item.m_nConfig = mode & 2 ? 11 : 4;
				sender = mode ? &plate : nullptr;
				invalid = mode == 1;
				vertical = mode == 3;
				view.DrawHandles( nullptr );
				for ( float f : facing )
				for ( const auto &p : positions )
				{
					view.m_camera.cameraY = -f;
					item.m_vecLocalPos = p;
					view.DrawHandles( &item );
				}
			}
			Check( "handles", handles[i] );
		}

		using Items = QVector<CEditorItemBase *>;
		auto *order = new ( view.sortedItemStorage ) Items;
		view.m_previewModel = { 37, 39, 41 };
		view.m_lastDragX = 53; view.m_lastDragY = -21;
		view.m_camera.cameraY = 1;
		item.type = HANDLE_4_DIRECTIONS;
		const unsigned scenes[] = { 0x891bd645, 0x680d2205, 0x69d49745, 0xbf0372a5, 0x0aeae665 };
		for ( int pass = 0; pass < 5; ++pass )
		{
			for ( int flags = 0; flags < 256; ++flags )
			{
				sceneItems.RemoveAll();
				if ( flags & 1 ) { sceneItems.AddToTail( &item ); sceneItems.AddToTail( &other ); }
				connection.MarkAsDeleted( ( flags & 2 ) != 0 );
				view.m_visibleSelection = ( flags & 4 ) != 0;
				view.m_dropShadows = ( flags & 8 ) != 0;
				view.m_itemDebugInfo = ( flags & 16 ) != 0;
				drawSelection = ( flags & 32 ) != 0;
				surface = ( flags & 64 ) != 0;
				g_nOpState = flags & 128 ? VWPT_DRAG_ITEM_HANDLE : OPRT_READY;
				view.m_voxelDataDirty = true;
				view.m_iEnabledGeometryTypes = 128;
				for ( int repeat = 0; repeat < 2; ++repeat )
				{
					view.Draw3DScene( RenderPass_t( pass ) );
					valid &= !view.m_voxelDataDirty && view.m_iEnabledGeometryTypes == 128 &&
						!view.m_allowedGeometry && view.m_renderPass == -1 && !matrices;
				}
			}
			Check( "scene", scenes[pass] );
		}
		order->~Items();
		sceneItems.RemoveAll();
	}
};

int main()
{
	EditorServiceProbe::Run();
	return valid ? 0 : 1;
}
