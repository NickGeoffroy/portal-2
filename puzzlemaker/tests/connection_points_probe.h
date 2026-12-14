#pragma once
#include "placement_probe.h"

extern double g_flCurTime;
Orientation_t NormalSurface( const IntVector3D & );

// Synthetic definitions use real editor services but never register the
// test items with the chamber. Invoke before the temporary barrier is added.
struct ConnectionPointProbe : PlacementProbe
{
	using Source = CEditorItemFactory::ItemConnectionPoint_t;
	using Point = CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t;
	static unsigned MixPos( unsigned hash, const QVector3D &v )
	{
		for ( float f : v.v ) hash = Mix( hash, int( f*4096 + ( f < 0 ? -.5f : .5f ) ) );
		return hash;
	}

	static unsigned HashPoint( unsigned hash, const Point &p )
	{
		const auto &s = p.m_start;
		const auto &o = p.m_offset;
		hash = MixPos( MixPos( hash, s.m_vPos ), s.m_vSignageOffset );
		hash = Mix( Mix( Mix( hash, s.m_ivDir ), s.m_ivVoxelPos ), s.m_planeSide );
		hash = Mix( Mix( MixPos( hash, o.m_vPos ), o.m_ivDir ), o.m_ivVoxelPos );
		return Mix( Mix( Mix( hash, o.m_planeSide ), p.m_nGroupID ), p.m_pConnectedItem != nullptr );
	}

	static void Definitions( ItemData &data )
	{
		data.m_defaultProperties.SetLessFunc( DefLessFunc( ItemPropertyType_t ) );
		data.m_defaultProperties.Insert( ITEM_PROPERTY_TIMER_DELAY, QString( "17" ) );
		data.m_color = QColor( 0x13572468 );
		data.m_occupiedVoxels.AddToTail();
		data.m_connectionPriorities.EnsureCount( 3 );
		// Priority 1 is deliberately empty. At 7.5 the point lies exactly
		// on the boundary between the two start position rules.
		const float radial[] = { 5, 7.5f, 8, 10 };
		for ( int i = 0; i < 4; ++i )
		for ( int j = 0; j < 4; ++j )
		{
			Source point = {};
			point.m_ivDir = Axis( i < 2 ? i : i+1 );
			const auto d = point.m_ivDir.ToQVector3D();
			point.m_vPos = QVector3D{ 3.5f,3.5f,0 };
			for ( int k = 0; k < 2; ++k ) point.m_vPos.v[k] -= d.v[k]*( radial[j]-3.5f );
			point.m_vSignageOffset = point.m_vPos;
			point.m_vSignageOffset.v[0] += d.v[1];
			point.m_vSignageOffset.v[1] -= d.v[0];
			point.m_nGroupID = i;
			data.m_connectionPriorities[j < 2 ? 0 : 2].AddToTail( point );
		}
	}

	static void InitCases( ItemData &data )
	{
		for ( int h = 0; h <= HANDLE_CATAPULT; ++h )
		{
			if ( h == 1 ) data.subtypes.AddToTail();
			if ( h == 2 )
			{
				auto &models = data.subtypes[0].models;
				models.AddToTail();
				models[0].m_modelHandle = ModelHandle_t{ 37, 38, 39 };
			}
			data.m_handleType = HandleType_t( h );
			ConnectionPointProbe item;
			item.Initialize( 500+h, IntVector3D( 2,2,0 ), IntVector3D( 0,90,0 ), &data );
			Msg( "LINKED_POINTS handle=%d id=%u config=%d model=%u tint=%08x time=%d timer=%s cells=%d priorities=%d ready=%d\n",
				h, item.GetID(), item.m_nConfig, item.m_animation.model, item.m_renderColor.rgba,
				item.GetCreationTime() == float( g_flCurTime ), item.GetPropertyValue( ITEM_PROPERTY_TIMER_DELAY ).Get(),
				item.m_collisionVoxels.Count(), item.m_connectionPoints.Count(),
				!item.m_bConnectionPointsNeedTransform && !item.m_bCollisionVoxelsNeedTransform );
		}
	}

	void Routes( ItemData &data )
	{
		SetNewItemType( &data );
		for ( int a = 0; a < 6; ++a )
		for ( int b = 0; b < 6; ++b )
		{
			if ( a%3 == b%3 ) continue;
			m_ivUp = Axis( a );
			m_ivForward = Axis( b );
			for ( int scenario = 0; scenario < 3; ++scenario )
			{
				m_ivVoxelPos = scenario == 2 ? IntVector3D( 2,2,1 ) : Support( m_ivUp );
				if ( scenario == 1 )
					for ( int i = 0; i < 25 && !g_TestChamber.IsSolid( m_ivVoxelPos - m_ivForward ); ++i )
						m_ivVoxelPos -= m_ivForward;
				m_vecLocalPos = scenario == 2 ? QVector3D{ .125f,-.1875f,.0625f } : QVector3D{};
				m_bConnectionPointsNeedTransform = true;
				const auto &priorities = GetTransformedConnectionPriorities();
				unsigned hash = 2166136261u;
				int startBends = 0, endBends = 0, count = 0;
				for ( int i = 0; i < priorities.Count(); ++i )
				{
					hash = Mix( hash, priorities[i].Count() );
					for ( int j = 0; j < priorities[i].Count(); ++j )
					{
						const auto &p = priorities[i][j];
						hash = HashPoint( hash, p );
						startBends += p.m_start.m_planeSide != NormalSurface( m_ivUp );
						endBends += p.m_offset.m_planeSide != p.m_start.m_planeSide;
						++count;
					}
				}
				Msg( "LINKED_POINTS up=%d forward=%d case=%d count=%d bends=%d,%d hash=%08x\n",
					a,b,scenario,count,startBends,endBends,hash );
			}
		}
	}

	void Priorities()
	{
		ConnectionPointProbe other;
		for ( int priority = 0; priority < 3; ++priority )
		for ( int index = 0; index < 4; ++index )
		{
			for ( int i = 0; i < 3; ++i )
			{
				QVector<Point> points;
				for ( int j = 0; j < 4; ++j )
				{
					Point p = {};
					p.m_nGroupID = j == 2 ? 9 : 5;
					p.m_start.m_ivVoxelPos = IntVector3D( i,j,0 );
					points.AddToTail( p );
				}
				SetTransformedConnectionPoints( points, i );
			}
			ConnectItemToConnectionPoint( &other, priority, index );
			unsigned hash = 2166136261u;
			int attached = 0;
			for ( int i = 0; i < m_connectionPoints.Count(); ++i )
			{
				const auto &group = m_connectionPoints[i];
				hash = Mix( hash, group.Count() );
				for ( int j = 0; j < group.Count(); ++j )
				{
					hash = HashPoint( hash, group[j] );
					attached += group[j].m_pConnectedItem == &other;
				}
			}
			Msg( "LINKED_POINTS pick=%d,%d sizes=%d,%d,%d attached=%d hash=%08x\n", priority, index,
				m_connectionPoints[0].Count(), m_connectionPoints[1].Count(), m_connectionPoints[2].Count(), attached, hash );
		}
	}

	static void Check()
	{
		ItemData data = {};
		Definitions( data );
		InitCases( data );
		ConnectionPointProbe item;
		item.Routes( data );
		item.Priorities();
	}
};
