#include "export_helpers.h"

static void DumpSolid( CExportSolid &solid )
{
	ExportLimitData_t limits = { 1, 2, 3, 4 };
	QString output( "prefix\n" );
	solid.Export( limits, NULL );
	solid.Export( limits, &output );
	printf( "%d %d %d %d %d\n%s", solid.m_bBeveled, limits.m_nEntityCount, limits.m_nBrushCount,
		limits.m_nBrushSideCount, limits.m_nOverlayCount, output.Get() );
}

int main()
{
	const QVector3D origin = {{ -73.5f, 93, -20 }}, size = {{ 128, 80, 8 }};
	for ( int mode = ALIGN_TOP_LEFT; mode <= ALIGN_DOOR_EDGE; ++mode )
	{
		for ( int dir = 0; dir < 6; ++dir )
		{
			QVector3D normal = {}, up = {};
			normal.v[dir % 3] = dir < 3 ? 1.f : -1.f;
			up.v[dir % 3 == 2 ? 1 : 2] = 1;
			for ( int bevel = 0; bevel < 2; ++bevel )
			{
				CExportSolid solid;
				for ( int i = 0; i < 6; ++i )
					solid.planes[i].SetMaterial( QString( "test/tile" ), PlaneTextureAlignment_t( mode ) );
				printf( "mode %d dir %d bevel %d\n", mode, dir, bevel );
				solid.GenerateRectangularSolid( origin, normal, up, size, bevel != 0 );
				DumpSolid( solid );
			}
		}
	}
	CExportSolid box;
	box.GenerateRectangularSolid( size, origin );
	DumpSolid( box );

	// At a full texture repeat the VMF must contain "0", including for negative shifts.
	const QVector3D gridMin = {{ 128, -384, -128 }}, gridMax = {{ 256, -376, 0 }};
	box.GenerateRectangularSolid( gridMin, gridMax );
	DumpSolid( box );

	// Exercise all justification modes after rotating a sloped face.
	const QVector3D points[] = { {{-24, 80, 8}}, {{-88, 32, 8}}, {{-88, 32, 56}}, {{-24, 80, 56}} };
	for ( int mode = 0; mode < TEXTURE_JUSTIFY_MAX; ++mode )
	{
		CExportPlane face;
		face.SetMaterial( QString( "test/trim" ), ALIGN_GRATING );
		face.m_Texture.width = 256;
		face.m_Texture.height = 128;
		face.m_nSmoothingGroup = 17;
		face.Initialize( points[0], points[1], points[2], points[3] );
		QVector3D extents[6];
		face.GetFaceExtents( extents );
		face.RotateTextureAxes( -30 );
		face.JustifyTextureUsingExtents( TextureJustification_t( mode ), extents );
		printf( "justify %d orientation %d\n%s", mode, face.GetOrientation(), face.Export().Get() );
	}
	return 0;
}
