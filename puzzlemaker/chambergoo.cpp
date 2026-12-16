#include "render_utils.h"
#include "utils.h"
#include "batchgeometry.h"

void glEnable( int );
void glDisable( int );
void glLoadName( unsigned );
void glPushName( unsigned );
void glPopName();

void CVoxelTestChamber::RenderGooSurfaces()
{
	auto *view = GetViewport();
	const auto &size = m_ivChamberSize;
	if ( view->m_iEnabledGeometryTypes & 8 )
	{
		glEnable( 0x444e4c42 );
		CBatchGeometrySubmitter<CBatchGeometryQuadPrivate> batch;
		const QColor goo( 0x96a79e81u );
		for ( int x = 0; x < size.x(); ++x )
			for ( int y = 0; y < size.y(); ++y )
				for ( int z = 0; z < size.z(); ++z )
				{
					const auto &cell = voxels[x][y][z];
					if ( !cell.drawDecorators || cell.m_gooState == GOO_NONE ) continue;
					const bool top = cell.m_gooState == GOO_TOP;
					const IntVector3D pos( x, y, z );
					for ( int i = 0; i < ORIENTATION_COUNT; ++i )
					{
						const auto side = Orientation_t( i );
						if ( top && side == ORIENTATION_Z_NEG ) continue;
						if ( !view->IsSurfaceVisible( pos, side, nullptr ) ) continue;
						const float height = top && i % 3 != 2 ? 0.75f : 1.f;
						IntVector3D u, v;
						GetXYonPlane( side, u, v );
						const auto p = GetQuadStartPosition( u, v, pos, side );
						QVector3D points[4];
						InitQuad( u, v, p.x(), p.y()+height, p.x()+1, p.y(), p.z()+0.001f, points );
						batch->AddQuad( points, goo, goo );
					}
				}
		glDisable( 0x444e4c42 );
	}

	// Picking uses the full cell above each top face, including hidden decorators.
	if ( !( view->m_iEnabledGeometryTypes & 32 ) ||
		( g_nOpState != VWPT_PRESS_PIECE && g_nOpState != VWPT_PRESS_PIECE_LOCK ) ) return;
	auto *item = g_ItemManager.GetSelectedItem();
	if ( !item || !item->m_pItemData->m_canAnchorOnGoo ) return;
	glLoadName( RENDER_NAME_SURFACE );
	IntVector3D u, v;
	GetXYonPlane( ORIENTATION_Z_POS, u, v );
	for ( int x = 0; x < size.x(); ++x )
		for ( int y = 0; y < size.y(); ++y )
			for ( int z = 0; z < size.z(); ++z )
			{
				if ( voxels[x][y][z].m_gooState != GOO_TOP ) continue;
				glPushName( ORIENTATION_Z_POS );
				glPushName( x );
				glPushName( y );
				glPushName( z + 1 );
				const auto p = GetQuadStartPosition( u, v, IntVector3D( x, y, z ), ORIENTATION_Z_POS );
				QVector3D points[4];
				InitQuad( u, v, p.x(), p.y()+1, p.x()+1, p.y(), p.z()+1, points );
				DrawQuad( points, QColor( 0xffffffffu ) );
				for ( int i = 0; i < 4; ++i ) glPopName();
			}
}
