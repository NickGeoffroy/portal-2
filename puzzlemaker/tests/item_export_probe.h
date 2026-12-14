#pragma once
#include "placement_probe.h"

// Run after the seeded chamber export. Writing VMF consumes face and entity
// IDs, so discard this test chamber after the probes finish.
struct ItemExportProbe : PlacementProbe
{
	static unsigned Hash( const QString &text )
	{
		unsigned hash = 2166136261u;
		for ( int i = 0; i < text.Length(); ++i ) hash = Mix( hash, (unsigned char)text.Get()[i] );
		return hash;
	}

	void Compare( int index, int up, int forward )
	{
		m_ivUp = Axis( up );
		m_ivForward = Axis( forward );
		m_bCollisionVoxelsNeedTransform = true;
		ExportLimitData_t estimate = {}, written = {};
		ExportWorldSolidsForItem( estimate, nullptr );
		ExportOverlays( estimate, nullptr );
		QString solids, overlays;
		ExportWorldSolidsForItem( written, &solids );
		ExportOverlays( written, &overlays );
		bool match = estimate.m_nBrushCount == written.m_nBrushCount &&
			estimate.m_nBrushSideCount == written.m_nBrushSideCount &&
			estimate.m_nOverlayCount == written.m_nOverlayCount &&
			estimate.m_nEntityCount == written.m_nEntityCount;
		Msg( "LINKED_ITEM_EXPORT i=%d axes=%d,%d brushes=%d sides=%d overlays=%d entities=%d estimate=%d solids=%d,%08x decals=%d,%08x\n",
			index, up, forward, written.m_nBrushCount, written.m_nBrushSideCount,
			written.m_nOverlayCount, written.m_nEntityCount, match,
			solids.Length(), Hash( solids ), overlays.Length(), Hash( overlays ) );
	}

	static void Check()
	{
		ItemData data = {};
		ItemExportProbe item;
		item.SetNewItemType( &data );
		item.m_ivVoxelPos = IntVector3D( 2,2,2 );
		item.Compare( 0, 2,0 );

		auto &cells = data.m_occupiedVoxels;
		cells.EnsureCount( 2 );
		cells[0].m_ivPos = IntVector3D( 0,0,0 );
		cells[1].m_ivPos = IntVector3D( 0,0,-1 );
		auto &solids = data.m_embedSolids;
		solids.AddToTail( { { 64,64,128 }, { 128,128,4 }, GRID_DEFAULT } );
		item.Compare( 1, 2,0 ); // A definition alone cannot create a hull.
		cells[1].m_bIsEmbedded = true;
		solids.RemoveAll();
		item.Compare( 2, 2,0 );

		solids.AddToTail( { { 64,64,128 }, { 128,128,4 }, GRID_DEFAULT } );
		solids.AddToTail( { { 24,88,120 }, { 32,64,8 }, GRID_SMALL } );
		data.m_overlays.AddToTail( { QString( "test/tile" ), QString( "center" ), { 64,64,0 }, { 64,64,0 }, 0 } );
		data.m_overlays.AddToTail( { QString( "test/stripe" ), QString( "corner" ), { 40,80,0 }, { 16,32,0 }, 90 } );
		int index = 3;
		for ( int up = 0; up < 6; ++up )
		for ( int forward = 0; forward < 6; ++forward )
			if ( up%3 != forward%3 ) item.Compare( index++, up, forward );

		auto &goo = g_TestChamber.voxels[2][2][3].m_gooState;
		const auto saved = goo;
		goo = GOO_FILLED;
		item.Compare( index, 2,0 );
		goo = saved;
	}
};
