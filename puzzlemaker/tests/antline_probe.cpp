#include "../antline_routing.h"
#include <stdio.h>

using Points = QVector<CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t>;
static QVector<Points> endpoints[2];
static CEditorItemBase *gridSender;
static AntLineSurface_t floorFace = { ORIENTATION_Z_POS };
static AntLineNode_t grid[25];
static int budget;
static ConnectionVisibility_t visibility;
static bool colliding;
const QVector<Points> *ConnectionGridPoints( CEditorItemBase *item )
{
	return gridSender ? &endpoints[item != gridSender] : nullptr;
}

bool CVoxelTestChamber::CanUpdateAntLine() { return budget-- > 0; }
void CVoxelTestChamber::ResetAntLineTempData()
{
	puts( "reset antline" );
	for ( auto &node : grid )
	{
		node.m_bProcessed = false;
		node.m_nCost = INT_MAX;
		node.m_fromDir = INVALID_ORIENTATION;
		node.m_pFrom = nullptr;
	}
}
bool CVoxelTestChamber::IsValidAntLineNode( AntLineNode_t *n ) { return n != nullptr; }
AntLineNode_t *CVoxelTestChamber::GetAntLineNode( const IntVector3D &, Orientation_t, const QVector3D &v )
{
	for ( auto &node : grid )
		if ( v.v[0] == node.m_vPos.v[0] && v.v[1] == node.m_vPos.v[1] ) return &node;
	return nullptr;
}
bool CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t::IsValidPosition() const { return true; }
ConnectionVisibility_t CEditorItemBase::GetConnectionVisibility() const { return visibility; }
bool CEditorItemBase::IsCollidingWith( CEditorItemBase * ) { return colliding; }
Orientation_t GetOppositeSide( Orientation_t side ) { return Orientation_t( ( side + 3 ) % 6 ); }
IntVector3D GetPositiveNormal( const IntVector3D &v ) { return IntVector3D( abs( v.x() ), abs( v.y() ), abs( v.z() ) ); }
QVector3D GetCenterOnPlane( const IntVector3D &v, Orientation_t side )
{
	return GetCenterOnPlane( v, AntLineRouting::Normal( side ) );
}

unsigned CQP2EditorViewport::LoadOpenGLTexture( const QString &name )
{
	static unsigned id = 100;
	printf( "texture %u %s\n", ++id, name.Get() );
	return id;
}

void TestAntLineTextures()
{
	auto *manager = GetAntLineTextureManager();
	if ( manager != &g_AntLineTextureManager ) abort();
	for ( int pass = 0; pass < 2; ++pass )
	{
		manager->LoadAntLineTextures();
		for ( int i = 0; i < INDICATOR_DOT_COUNT; ++i )
		{
			auto type = IndicatorDotType_t( i );
			printf( "dot %u %s\n", manager->GetIndicatorDotTexture( type ), manager->GetIndicatorDotMaterial( type ).Get() );
		}
		for ( int i = 0; i < INDICATOR_PANEL_NONE; ++i )
			printf( "panel %u\n", manager->GetIndicatorPanelTexture( IndicatorPanelType_t( i ) ) );
		for ( int i = 0; i < 4; ++i )
		{
			auto type = DoorSignage_t( i );
			printf( "door %u %s\n", manager->GetDoorSignageTexture( type ), manager->GetDoorSignageMaterial( type ).Get() );
		}
		// Reload mid-cycle so a reset of the next shape would be visible.
		for ( int i = 0; i < 13; ++i )
		{
			auto type = manager->GetIndicatorSignageType();
			printf( "shape %d %u %s\n", type, manager->GetIndicatorSignageTexture( type ),
				manager->GetIndicatorSignageMaterial( type ).Get() );
		}
	}
}

class SignPairProbe : public CEditorItemConnectionAntLine
{
public:
	void Check( IndicatorSignageType_t expected )
	{
		OnUpdate();
		FrameUpdate();
		printf( "pair %d %d %d panel %d\n", IsReady(), m_senderPanel.m_indicatorSignageType,
			m_receiverPanel.m_indicatorSignageType, GetEndPanelIndicatorType() );
		if ( !IsReady() || m_senderPanel.m_indicatorSignageType != expected ||
			m_receiverPanel.m_indicatorSignageType != expected ) abort();
	}
};


static void SetEndpoints( CEditorItemBase *source, int row, int offset, bool blocked )
{
	gridSender = source;
	for ( int i = 0; i < 25; ++i )
	{
		auto &node = grid[i];
		node.m_pParentSurface = &floorFace;
		node.m_bAntLineX = blocked && i % 5 == 2;
		node.m_bAntLineY = false;
		node.m_vPos = {{ 3.25f + .125f * ( i % 5 ), 3.75f - .125f * ( i / 5 ), 1 }};
		node.m_neighborNodes[0] = i % 5 < 4 ? &grid[i+1] : nullptr;
		node.m_neighborNodes[1] = i < 20 ? &grid[i+5] : nullptr;
		node.m_neighborNodes[2] = i % 5 ? &grid[i-1] : nullptr;
		node.m_neighborNodes[3] = i >= 5 ? &grid[i-5] : nullptr;
	}
	for ( int end = 0; end < 2; ++end )
	{
		auto &groups = endpoints[end];
		groups.Purge();
		auto &points = groups[groups.AddToTail()];
		auto &pt = points[points.AddToTail()];
		int index = end ? row * 5 + 4 : 0;
		int sign = end ? 1 : -1;
		pt.m_start.m_ivVoxelPos.Init( 3, 3, 1 );
		pt.m_start.m_ivDir.Init( sign, 0, 0 );
		pt.m_start.m_vPos = grid[index].m_vPos;
		pt.m_start.m_vSignageOffset = grid[index - sign * 2].m_vPos;
		pt.m_start.m_planeSide = ORIENTATION_Z_POS;
		pt.m_offset.m_ivVoxelPos = pt.m_start.m_ivVoxelPos;
		pt.m_offset.m_ivDir = pt.m_start.m_ivDir;
		pt.m_offset.m_vPos = grid[index - sign * offset].m_vPos;
		pt.m_offset.m_planeSide = ORIENTATION_Z_POS;
		pt.m_nGroupID = 0;
		pt.m_pConnectedItem = nullptr;
	}
}

class GridLineProbe : public CEditorItemConnectionAntLine
{
public:
	void Check( int scenario )
	{
		printf( "grid %d\n", scenario );
		GetViewport()->m_iEnabledGeometryTypes = 8;
		OnUpdate();
		for ( int frame = 0; ShouldFrameUpdate(); ++frame )
		{
			if ( frame > 40 ) abort();
			budget = 4;
			FrameUpdate();
			printf( "step %d %d %d %d\n", frame, IsReady(), m_nIteration, m_nCurrentPriority );
		}
		for ( int i = 0; i < m_AntLinePath.Count(); ++i )
		{
			auto &p = m_AntLinePath[i];
			printf( "path %d %d %g %g %g %g %g %g\n", p.m_surfaceSide, p.m_indicatorDotType,
				p.m_vStart.v[0], p.m_vStart.v[1], p.m_vStart.v[2], p.m_vEnd.v[0], p.m_vEnd.v[1], p.m_vEnd.v[2] );
		}
		SignagePanel_t *panels[] = { &m_senderPanel, &m_receiverPanel };
		for ( auto *panel : panels )
		{
			printf( "sign %d %d panel %d %d\n", panel->m_indicatorSignageType, panel->m_SignagePlane,
				panel->m_indicatorPanelType, panel->m_panelPlane );
			for ( int i = 0; i < 4; ++i )
			{
				auto &a = panel->m_signageQuad[i], &b = panel->m_panelQuad[i];
				printf( "quad %g %g %g %g %g %g\n", a.v[0],a.v[1],a.v[2], b.v[0],b.v[1],b.v[2] );
			}
		}
		Highlight( ( scenario & 1 ) != 0 );
		Render();
		ExportLimitData_t limit = {};
		QString out;
		Export( limit, &out );
		printf( "export %d %d\n%s", limit.m_nEntityCount, limit.m_nOverlayCount, out.Get() );
		if ( auto *panel = CreateIndicatorPanelItem() )
		{
			auto p = panel->GetLocalPos();
			printf( "local %g %g %g\n", p.v[0], p.v[1], p.v[2] );
		}
		OnWorldMoved( IntVector3D( 1, -2, 1 ) );
		Render();
	}
};

void SetSignTestPoint();
void SetBlockedX( int );
void TestSignPairs( CEditorItemFactory::ItemData &a, CEditorItemFactory::ItemData &b, QString *values )
{
	SetSignTestPoint();
	CEditorItemBase source, target;
	source.m_ID = 1401;
	target.m_ID = 1402;
	source.m_pItemData = &a;
	target.m_pItemData = &b;
	b.m_strType = QString( "ITEM_TBEAM" );
	values[ITEM_PROPERTY_TIMER_DELAY] = QString( "0" );
	g_TestChamber.m_bDoneGeneratingAntLineMap = g_TestChamber.m_bDoneNeighboringSurfaces = true;
	SignPairProbe line;
	line.SetSender( &source );
	line.SetReceiver( &target );
	int nextShape = GetAntLineTextureManager()->GetIndicatorSignageType() + 1;
	visibility = CONNECTION_VISIBILITY_NONE;
	line.Check( INDICATOR_SIGNAGE_NONE );
	visibility = CONNECTION_VISIBILITY_SIGNAGE;
	colliding = true;
	line.Check( INDICATOR_SIGNAGE_NONE );
	colliding = false;
	// Hidden and colliding connections should not consume a shape.
	for ( int i = 0; i <= INDICATOR_SIGNAGE_NONE; ++i )
		line.Check( IndicatorSignageType_t( ( nextShape + i ) % INDICATOR_SIGNAGE_NONE ) );

	source.m_selectState = SELECT_STATE_SOLE_SELECTION;
	a.m_strTargetName = QString( "test" );
	for ( int i = 0; i < 13; ++i )
	{
		SetEndpoints( &source, i == 0 ? 0 : 4, i == 2 ? 1 : 0, i == 3 || i == 9 );
		visibility = i == 8 ? CONNECTION_VISIBILITY_NONE : i >= 4 ? CONNECTION_VISIBILITY_SIGNAGE : CONNECTION_VISIBILITY_ANTLINE;
		values[ITEM_PROPERTY_TIMER_DELAY] = QString( i == 2 || i == 5 ? "3" : "0" );
		b.m_strType = QString( i == 6 ? "ITEM_EXIT_DOOR" : "ITEM_TBEAM" );
		if ( i == 9 )
		{
			// A barrier cuts off the first receiver point. The second priority
			// is on the sender's side and should win on the next frame.
			visibility = CONNECTION_VISIBILITY_ANTLINE;
			auto &group = endpoints[1][endpoints[1].AddToTail()];
			auto pt = endpoints[1][0][0];
			pt.m_start.m_vPos = pt.m_offset.m_vPos = grid[21].m_vPos;
			group.AddToTail( pt );
		}
		if ( i >= 10 )
		{
			// Move the timer's sign to a voxel edge and check both folds.
			values[ITEM_PROPERTY_TIMER_DELAY] = QString( "6" );
			endpoints[1][0][0].m_start.m_vSignageOffset.v[0] = 3.125f;
			SetBlockedX( i == 10 ? 2 : -100 );
			if ( i == 12 ) endpoints[0].Purge();
		}
		GridLineProbe test;
		test.SetSender( &source );
		test.SetReceiver( &target );
		test.Check( i );
	}
	gridSender = nullptr;
}

