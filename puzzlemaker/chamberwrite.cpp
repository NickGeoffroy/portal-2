#include "chamberpuzzle.h"

bool CVoxelTestChamber::WriteP2CFile( const QString &path )
{
	using namespace ChamberFile;
	WaitCursor cursor;
	const auto &info = GetMainWindow()->GetPuzzleInfo();
	auto *root = new CKeyValues( "portal2_puzzle" );
	KeyValues::AutoDelete cleanup( root );
	root->UsesEscapeSequences( true );
	root->SetInt( "AppID", AppID );
	root->SetInt( "Version", Version );
	root->SetUint64( "FileID", info.m_uFileID );
	root->SetUint64( "Timestamp_Created", info.m_uTimeStamp_Created );
	root->SetUint64( "Timestamp_Modified", info.m_uTimeStamp_Modified );
	root->SetFloat( "CompileTime", m_lastCompileTime );
	root->SetInt( "Coop", info.m_bIsCoop );
	root->SetString( "Title", info.m_strPuzzleTitle.Get() );
	root->SetString( "Description", info.m_strDescription.Get() );
	root->SetInt( "PreviewDirty", m_previewDirty );

	const auto &size = m_ivChamberSize;
	QString dimensions;
	dimensions.Format( "%d %d %d", size.x(), size.y(), size.z() );
	root->SetString( "ChamberSize", dimensions.Get() );
	auto *grid = root->FindKey( "Voxels", true );
	KeyValues *layers[4];
	for ( int i = 0; i < 4; ++i ) layers[i] = grid->FindKey( fields[i], true );

	// Include the boundary faces. The 'f' keeps leading zeroes intact in KeyValues.
	for ( int z = 0; z <= size.z(); ++z )
	{
		QString plane;
		plane.Format( "Z%d", z );
		KeyValues *slices[4];
		for ( int i = 0; i < 4; ++i ) slices[i] = layers[i]->FindKey( plane.Get(), true );
		for ( int y = size.y(); y >= 0; --y )
		{
			QString row;
			row.Format( "Y%d", y );
			char bits[4][ChamberSize + 2] = {};
			for ( auto &field : bits ) field[0] = 'f';
			for ( int x = 0; x <= size.x(); ++x )
			{
				const auto &cell = voxels[x][y][z];
				bits[0][x+1] = cell.m_bSolid ? '1' : '0';
				for ( int i = 0; i < 3; ++i ) bits[i+1][x+1] = cell.portalable[i] ? '1' : '0';
			}
			for ( int i = 0; i < 4; ++i ) slices[i]->SetString( row.Get(), bits[i] );
		}
	}
	g_ItemManager.WriteDataToKeyValues( root );
	return root->SaveToFile( g_pFullFileSystem, path.Get() );
}
