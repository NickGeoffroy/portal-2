#include "editoractions.h"
#include "editoruimanager.h"
#include "utils.h"

void CVoxelTestChamber::AddConnection( CEditorItemBase *a, CEditorItemBase *b, ConnectionType_t type )
{
	if ( !a || !b || a == b ) return;
	CEditorItemBase *sender = b, *receiver = a;
	UTIL_GetSenderReceiver( a, b, &sender, &receiver );
	g_ItemManager.EmitSound( SOUND_ADD_CONNECTION );

	if ( sender->m_pItemData->m_strType == "ITEM_TBEAM" || receiver->m_pItemData->m_strType == "ITEM_TBEAM" )
	{
		g_pUIManager->ShowTBeamConnectionMenu( sender, receiver );
		return;
	}

	auto *link = g_ItemManager.CreateConnection( sender, receiver, type, false, true );
	if ( link ) CActionFactory::Get()->AddAction( new CPlaceConnection( link, true ) );
}
