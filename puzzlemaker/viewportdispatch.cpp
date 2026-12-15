#include "render_utils.h"
#include "utils.h"
#include "itemcatapulttarget.h"
#include "editorevents.h"

void glEnable( int );
void glDisable( int );
void glDepthFunc( int );
void glDepthMask( bool );

static_assert( offsetof( CEditorItemBase, m_nConfig ) == 0x14 &&
	offsetof( CEditorItemBase, m_vFacingOffset ) == 0x1ec, "Win32 item handle layout" );

namespace
{
	const auto opaque = GeometryTypeFlag_t( 1 );
	const auto translucent = GeometryTypeFlag_t( 2 );
	const auto obscured = GeometryTypeFlag_t( 4 );
	const auto picking = GeometryTypeFlag_t( 32 );
}

void CQP2EditorViewport::DrawHandles( const CEditorItemBase *item )
{
	if ( !item || !( m_iEnabledGeometryTypes & ( translucent | obscured | picking ) ) ) return;
	const auto type = item->GetHandleType();
	if ( type <= HANDLE_NONE || type > HANDLE_CATAPULT ) return;

	const auto up = item->GetUp().ToQVector3D();
	const QVector3D camera( m_camera.cameraX, m_camera.cameraY, m_camera.cameraVertical );
	const float facing = QVector3D::dotProduct( camera, up );
	const bool behind = IsGeometryEnabled( obscured );
	float opacity = 1;
	if ( type != HANDLE_CATAPULT )
	{
		// Fade the grip as the camera approaches the item's mounting plane.
		if ( facing >= -0.10f ) return;
		if ( facing >= -0.15f ) opacity -= ( facing + 0.15f ) * ( 1.f / ( 0.15f - 0.10f ) );
	}
	if ( behind ) opacity = 0.35f;
	const bool placing = g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK;
	const bool dragging = g_nOpState == VWPT_DRAG_ITEM_HANDLE;
	const bool pick = IsGeometryEnabled( picking );
	if ( pick && placing ) return;
	const int alpha = int( ( placing ? 50 : 155 ) * opacity );
	const int activeAlpha = behind ? 155 : 255;
	const auto &local = item->GetLocalPos();
	const auto offset = up * QVector3D::dotProduct( local, up );
	const auto &cell = item->GetVoxelPos();
	const auto &angles = item->GetAngles();

	if ( pick && dragging && type != HANDLE_CATAPULT )
	{
		const auto center = GetVoxelCenter( cell ) + offset;
		switch ( type )
		{
		case HANDLE_36_DIRECTIONS: DrawHandleSelection36Way( center, angles ); break;
		case HANDLE_4_DIRECTIONS: DrawHandleSelection4Way( center, angles ); break;
		case HANDLE_5_POSITIONS: DrawHandleSelection5Way( center, angles ); break;
		case HANDLE_6_POSITIONS:
		case HANDLE_8_POSITIONS: DrawHandleSelection6Way( center, angles ); break;
		default: break;
		}
		return;
	}

	if ( type == HANDLE_CATAPULT )
	{
		CEditorItemBase *sender = nullptr;
		if ( !GetConnectionTypeItems( item, &sender, nullptr, CONNECTION_CATAPULT_TARGET ) ||
			!sender || sender->GetInvalidFlag( INVALID_POSITION_NOT_ALLIGNED ) ) return;
		const auto point = static_cast<CItemCatapult *>( sender )->GetCatapultHandlePosition();
		if ( !IsExtrudableDirection( QVector3D( 0, 0, 1 ) ) ) return;
		DrawDisplayListModel( gripSphere, QColor( 255, 228, 68, alpha ), point - QVector3D( 0.5f, 0.5f, 0.5f ),
			IntVector3D( 0, 0, 0 ), RENDER_NAME_HANDLE_DIR, 0, 0, 0 );
		return;
	}

	const auto origin = cell.ToQVector3D() + offset;
	const QColor white( 255, 255, 255, alpha );
	if ( type == HANDLE_36_DIRECTIONS )
	{
		const auto model = dragging ? ( m_shiftHeld ? rotation45 : rotation ) : rotationGrip;
		DrawDisplayListModel( model, white, origin, angles + IntVector3D::ApproximateQVector3D_Round( item->m_vFacingOffset ),
			RENDER_NAME_ITEM_HANDLE, 0, 0, 0 );
		return;
	}

	if ( dragging )
	{
		const bool four = type == HANDLE_4_DIRECTIONS;
		const auto guide = four ? position4Way : type == HANDLE_5_POSITIONS ? handle5Way : handle6Way;
		DrawDisplayListModel( guide, QColor( 255, 255, 128, four ? alpha : activeAlpha ), origin,
			angles, RENDER_NAME_ITEM_HANDLE, 0, 0, 0 );
	}
	const QColor tint = dragging ? QColor( 255, 250, 250, activeAlpha ) : white;
	const auto forward = item->GetForward().ToQVector3D();
	auto pos = origin;
	auto model = grip6Way;
	switch ( type )
	{
	case HANDLE_4_DIRECTIONS:
		model = gripArrow;
		pos = origin - forward * 0.58f - up * 0.32f;
		break;
	case HANDLE_5_POSITIONS:
		model = gripDiamond;
		if ( item->m_nConfig != 11 ) pos = pos - forward * 0.5f;
		pos = pos - up * 0.25f;
		break;
	case HANDLE_6_POSITIONS:
		if ( !NearEnough( local.x(), 0, 0.01f ) || !NearEnough( local.y(), 0, 0.01f ) || !NearEnough( local.z(), 0, 0.01f ) )
			pos = pos - forward * 0.4f;
		break;
	case HANDLE_8_POSITIONS:
		if ( !NearEnough( local.lengthSquared(), 0.125f * 0.125f, 0.01f ) ) pos = pos - forward * 0.35f;
		break;
	default: return;
	}
	DrawDisplayListModel( model, tint, pos, angles, RENDER_NAME_ITEM_HANDLE, 0, 0, 0 );
}

static_assert( offsetof( CQP2EditorViewport, sortedItemStorage ) == 0xa34 &&
	sizeof( QVector<CEditorItemBase *> ) == 20 && offsetof( CQP2EditorViewport, m_voxelDataDirty ) == 0xa54,
	"Win32 scene dispatch layout" );

void CQP2EditorViewport::Draw3DScene( RenderPass_t pass )
{
	const int fog = 0x5f474f46, blend = 0x444e4c42, depthAlways = 0x59574c41, depthLess = 0x5353454c;
	if ( m_voxelDataDirty )
	{
		g_TestChamber.UpdateVoxelCachedData();
		m_voxelDataDirty = false;
	}
	if ( m_visibleSelection && pass == 0 ) pass = RenderPass_t( 2 );
	StartRenderPass( pass );
	if ( m_dropShadows ) DrawDropShadowsSoft();

	EnableFog( false );
	EnableGeometry( opaque );
	DrawOpaqueVoxels();
	g_TestChamber.RenderGooSurfaces();
	DrawVoxelDecorators();
	DisableGeometry( opaque );
	glDisable( fog );

	// Reuse the same depth order for every item layer and for the final icons.
	auto &items = *reinterpret_cast<QVector<CEditorItemBase *> *>( sortedItemStorage );
	g_ItemManager.GetBackToFrontSortedItems( items );
	auto renderItems = [&]() {
		for ( int i = 0; i < items.Count(); ++i ) items[i]->Render();
	};
	auto handles = [&]( bool hidden ) {
		DrawHandles( g_ItemManager.GetSelectedItem() );
		DrawSelectionResizeHandles( hidden );
	};

	EnableFog( true );
	EnableGeometry( opaque );
	renderItems();
	if ( IsGeometryEnabled( picking ) ) handles( false );
	DisableGeometry( opaque );

	glEnable( blend );
	EnableGeometry( translucent );
	glDepthMask( false );
	DrawCarat();
	handles( false );
	glDepthMask( true );
	renderItems();
	DisableGeometry( translucent );

	glDepthFunc( depthAlways );
	glDepthMask( false );
	EnableGeometry( obscured );
	renderItems();
	handles( true );
	DisableGeometry( obscured );
	glDepthMask( true );
	glDepthFunc( depthLess );
	glDisable( fog );

	for ( int i = 0; i < g_ItemManager.ConnectionCount(); ++i )
	{
		auto *connection = g_ItemManager.GetConnectionAtIndex( i );
		if ( connection && !connection->IsMarkedAsDeleted() ) connection->Render();
	}

	static bool drawAxes = false;
	if ( IsGeometryEnabled( GeometryTypeFlag_t( 8 ) ) && drawAxes )
		DrawAxes( g_TestChamber.m_ivChamberSize.ToQVector3D() * 0.5f,
			IntVector3D( 1, 0, 0 ), IntVector3D( 0, 1, 0 ), IntVector3D( 0, 0, 1 ) );
	if ( m_itemDebugInfo )
	{
		for ( int i = 0; i < items.Count(); ++i ) items[i]->RenderDebugInfo();
		g_TestChamber.RenderAntLineMap();
	}

	DrawExtrusionHint();
	DrawExtrusionCollisionHint();
	for ( int i = 0; i < items.Count(); ++i ) items[i]->RenderIcons();
	if ( !IsGeometryEnabled( picking ) )
	{
		EnableGeometry( opaque );
		DrawDisplayListModelScreenSpace( m_previewModel.nRenderModel, m_previewModel.nTexture,
			QPoint( m_lastDragX, m_lastDragY ) );
		DisableGeometry( opaque );
	}
	glDisable( blend );
	EndRenderPass();
}
