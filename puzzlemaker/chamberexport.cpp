#include "itemVMFExport.h"

const QString &CVoxelTestChamber::VMFHeader()
{
	static const QString header(
		"versioninfo\n{\n\t\"editorversion\" \"400\"\n\t\"editorbuild\" \"5304\"\n"
		"\t\"mapversion\" \"1\"\n\t\"formatversion\" \"100\"\n\t\"prefab\" \"0\"\n}\n"
		"visgroups\n{\n}\nviewsettings\n{\n\t\"bSnapToGrid\" \"1\"\n\t\"bShowGrid\" \"1\"\n"
		"\t\"bShowLogicalGrid\" \"0\"\n\t\"nGridSpacing\" \"16\"\n\t\"bShow3DGrid\" \"0\"\n}\n" );
	return header;
}

const QString &CVoxelTestChamber::VMFFooter()
{
	static const QString footer( "cameras\n{\n\t\"activecamera\" \"-1\"\n}\ncordons\n{\n\t\"active\" \"0\"\n}\n" );
	return footer;
}

void CVoxelTestChamber::GetVMFExportString( QString *out )
{
	g_ExportLimitDetailedData.Reset();
	ResetExportID();
	additionalFaces.Purge();
	if ( out ) *out += VMFHeader();
	VMFWorld( out );
	g_ItemManager.ExportItemsToVMF( out );
	if ( out ) *out += VMFFooter();
}

static void AddLimits( ExportLimitData_t &total, const ExportLimitData_t &part )
{
	total.m_nEntityCount += part.m_nEntityCount;
	total.m_nBrushCount += part.m_nBrushCount;
	total.m_nBrushSideCount += part.m_nBrushSideCount;
	total.m_nOverlayCount += part.m_nOverlayCount;
}

void CVoxelTestChamber::UpdateCachedExportLimit()
{
	// A null destination counts the same geometry without formatting the file.
	GetVMFExportString( nullptr );
	const auto &limits = g_ExportLimitDetailedData;
	m_exportLimit = ExportLimitData_t();
	for ( int i = 0; i < limits.m_items.Count(); ++i )
		AddLimits( m_exportLimit, limits.m_items[i] );
	AddLimits( m_exportLimit, limits.m_antlines );
	AddLimits( m_exportLimit, limits.m_world );
}
