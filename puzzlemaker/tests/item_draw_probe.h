#pragma once
#include "placement_probe.h"

extern double g_flCurTime;

// Only the isolated item base object calls these two methods. Forward
// normal draws, and capture the arguments for one local item at a time.
namespace
{
	CEditorItemBase *drawSubject;
	unsigned faceCount, faceHash, faceColor;
}

void CQP2EditorViewport::TestDisplayListModel( ModelHandle_t model, const QColor &color, const QVector3D &pos,
	const IntVector3D &angles, unsigned flags, unsigned id, int seq, float cycle )
{
	if ( !drawSubject || drawSubject->GetID() != id )
		return DrawDisplayListModel( model, color, pos, angles, flags, id, seq, cycle );
	Msg( "LINKED_MODEL id=%u model=%u,%u,%u color=%08x pos=%.3f,%.3f,%.3f angles=%d,%d,%d flags=%u seq=%d cycle=%.3f\n",
		id, model.nRenderModel, model.nSelectModel, model.nTexture, color.rgba,
		pos.v[0], pos.v[1], pos.v[2], angles.x(), angles.y(), angles.z(), flags, seq, cycle );
}

void CQP2EditorViewport::TestBackfaceOutline( const IntVector3D &pos, Orientation_t side,
	const CEditorItemBase *item, QColor color )
{
	if ( !drawSubject || item != drawSubject ) return DrawBackfaceOutline( pos, side, item, color );
	++faceCount;
	faceColor = color.rgba;
	faceHash = PlacementProbe::Mix( PlacementProbe::Mix( PlacementProbe::Mix( faceHash, pos ), side ), faceColor );
}

struct ItemDrawProbe : PlacementProbe
{
	QColor GetRenderColor() const override { return 0x80402010u + m_ID; }

	void Models()
	{
		auto &types = m_pItemData->subtypes;
		m_ivVoxelPos = { 2,3,4 };
		m_vecLocalPos = {{ .125f,-.5f,.25f }};
		m_ivAng = { 90,-90,0 };
		for ( int i = 0; i < 6; ++i )
		{
			if ( i == 1 ) types.EnsureCount( 3 );
			if ( i == 2 )
				for ( int k = 0; k < 2; ++k )
				{
					auto &models = types[k].models;
					models.EnsureCount( 2 );
					models[0].m_modelHandle = { 11u+k, 21u+k, 31u+k };
					models[1].m_modelHandle = { 99,98,97 };
				}
			m_nCurrentSubType = i < 2 ? 0 : ( i-2 )%3;
			m_ID = 800+i;
			m_vFacingOffset = {{ i*.5f, -i*.5f, i*1.25f }};
			m_animation.current.sequence = i-1;
			m_animation.cycle = i*.125f;
			CEditorItemBase::RenderOpaque();
		}
	}

	void Embedded()
	{
		auto &cells = m_pItemData->m_occupiedVoxels;
		cells.EnsureCount( 3 );
		cells[0].m_ivPos = { 1,0,-1 };
		cells[1].m_ivPos = { 0,0,0 };
		cells[2].m_ivPos = { -1,2,-1 };
		m_vecLocalPos = {};
		const double saved = g_flCurTime;
		for ( int side = 0; side < 6; ++side )
		for ( int i = 0; i < 10; ++i )
		{
			m_ivUp = Axis( side );
			m_ivForward = Axis( ( side+1 )%3 );
			cells[0].m_bIsEmbedded = i != 3;
			cells[2].m_bIsEmbedded = i >= 5;
			m_selectState = i == 0 || i >= 6 ? SELECT_STATE_UNSELECTED : SELECT_STATE_SOLE_SELECTION;
			g_nOpState = i == 1 || i >= 6 ? OPRT_READY : i == 2 ? VWPT_PRESS_PIECE_LOCK : VWPT_PRESS_PIECE;
			m_fInvalidFlags = i >= 6 ? 1u << INVALID_POSITION : 0;
			g_flCurTime = ( i-6 ) * .125;
			m_bCollisionVoxelsNeedTransform = true;
			faceCount = faceColor = 0;
			faceHash = 2166136261u;
			CEditorItemBase::RenderEmbeddingVoxels();
			Msg( "LINKED_EMBED side=%d i=%d count=%u dirty=%d color=%08x hash=%08x\n",
				side, i, faceCount, m_bCollisionVoxelsNeedTransform, faceColor, faceHash );
		}
		g_flCurTime = saved;
	}

	unsigned order;
	void RenderOpaque() override { order = order*10+1; }
	void RenderCollision( bool ghost ) override { order = order*10+( ghost ? 3 : 2 ); }
	void RenderEmbeddingVoxels() override { order = order*10+4; }
	void RenderTranslucent() override { order = order*10+5; }
	void RenderGhost() override { order = order*10+6; }
	void RenderPickingHelpers() override { order = order*10+7; }

	void Passes( CQP2EditorViewport &view )
	{
		view.m_bShowBackfaces = false;
		view.m_nForceBackfaceSurfaceRendering = 0;
		view.m_pHoveringItem = nullptr;
		m_fInvalidFlags = 0;
		const int operations[] = { 0,3,7,8,9,10,11 };
		for ( int op : operations )
		for ( int selected = 0; selected < 2; ++selected )
		{
			m_selectState = selected ? SELECT_STATE_SOLE_SELECTION : SELECT_STATE_UNSELECTED;
			g_nOpState = ViewportOperationState_t( op );
			unsigned hash = 2166136261u;
			int draws = 0;
			for ( unsigned flags = 0; flags < 64; ++flags )
			{
				view.m_iEnabledGeometryTypes = flags;
				order = 0;
				Render();
				hash = Mix( hash, order );
				if ( order ) ++draws;
			}
			Msg( "LINKED_PASS op=%d selected=%d draws=%d hash=%08x\n", op, selected, draws, hash );
		}
	}

	static void Check()
	{
		ItemData data = {};
		ItemDrawProbe item;
		item.SetNewItemType( &data );
		auto &view = *GetViewport();
		auto operation = g_nOpState;
		auto flags = view.m_iEnabledGeometryTypes;
		auto hover = view.m_pHoveringItem;
		auto force = view.m_nForceBackfaceSurfaceRendering;
		auto show = view.m_bShowBackfaces;
		drawSubject = &item;
		item.Models();
		item.Embedded();
		item.Passes( view );
		drawSubject = nullptr;
		view.m_bShowBackfaces = show;
		view.m_nForceBackfaceSurfaceRendering = force;
		view.m_pHoveringItem = hover;
		view.m_iEnabledGeometryTypes = flags;
		g_nOpState = operation;
	}
};
