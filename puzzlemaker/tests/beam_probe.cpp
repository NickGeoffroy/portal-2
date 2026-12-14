#include "../itembeams.h"
#include <stdio.h>

void SetTestBridgeLength( int );
void SetTestPortalable( bool );
void CompareExport( CEditorItemBase & );
void DrawLine( const QVector3D &, const QVector3D &, const QColor &, const QColor &, bool );
void glPushMatrix() { puts( "push matrix" ); }
void glPopMatrix() { puts( "pop matrix" ); }
void DrawDottedLine_NumSegments( const QVector3D &a, const QVector3D &b, const QColor &c, int width, int count )
{
	printf( "segments %d %d\n", width, count );
	DrawLine( a, b, c, c, false );
}

static void TestBeamInputs( CEditorItemBase &item )
{
	CEditorItemConnection power, polarity;
	power.SetType( CONNECTION_STANDARD );
	polarity.SetType( CONNECTION_TBEAM_POLARITY );
	for ( int i = 0; i <= 2; ++i )
	{
		item.m_Inputs.RemoveAll();
		for ( int j = 0; j < i; ++j ) item.m_Inputs.AddToTail( &power );
		item.AddInput( &power, false );
		item.AddInput( &power, true );
		item.RemoveInput( &power );
		item.m_Inputs.AddToTail( &polarity );
		item.AddInput( &power, false );
		item.RemoveInput( &power );
		item.AddInput( &polarity, false );
		item.RemoveInput( &polarity );
	}
	item.m_Inputs.RemoveAll();
}

void TestBeams( CEditorItemFactory::ItemData &data, QString *values )
{
	puts( "beam tests" );
	CItemLaserEmitter laser;
	CItemTBeam funnel;
	laser.m_ID = 1201;
	funnel.m_ID = 1202;
	laser.m_pItemData = funnel.m_pItemData = &data;
	data.m_strType = QString( "ITEM_LASER_EMITTER_CENTER" );
	printf( "laser config %d\n", laser.m_nConfig );
	TestBeamInputs( laser );
	data.m_strType = QString( "ITEM_TBEAM" );
	TestBeamInputs( funnel );
	data.m_defaultProperties.SetLessFunc( DefLessFunc( ItemPropertyType_t ) );
	funnel.OnPreExport();
	data.m_defaultProperties.Insert( ITEM_PROPERTY_CONNECTION_COUNT_POLARITY, QString( "0" ) );
	data.m_strTargetName = QString( "tbeam" );
	data.m_instances.SetCount( 3 );
	for ( int i = 0; i < 3; ++i )
	{
		data.m_instances[i].m_strName.Format( "beam%d.vmf", i );
		data.m_instances[i].m_exportLimit = ExportLimitData_t{ i + 1, i, 2, 1 };
	}
	CEditorItemConnection polarity;
	polarity.SetType( CONNECTION_TBEAM_POLARITY );
	funnel.m_vFacingOffset = funnel.m_vecLocalPos = {};
	for ( int i = 0; i < 3; ++i )
	{
		if ( i ) funnel.m_Inputs.AddToTail( &polarity );
		SetTestPortalable( i == 1 );
		CompareExport( funnel );
	}
	funnel.m_Inputs.RemoveAll();
	auto *view = GetViewport();
	view->minCameraDistance = 1;
	view->maxCameraDistance = 11;
	const IntVector3D axes[] = { {0,0,1}, {1,0,0}, {0,1,0}, {0,0,-1}, {-1,0,0}, {0,-1,0} };
	for ( int kind = 0; kind < 3; ++kind )
	{
		CEditorItemBase *item = kind == 2 ? static_cast<CEditorItemBase *>( &funnel ) : &laser;
		auto render = [&]() { if ( kind == 2 ) funnel.RenderTranslucent(); else laser.RenderTranslucent(); };
		data.m_strType = QString( kind == 2 ? "ITEM_TBEAM" : kind ? "ITEM_LASER_EMITTER_OFFSET" : "ITEM_LASER_EMITTER_CENTER" );
		for ( int i = 0; i < 6; ++i )
		{
			item->m_ivUp = axes[i];
			item->m_ivForward = axes[(i + 1) % 6];
			item->m_ivVoxelPos.Init( 3, 4, 5 );
			item->m_vecLocalPos = item->GetVoxelPos().ToQVector3D();
			SetTestBridgeLength( i );
			view->cameraDistance = 1.f + ( i % 3 ) * 5.f;
			view->m_iEnabledGeometryTypes = 32;
			render();
			view->m_iEnabledGeometryTypes = 8;
			for ( int mode = 0; mode < ( kind == 2 ? 8 : 4 ); ++mode )
			{
				printf( "beam %d %d %d\n", kind, i, mode );
				item->m_selectState = mode & 2 ? SELECT_STATE_SOLE_SELECTION : SELECT_STATE_UNSELECTED;
				values[ITEM_PROPERTY_START_ENABLED] = QString( mode & 1 ? "1" : "0" );
				values[ITEM_PROPERTY_START_REVERSED] = QString( mode & 4 ? "1" : "0" );
				render();
			}
		}
		item->m_vecLocalPos.v[1] += .25f;
		item->m_selectState = SELECT_STATE_HOVER;
		values[ITEM_PROPERTY_START_ENABLED] = QString( "0" );
		render();
	}
	SetTestBridgeLength( -1 );
}
