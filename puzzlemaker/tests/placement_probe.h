#pragma once
#include "../itembarrier.h"

// Run after export in the isolated editor session. The last check adds
// a glass barrier to the temporary puzzle, which is discarded on exit.
struct PlacementProbe : CEditorItemBase
{
	using ItemData = CEditorItemFactory::ItemData;
	using Voxel = CEditorItemFactory::OccupiedVoxel;
	static unsigned Mix( unsigned hash, unsigned value ) { return ( hash ^ value ) * 16777619u; }
	static unsigned Mix( unsigned hash, const IntVector3D &v )
	{
		return Mix( Mix( Mix( hash, v.x() ), v.y() ), v.z() );
	}
	static IntVector3D Axis( int side )
	{
		int n = side < 3 ? 1 : -1;
		return IntVector3D( side%3 == 0 ? n : 0, side%3 == 1 ? n : 0, side%3 == 2 ? n : 0 );
	}

	static IntVector3D Support( const IntVector3D &normal )
	{
		// Start at a known open cell in the seeded puzzle.
		IntVector3D cell( 2,2,1 );
		for ( int i = 0; i < 25 && !g_TestChamber.IsSolid( cell - normal ); ++i ) cell -= normal;
		return cell;
	}

	unsigned State( unsigned hash ) const
	{
		hash = Mix( Mix( Mix( hash, m_ivUp ), m_ivForward ), m_ivAng );
		hash = Mix( hash, m_ivVoxelPos );
		for ( float f : m_vecLocalPos.v ) hash = Mix( hash, int( f*4096 + ( f < 0 ? -0.5f : 0.5f ) ) );
		return Mix( hash, m_bCollisionVoxelsNeedTransform );
	}

	void Faces( ItemData &data )
	{
		for ( int side = 0; side < 6; ++side )
		{
			auto normal = Axis( side );
			auto cell = Support( normal );
			for ( int mode = 0; mode < 4; ++mode )
			{
				data.m_desiredOrientation = DesiredOrientation_t( mode );
				unsigned hash = 2166136261u;
				int accepted = 0;
				for ( int a = 0; a < 6; ++a )
				for ( int b = 0; b < 6; ++b )
				{
					if ( a%3 == b%3 ) continue;
					m_ivUp = Axis( a );
					m_ivForward = Axis( b );
					m_vecLocalPos = QVector3D{ 0.125f,-0.25f,0.375f };
					m_bCollisionVoxelsNeedTransform = false;
					SetValidPos( cell, normal );
					if ( m_ivUp == normal && GetVoxelPos() == cell ) ++accepted;
					hash = State( hash );
				}
				Msg( "LINKED_PLACE side=%d mode=%d accepted=%d hash=%08x\n", side, mode, accepted, hash );
			}
		}

		data.m_desiredOrientation = DESIRES_ANYTHING;
		for ( int mask = 0; mask < 8; ++mask )
		{
			data.m_invalidSurfaces = mask;
			unsigned hash = 2166136261u;
			for ( int i = 0; i < 6; ++i )
			{
				m_ivUp = Axis( i );
				m_ivForward = Axis( ( i+1 )%3 );
				m_vecLocalPos = {};
				IntVector3D corner;
				hash = Mix( hash, TryToAnchor( corner ) );
				SetValidPos( corner, IntVector3D() );
				hash = State( hash );
			}
			Msg( "LINKED_PLACE fallback=%d hash=%08x\n", mask, hash );
		}
		data.m_invalidSurfaces = 0;
	}

	void Cells( ItemData &data )
	{
		auto &source = data.m_occupiedVoxels;
		source.EnsureCount( 2 );
		source[0].m_ivPos = IntVector3D( 1,-2,3 );
		source[0].m_bIsEmbedded = true;
		source[0].m_bIsAnchor = false;
		source[1].m_ivPos = IntVector3D( -2,1,0 );
		source[1].m_fCollisionFlags = 0x21;
		source[1].m_fCollisionTypeFlags = 0x84;
		for ( int i = 0; i < 6; ++i )
			source[1].m_occupiedSurfaces.AddToTail( { Axis( i ), IntVector3D( i%4, ( i+1 )%4, 3-i%4 ) } );

		m_ivVoxelPos = IntVector3D( 5,4,3 );
		const float heights[] = { -0.5f, 0, 1.0f/3.0f, 0.333334f, 0.5f };
		for ( int i = 0; i < 5; ++i )
		{
			unsigned hash = 2166136261u;
			int faces = 0;
			for ( int a = 0; a < 6; ++a )
			for ( int b = 0; b < 6; ++b )
			{
				if ( a%3 == b%3 ) continue;
				m_ivUp = Axis( a );
				m_ivForward = Axis( b );
				m_vecLocalPos = m_ivUp.ToQVector3D();
				for ( float &value : m_vecLocalPos.v ) value *= heights[i];
				InvalidateTransforms();
				const auto &cells = *GetTransformedCollisionVoxels();
				hash = Mix( hash, cells.Count() );
				for ( int j = 0; j < cells.Count(); ++j )
				{
					const auto &v = cells[j];
					hash = Mix( hash, v.m_ivPos );
					hash = Mix( hash, v.m_bOccupiesEntireVoxel + 2*v.m_bIsEmbedded + 4*v.m_bIsAnchor );
					hash = Mix( Mix( hash, v.m_fCollisionFlags ), v.m_fCollisionTypeFlags );
					for ( int n = 0; n < v.m_occupiedSurfaces.Count(); ++n )
					{
						const auto &face = v.m_occupiedSurfaces[n];
						hash = Mix( Mix( hash, face.m_ivNormal ), face.m_ivPos );
						++faces;
					}
				}
			}
			Msg( "LINKED_PLACE height=%d faces=%d hash=%08x\n", i, faces, hash );
		}
	}

	void Conflicts()
	{
		const IntVector3D cell( 2,2,1 );
		QVector<Voxel> cells;
		cells.AddToTail();
		cells[0].m_ivPos = cell;
		cells[0].m_fCollisionFlags = 1;
		SetTransformedCollisionVoxels( cells );
		PlacementProbe other;
		Voxel embedded, obstacle;
		embedded.m_ivPos = obstacle.m_ivPos = cell;
		embedded.m_bIsEmbedded = true;
		obstacle.m_fCollisionTypeFlags = 1;
		QVector<CollisionEntry_t> entries;
		entries.AddToTail( { this, &embedded } );
		entries.AddToTail( { &other, &obstacle } );
		// Substitute one cell for the duration of a synchronous query.
		const int origin = CVoxelTestChamber::GridOrigin;
		auto &slot = g_TestChamber.m_extraVoxelData[origin+cell.x()][origin+cell.y()][origin+cell.z()].entries;
		auto *previous = slot;
		slot = &entries;
		QVector<IntVector3D> invalid;
		GetInvalidPositions( invalid );
		slot = previous;
		Msg( "LINKED_PLACE conflicts=%d duplicate=%d\n", invalid.Count(),
			invalid.Count() == 2 && invalid[0] == cell && invalid[1] == cell );
	}

	void Barrier( ItemData &data )
	{
		IntVector3D pos( 2,3,0 );
		auto *barrier = static_cast<CItemBarrierAnchor *>( g_ItemManager.CreateItem(
			QString( "ITEM_BARRIER" ), pos, IntVector3D() ) );
		if ( !barrier ) return;
		if ( !barrier->IsFullyFormed() ) barrier->CreateSubItems();
		barrier->InvalidateTransforms();
		barrier->GetTransformedCollisionVoxels();
		m_ivUp = barrier->GetForward();
		m_ivVoxelPos = pos;
		const float offsets[] = { 0, 0, 0.41f, 0.43f, -0.59f };
		for ( int i = 0; i < 5; ++i )
		{
			data.m_bCanAnchorOnBarriers = i != 0;
			m_vecLocalPos = m_ivUp.ToQVector3D();
			for ( float &value : m_vecLocalPos.v ) value *= offsets[i];
			m_bCollisionVoxelsNeedTransform = false;
			float distance = 99;
			bool hit = FindNearestBarrier( &distance );
			ReAnchorOntoBarrier();
			Msg( "LINKED_PLACE barrier=%d hit=%d distance=%.3f local=%.3f dirty=%d\n",
				i, hit, distance, m_vecLocalPos.v[0], m_bCollisionVoxelsNeedTransform );
		}
	}

	static void Check()
	{
		ItemData data = {};
		PlacementProbe item;
		item.SetNewItemType( &data );
		item.Faces( data );
		item.Cells( data );
		item.Conflicts();
		item.Barrier( data );
	}
};
