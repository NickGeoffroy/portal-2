#include "itemVMFExport.h"
#include "utils.h"

QString CVoxelTestChamber::VMFFace( int x, int y, int z, Orientation_t side, bool portalable, bool noDraw )
{
	const IntVector3D pos( x, y, z );
	const IntVector3D adjacent = pos + SurfaceNormal( side );
	const unsigned id = IsSolid( adjacent ) ? GetNextExportID() : GetExportIDForVoxelSurface( x, y, z, side );

	// Three corners define the outward plane. Bits 0, 1 and 2 select the
	// upper X, Y and Z coordinates of the 128-unit brush respectively.
	static const int corners[ORIENTATION_COUNT][3] = {
		{ 3, 1, 5 }, { 7, 6, 2 }, { 6, 7, 5 },
		{ 6, 4, 0 }, { 1, 0, 4 }, { 0, 1, 3 }
	};
	QString face;
	face.Format( "\t\tside\n\t\t{\n\t\t\t\"id\" \"%u\"\n\t\t\t\"plane\" \"", id );
	for ( int i = 0; i < 3; ++i )
	{
		const int corner = corners[side][i];
		QString point;
		point.Format( "(%d %d %d)", 128 * ( x + ( corner & 1 ) ),
			128 * ( y + ( ( corner >> 1 ) & 1 ) ), 128 * ( z + ( corner >> 2 ) ) );
		if ( i ) face += " ";
		face += point;
	}
	face += "\"\n\t\t\t\"material\" \"";
	if ( IsGoo( adjacent ) ) face += "metal/black_wall_metal_002b";
	else if ( noDraw ) face += "TOOLS/TOOLSNODRAW";
	else face += GetSurfaceMaterial( side, portalable, HasSmallGridItem( pos, side ) ? GRID_SMALL : GRID_DEFAULT );
	face += "\"\n";

	static const char *const axes[] = {
		"\t\t\t\"uaxis\" \"[0 1  0 0] 0.25\"\n\t\t\t\"vaxis\" \"[0 0 -1 0] 0.25\"\n",
		"\t\t\t\"uaxis\" \"[1 0  0 0] 0.25\"\n\t\t\t\"vaxis\" \"[0 0 -1 0] 0.25\"\n",
		"\t\t\t\"uaxis\" \"[1  0 0 0] 0.25\"\n\t\t\t\"vaxis\" \"[0 -1 0 0] 0.25\"\n"
	};
	face += axes[side % 3];
	face += "\t\t\t\"rotation\" \"0\"\n\t\t\t\"lightmapscale\" \"16\"\n\t\t\t\"smoothing_groups\" \"0\"\n\t\t}\n";
	return face;
}

void CVoxelTestChamber::VMFSolid( int x, int y, int z, ExportLimitData_t &limits, QString *out )
{
	++limits.m_nBrushCount;
	limits.m_nBrushSideCount += ORIENTATION_COUNT;
	if ( !out ) return;

	QString header;
	header.Format( "\tsolid\n\t{\n\t\t\"id\" \"%u\"\n", GetNextExportID() );
	*out += header;
	const IntVector3D pos( x, y, z );
	for ( int i = 0; i < ORIENTATION_COUNT; ++i )
	{
		const auto side = Orientation_t( i );
		const bool portalable = IsPortalableSide( pos, GetOppositeSide( side ) );
		*out += VMFFace( x, y, z, side, portalable, false );
	}
	*out += "\t\teditor\n\t\t{\n\t\t\t\"color\" \"0 183 193\"\n\t\t\t\"visgroupshown\" \"1\"\n"
		"\t\t\t\"visgroupautoshown\" \"1\"\n\t\t}\n\t}\n";
}
