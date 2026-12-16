#pragma once
#include "connection_points_probe.h"

void BeginDebugCapture( int );
void EndDebugCapture();

struct ItemDebugProbe : ConnectionPointProbe
{
	void Debug( int i )
	{
		BeginDebugCapture( i );
		RenderDebugInfo();
		EndDebugCapture();
	}

	void Geometry( ItemData &data )
	{
		m_bConnectionPointsNeedTransform = false;
		m_collisionVoxels.EnsureCount( 3 );
		for ( int i = 0; i < 3; ++i )
		{
			auto &v = m_collisionVoxels[i];
			v.m_ivPos = { 2,3,i };
			v.m_bIsEmbedded = i == 2;
			v.m_bIsAnchor = i == 0;
		}
		auto &flags = GetViewport()->m_iEnabledGeometryTypes;
		flags = 1;
		Debug( 0 );
		flags = 8;
		Debug( 1 );
		auto &cells = m_collisionVoxels[0].m_occupiedSurfaces;
		for ( int i = 0; i < 6; ++i )
			cells.AddToTail( { Axis( i ), { i%4, ( i+1 )%4, 3-i%4 } } );
		Debug( 2 );
		m_collisionVoxels.Purge();

		Definitions( data );
		for ( int side = 0; side < 6; ++side )
		{
			m_ivUp = Axis( side );
			m_ivForward = Axis( ( side+1 )%3 );
			m_ivVoxelPos = Support( m_ivUp );
			m_bConnectionPointsNeedTransform = true;
			auto &groups = GetTransformedConnectionPriorities();
			QVector<Point> valid;
			for ( int p = 0; p < groups.Count(); ++p )
				for ( int n = 0; n < groups[p].Count(); ++n )
					if ( groups[p][n].IsValidPosition() ) valid.AddToTail( groups[p][n] );
			m_connectionPoints.Purge();
			m_bConnectionPointsNeedTransform = false;
			if ( valid.Count() )
			{
				auto &pt = valid[0];
				const auto &a = pt.m_start;
				const auto &b = pt.m_offset;
				if ( side == 0 ) Msg( "DEBUG_SOURCE a=%.5f,%.5f,%.5f dir=%d,%d,%d sign=%.5f,%.5f,%.5f b=%.5f,%.5f,%.5f dir=%d,%d,%d sides=%d,%d\n",
					a.m_vPos.v[0],a.m_vPos.v[1],a.m_vPos.v[2],a.m_ivDir.x(),a.m_ivDir.y(),a.m_ivDir.z(),
					a.m_vSignageOffset.v[0],a.m_vSignageOffset.v[1],a.m_vSignageOffset.v[2],
					b.m_vPos.v[0],b.m_vPos.v[1],b.m_vPos.v[2],b.m_ivDir.x(),b.m_ivDir.y(),b.m_ivDir.z(),
					a.m_planeSide,b.m_planeSide );
				QVector<Point> one;
				one.AddToTail( pt );
				SetTransformedConnectionPoints( one, 0 );
				Debug( 4+side*2 );
				pt.m_pConnectedItem = this;
				SetTransformedConnectionPoints( valid, 0 );
				Debug( 5+side*2 );
			}
		}
	}

	void Collisions()
	{
		PlacementProbe other;
		Voxel obstacle;
		obstacle.m_fCollisionTypeFlags = 1;
		QVector<CollisionEntry_t> entries;
		entries.AddToTail( { &other, &obstacle } );
		const double saved = g_flCurTime;
		const int origin = CVoxelTestChamber::GridOrigin;
		for ( int i = 0; i < 4; ++i )
		{
			auto cell = Support( Axis( 2 ) );
			if ( i == 0 ) cell = { 2,2,1 };
			if ( i > 1 ) cell -= Axis( 2 );
			auto &slot = g_TestChamber.m_extraVoxelData[origin+cell.x()][origin+cell.y()][origin+cell.z()].entries;
			auto *savedSlot = slot;
			slot = &entries;
			m_collisionVoxels.EnsureCount( 1 );
			auto &v = m_collisionVoxels[0];
			obstacle.m_ivPos = v.m_ivPos = cell;
			v.m_fCollisionFlags = 1;
			v.m_bIsEmbedded = i == 3;
			m_bCollisionVoxelsNeedTransform = false;
			for ( int mode = 0; mode < 6; ++mode )
			{
				g_flCurTime = mode < 4 ? 0 : .25;
				m_fInvalidFlags = mode == 0 ? 0 : mode == 1 ? 1u << INVALID_NO_CONNECTIONS : 1u << INVALID_POSITION;
				BeginDebugCapture( 20 + i*6 + mode );
				RenderCollision( ( mode & 1 ) != 0 );
				EndDebugCapture();
			}
			slot = savedSlot;
		}
		g_flCurTime = saved;
	}

	static void Check()
	{
		ItemData data = {};
		ItemDebugProbe item;
		item.SetNewItemType( &data );
		auto &flags = GetViewport()->m_iEnabledGeometryTypes;
		auto saved = flags;
		item.Geometry( data );
		item.Collisions();
		flags = saved;
	}
};
