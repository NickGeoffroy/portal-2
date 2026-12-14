#pragma once
#include "itemVMFExport.h"
#include <math.h>

// Win32 representations used by the editor's brush budget calculator.
struct plane_t
{
	QVector3D normal;
	float distance;
};

struct winding_t
{
	int count;
	QVector3D *points;
	int capacity;
	winding_t *next;
};

struct side_t
{
	plane_t plane = {};
	winding_t *winding = nullptr;
	bool visible = false, bevel = false, thin = false;
};

struct mapbrush_t
{
	QVector3D mins, maxs;
	QVector<side_t> sides;
	~mapbrush_t();
};

static_assert( sizeof( plane_t ) == 16 && sizeof( winding_t ) == 16 &&
	sizeof( side_t ) == 24 && sizeof( mapbrush_t ) == 44, "Win32 brush layout" );

void ClearBounds( QVector3D &, QVector3D & );
winding_t *AllocWinding( int count );
void FreeWinding( winding_t * );
void ChopWindingInPlace( winding_t **, const QVector3D &, float, float );
void SetBrushSideThickness( side_t * );
bool SnapVector( QVector3D & );
bool PlaneEqual( plane_t *, QVector3D &, float, float, float );
void SnapPlane( QVector3D &, float &, const QVector3D &, const QVector3D &, const QVector3D & );
inline bool NearEnough( const QVector3D &a, const QVector3D &b, float epsilon )
{
	for ( int i = 0; i < 3; ++i ) if ( fabsf( a.v[i] - b.v[i] ) > epsilon ) return false;
	return true;
}
winding_t *BaseWindingForPlane( const QVector3D &, float );
plane_t CreateNewFloatPlane( QVector3D &, float );
plane_t PlaneFromPoints( const QVector3D &, const QVector3D &, const QVector3D & );
bool MakeBrushWindings( mapbrush_t * );
void AddBrushBevels( mapbrush_t * );
int GetKeyNameCountFromKeyValues( CKeyValues *, const QString &, bool );
int GetBrushSideCountFromInstance( CKeyValues * );
int GetBrushSideCountFromSolid( CExportSolid * );
