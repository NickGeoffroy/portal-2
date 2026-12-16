#include "editoractions.h"
#include <math.h>

CEditorItemBase *CVoxelTestChamber::AddPieceAtCarat( const QString &type )
{
	CEditorItemBase *item = g_ItemManager.CreateItem( type, m_carat.GetStartCarat().m_ivVoxelPos,
		IntVector3D( 0, 0, 0 ) );
	if ( item ) CActionFactory::Get()->AddAction( new CAddObject( true, item ) );
	return item;
}

void CVoxelTestChamber::InsertPieceType( int index )
{
	static const char *const shortcuts[] = {
		"ITEM_CUBE_WEIGHTED", "ITEM_BUTTON_PEDESTAL", "ITEM_CATAPULT",
		"ITEM_GOO", "ITEM_LASER_EMITTER_CENTER", "ITEM_FIZZLER",
		"ITEM_TBEAM", "ITEM_BARRIER", "ITEM_PANEL_STAIRS"
	};
	if ( index == 0 )
	{
		static unsigned next;
		const unsigned count = g_ItemManager.GetItemDataCount();
		if ( !count ) return;
		index = next++ % count;
	}
	else if ( index > 0 && index <= int( sizeof( shortcuts ) / sizeof( shortcuts[0] ) ) )
		index = g_ItemManager.GetItemDataIndexFromType( QString( shortcuts[index - 1] ) );

	const auto &data = g_ItemManager.GetItemDataFromIndex( index );
	CActionFactory::Get()->MarkUndoPointNow();
	CEditorItemBase *item = AddPieceAtCarat( data.m_strType );
	if ( !item ) return;
	g_ItemManager.SetSelectedItem( item );
	item->OnMoveEnd();
}

bool CVoxelTestChamber::MovePiece( CEditorItemBase *item, const IntVector3D &pos,
	const QVector3D &local, const IntVector3D &up )
{
	if ( !item ) return false;
	if ( pos == item->GetVoxelPos() && up == item->GetUp() )
	{
		const QVector3D &before = item->GetLocalPos();
		if ( fabsf( local.v[0] - before.v[0] ) <= 0.01f &&
			fabsf( local.v[1] - before.v[1] ) <= 0.01f &&
			fabsf( local.v[2] - before.v[2] ) <= 0.01f ) return false;
	}
	// The Win32 editor returns false even after notifying the factory.
	item->SetLocalPos( local );
	item->SetGroupValidPos( pos, up );
	g_ItemManager.ItemsNeedUpdating();
	return false;
}

void CVoxelTestChamber::SetPieceConfigValue( CEditorItemBase *item, int value )
{
	if ( item ) CActionFactory::Get()->AddAction( new CSetConfig( item, value ) );
}

bool CVoxelTestChamber::RemovePiece( const IntVector3D &pos )
{
	return g_ItemManager.GetFirstItemAt( pos, IntVector3D( 0, 0, 0 ) ) && g_ItemManager.DeleteItemAt( pos );
}
