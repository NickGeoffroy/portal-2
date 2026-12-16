#include "itemVMFExport.h"
#include "brushcreation.h"

void CVoxelTestChamber::VMFWorld( QString *out )
{
	chamberItems.Purge();
	g_ItemManager.GetItemsOfDataType( QString( "ITEM_LIGHT_PANEL" ), chamberItems );
	g_ItemManager.GetItemsOfDataType( QString( "ITEM_BARRIER_HAZARD" ), chamberItems );
	if ( out )
	{
		QString header;
		header.Format( "world\n{\n\t\"id\" \"%u\"\n\t\"mapversion\" \"1\"\n\t\"classname\" \"worldspawn\"\n"
			"\t\"detailmaterial\" \"detail/detailsprites\"\n\t\"detailvbsp\" \"detail.vbsp\"\n"
			"\t\"maxblobcount\" \"250\"\n\t\"maxpropscreenwidth\" \"-1\"\n\t\"skyname\" \"sky_black_nofog\"\n"
			"\t\"paintinmap\" \"%d\"\n", GetNextExportID(), int( g_ItemManager.HasPaintItems() ) );
		*out += header;
	}

	// Include the shell immediately outside the editable volume.
	for ( int x = -1; x <= m_ivChamberSize.x(); ++x )
	for ( int y = -1; y <= m_ivChamberSize.y(); ++y )
	for ( int z = -1; z <= m_ivChamberSize.z(); ++z )
		if ( ShouldExportVoxel( x, y, z ) )
			VMFSolid( x, y, z, g_ExportLimitDetailedData.m_world, out );

	g_ItemManager.ExportWorldSolidsForItems( out );
	QVector<CEditorItemBase *> goo;
	g_ItemManager.GetItemsOfDataType( QString( "ITEM_GOO" ), goo );
	if ( goo.Count() )
	{
		// Different water levels require the cheaper material on every column.
		int height = -1;
		bool cheap = false;
		for ( int i = 0; i < goo.Count(); ++i )
		{
			const IntVector3D &pos = goo[i]->GetVoxelPos();
			if ( GetVoxel( pos ).m_gooState != GOO_TOP ) continue;
			if ( height != -1 && height != pos.z() ) { cheap = true; break; }
			height = pos.z();
		}
		auto &limits = g_ExportLimitDetailedData.GetItemExportLimit( goo[0]->m_pItemData->m_nItemIndex );
		for ( int x = 0; x < m_ivChamberSize.x(); ++x )
		for ( int y = 0; y < m_ivChamberSize.y(); ++y )
		for ( int z = 0; z < m_ivChamberSize.z(); ++z )
		{
			if ( voxels[x][y][z].m_gooState != GOO_TOP ) continue;
			int bottom = z;
			while ( !IsSolid( IntVector3D( x, y, bottom ) ) ) --bottom;
			CreateGooSolid( IntVector3D( x, y, z ), IntVector3D( x, y, bottom + 1 ), true, cheap, limits, out );
		}
	}
	if ( out ) *out += "}\n";
}
