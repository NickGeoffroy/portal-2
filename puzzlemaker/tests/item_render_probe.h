#pragma once
#include "placement_probe.h"

void BeginHintCapture();
void EndHintCapture( int index );

struct ItemRenderProbe : PlacementProbe
{
	void Colors( CQP2EditorViewport &view )
	{
		g_nOpState = OPRT_READY;
		view.m_bExtrudeModifier = false;
		m_ivUp = Axis( ORIENTATION_Z_POS );
		m_ivVoxelPos = Support( m_ivUp );
		const auto side = ORIENTATION_Z_POS;
		const bool saved = g_TestChamber.IsPortalableSide( m_ivVoxelPos, side );
		for ( int tile = 0; tile < 2; ++tile )
		{
			g_TestChamber.SetPortalable( m_ivVoxelPos, side, tile != 0 );
			bool portalable = g_TestChamber.IsPortalableSide( m_ivVoxelPos, side );
			for ( int state = 0; state < 4; ++state )
			for ( int hover = 0; hover < 2; ++hover )
			for ( int glow = 0; glow < 2; ++glow )
			for ( int flag = -1; flag < INVALID_STATE_COUNT; ++flag )
			{
				m_selectState = SelectState_t( state );
				view.m_pHoveringItem = hover ? this : nullptr;
				view.m_iEnabledGeometryTypes = glow ? 16 : 8;
				m_fInvalidFlags = flag < 0 ? 0u : 1u << flag;
				Msg( "LINKED_COLOR tile=%d selected=%d hover=%d glow=%d flag=%d valid=%d rgba=%08x\n",
					portalable, state, IsHovered(), glow, flag, IsValid(), GetRenderColor().rgba );
			}
		}
		g_TestChamber.SetPortalable( m_ivVoxelPos, side, saved );
	}

	void Hints( CQP2EditorViewport &view )
	{
		view.m_pHoveringItem = nullptr;
		view.m_iEnabledGeometryTypes = 8;
		m_fInvalidFlags = 0;
		int index = 0;
		for ( int side = 0; side < 6; ++side )
		{
			m_ivUp = Axis( side );
			m_ivVoxelPos = Support( m_ivUp );
			// Look from behind this wall to exercise the hidden faces.
			view.m_camera.position = ( m_ivVoxelPos - m_ivUp - m_ivUp ).ToQVector3D();
			for ( int mode = 0; mode < 9; ++mode )
			{
				m_selectState = mode == 0 ? SELECT_STATE_ONE_OF_MANY : SELECT_STATE_SOLE_SELECTION;
				g_nOpState = mode == 1 ? OPRT_READY : mode == 5 ? VWPT_PRESS_PIECE_LOCK : VWPT_PRESS_PIECE;
				view.m_bShowBackfaces = mode != 2 && mode != 5;
				view.m_nForceBackfaceSurfaceRendering = mode == 5 ? 1u << side : 0;
				m_moveStart = float( Plat_FloatTime() ) + ( mode == 3 ? 1.f : -1.f );
				m_pItemData->m_invalidSurfaces = mode < 6 ? 0 : 1u << ( mode-6 );
				BeginHintCapture();
				RenderBackFacingSurfaceHint();
				EndHintCapture( index++ );
			}
		}
	}

	static void Check()
	{
		ItemData data = {};
		ItemRenderProbe item;
		item.SetNewItemType( &data );
		auto &view = *GetViewport();
		auto operation = g_nOpState;
		auto flags = view.m_iEnabledGeometryTypes;
		auto hover = view.m_pHoveringItem;
		auto extrude = view.m_bExtrudeModifier;
		auto force = view.m_nForceBackfaceSurfaceRendering;
		auto show = view.m_bShowBackfaces;
		auto camera = view.m_camera.position;
		item.Colors( view );
		item.Hints( view );
		view.m_camera.position = camera;
		view.m_bShowBackfaces = show;
		view.m_nForceBackfaceSurfaceRendering = force;
		view.m_bExtrudeModifier = extrude;
		view.m_pHoveringItem = hover;
		view.m_iEnabledGeometryTypes = flags;
		g_nOpState = operation;
	}
};
