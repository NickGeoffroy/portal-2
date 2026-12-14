#pragma once
#include "../itemVMFExport.h"

// Run after TestButtonPlacement in the isolated editor client. Record logical IDs
// and table keys so a reference build and an ASLR-enabled client can be compared.
namespace ItemFactoryProbe
{
	// Run after exporting, immediately before closing this temporary chamber.
	inline void CheckPalette()
	{
		auto &factory = g_ItemManager;
		const int before = factory.ItemCount();
		const IntVector3D pos( 3, 2, 0 );
		const int index = factory.GetItemDataIndexFromType( QString( "ITEM_BUTTON_FLOOR" ) );
		auto *item = factory.CreateItemFromPalette( index, 1, pos );
		if ( !item ) { Msg( "LINKED_CREATION failed\n" ); return; }
		Msg( "LINKED_CREATION added=%d type=%s subtype=%d value=%s dropped=%d pos=%d angles=%d lookup=%d\n",
			factory.ItemCount() - before, item->m_pItemData->m_strType.Get(), item->GetSubType(),
			item->GetPropertyValue( ITEM_PROPERTY_BUTTON_TYPE ).Get(), item->m_droppedIn,
			item->GetVoxelPos() == pos, item->GetAngles().isNull(), factory.GetItemByID( item->GetID() ) == item );
	}

	inline void Check()
	{
		auto &factory = g_ItemManager;
		const auto &creators = factory.m_creators;
		Msg( "LINKED_FACTORY counts %u %u %d %d\n", creators.Count(), factory.GetItemDataCount(),
			factory.ItemCount(), factory.ConnectionCount() );
		for ( auto i = creators.FirstInorder(); i != creators.InvalidIndex(); i = creators.NextInorder( i ) )
			Msg( "LINKED_FACTORY creator %s %d\n", creators.Key( i ).Get(), creators[i] != nullptr );
		for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
		{
			const auto &p = factory.GetItemPropertyData( ItemPropertyType_t( i ) );
			Msg( "LINKED_FACTORY property %d %s|%s|%s|%s|%u\n", i, p.m_strSaveFileName.Get(),
				p.m_strExportName.Get(), p.m_strDataFileName.Get(), p.m_strDefaultValue.Get(), p.m_fUpdateFlags );
		}
		for ( int i = 0; i < CONNECTION_TYPE_COUNT; ++i )
			Msg( "LINKED_FACTORY connection %d %s\n", i, factory.m_connectionNames[i].Get() );
		for ( int i = 0; i < EDITOR_SOUND_COUNT; ++i )
			Msg( "LINKED_FACTORY sound %d %s\n", i, factory.m_sounds[i].Get() );
		for ( unsigned i = 0; i < factory.GetItemDataCount(); ++i )
		{
			const auto &d = factory.GetItemDataFromIndex( i );
			const char *creator = "-";
			for ( auto j = creators.FirstInorder(); j != creators.InvalidIndex(); j = creators.NextInorder( j ) )
				if ( creators[j] == d.m_pItemCreateFunc ) creator = creators.Key( j ).Get();
			Msg( "LINKED_FACTORY data %u %s %s %u %d %d\n", i, d.m_strType.Get(), creator,
				factory.GetItemDataIndexFromType( d.m_strType ), &factory.GetItemDataFromType( d.m_strType ) == &d,
				factory.IsValidItemType( d.m_strType ) );
		}
		for ( int i = 0; i < factory.ItemCount(); ++i )
		{
			auto *item = factory.GetItemAtIndex( i );
			const auto &pos = item->GetVoxelPos();
			QVector<CEditorItemBase *> found;
			factory.GetItemsAt( pos, &found );
			auto *first = factory.GetFirstItemAt( pos, item->GetUp() );
			Msg( "LINKED_FACTORY item %d %u %d %d %d %d\n", i, item->GetID(), factory.GetItemByID( item->GetID() ) == item,
				found.Find( item ), first == item, factory.CheckIfItemEmbeds( pos.x(), pos.y(), pos.z() ) );
		}
		for ( int i = 0; i < factory.ConnectionCount(); ++i )
		{
			auto *link = factory.GetConnectionAtIndex( i );
			Msg( "LINKED_FACTORY link %d %d %d\n", i, factory.GetConnectionIndex( link ),
				factory.ConnectionExists( link->GetSender(), link->GetReceiver() ) == link );
		}
	}
}
