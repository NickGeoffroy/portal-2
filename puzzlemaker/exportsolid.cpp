#include "exportsolid.h"

QVector3D GetMins( const QVector3D &, const QVector3D & );
QVector3D GetMaxs( const QVector3D &, const QVector3D & );
int GetBrushSideCountFromSolid( CExportSolid * );

void CExportSolid::ComputePlanePoints( const QVector3D &up, const QVector3D &right, const QVector3D &origin,
	float halfWidth, float halfHeight, QVector3D *const points )
{
	for ( int i = 0; i < 3; ++i )
	{
		float x = right.v[i] * halfWidth, y = up.v[i] * halfHeight;
		points[0].v[i] = origin.v[i] + x + y;
		points[1].v[i] = origin.v[i] + x - y;
		points[2].v[i] = origin.v[i] - x - y;
		points[3].v[i] = origin.v[i] - x + y;
	}
}

void CExportSolid::InitializePlanes( const QVector3D *const a, const QVector3D *const b )
{
	// The back rectangle is viewed from the opposite direction.
	planes[0].Initialize( a[1], a[2], a[3], a[0] );
	planes[1].Initialize( b[1], b[2], b[3], b[0] );
	planes[2].Initialize( b[0], b[3], a[0], a[3] );
	planes[3].Initialize( a[2], a[1], b[2], b[1] );
	planes[4].Initialize( a[3], a[2], b[1], b[0] );
	planes[5].Initialize( b[3], b[2], a[1], a[0] );
}

void CExportSolid::GenerateRectangularSolid( const QVector3D &origin, const QVector3D &normal,
	const QVector3D &up, const QVector3D &size, bool beveled )
{
	QVector3D front[4], back[4], right, opposite, rear;
	for ( int i = 0; i < 3; ++i )
	{
		int j = ( i + 1 ) % 3, k = ( i + 2 ) % 3;
		right.v[i] = up.v[j] * normal.v[k] - up.v[k] * normal.v[j];
		opposite.v[i] = -right.v[i];
		rear.v[i] = origin.v[i] - normal.v[i] * size.v[2];
	}
	ComputePlanePoints( up, right, origin, size.v[0] * 0.5f, size.v[1] * 0.5f, front );
	float inset = beveled ? 2 * size.v[2] : 0;
	ComputePlanePoints( up, opposite, rear, ( size.v[0] - inset ) * 0.5f, ( size.v[1] - inset ) * 0.5f, back );
	InitializePlanes( front, back );
	m_bBeveled = beveled;
}

void CExportSolid::GenerateRectangularSolid( const QVector3D &a, const QVector3D &b )
{
	m_vecMins = GetMins( a, b );
	m_vecMaxs = GetMaxs( a, b );
	QVector3D origin, size;
	for ( int i = 0; i < 3; ++i )
	{
		size.v[i] = m_vecMaxs.v[i] - m_vecMins.v[i];
		origin.v[i] = m_vecMins.v[i] + size.v[i] * 0.5f;
	}
	origin.v[2] += size.v[2] * 0.5f;
	const QVector3D normal = {{ 0, 0, 1 }}, up = {{ 0, 1, 0 }};
	GenerateRectangularSolid( origin, normal, up, size, false );
}

void CExportSolid::Export( ExportLimitData_t &limits, QString *output )
{
	if ( output )
	{
		CUtlString header;
		header.Format( "\tsolid\n\t{\n\t\t\"id\" \"%u\"\n", g_TestChamber.GetNextExportID() );
		*output += header;
		for ( int i = 0; i < 6; ++i )
			*output += planes[i].Export();
		*output += "\t\teditor\n\t\t{\n\t\t\t\"color\" \"255 255 255\"\n"
			"\t\t\t\"visgroupshown\" \"1\"\n\t\t\t\"visgroupautoshown\" \"1\"\n\t\t}\n\t}\n";
	}
	++limits.m_nBrushCount;
	limits.m_nBrushSideCount += GetBrushSideCountFromSolid( this );
}
