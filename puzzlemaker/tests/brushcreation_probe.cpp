#include "../brushcreation.h"
#include "../batchgeometry.h"
#include "export_helpers.h"
#include "item_base_probe.h"
#include <new>
#include <string.h>

static QVector<CEditorItemFactory::OccupiedVoxel> voxels;
unsigned CEditorItemBase::GetID() const { return m_ID; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
const QVector<CEditorItemFactory::OccupiedVoxel> *CEditorItemBase::GetTransformedCollisionVoxels() { return &voxels; }

unsigned CVoxelTestChamber::GetExportIDForVoxelSurface( int x, int y, int z, Orientation_t side )
{
	printf( "surface %d %d %d %d\n", x, y, z, side );
	return 9000 + side;
}
unsigned CVoxelTestChamber::AddAdditionalFace( const IntVector3D &p, Orientation_t side )
{
	printf( "additional %d %d %d %d\n", p.x(), p.y(), p.z(), side );
	return 9100 + side;
}
bool CVoxelTestChamber::IsPortalableSide( const IntVector3D &p, Orientation_t side )
{
	printf( "portalable %d %d %d %d\n", p.x(), p.y(), p.z(), side );
	return side == ORIENTATION_Y_NEG || side == ORIENTATION_Z_POS;
}
bool CVoxelTestChamber::HasSmallGridItem( const IntVector3D &p, Orientation_t side )
{
	printf( "small %d %d %d %d\n", p.x(), p.y(), p.z(), side );
	return side == ORIENTATION_Y_NEG;
}
bool CVoxelTestChamber::IsGoo( const IntVector3D &p )
{
	printf( "goo %d %d %d\n", p.x(), p.y(), p.z() );
	return p.z() == 0;
}
QString CVoxelTestChamber::GetSurfaceMaterial( Orientation_t side, bool portalable, MaterialGridType_t grid )
{
	QString material;
	material.Format( "test/side_%d_%d_%d", side, portalable, grid );
	return material;
}

static void Dump( CExportSolid &solid )
{
	ExportLimitData_t limits = {};
	QString output;
	solid.Export( limits, &output );
	printf( "solid %d %d\n%s", limits.m_nBrushCount, limits.m_nBrushSideCount, output.Get() );
}

static void Brushes()
{
	const IntVector3D dirs[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
	const IntVector3D pos( 32, -128, 77 ), voxel( 2, 1, 4 ), size( 32, 96, 7 );
	const QString tile( "test/tile" );
	for ( const auto &n : dirs )
	{
		const auto &f = GetForwardForEmbeddingHullPlane( n );
		printf( "forward %d %d %d\n", f.x(), f.y(), f.z() );
		for ( const auto &axis : dirs )
		{
			if ( IntVector3D::dotProduct( axis, n ) ) continue;
			CExportSolid pedestal, trigger;
			GeneratePedestalSolid( pos, n, axis, size, pedestal );
			GenerateInvisibleTriggerSolid( pos, n, axis, size, trigger );
			Dump( pedestal );
			Dump( trigger );
		}
		const IntVector3D sizes[] = { {128,128,4}, {128,64,8}, {64,128,4} };
		for ( const auto &dimensions : sizes )
		{
			CExportSolid hull;
			GenerateEmbeddingHullSolid( pos, n, f, dimensions, tile, voxel, hull );
			Dump( hull );
		}
		CExportSolid flip, fizzler;
		GenerateFlipPanelBrush( pos, n, f, size, voxel, flip );
		GenerateFizzlerSolid( pos, n, f, size, tile, fizzler );
		Dump( flip );
		Dump( fizzler );
		for ( int i = 0; i < 2; ++i )
		{
			CExportSolid barrier, field;
			GenerateBarrierSolid( pos, n, f, {{128, 256, 0.5f}}, tile, barrier, i ? ALIGN_GLASS : ALIGN_GRATING );
			GenerateLaserFieldSolid( pos, n, f, size, tile, field, i != 0 );
			Dump( barrier );
			Dump( field );
		}
	}
}

static void Volumes()
{
	const IntVector3D a( 1, 4, 3 ), b( 2, 1, 2 );
	ExportLimitData_t limits = {};
	QString output;
	for ( int i = 0; i < 4; ++i ) CreateGooSolid( a, b, ( i & 1 ) != 0, i > 1, limits, &output );
	CreateGooTrigger( b, a, 0.23f, limits, &output );
	CreateGooTrigger( b, b, 0.5f, limits, &output );
	CreateGooTrigger( a, a, 0, limits, nullptr );
	printf( "goo limits %d %d\n%s", limits.m_nBrushCount, limits.m_nBrushSideCount, output.Get() );

	CEditorItemBase item, other;
	GenerateEmbeddingHull( &item, limits, &output );
	voxels.SetCount( 3 );
	for ( int i = 0; i < 3; ++i )
	{
		voxels[i].m_ivPos = IntVector3D( i, 0, 1 );
		voxels[i].m_bIsEmbedded = i < 2;
	}
	// The middle voxel contains two collision entries. Only one belongs to
	// the tested item, so skip the interior face even when it appears last.
	QVector<CollisionEntry_t> entries[3];
	const int base = CVoxelTestChamber::GridOrigin;
	for ( int i = 0; i < 3; ++i )
	{
		if ( i ) entries[i].AddToTail( { &other, &voxels[i] } );
		if ( i < 2 ) entries[i].AddToTail( { &item, &voxels[i] } );
		g_TestChamber.m_extraVoxelData[base+i][base][base+1].entries = &entries[i];
	}
	limits = {};
	output = QString();
	GenerateEmbeddingHull( &item, limits, &output );
	printf( "hull limits %d %d\n%s", limits.m_nBrushCount, limits.m_nBrushSideCount, output.Get() );
	if ( limits.m_nBrushCount != 10 ) abort();
	for ( int i = 0; i < 3; ++i ) g_TestChamber.m_extraVoxelData[base+i][base][base+1].entries = nullptr;
}

#include "viewport_fixture.h"
static CQP2EditorViewport viewport;
CQP2EditorViewport *GetViewport() { puts( "viewport" ); return &viewport; }
void glEnable( int mode ) { printf( "enable %x\n", mode ); }
void glBindTexture( int mode, int texture ) { printf( "bind %x %d\n", mode, texture ); }
void glBegin( int kind, int count ) { printf( "begin %x %d\n", kind, count ); }
void qglColor( const QColor &c ) { printf( "color %08x\n", c.rgba ); }
void glTexCoord2f( float u, float v ) { printf( "uv %g %g\n", u, v ); }
void glVertex3f( float x, float y, float z ) { printf( "vertex %g %g %g\n", x, y, z ); }
void glEnd() { puts( "end" ); }
void glDisable( int mode ) { printf( "disable %x\n", mode ); }

class BatchGeometryProbe
{
	static void Exercise( CBatchGeometry &batch )
	{
		printf( "batch %d %d\n", batch.vertsPerItem, batch.lists.Count() );
		if ( !batch.lists.Count() ) return;
		const QVector3D points[4] = { {{-1,2,3}}, {{4,-5,6}}, {{7,8,-9}}, {{10,11,12}} };
		const float uv[4][2] = { {0,0}, {.25f,1}, {.75f,1}, {1,.125f} };
		int last = batch.lists.Count() - 1;
		batch.AddQuad( points, QColor( 0x11223344 ), QColor( 0xaa0000ff ), uv, last );
		for ( int i = 0; i < 5; ++i ) batch.lists[last][0].colors[i] = QColor( 0x55223300u + i );
		batch.SetTextureCount( last + 3 );
		batch.SetTextureCount( last + 1 );
		batch.AddQuad( points, QColor( 1 ), QColor( 2 ), uv, last );
		batch.Submit( last );
		printf( "remaining %d %d\n", batch.lists[last].Count(), batch.lists[last].NumAllocated() );
		batch.AddQuad( points, QColor( 3 ), QColor( 4 ), uv, last );
		batch.AddQuad( points, QColor( 5 ), QColor( 6 ) );
		batch.Draw();
	}
public:
	static void Run()
	{
		CBatchGeometryTrianglePrivate triangles;
		CBatchGeometryQuadPrivate quads;
		Exercise( triangles );
		Exercise( quads );
		const unsigned short counts[] = { 0, 1, 7, 257 };
		for ( auto count : counts )
		{
			using Map = CQP2EditorViewport::ResourceMap;
			auto *textures = new ( viewport.textureStorage ) Map(
				[]( const QString &a, const QString &b ) { return strcmp( a.Get(), b.Get() ) < 0; } );
			for ( int i = 0; i < count; ++i )
			{
				char key[16];
				sprintf( key, "%d", i );
				textures->Insert( QString( key ), i );
			}
			CBatchGeometrySurfaceTexturePrivate textured;
			Exercise( textured );
			textures->~Map();
		}
	}
};

int main()
{
	Brushes();
	Volumes();
	BatchGeometryProbe::Run();
	return 0;
}
