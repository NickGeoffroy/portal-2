#include "vbsp_test.h"
#include "mathlib/vector.h"
#include "tier1/KeyValues.h"
#include "tier1/utlbuffer.h"
#include "filesystem.h"
#include <float.h>
#include <math.h>

extern QString basepath;
QVector3D GetMins( const QVector3D &, const QVector3D & );
QVector3D GetMaxs( const QVector3D &, const QVector3D & );

winding_t *winding_pool[68] = {};

namespace
{
	Vector Vec( const QVector3D &v ) { return Vector( v.v[0], v.v[1], v.v[2] ); }
	QVector3D Point( const Vector &v ) { return {{v.x, v.y, v.z}}; }
	float Dot( const QVector3D &a, const QVector3D &b ) { return DotProduct( Vec( a ), Vec( b ) ); }

	struct WindingCleanup
	{
		~WindingCleanup()
		{
			for ( auto *head : winding_pool )
			{
				while ( head )
				{
					auto *next = head->next;
					delete[] head->points;
					delete head;
					head = next;
				}
			}
		}
	} cleanup;
}

void ClearBounds( QVector3D &mins, QVector3D &maxs )
{
	mins = {{FLT_MAX, FLT_MAX, FLT_MAX}};
	maxs = {{-FLT_MAX, -FLT_MAX, -FLT_MAX}};
}

winding_t *AllocWinding( int count )
{
	if ( count <= 0 ) return nullptr;
	winding_t *w = count < ARRAYSIZE( winding_pool ) ? winding_pool[count] : nullptr;
	if ( w ) winding_pool[count] = w->next;
	else
	{
		w = new winding_t;
		w->points = new QVector3D[count]();
		w->capacity = count;
	}
	w->count = 0;
	w->next = nullptr;
	return w;
}

void FreeWinding( winding_t *w )
{
	if ( !w ) return;
	if ( unsigned( w->capacity ) >= ARRAYSIZE( winding_pool ) )
	{
		delete[] w->points;
		delete w;
		return;
	}
	w->next = winding_pool[w->capacity];
	winding_pool[w->capacity] = w;
}

mapbrush_t::~mapbrush_t()
{
	for ( int i = 0; i < sides.Count(); ++i ) FreeWinding( sides[i].winding );
}

void ChopWindingInPlace( winding_t **input, const QVector3D &normal, float distance, float epsilon )
{
	winding_t *w = *input;
	if ( !w ) return;
	enum { Front, Back, On };
	struct PointSide { float distance; int side; };
	CUtlVectorFixedGrowable<PointSide, 68> points;
	points.SetCount( w->count + 1 );
	bool front = false, back = false;
	for ( int i = 0; i < w->count; ++i )
	{
		float d = Dot( w->points[i], normal ) - distance;
		points[i].distance = d;
		points[i].side = d > epsilon ? Front : d < -epsilon ? Back : On;
		front |= points[i].side == Front;
		back |= points[i].side == Back;
	}
	if ( !front )
	{
		FreeWinding( w );
		*input = nullptr;
		return;
	}
	if ( !back ) return;
	points[w->count] = points[0];
	// Clipping a convex polygon can add at most one vertex.
	auto *out = AllocWinding( w->count + 4 );
	for ( int i = 0; i < w->count; ++i )
	{
		const auto &a = w->points[i];
		const auto &b = w->points[( i + 1 ) % w->count];
		if ( points[i].side != Back ) out->points[out->count++] = a;
		if ( points[i].side == On || points[i+1].side == On || points[i].side == points[i+1].side ) continue;
		float t = points[i].distance / ( points[i].distance - points[i+1].distance );
		auto &p = out->points[out->count++];
		for ( int j = 0; j < 3; ++j )
			p.v[j] = normal.v[j] == 1 ? distance : normal.v[j] == -1 ? -distance :
				a.v[j] + t * ( b.v[j] - a.v[j] );
	}
	FreeWinding( w );
	*input = out;
}

void SetBrushSideThickness( side_t *side )
{
	const auto &w = *side->winding;
	side->thin = false;
	for ( int i = 0; i < w.count; ++i )
	{
		Vector edge = Vec( w.points[i] ) - Vec( w.points[( i + 1 ) % w.count] );
		if ( edge.LengthSqr() - 256.f < 0.001 )
		{
			side->thin = true;
			break;
		}
	}
}

bool SnapVector( QVector3D &v )
{
	for ( int i = 0; i < 3; ++i )
	{
		if ( fabsf( fabsf( v.v[i] ) - 1.f ) < 0.00001 )
		{
			float sign = v.v[i] < 0 ? -1.f : 1.f;
			v = {};
			v.v[i] = sign;
			return true;
		}
	}
	return false;
}

bool PlaneEqual( plane_t *plane, QVector3D &normal, float distance, float normalEpsilon, float distanceEpsilon )
{
	for ( int i = 0; i < 3; ++i )
		if ( fabsf( plane->normal.v[i] - normal.v[i] ) >= normalEpsilon ) return false;
	return fabsf( plane->distance - distance ) < distanceEpsilon;
}

void SnapPlane( QVector3D &normal, float &distance, const QVector3D &a, const QVector3D &b, const QVector3D &c )
{
	if ( SnapVector( normal ) )
		distance = DotProduct( Vec( normal ), ( Vec( a ) + Vec( b ) + Vec( c ) ) * ( 1.f / 3.f ) );
	float rounded = float( int( distance + ( distance < 0 ? -0.5f : 0.5f ) ) );
	if ( fabsf( distance - rounded ) < 0.01f ) distance = rounded;
}

winding_t *BaseWindingForPlane( const QVector3D &normal, float distance )
{
	int major = 0;
	for ( int i = 1; i < 3; ++i )
		if ( fabsf( normal.v[i] ) > fabsf( normal.v[major] ) ) major = i;
	Vector n = Vec( normal ), up( 0, 0, 0 );
	up[major == 2 ? 0 : 2] = 1;
	up -= n * DotProduct( n, up );
	VectorNormalize( up );
	Vector center = n * distance, right = up.Cross( n ) * 65536.f;
	up *= 65536.f;
	auto *w = AllocWinding( 4 );
	w->points[0] = Point( center - right + up );
	w->points[1] = Point( center + right + up );
	w->points[2] = Point( center + right - up );
	w->points[3] = Point( center - right - up );
	w->count = 4;
	return w;
}

plane_t CreateNewFloatPlane( QVector3D &normal, float distance ) { return { normal, distance }; }

plane_t PlaneFromPoints( const QVector3D &a, const QVector3D &b, const QVector3D &c )
{
	Vector n = ( Vec( a ) - Vec( b ) ).Cross( Vec( c ) - Vec( b ) );
	VectorNormalize( n );
	QVector3D normal = Point( n );
	float distance = Dot( normal, a );
	SnapPlane( normal, distance, a, b, c );
	return CreateNewFloatPlane( normal, distance );
}

bool MakeBrushWindings( mapbrush_t *brush )
{
	ClearBounds( brush->mins, brush->maxs );
	auto &sides = brush->sides;
	for ( int i = 0; i < sides.Count(); ++i )
	{
		auto &side = sides[i];
		const auto &plane = side.plane;
		auto *w = BaseWindingForPlane( plane.normal, plane.distance );
		// The Win32 estimator clips against the current face's inverse for
		// each other non-bevel side. This affects the editor's budget totals.
		for ( int j = 0; j < sides.Count() && w; ++j )
			if ( i != j && !sides[j].bevel )
				ChopWindingInPlace( &w, Point( -Vec( plane.normal ) ), -plane.distance, .01f );
		FreeWinding( side.winding );
		side.winding = w;
		if ( !w ) continue;
		side.visible = true;
		for ( int j = 0; j < w->count; ++j )
		{
			brush->mins = GetMins( w->points[j], brush->mins );
			brush->maxs = GetMaxs( w->points[j], brush->maxs );
		}
		SetBrushSideThickness( &side );
	}
	return true;
}

static bool CanAddBevel( mapbrush_t *brush, QVector3D normal, float distance )
{
	for ( int i = 0; i < brush->sides.Count(); ++i )
	{
		auto &side = brush->sides[i];
		if ( PlaneEqual( &side.plane, normal, distance, .01f, .01f ) ) return false;
		const auto *w = side.winding;
		if ( !w ) continue;
		for ( int j = 0; j < w->count; ++j )
			if ( Dot( w->points[j], normal ) - distance > 0.1 ) return false;
	}
	return true;
}

static void AppendBevel( mapbrush_t *brush, const QVector3D &normal, float distance )
{
	side_t side;
	side.plane = {normal, distance};
	side.bevel = true;
	brush->sides.AddToTail( side );
}

void AddBrushBevels( mapbrush_t *brush )
{
	const Vector axes[] = { {1,0,0}, {0,1,0}, {0,0,1} };
	auto &sides = brush->sides;
	// Place the six axial faces in -X,+X,-Y,+Y,-Z,+Z order.
	int index = 0;
	for ( const auto &axis : axes ) for ( int sign = -1; sign <= 1; sign += 2 )
	{
		QVector3D normal = Point( axis * sign );
		int match = 0;
		while ( match < sides.Count() && !NearEnough( sides[match].plane.normal, normal, .01f ) ) ++match;
		if ( match == sides.Count() )
			AppendBevel( brush, normal, Dot( normal, sign > 0 ? brush->maxs : brush->mins ) );
		if ( match != index )
		{
			side_t temp = sides[match];
			sides[match] = sides[index];
			sides[index] = temp;
		}
		++index;
	}
	for ( int i = 6; i < sides.Count(); ++i )
	{
		const auto *w = sides[i].winding;
		if ( !w ) continue;
		for ( int j = 0; j < w->count; ++j )
		{
			const auto &p = w->points[j];
			Vector edge = Vec( p ) - Vec( w->points[( j + 1 ) % w->count] );
			if ( edge.LengthSqr() < .25f ) continue;
			VectorNormalize( edge );
			auto direction = Point( edge );
			if ( SnapVector( direction ) ) continue;
			for ( const auto &axis : axes ) for ( int sign = -1; sign <= 1; sign += 2 )
			{
				Vector n = edge.Cross( axis * sign );
				if ( n.LengthSqr() < .25f ) continue;
				VectorNormalize( n );
				const float d = DotProduct( n, Vec( p ) );
				if ( CanAddBevel( brush, Point( n ), d ) ) AppendBevel( brush, Point( n ), d );
			}
		}
	}
}

static void AddPlane( mapbrush_t &brush, const QVector3D *points )
{
	side_t side;
	side.plane = PlaneFromPoints( points[0], points[1], points[2] );
	brush.sides.AddToTail( side );
}

static int CountSides( mapbrush_t &brush )
{
	MakeBrushWindings( &brush );
	AddBrushBevels( &brush );
	return brush.sides.Count();
}

int GetBrushSideCountFromSolid( CExportSolid *solid )
{
	if ( !solid->m_bBeveled ) return 6;
	mapbrush_t brush;
	for ( auto &face : solid->planes ) AddPlane( brush, face.m_vecPlanePoints );
	return CountSides( brush );
}

static int CountSolid( KeyValues *solid )
{
	mapbrush_t brush;
	for ( auto *side = solid->GetFirstSubKey(); side; side = side->GetNextKey() )
	{
		if ( !( QString( "side" ) == side->GetName() ) ) continue;
		QVector3D p[3];
		if ( sscanf( side->GetString( "plane", "" ), "(%f %f %f) (%f %f %f) (%f %f %f)",
			&p[0].v[0], &p[0].v[1], &p[0].v[2], &p[1].v[0], &p[1].v[1], &p[1].v[2],
			&p[2].v[0], &p[2].v[1], &p[2].v[2] ) != 9 )
		{
			Warning( "Failed to read plane.\n" );
			continue;
		}
		AddPlane( brush, p );
	}
	return CountSides( brush );
}

// Only reject cycles along the current chain. Two placements of the same
// instance in separate branches each contribute to the budget.
struct InstancePath
{
	const char *file;
	const InstancePath *parent;
};

static bool AlreadyLoading( const InstancePath *path, const char *file )
{
	for ( ; path; path = path->parent )
		if ( !V_stricmp( path->file, file ) ) return true;
	return false;
}

// A null name requests the side budget. Otherwise count matching keys,
// optionally excluding leaf values. Hidden groups are skipped in both modes.
static int CountKeys( KeyValues *key, const QString *name, bool groupsOnly, int depth, const InstancePath *loading = nullptr )
{
	if ( depth > 64 ) return 0;
	int count = 0;
	for ( ; key; key = key->GetNextKey() )
	{
		QString type( key->GetName() );
		if ( type == "hidden" ) continue;
		auto *child = key->GetFirstSubKey();
		if ( !child && groupsOnly ) continue;
		if ( child ) count += CountKeys( child, name, groupsOnly, depth + 1, loading );
		if ( type == "entity" && QString( key->GetString( "classname", "" ) ) == "func_instance" )
		{
			QString path = basepath;
			path += "sdk_content/maps/";
			path += key->GetString( "file", "" );
			CUtlBuffer data;
			InstancePath current = { path.Get(), loading };
			if ( g_pFullFileSystem && !AlreadyLoading( loading, current.file ) &&
				g_pFullFileSystem->ReadFile( current.file, nullptr, data ) )
			{
				data.SetBufferType( true, true );
				auto *instance = new KeyValues( "InstanceData" );
				if ( instance->LoadFromBuffer( path.Get(), data ) )
					count += CountKeys( instance, name, groupsOnly, depth + 1, &current );
				instance->deleteThis();
			}
		}
		if ( name && type == *name ) ++count;
		if ( !name && type == "solid" ) count += CountSolid( key );
	}
	return count;
}

int GetKeyNameCountFromKeyValues( CKeyValues *root, const QString &name, bool groupsOnly )
{
	return CountKeys( reinterpret_cast<KeyValues *>( root ), &name, groupsOnly, 0 );
}

int GetBrushSideCountFromInstance( CKeyValues *root )
{
	return CountKeys( reinterpret_cast<KeyValues *>( root ), nullptr, true, 0 );
}
