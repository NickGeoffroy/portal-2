#pragma once
#include "editoritemconnectionantline.h"

void GetXYonPlane( Orientation_t, IntVector3D &, IntVector3D & );
IntVector3D GetPositiveNormal( const IntVector3D & );
Orientation_t NormalSurface( const IntVector3D & );

namespace AntLineRouting
{
	inline IntVector3D Normal( Orientation_t side )
	{
		int sign = side < ORIENTATION_X_NEG ? 1 : -1;
		return IntVector3D( side % 3 == 0 ? sign : 0, side % 3 == 1 ? sign : 0, side % 3 == 2 ? sign : 0 );
	}

	inline int NeighborIndex( const AntLineNode_t &node, Orientation_t direction )
	{
		IntVector3D x, y;
		GetXYonPlane( node.m_pParentSurface->m_side, x, y );
		x = GetPositiveNormal( x );
		y = GetPositiveNormal( y );
		const IntVector3D axes[] = { x, y, -x, -y };
		const auto normal = Normal( direction );
		for ( int i = 0; i < 4; ++i )
			if ( axes[i] == normal ) return i;
		return -1;
	}

	inline bool OccupiedAlong( const AntLineNode_t &node, const IntVector3D &dir,
		const IntVector3D &x, const IntVector3D &y )
	{
		return ( node.m_bAntLineX && IntVector3D::dotProduct( dir, x ) ) ||
			( node.m_bAntLineY && IntVector3D::dotProduct( dir, y ) );
	}

	inline bool CanCross( const IntVector3D &dir, const AntLineNode_t &node, const AntLineNode_t &next )
	{
		const auto side = node.m_pParentSurface->m_side;
		IntVector3D x, y;
		GetXYonPlane( side, x, y );
		if ( OccupiedAlong( node, dir, x, y ) ) return false;
		// The Win32 editor checks both occupancy masks in the source basis.
		// On a fold it compares the outgoing normal with that same basis.
		const auto across = side == next.m_pParentSurface->m_side ? dir : Normal( side );
		IntVector3D nextX, nextY;
		GetXYonPlane( next.m_pParentSurface->m_side, nextX, nextY );
		return !OccupiedAlong( next, across, x, y );
	}

	// Process one entry per call so the chamber can budget work across frames.
	// Bucket indices are path costs. Equal-cost entries are visited newest first.
	inline void FloodMap( QVector<QVector<AntLineNode_t *>> &buckets, int &current, int &iterations, bool &done )
	{
		while ( current < buckets.Count() && !buckets[current].Count() ) ++current;
		if ( current == buckets.Count() )
		{
			done = true;
			return;
		}

		auto &bucket = buckets[current];
		auto *node = bucket.Tail();
		bucket.RemoveMultipleFromTail( 1 );
		++iterations;
		if ( node->m_bProcessed ) return; // A cheaper route reached this node first.

		const auto side = node->m_pParentSurface->m_side;
		const auto from = Normal( node->m_fromDir );
		IntVector3D x, y;
		GetXYonPlane( side, x, y );
		const IntVector3D axes[] = { x, y, -x, -y };
		for ( int i = 0; i < 4; ++i )
		{
			const auto &dir = axes[i];
			if ( from == -dir ) continue;
			auto *next = node->m_neighborNodes[i];
			const int cost = node->m_nCost + ( from == dir ? 1 : 10 );
			if ( !next || next->m_bProcessed || cost >= next->m_nCost || !CanCross( dir, *node, *next ) ) continue;

			const auto nextSide = next->m_pParentSurface->m_side;
			Orientation_t entry = INVALID_ORIENTATION;
			if ( side == nextSide ) entry = NormalSurface( dir );
			else if ( Normal( nextSide ) == -dir ) entry = side;
			else if ( Normal( nextSide ) == dir ) entry = NormalSurface( -Normal( side ) );
			if ( entry == INVALID_ORIENTATION ) continue;

			next->m_fromDir = entry;
			next->m_pFrom = node;
			next->m_nCost = cost;
			while ( buckets.Count() <= cost ) buckets.AddToTail();
			buckets[cost].AddToTail( next );
		}
		node->m_bProcessed = true;
	}
}
