#include "../itemcubedropper.h"
#include "action_stubs.h"
#include <stdio.h>
#include <stdlib.h>

#include "service_fixture.h"
CPuzzleMaker g_PuzzleMaker;
#include "viewport_fixture.h"
static CQP2EditorViewport viewport;
CQP2EditorViewport *GetViewport() { return &viewport; }
void CEditorItemFactory::EmitSound( EditorSoundEvent_t event ) { printf( "sound %d\n", event ); }
int CEditorItemBase::GetSequenceFromAnimation( AnimationSequence_t sequence ) { return sequence + 100; }
void CPuzzleMaker::GetAnimationInfo( unsigned model, int sequence, float *rate, bool *loop )
{
	printf( "animation %u %d\n", model, sequence );
	*rate = 3.5f;
	*loop = model == 420 && sequence == 104;
}
static int bridgeLength = -1;
void SetTestBridgeLength( int length ) { bridgeLength = length; }
void CVoxelTestChamber::PieceAcrossFrom( const CEditorItemBase *item, IntVector3D *v, int dir, bool moving )
{
	printf( "across %u %d %d\n", item->GetID(), dir, moving );
	if ( bridgeLength >= 0 )
	{
		auto delta = item->GetUp();
		delta *= bridgeLength;
		*v = item->GetVoxelPos() + delta;
	}
	else v->Init( 1, 2, dir == 0 ? 0 : 3 );
}
CMoveObject::CMoveObject( CEditorItemBase *item, bool callOnMove )
{
	m_action[0] = 5;
	printf( "move %u %d\n", item->GetID(), callOnMove );
}
bool CMoveObject::SetEndData() { puts( "end data" ); return true; }

class ProbeDropper : public CItemCubeDropper
{
public:
	using CItemCubeDropper::CheckValidStartingState;
	void Report()
	{
		printf( "dropper %d %d %u %d\n", IsFullyFormed(), m_bEnabled, m_fInvalidFlags, m_bCollisionVoxelsNeedTransform );
		RenderOpaque();
		RenderIcons();
	}
};

void TestCubeDropper( CEditorItemFactory::ItemData &data, QString *values )
{
	ProbeDropper drop;
	drop.m_ID = 201;
	drop.m_pItemData = &data;
	drop.m_ivUp.Init( 0, 0, -1 );
	drop.m_ivAng.Init( 0, 180, 180 );
	drop.m_ivVoxelPos.Init( 1, 2, 3 );
	drop.m_vecLocalPos = drop.GetVoxelPos().ToQVector3D();
	drop.m_vFacingOffset = {};
	drop.m_animation.model = 77;
	drop.m_bCollisionVoxelsNeedTransform = false;
	drop.m_fInvalidFlags = 0;
	drop.Report();
	CEditorItemBase cube;
	cube.m_ID = 203;
	CEditorItemConnection input;
	input.SetSender( &cube );
	input.SetType( CONNECTION_STANDARD );
	drop.AddInput( &input, false );
	drop.Report();
	input.SetType( CONNECTION_BOX_DROPPER );
	drop.AddInput( &input, true );
	drop.Report();

	for ( int dir = -1; dir <= 1; ++dir )
	for ( int state = 0; state < 4; ++state )
	{
		viewport.m_camera.cameraVertical = float( dir );
		drop.m_selectState = SelectState_t( state );
		printf( "placement %d %d\n", dir, state );
		drop.SetValidPos( drop.GetVoxelPos(), IntVector3D( 1, 0, 0 ) );
		drop.SetValidPos( drop.GetVoxelPos(), drop.GetUp() );
	}
	viewport.m_nForceBackfaceSurfaceRendering = 2;
	drop.OnMoveStart();
	printf( "moving %u\n", viewport.m_nForceBackfaceSurfaceRendering );
	drop.OnMoved( {}, {}, {}, {}, {}, {} );
	drop.OnMoveEnd();
	printf( "moved %u\n", viewport.m_nForceBackfaceSurfaceRendering );

	for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
	{
		values[i] = QString( "0" );
		drop.OnPropertyChanged( ItemPropertyType_t( i ), QString( "0" ), QString( "1" ) );
	}
	for ( int enabled = 0; enabled < 2; ++enabled )
	{
		values[ITEM_PROPERTY_DROPPER_ENABLED] = QString( enabled ? "1" : "0" );
		drop.m_fInvalidFlags = 9;
		drop.m_bCollisionVoxelsNeedTransform = false;
		drop.m_animation.queue.AddToTail( ItemAnimation::Event{} );
		drop.OnPropertyChanged( ITEM_PROPERTY_DROPPER_ENABLED, QString(), values[ITEM_PROPERTY_DROPPER_ENABLED] );
		auto &anim = drop.m_animation;
		auto &e = anim.current;
		printf( "event %d %d %d %d %g %g %d\n", anim.queue.Count(), e.sequence, e.item == &drop,
			e.callback != nullptr, anim.cycle, anim.rate, anim.looping );
		drop.Report();
		if ( e.callback ) (e.item->*e.callback)( e.action );
		drop.Validate();
		drop.Report();
		drop.LoadExtraData( nullptr );
		drop.Report();
		for ( int flags = 0; flags < 8; ++flags )
		{
			drop.m_Inputs.RemoveAll();
			if ( flags & 4 ) drop.m_Inputs.AddToTail( &input );
			values[ITEM_PROPERTY_AUTO_DROP_CUBE] = QString( flags & 1 ? "1" : "0" );
			values[ITEM_PROPERTY_AUTO_RESPAWN_CUBE] = QString( flags & 2 ? "1" : "0" );
			drop.CheckValidStartingState();
			for ( int type = -1; type <= 6; ++type )
			{
				values[ITEM_PROPERTY_CUBE_TYPE].Format( "%d", type );
				ExportLimitData_t limits = {};
				QString out;
				drop.OnPreExport();
				drop.Export( limits, nullptr );
				drop.Export( limits, &out );
				drop.OnPostExport();
				printf( "export %d %d %d %d %s\n", enabled, flags, type, limits.m_nEntityCount, out.Get() );
				if ( atoi( values[ITEM_PROPERTY_CUBE_TYPE].Get() ) != type ||
					atoi( values[ITEM_PROPERTY_AUTO_DROP_CUBE].Get() ) != (flags & 1) ||
					atoi( values[ITEM_PROPERTY_AUTO_RESPAWN_CUBE].Get() ) != ((flags >> 1) & 1) ) abort();
			}
		}
	}

	drop.m_Properties.SetLessFunc( DefLessFunc( ItemPropertyType_t ) );
	const ItemPropertyType_t props[] = { ITEM_PROPERTY_AUTO_DROP_CUBE, ITEM_PROPERTY_AUTO_RESPAWN_CUBE, ITEM_PROPERTY_DROPPER_ENABLED };
	for ( auto p : props )
		drop.m_Properties.Insert( p, values[p] );
	drop.CreateSubItems();
	drop.m_ivVoxelPos.setZ( 0 );
	drop.CreateSubItems();
	ProbeDropper copy;
	copy.m_ID = 204;
	copy.m_fInvalidFlags = 0;
	copy.m_bCollisionVoxelsNeedTransform = false;
	copy.AddInput( &input, false );
	copy.Copy( &drop );
	copy.Report();
}
