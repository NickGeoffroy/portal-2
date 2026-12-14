#pragma once
#include "../itemVMFExport.h"

// Run at the end of the seeded chamber test. These items and links are
// local to the test and never registered with the chamber or undo stack.
struct ItemBaseProbe : CEditorItemBase
{
	static void Check()
	{
		auto &factory = g_ItemManager;
		const bool dirty = factory.m_bItemsNeedUpdating;
		CEditorItemFactory::ItemData data = {};
		data.m_defaultProperties.SetLessFunc( DefLessFunc( ItemPropertyType_t ) );
		data.m_defaultProperties.Insert( ITEM_PROPERTY_START_ENABLED, QString( "0" ) );
		data.m_subTypeProperty = INVALID_ITEM_PROPERTY;
		data.m_inputStrings.AddToTail();
		data.m_outputStrings.AddToTail();
		data.m_inputStrings[0].m_strActivate = QString( "Enable" );
		data.m_outputStrings[0].m_strActivate = QString( "OnTrigger" );
		data.m_canDelete = true;
		ItemBaseProbe item, other;
		item.SetNewItemType( &data );
		other.SetNewItemType( &data );
		item.SetupProperties();
		unsigned valid = 0;
		for ( int i = 0; i < 32; ++i )
		{
			for ( int j = 0; j < 5; ++j ) item.SetInvalidFlag( InvalidItemState_t( j ), ( i & ( 1 << j ) ) != 0 );
			if ( item.IsValid() ) valid |= 1u << i;
		}
		item.m_fInvalidFlags = 0;
		Msg( "LINKED_BASE valid=%08x delete=%d props=%d missing=%d\n", valid, item.IsDeletable(),
			item.GetProperties().Count(), item.GetPropertyValue( ITEM_PROPERTY_TIMER_DELAY ).Length() );

		IntVector3D normals[] = { {}, {0,0,1}, {0,0,-1}, {1,0,0}, {0,-1,0}, {1,1,1} };
		for ( int i = 0; i < 8; ++i )
		{
			data.m_invalidSurfaces = i;
			unsigned allowed = 0;
			for ( int j = 0; j < 6; ++j ) if ( item.IsValidNormal( normals[j] ) ) allowed |= 1u << j;
			Msg( "LINKED_BASE mask=%d allowed=%02x\n", i, allowed );
		}
		item.SetPos( IntVector3D( 1,2,3 ), QVector3D{ 0.125f,-0.5f,0.75f } );
		item.SetItemAcrossFrom( IntVector3D( 4,5,6 ), IntVector3D() );
		item.SetConnectionVisibility( CONNECTION_VISIBILITY_SIGNAGE );
		auto pos = item.GetPos();
		Msg( "LINKED_BASE pos=%.3f,%.3f,%.3f across=%d visibility=%d\n", pos.v[0], pos.v[1], pos.v[2],
			item.GetVoxelAcrossFrom().z(), item.GetConnectionVisibility() );
		for ( int i = 0; i < 6; ++i )
		{
			item.SetAngles( IntVector3D( ( i % 3 ) * 90, 90, ( i / 3 ) * 90 ) );
			for ( int n = 0; n < 4; ++n )
			{
				item.Rotate( 90 );
				const auto &a = item.GetAngles();
				const auto &f = item.GetForward();
				auto r = item.GetRight();
				Msg( "LINKED_BASE rotation=%d,%d a=%d,%d,%d f=%d,%d,%d r=%d,%d,%d\n", i,n,
					a.x(),a.y(),a.z(),f.x(),f.y(),f.z(),r.x(),r.y(),r.z() );
			}
		}

		QVector<CEditorItemFactory::OccupiedVoxel> voxels;
		voxels.AddToTail();
		voxels.AddToTail();
		voxels[0].m_ivPos = IntVector3D( 2,3,4 );
		voxels[1].m_ivPos = IntVector3D( 2,3,5 );
		voxels[1].m_bIsEmbedded = true;
		voxels[1].m_bIsAnchor = false;
		item.SetTransformedCollisionVoxels( voxels );
		for ( int z = 3; z <= 6; ++z )
		{
			IntVector3D p( 2,3,z );
			Msg( "LINKED_BASE z=%d voxel=%d embedded=%d anchor=%d\n", z, item.IsVoxelWithinExtents( p ),
				item.CheckEmbedsHere( p ), item.IsBoundIntersectingWithAnchorPoint( p,p ) );
		}

		QVector<CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t> points;
		points.AddToTail();
		points[0].m_pConnectedItem = nullptr;
		item.SetTransformedConnectionPoints( points, 0 );
		points[0].m_pConnectedItem = &other;
		item.SetTransformedConnectionPoints( points, 2 );
		item.CheckValidStartingState();
		Msg( "LINKED_BASE groups=%d free=%d%d%d%d needs=%d\n", item.GetTransformedConnectionPriorities().Count(),
			item.IsConnectionPointAvailable( 0,0 ), item.IsConnectionPointAvailable( 1,0 ),
			item.IsConnectionPointAvailable( 2,0 ), item.IsConnectionPointAvailable( 3,0 ),
			item.GetInvalidFlag( INVALID_NO_CONNECTIONS ) );
		CEditorItemConnection input, output;
		input.SetType( CONNECTION_STANDARD );
		input.SetSender( &other );
		input.SetReceiver( &item );
		output.SetType( CONNECTION_BOX_DROPPER );
		output.SetSender( &item );
		output.SetReceiver( &other );
		item.AddInput( &input, true );
		item.AddOutput( &output );
		QVector<CEditorItemBase *> children;
		item.GetSubItems( children );
		Msg( "LINKED_BASE connected=%d children=%d first=%d inputs=%d outputs=%d needs=%d\n",
			item.IsConnectedTo( &other ), children.Count(), item.GetFirstConnectionOfType( CONNECTION_TYPE_ANY ) == &output,
			item.GetInputCountForType( CONNECTION_STANDARD ), item.GetOutputCountForType( CONNECTION_BOX_DROPPER ),
			item.GetInvalidFlag( INVALID_NO_CONNECTIONS ) );
		item.RemoveInput( &input );
		item.RemoveOutput( &output );
		for ( int i = 0; i <= 8; ++i )
		{
			Msg( "LINKED_BASE count=%d in=%d%d out=%d%d connect=%d\n", i, item.CanTakeInputs( false ),
				item.CanTakeInputs( true ), item.CanGiveOutputs( false ), item.CanGiveOutputs( true ), item.CanConnect() );
			if ( i < 8 ) { item.m_Inputs.AddToTail( &input ); item.m_Outputs.AddToTail( &output ); }
		}
		factory.m_bItemsNeedUpdating = dirty;
	}
};
