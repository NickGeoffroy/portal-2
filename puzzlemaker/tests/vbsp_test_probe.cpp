#include "../vbsp_test.h"
#define TEST_VBSP_SIDE_COUNTS
#include "export_helpers.h"
#include "tier1/KeyValues.h"
#include "tier1/utlbuffer.h"
#include "filesystem_passthru.h"

class ICvar;
ICvar *g_pCVar = nullptr;
QString basepath( "test/" );

class InstanceFiles : public CFileSystemPassThru
{
public:
	int reads = 0;
	bool ReadFile( const char *path, const char *, CUtlBuffer &data, int, int, FSAllocFunc_t ) override
	{
		++reads;
		printf( "read %s\n", path );
		const char *text = nullptr;
		if ( !strcmp( path, "test/sdk_content/maps/child.vmf" ) )
			text = "world { solid { side { plane \"(0 0 0) (0 1 0) (1 1 0)\" } } } "
				"entity { classname func_instance file detail.vmf }";
		if ( !strcmp( path, "test/sdk_content/maps/detail.vmf" ) )
			text = "entity { classname info_target } hidden { entity { classname info_target } }";
		if ( !strcmp( path, "test/sdk_content/maps/loop.vmf" ) )
			text = "entity { classname func_instance file loop.vmf }";
		if ( !text ) return false;
		data.Put( text, int( strlen( text ) ) );
		return true;
	}
};
static InstanceFiles files;
IFileSystem *g_pFullFileSystem = &files;

static void PrintWinding( winding_t *w )
{
	if ( !w ) { puts( "empty" ); return; }
	printf( "points %d capacity %d\n", w->count, w->capacity );
	for ( int i = 0; i < w->count; ++i )
		printf( "p %.8g %.8g %.8g\n", w->points[i].v[0], w->points[i].v[1], w->points[i].v[2] );
}

static void PrintBrush( mapbrush_t &brush )
{
	printf( "brush %d\n", brush.sides.Count() );
	for ( int i = 0; i < brush.sides.Count(); ++i )
	{
		const auto &side = brush.sides[i];
		const float *n = side.plane.normal.v;
		printf( "side %.7g %.7g %.7g %.7g flags %d %d %d\n", n[0], n[1], n[2],
			side.plane.distance, side.visible, side.bevel, side.thin );
		PrintWinding( side.winding );
	}
}

static void TestGeometry()
{
	const QVector3D normals[] = { {{1,0,0}}, {{0,-1,0}}, {{0,0,1}}, {{0,0,-1}}, {{.6f,.8f,0}}, {{0,.8f,-.6f}} };
	for ( auto normal : normals )
	{
		auto *w = BaseWindingForPlane( normal, 16 );
		PrintWinding( w );
		for ( auto cut : normals )
		{
			if ( !w ) break;
			ChopWindingInPlace( &w, cut, -32, .01f );
			PrintWinding( w );
		}
		if ( w ) FreeWinding( w );
	}
	const float offsets[] = { 0, .000001f, .0001f, .009f, .01f, .02f };
	for ( float f : offsets )
	{
		QVector3D n = {{-1+f,.0002f,0}};
		bool snapped = SnapVector( n );
		float distance = 10 + f;
		SnapPlane( n, distance, {{-10,1,1}}, {{-10,0,1}}, {{-10,0,0}} );
		plane_t p = { {{-1,0,0}}, 10 };
		printf( "snap %d %.8g %.8g %.8g %d %d\n", snapped, n.v[0], n.v[1], distance,
			NearEnough( n, p.normal, .01f ), PlaneEqual( &p, n, distance, .01f, .01f ) );
	}
	const float widths[] = { 8, 16, 16.01f, 20 };
	for ( float width : widths )
	{
		side_t side;
		auto *w = side.winding = AllocWinding( 3 );
		w->count = 3;
		w->points[0] = {{0,0,0}};
		w->points[1] = {{width,0,0}};
		w->points[2] = {{width,64,0}};
		SetBrushSideThickness( &side );
		printf( "thickness %g %d\n", width, side.thin );
		FreeWinding( w );
	}
	// A non-axial triangular face exercises the edge bevel pass separately
	// from the estimator's usual winding construction.
	mapbrush_t brush;
	brush.mins = {{0,0,0}};
	brush.maxs = {{32,32,32}};
	side_t side;
	auto *w = side.winding = AllocWinding( 3 );
	w->count = 3;
	w->points[0] = {{32,0,0}};
	w->points[1] = {{0,32,0}};
	w->points[2] = {{0,0,32}};
	side.plane = PlaneFromPoints( w->points[0], w->points[1], w->points[2] );
	brush.sides.AddToTail( side );
	AddBrushBevels( &brush );
	PrintBrush( brush );
	for ( auto n : normals )
	{
		for ( int i = 0; i < 4; ++i )
		{
			CExportSolid solid;
			QVector3D axis = n.v[2] ? QVector3D{{1,0,0}} : QVector3D{{0,0,1}};
			solid.GenerateRectangularSolid( {{-32,64,512}}, n, axis, {{128,96,4.f*i}}, i != 0 );
			printf( "budget %d %d\n", i, GetBrushSideCountFromSolid( &solid ) );
			mapbrush_t model;
			for ( const auto &face : solid.planes )
			{
				auto *p = face.m_vecPlanePoints;
				side_t s;
				s.plane = PlaneFromPoints( p[0], p[1], p[2] );
				model.sides.AddToTail( s );
			}
			MakeBrushWindings( &model );
			AddBrushBevels( &model );
			PrintBrush( model );
		}
	}
}

static void TestTree()
{
	auto *root = new KeyValues( "map" );
	const char *text = "world { solid { side { plane \"(0 0 0) (0 32 0) (32 32 0)\" } "
		"side { plane \"(32 0 0) (0 32 0) (0 0 32)\" } } } "
		"entity { classname func_instance file child.vmf } "
		"entity { classname func_instance file missing.vmf } "
		"hidden { entity { classname func_instance file child.vmf } } "
		"entity { classname info_target }";
	if ( !root->LoadFromBuffer( "scene", text ) ) abort();
	auto *tree = reinterpret_cast<CKeyValues *>( root );
	const char *names[] = { "world", "solid", "side", "plane", "classname", "hidden", "entity", "file" };
	for ( auto name : names )
		for ( int groups = 0; groups < 2; ++groups )
		{
			int total = GetKeyNameCountFromKeyValues( tree, QString( name ), groups != 0 );
			printf( "keys %s %d %d\n", name, groups, total );
		}
	printf( "total %d\n", GetBrushSideCountFromInstance( tree ) );
	root->deleteThis();
}

int main( int argc, char **argv )
{
	if ( argc == 2 && !strcmp( argv[1], "-guards" ) )
	{
		auto *root = new KeyValues( "map" );
		root->LoadFromBuffer( "scene", "entity { classname func_instance file loop.vmf } "
			"solid { side { plane invalid } }" );
		int count = GetBrushSideCountFromInstance( reinterpret_cast<CKeyValues *>( root ) );
		root->deleteThis();
		return count != 6 || files.reads != 1;
	}
	TestGeometry();
	TestTree();
	return 0;
}
