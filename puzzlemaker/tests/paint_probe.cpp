#include "../itempaintdropper.h"
#include <stdio.h>
#include <stdlib.h>

static bool valid = true;
void SetTestValidity( bool value ) { valid = value; }

bool CEditorItemBase::IsValid() const { return valid; }
void CVoxelTestChamber::PieceAcrossFrom( const CEditorItemBase *item, const IntVector3D &v,
	const IntVector3D &up, IntVector3D *result, int dir, bool moving )
{
	printf( "across from %d %d %d %d %d\n", item != nullptr, v.z(), up.z(), dir, moving );
	result->Init( v.x(), v.y(), 0 );
}
void CEditorItemFactory::SetItemProperty( CEditorItemBase *item, ItemPropertyType_t property, const QString &value )
{
	printf( "set item %u %d %s\n", item->GetID(), property, value.Get() );
}
bool CEditorItemFactory::DeleteItem( CEditorItemBase *item, bool flag )
{
	printf( "delete item %u %d\n", item->GetID(), flag );
	if ( item->GetID() != 503 ) abort();
	delete item;
	return true;
}

static void ComparePaintExport( CItemPaintDropper &paint )
{
	ExportLimitData_t estimate = {}, written = {};
	QString output;
	paint.OnPreExport();
	paint.Export( estimate, nullptr );
	paint.Export( written, &output );
	if ( memcmp( &estimate, &written, sizeof( written ) ) ) abort();
	printf( "paint limits %d %d %d %d\n%s", written.m_nEntityCount, written.m_nBrushCount,
		written.m_nBrushSideCount, written.m_nOverlayCount, output.Get() );
	paint.OnPostExport();
}

void TestPaint( CEditorItemFactory::ItemData &data, QString *values )
{
	data.m_strTargetName = QString( "gel" );
	for ( int i = 0; i < 2; ++i ) data.m_instances[i].m_strName.Format( "gel%d.vmf", i );
	CItemPaintDropper paint;
	paint.m_ID = 501;
	paint.m_pItemData = &data;
	paint.m_ivVoxelPos.Init( 0, 2, 3 );
	paint.m_ivAng.Init( 0, 180, 180 );
	paint.m_ivUp.Init( 0, 0, -1 );
	paint.m_vecLocalPos = paint.GetVoxelPos().ToQVector3D();
	paint.m_vFacingOffset = {};
	paint.m_animation.current.sequence = 4;
	paint.m_animation.cycle = .25f;
	paint.m_selectState = SELECT_STATE_UNSELECTED;
	printf( "paint formed %d\n", paint.IsFullyFormed() );
	paint.CreateSubItems();
	auto *splat = static_cast<CItemPaintSplat *>( paint.GetPartner() );
	printf( "paint formed %d\n", paint.IsFullyFormed() );
	CEditorItemConnection c;
	c.SetType( CONNECTION_STANDARD );
	for ( int count = 0; count <= 2; ++count )
	{
		if ( count ) paint.m_Inputs.AddToTail( &c );
		paint.AddInput( &c, false );
		paint.AddInput( &c, true );
		paint.RemoveInput( &c );
	}
	for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
	{
		values[i] = QString( "0" );
		paint.OnPropertyChanged( ItemPropertyType_t( i ), QString( "0" ), QString( "1" ) );
		paint.OnPropertyChanged( ItemPropertyType_t( i ), QString( "1" ), QString( "1" ) );
	}
	for ( int i = -1; i < 6; ++i )
		printf( "flow %d %d %d\n", i, GetNumBlobsPerSecond( PaintFlowType_t( i ) ), GetAmbientSoundIndex( PaintFlowType_t( i ) ) );
	GetViewport()->m_iEnabledGeometryTypes = 8;
	for ( int enabled = 0; enabled < 2; ++enabled )
	{
		values[ITEM_PROPERTY_DROPPER_ENABLED].Format( "%d", enabled );
		paint.LoadExtraData( nullptr );
		paint.Validate();
		paint.RenderOpaque();
		paint.RenderIcons();
		paint.RenderTranslucent();
		ComparePaintExport( paint );
	}
	const IntVector3D normals[] = { {1,0,0}, {0,1,0}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
	for ( const auto &normal : normals )
	{
		paint.m_ivUp = normal;
		paint.m_ivForward = normal.x() ? IntVector3D( 0, 1, 0 ) : IntVector3D( 1, 0, 0 );
		for ( int height = 0; height <= 3; ++height )
		for ( int distance = -1; distance <= 4; ++distance )
		for ( int side = 0; side <= 1; ++side )
		{
			splat->m_ivVoxelPos.Init( normal.x() * distance + normal.y() * side, 2 + normal.y() * distance + normal.x() * side, height );
			bool ok = paint.ShouldHighlightValidPlacementSurface( paint.GetVoxelPos(), normal );
			printf( "placement %d %d %d %d\n", height, distance, side, ok );
		}
		splat->m_ivVoxelPos.Init( 3 * normal.x(), 2 + 3 * normal.y(), 0 );
		for ( int state = 9; state <= 10; ++state )
		for ( int sign = -1; sign <= 1; sign += 2 )
		{
			g_nOpState = ViewportOperationState_t( state );
			splat->m_ivUp.Init( 0, 0, sign );
			paint.OnMoveStart();
			paint.OnMoved( {}, {}, {}, {}, {}, {} );
			paint.SetGroupValidPos( paint.GetVoxelPos(), normal );
			paint.Validate();
			paint.OnMoveEnd();
			paint.OnWorldChanged();
			paint.RenderTranslucent();
		}
		for ( int mode = 0; mode < 3; ++mode )
		{
			valid = mode != 0;
			paint.m_selectState = mode == 2 ? SELECT_STATE_SOLE_SELECTION : SELECT_STATE_UNSELECTED;
			paint.RecomputeBlobSpeed();
			paint.RenderTranslucent();
		}
		for ( int type = 0; type < 4; ++type )
		for ( int flow = 0; flow < 5; ++flow )
		for ( int streak = 0; streak < 2; ++streak )
		{
			values[ITEM_PROPERTY_PAINT_TYPE].Format( "%d", type );
			values[ITEM_PROPERTY_PAINT_FLOW_TYPE].Format( "%d", flow );
			values[ITEM_PROPERTY_ALLOW_STREAK_PAINT].Format( "%d", streak );
			paint.RenderOpaque();
			ComparePaintExport( paint );
		}
	}
	delete splat;
}
