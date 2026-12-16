#include "itemVMFExport.h"

void CVoxelTestChamber::VMFLight( int x, int y, int z, const QColor &color, int brightness,
	ExportLimitData_t &limits, QString *out )
{
	VMFEntityGenericHeader( QString( "light" ), QString(), limits, out );
	if ( !out ) return;
	QString fields;
	fields.Format( "\t\"_light\" \"%d %d %d %d\"\n\t\"_constant_attn\" \"100000\"\n"
		"\t\"_lightHDR\" \"-1 -1 -1 -1\"\n\t\"origin\" \"%g %g %g\"\n"
		"\teditor\n\t{\n\t\t\"color\" \"220 30 220\"\n\t}\n}\n",
		color.red(), color.green(), color.blue(), brightness,
		x * 128.0f + 64, y * 128.0f + 64, z * 128.0f + 64 );
	*out += fields;
}

void CVoxelTestChamber::AutoLightAmbient( QString *out )
{
	const QColor color( 0xffdaccb7u );
	auto &limits = g_ExportLimitDetailedData.GetItemExportLimit( QString( "ITEM_POINT_LIGHT" ) );
	const IntVector3D radius( 1, 1, 1 );
	for ( int x = 1; x < m_ivChamberSize.x(); x += 3 )
	for ( int y = 1; y < m_ivChamberSize.y(); y += 3 )
	for ( int z = 1; z < m_ivChamberSize.z(); z += 3 )
	{
		const IntVector3D pos( x, y, z );
		if ( IsSolid( pos ) ) continue;
		const float factor = PortalabilityFactor( pos - radius, pos + radius, true );
		VMFLight( x, y, z, color, 2 + int( factor * 2 + 0.5f ), limits, out );
	}
}
