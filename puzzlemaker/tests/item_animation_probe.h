#pragma once
#include "placement_probe.h"

extern double g_flDeltaTime;

// Run with loaded model data. All test items are local to this command.
struct ItemAnimationProbe : PlacementProbe
{
	int callbacks = 0;
	void AnimationEvent( AnimationAction_t action ) override
	{
		if ( action == ANIM_HIDE_AFTER_COMPLETE ) ++callbacks;
	}

	static void Configs()
	{
		const IntVector3D angles[] = { {}, {90,0,0}, {0,90,90} };
		ItemData data = {};
		ItemAnimationProbe item;
		item.SetNewItemType( &data );
		for ( int h = 0; h <= HANDLE_CATAPULT; ++h )
		{
			data.m_handleType = HandleType_t( h );
			for ( int a = 0; a < 3; ++a )
			{
				unsigned hash = 2166136261u;
				int accepted = 0;
				for ( int n = -9; n <= 36; ++n )
				{
					item.SetAngles( angles[a] );
					item.m_vecLocalPos = QVector3D{ .25f, -.125f, .5f };
					item.m_vFacingOffset = QVector3D{ 1,2,3 };
					item.m_nConfig = 99;
					item.m_bCollisionVoxelsNeedTransform = false;
					item.SetConfig( n );
					if ( item.m_nConfig == n ) ++accepted;
					hash = Mix( item.State( hash ), item.m_nConfig );
					for ( float f : item.m_vFacingOffset.v )
						hash = Mix( hash, int( f*1000 + ( f < 0 ? -.5f : .5f ) ) );
				}
				Msg( "LINKED_ANIM handle=%d axis=%d accepted=%d hash=%08x\n", h,a,accepted,hash );
			}
		}

		const char *families[] = { "EMITTER", "CATCHER", "RELAY" };
		for ( auto family : families )
		{
			QString center, offset;
			center.Format( "ITEM_LASER_%s_CENTER", family );
			offset.Format( "ITEM_LASER_%s_OFFSET", family );
			const unsigned count = g_ItemManager.GetItemDataCount();
			if ( g_ItemManager.GetItemDataIndexFromType( center ) >= count ||
				g_ItemManager.GetItemDataIndexFromType( offset ) >= count ) continue;
			data.m_handleType = HANDLE_5_POSITIONS;
			data.m_strType = center;
			item.SetNewItemType( &data );
			item.SetAngles( IntVector3D() );
			item.SetConfig( 9 );
			bool shifted = item.m_pItemData->m_strType == offset.Get();
			item.SetConfig( 11 );
			Msg( "LINKED_ANIM type=%s shifted=%d centered=%d\n", family, shifted, item.m_pItemData->m_strType == center.Get() );
		}
	}

	static void Definitions( ItemData &data )
	{
		data.m_defaultProperties.SetLessFunc( DefLessFunc( ItemPropertyType_t ) );
		data.m_defaultProperties.Insert( ITEM_PROPERTY_TIMER_DELAY, QString( "7" ) );
		data.m_occupiedVoxels.AddToTail();
		data.subtypes.EnsureCount( 3 );
		const char *names[] = { "ErrorState", "ConnectionHeartSolid" };
		for ( int i = 0; i < 2; ++i )
		{
			const auto *icon = g_ItemManager.GetRenderableData( QString( names[i] ) );
			auto &type = data.subtypes[i];
			type.models.AddToTail();
			type.models[0].m_modelHandle = icon->m_model.m_modelHandle;
			for ( int j = 0; j < ANIM_COUNT; ++j ) type.sequences[j] = icon->m_animToSequences[j];
		}
	}

	void Print( int step )
	{
		const auto &a = m_animation;
		Msg( "LINKED_ANIM step=%d seq=%d cycle=%.5f rate=%.5f loop=%d queue=%d next=%d action=%d callbacks=%d\n",
			step, a.current.sequence, a.cycle, a.rate, a.looping, a.queue.Count(),
			a.queue.Count() ? a.queue[0].sequence : -1, a.current.action, callbacks );
	}

	void Playback()
	{
		SetAnimation( ANIM_ICON_SHOW );
		QueueAnimation( ANIM_ICON_IDLE );
		QueueAnimation( ANIM_ICON_HIDE );
		Print( 0 );
		QueueNextAnimation( ANIM_ICON_SHOW );
		Print( 1 );
		QueueAnimation( ANIM_ICON_HIDE );
		Print( 2 );
		SetAnimation( ANIM_ICON_IDLE );
		Print( 3 );

		const double saved = g_flDeltaTime;
		g_flDeltaTime = .125;
		const float cycles[] = { 0, .125f, .375f, .5f, .75f, .875f, 1 };
		for ( int flags = 0; flags < 4; ++flags )
		for ( int i = 0; i < 7; ++i )
		{
			SetAnimation( ANIM_ICON_SHOW );
			if ( flags & 1 ) QueueAnimation( ANIM_ICON_HIDE );
			m_animation.looping = ( flags & 2 ) != 0;
			m_animation.cycle = cycles[i];
			m_animation.rate = 1;
			m_animation.current.item = this;
			m_animation.current.callback = &CEditorItemBase::AnimationEvent;
			m_animation.current.action = ANIM_HIDE_AFTER_COMPLETE;
			callbacks = 0;
			UpdateAnimations();
			Print( 4 + flags*7 + i );
		}
		g_flDeltaTime = saved;
	}

	void SubtypesAndCopy( ItemData &data )
	{
		for ( int i = 0; i < 3; ++i )
		{
			SetSubType( i );
			Msg( "LINKED_ANIM subtype=%d model=%d empty=%d\n", GetSubType(),
				m_animation.model == GetModel( 0 ).nRenderModel, m_animation.model == 0 );
		}
		SetSubType( 1 );
		SetAnimation( ANIM_ICON_SHOW );
		QueueAnimation( ANIM_ICON_HIDE );
		m_animation.cycle = .375f;
		m_vecLocalPos = QVector3D{ .25f,.125f,.5f };
		m_vFacingOffset = QVector3D{ 90,10,-20 };
		m_nConfig = 13;
		m_Properties.InsertOrReplace( ITEM_PROPERTY_TIMER_DELAY, QString( "23" ) );
		ItemAnimationProbe copy;
		copy.Initialize( 701, IntVector3D(), IntVector3D(), &data );
		copy.Copy( this );
		m_animation.queue.Purge();
		m_Properties.InsertOrReplace( ITEM_PROPERTY_TIMER_DELAY, QString( "11" ) );
		Msg( "LINKED_ANIM copy=%u config=%d subtype=%d color=%d pos=%d local=%.3f face=%.1f angles=%d timer=%s voxel=%d model=%d\n",
			copy.GetID(), copy.m_nConfig, copy.GetSubType(), copy.m_renderColor.rgba == m_renderColor.rgba,
			copy.GetVoxelPos() == GetVoxelPos(), copy.GetLocalPos().v[1], copy.m_vFacingOffset.v[1],
			copy.GetAngles() == GetAngles(), copy.GetPropertyValue( ITEM_PROPERTY_TIMER_DELAY ).Get(),
			copy.IsVoxelWithinExtents( GetVoxelPos() ), copy.m_animation.model == m_animation.model );
		copy.Print( 32 );
	}

	static void Check()
	{
		Configs();
		ItemData data = {};
		Definitions( data );
		ItemAnimationProbe item;
		item.Initialize( 700, IntVector3D( 2,2,0 ), IntVector3D( 0,90,0 ), &data );
		item.Playback();
		item.SubtypesAndCopy( data );
	}
};
