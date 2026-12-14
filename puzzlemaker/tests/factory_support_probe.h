#pragma once
#include "factory_model_probe.h"

int DepthTest( CEditorItemBase *const *, CEditorItemBase *const * );
void VerifyInstanceData( const CEditorItemFactory::ItemData::InstanceData_t &, const QString & );

namespace FactorySupportProbe
{
	using Factory = CEditorItemFactory;
	using Voxel = Factory::OccupiedVoxel;
	using Digest = FactoryModelProbe::Digest;

	inline void Accumulate( Digest &hash, const Voxel &voxel )
	{
		hash.Add( voxel.m_bOccupiesEntireVoxel );
		hash.Add( voxel.m_occupiedSurfaces.Count() );
		for ( int i = 0; i < voxel.m_occupiedSurfaces.Count(); ++i )
		{
			hash.Add( voxel.m_occupiedSurfaces[i].m_ivNormal );
			hash.Add( voxel.m_occupiedSurfaces[i].m_ivPos );
		}
	}

	inline void Check()
	{
		Factory empty;
		Factory::ItemSubType subtype;
		int defaults = 0;
		for ( const auto &p : empty.m_properties )
			if ( p.m_strSaveFileName == "NOT_INITIALIZED" && p.m_strExportName == "NOT_INITIALIZED" &&
				p.m_strDataFileName == "NOT_INITIALIZED" && p.m_strDefaultValue == "NOT_INITIALIZED" && !p.m_fUpdateFlags )
				++defaults;
		Digest values;
		for ( int seq : subtype.sequences ) values.Add( seq );
		for ( auto &sound : subtype.sounds ) values.Add( sound );
		auto &factory = g_ItemManager;
		const auto &map = factory.m_creators;
		Msg( "LINKED_SUPPORT defaults=%d flags=%d%d%d%d lookup=%d subtype=%08x\n", defaults, empty.m_bItemsNeedUpdating,
			empty.m_bDisableItemsNeedUpdating, empty.m_bConnectionsNeedUpdating, empty.m_bWorldChanged,
			map.Find( QString( "ItemBase" ) ) != map.InvalidIndex(), values.value );

		const IntVector3D normals[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
		const IntVector3D pos( 2, 1, 3 );
		for ( int n = 0; n < 6; ++n )
		{
			Voxel face, slice;
			face.MarkEntireSurface( normals[n] );
			slice.MarkSlice( pos, normals[n] );
			Digest faces, slices, partial;
			Accumulate( faces, face );
			Accumulate( slices, slice );
			for ( const auto &direction : normals )
			for ( int width = 0; width <= 4; ++width )
			{
				Voxel v;
				v.MarkPartialSlice( pos, normals[n], direction, width );
				Accumulate( partial, v );
			}
			Msg( "LINKED_SUPPORT side=%d counts=%d,%d face=%08x slice=%08x partial=%08x\n", n,
				face.m_occupiedSurfaces.Count(), slice.m_occupiedSurfaces.Count(), faces.value, slices.value, partial.value );
		}

		auto &eye = GetViewport()->m_camera.position;
		const auto saved = eye;
		const QVector3D cameras[] = { {}, { 1.5f, 2.5f, -3.25f }, { .05f, .15f, .45f },
			{ -5.79f, 4.12f, -3.71f }, { .49999f, .50001f, -12.02f } };
		for ( int k = 0; k < 5; ++k )
		{
			eye = cameras[k];
			Digest depth;
			for ( int i = 0; i < factory.ItemCount(); ++i )
			for ( int j = 0; j < factory.ItemCount(); ++j )
			{
				auto *a = factory.GetItemAtIndex( i ), *b = factory.GetItemAtIndex( j );
				depth.Add( DepthTest( &a, &b ) );
			}
			Msg( "LINKED_SUPPORT depth=%d count=%d hash=%08x\n", k, factory.ItemCount(), depth.value );
		}
		eye = saved;
	}

	inline void CheckInstance()
	{
		// Use impossible counts so each diagnostic is exercised against the test VMF.
		Factory::ItemData::InstanceData_t instance;
		instance.m_strName = QString( "pm_verify_2112.vmf" );
		instance.m_exportLimit = { -1, -1, -1, 0 };
		VerifyInstanceData( instance, QString( "LINKED_INSTANCE" ) );
	}
}
