#pragma once
#include "../itemVMFExport.h"

// Hash individual fields, never padding, allocation addresses or graphics object IDs.
namespace FactoryModelProbe
{
	struct Digest
	{
		unsigned value = 2166136261u;
		void Add( unsigned x ) { value = ( value ^ x ) * 16777619u; }
		void Add( const QString &s )
		{
			for ( const char *p = s.Get(); *p; ++p ) Add( unsigned( *p ) );
			Add( 0 );
		}
		void Add( const IntVector3D &v ) { Add( v.x() ); Add( v.y() ); Add( v.z() ); }
		void Add( const QVector3D &v )
		{
			unsigned bits[3];
			memcpy( bits, v.v, sizeof( bits ) );
			for ( auto x : bits ) Add( x );
		}
	};

	inline void Check()
	{
		auto &factory = g_ItemManager;
		int checked = 0, models = 0;
		for ( unsigned i = 0; i < factory.GetItemDataCount(); ++i )
		{
			const auto &d = factory.GetItemDataFromIndex( i );
			Digest settings, properties, geometry, connections, instances;
			settings.Add( d.m_strItemClass ); settings.Add( d.m_nItemIndex ); settings.Add( d.m_subTypeProperty );
			settings.Add( d.m_handleType ); settings.Add( d.m_invalidSurfaces ); settings.Add( d.m_color.rgba );
			settings.Add( d.m_desiredOrientation ); settings.Add( d.m_canCopy ); settings.Add( d.m_canDelete );
			settings.Add( d.m_bCanAnchorOnBarriers ); settings.Add( d.m_occupiesVoxel );
			settings.Add( d.m_locked ); settings.Add( d.m_canAnchorOnGoo );
			for ( auto index : d.m_iPropertyIndex ) properties.Add( index );
			const auto &props = d.m_defaultProperties;
			for ( auto j = props.FirstInorder(); j != props.InvalidIndex(); j = props.NextInorder( j ) )
			{
				properties.Add( props.Key( j ) ); properties.Add( props[j] );
			}
			for ( int j = 0; j < d.m_occupiedVoxels.Count(); ++j )
			{
				const auto &v = d.m_occupiedVoxels[j];
				geometry.Add( v.m_ivPos ); geometry.Add( v.m_bOccupiesEntireVoxel ); geometry.Add( v.m_bIsAnchor );
				geometry.Add( v.m_bIsEmbedded ); geometry.Add( v.m_fCollisionFlags ); geometry.Add( v.m_fCollisionTypeFlags );
				for ( int k = 0; k < v.m_occupiedSurfaces.Count(); ++k )
				{
					geometry.Add( v.m_occupiedSurfaces[k].m_ivNormal ); geometry.Add( v.m_occupiedSurfaces[k].m_ivPos );
				}
			}
			for ( int j = 0; j < d.m_embedSolids.Count(); ++j )
			{
				const auto &s = d.m_embedSolids[j];
				geometry.Add( s.m_ivCenter ); geometry.Add( s.m_ivDimensions ); geometry.Add( s.m_grid );
			}
			for ( int j = 0; j < d.m_overlays.Count(); ++j )
			{
				const auto &o = d.m_overlays[j];
				geometry.Add( o.m_strMaterial ); geometry.Add( o.m_strTargetName ); geometry.Add( o.m_ivCenter );
				geometry.Add( o.m_ivDimensions ); geometry.Add( o.m_nRotation );
			}
			for ( int j = 0; j < CONNECTION_TYPE_COUNT; ++j )
			{
				connections.Add( d.m_inputStrings[j].m_strActivate ); connections.Add( d.m_inputStrings[j].m_strDeactivate );
				connections.Add( d.m_outputStrings[j].m_strActivate ); connections.Add( d.m_outputStrings[j].m_strDeactivate );
			}
			for ( int j = 0; j < d.m_connectionPriorities.Count(); ++j )
			{
				const auto &points = d.m_connectionPriorities[j];
				connections.Add( points.Count() );
				for ( int k = 0; k < points.Count(); ++k )
				{
					const auto &p = points[k];
					connections.Add( p.m_vPos ); connections.Add( p.m_ivDir );
					connections.Add( p.m_vSignageOffset ); connections.Add( p.m_nGroupID );
				}
			}
			instances.Add( d.m_strTargetName ); instances.Add( d.m_ivExportOffset );
			for ( int j = 0; j < d.m_instances.Count(); ++j )
			{
				const auto &inst = d.m_instances[j];
				instances.Add( inst.m_strName ); instances.Add( inst.m_exportLimit.m_nEntityCount );
				instances.Add( inst.m_exportLimit.m_nBrushCount ); instances.Add( inst.m_exportLimit.m_nBrushSideCount );
				instances.Add( inst.m_exportLimit.m_nOverlayCount );
			}
			Msg( "LINKED_ASSETS item %u %s settings=%08x props=%08x cells=%08x io=%08x export=%08x\n", i,
				d.m_strType.Get(), settings.value, properties.value, geometry.value, connections.value, instances.value );
			for ( int j = 0; j < d.subtypes.Count(); ++j )
			{
				const auto &sub = d.subtypes[j];
				Digest palette, sounds, anim, files;
				palette.Add( sub.name ); palette.Add( sub.paletteIcon ); palette.Add( sub.paletteName ); palette.Add( sub.palettePos );
				for ( auto &s : sub.sounds ) sounds.Add( s );
				for ( auto seq : sub.sequences ) anim.Add( seq );
				for ( int k = 0; k < sub.models.Count(); ++k )
				{
					const auto &model = sub.models[k];
					files.Add( model.m_strModelName ); files.Add( model.m_strTextureName );
					const ModelHandle_t saved = model.m_modelHandle, test = { 101, 202, 303 };
					factory.SetRenderInfoForItemData( i, j, k, test );
					auto h = k == 0 ? factory.GetModelHandleFromIndex( i, j ) : model.m_modelHandle;
					if ( h.nRenderModel == 101 && h.nSelectModel == 202 && h.nTexture == 303 ) ++checked;
					factory.SetRenderInfoForItemData( i, j, k, saved );
					++models;
				}
				auto h = factory.GetModelHandleFromIndex( i, j );
				Msg( "LINKED_ASSETS subtype %u %d palette=%08x sounds=%08x anim=%08x files=%08x models=%d loaded=%d\n",
					i, j, palette.value, sounds.value, anim.value, files.value, sub.models.Count(), h.nRenderModel != 0 );
			}
		}
		for ( int i = 0; i < factory.m_renderables.Count(); ++i )
		{
			auto &r = factory.m_renderables[i];
			Digest sequences;
			for ( auto seq : r.m_animToSequences ) sequences.Add( seq );
			auto *created = factory.CreateRenderable( r.m_strType );
			Msg( "LINKED_ASSETS render %d %s %s seq=%08x loaded=%d found=%d created=%d\n", i, r.m_strType.Get(),
				r.m_model.m_strModelName.Get(), sequences.value, r.m_model.m_modelHandle.nRenderModel != 0,
				factory.GetRenderableData( r.m_strType ) == &r, created != nullptr );
			delete created;
		}
		Msg( "LINKED_ASSETS summary handles=%d/%d missing=%d\n", checked, models,
			factory.GetRenderableData( QString( "__missing_renderable" ) ) == nullptr );
	}
}
