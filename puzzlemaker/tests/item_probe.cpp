#include "../itembuttons.h"
#include <stdio.h>

// A small deterministic chamber for both versions of the exporter.
CVoxelTestChamber g_TestChamber;
CEditorItemFactory g_ItemManager;
// This headless probe supplies its own window without linking the editor UI.
void CQP2EditorMainWindow::closeEvent( QEvent * ) {}
static CQP2EditorMainWindow window;
static CEditorItemBase sender, receiver;
static CEditorItemFactory::ItemPropertyData properties[ITEM_PROPERTY_COUNT];
static QString values[ITEM_PROPERTY_COUNT];
static int count = 2;

unsigned CVoxelTestChamber::GetNextExportID() { static unsigned id = 100; return ++id; }
CQP2EditorMainWindow *GetMainWindow() { return &window; }
unsigned CEditorItemFactory::GetItemDataCount() const { return count; }
unsigned CEditorItemFactory::GetItemDataIndexFromType( const QString &type ) const { return type == "second" ? 1 : 0; }
int CEditorItemFactory::ItemCount() const { return 2; }
CEditorItemBase *CEditorItemFactory::GetItemAtIndex( int index ) const { return index ? &receiver : &sender; }
const CEditorItemFactory::ItemPropertyData &CEditorItemFactory::GetItemPropertyData( ItemPropertyType_t type ) const
{
	return properties[type];
}
unsigned CEditorItemBase::GetID() const { return m_ID; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
QVector3D CEditorItemBase::GetPos() const { return m_vecLocalPos; }
const QVector<CEditorItemConnection *> &CEditorItemBase::GetOutputs() const { return m_Outputs; }
int CEditorItemBase::GetInputCountForType( ConnectionType_t type ) const
{
	int matches = 0;
	for ( int i = 0; i < m_Inputs.Count(); ++i )
		if ( m_Inputs[i]->GetType() == type ) ++matches;
	return matches;
}
int CEditorItemBase::GetItemPropertyCount() const { return this == &receiver ? 0 : 4; }
QString CEditorItemBase::GetPropertyValue( ItemPropertyType_t type ) const { return values[type]; }
void CEditorItemBase::SetPropertyValue( ItemPropertyType_t type, const QString &value, bool notify )
{
	printf( "set %d %s notify %d\n", type, value.Get(), notify );
	values[type] = value;
}
void TestButtons( CEditorItemFactory::ItemData &data, CEditorItemBase &target, QString *properties );
void TestLinkedItems( QString *values );
void TestCubeDropper( CEditorItemFactory::ItemData &data, QString *values );
void TestCatapult( CEditorItemFactory::ItemData &data, QString *values );
void TestCube( CEditorItemFactory::ItemData &data, QString *values );
void TestPaint( CEditorItemFactory::ItemData &data, QString *values );
void TestSplat( CEditorItemFactory::ItemData &data, QString *values );
void TestLightStrip();
void TestBridgeAndStairs( CEditorItemFactory::ItemData &data, QString *values );
void TestPanels( CEditorItemFactory::ItemData &data, QString *values );
void TestPiston( CEditorItemFactory::ItemData &data );
void TestRail( CEditorItemFactory::ItemData &data, QString *values );
void TestBarrier( CEditorItemFactory::ItemData &data );
void TestHazard( CEditorItemFactory::ItemData &data, QString *values );
void TestBeams( CEditorItemFactory::ItemData &data, QString *values );
void TestDoorsAndGoo( CEditorItemFactory::ItemData &data, QString *values );
void TestAntLineTextures();
void TestAntLineRouting();
void TestTurret( CEditorItemFactory::ItemData &, CEditorItemFactory::ItemData & );
void TestBaseRenderable();
void TestConnectionView();
void TestSignPairs( CEditorItemFactory::ItemData &, CEditorItemFactory::ItemData &, QString * );
QString CreateConnectionString( const QString &event, const QString &target, const QString &action )
{
	QString result;
	result.Format( "%s>%s>%s", event.Get(), target.Get(), action.Get() );
	return result;
}

bool distinguishAngleAxes = false;
void VectorAngles( const IntVector3D &a, const IntVector3D &b, IntVector3D &result )
{
	// Preserve the order of the forward and up axes when testing field endpoints.
	result = distinguishAngleAxes ? a + a + b : a + b;
}
Orientation_t NormalSurface( const IntVector3D &normal )
{
	const int v[] = {normal.x(),normal.y(),normal.z()};
	for ( int i = 0; i < 3; ++i )
		if ( v[i] ) return Orientation_t( i + ( v[i] < 0 ? 3 : 0 ) );
	return INVALID_ORIENTATION;
}
QVector3D GetMins( const QVector3D &a, const QVector3D &b )
{
	QVector3D result;
	for ( int i = 0; i < 3; ++i ) result.v[i] = MIN( a.v[i], b.v[i] );
	return result;
}
QVector3D GetMaxs( const QVector3D &a, const QVector3D &b )
{
	QVector3D result;
	for ( int i = 0; i < 3; ++i ) result.v[i] = MAX( a.v[i], b.v[i] );
	return result;
}
void UTIL_GetSolidVoxelsBehindSurfaceBounds( const QVector3D &a, const QVector3D &b, Orientation_t dir, QVector<IntVector3D> &voxels )
{
	printf( "bounds %g %g %g %g %g %g %d\n", a.v[0], a.v[1], a.v[2], b.v[0], b.v[1], b.v[2], dir );
	if ( dir == ORIENTATION_Z_NEG ) return;
	voxels.AddToTail( IntVector3D( 1, 0, 0 ) );
	voxels.AddToTail( IntVector3D( 2, 0, 0 ) );
}
void CVoxelTestChamber::GetAllFaceIDsForSurface( const IntVector3D &v, Orientation_t dir, QVector<unsigned> &ids )
{
	ids.AddToTail( 100 * v.x() + dir );
	ids.AddToTail( 100 * v.x() + dir + 10 );
}

static void PrintLimits( const ExportLimitData_t &v )
{
	printf( "limits %d %d %d %d\n", v.m_nEntityCount, v.m_nBrushCount, v.m_nBrushSideCount, v.m_nOverlayCount );
}

static void TestOverlays()
{
	OverlayData_t data;
	data.m_strMaterial = QString( "test/overlay" );
	data.m_strTargetName = QString( "wall" );
	data.m_ivCenter.Init( 50, 60, 70 );
	data.m_ivDimensions.Init( 65, 98, 3 );
	const IntVector3D origin( -80, 52, 126 );
	const QVector2D repeat = {{ 0.75f, 3.25f }};
	for ( int dir = 0; dir < 6; ++dir )
	{
		int axis[3] = {};
		axis[dir % 3] = dir < 3 ? 1 : -1;
		IntVector3D normal( axis[0], axis[1], axis[2] );
		IntVector3D up = dir % 3 == 2 ? IntVector3D( 0, 1, 0 ) : IntVector3D( 0, 0, 1 );
		for ( int i = -1; i < 4; ++i )
		{
			QString result;
			data.m_nRotation = i * 90;
			ExportLimitData_t limits = {};
			VMFOverlay( data, origin, normal, up, repeat, limits, NULL );
			VMFOverlay( data, origin, normal, up, repeat, limits, &result );
			printf( "%s", result.Get() );
			PrintLimits( limits );
		}
	}
	data.m_strTargetName = QString();
	data.m_nRotation = 45;
	const QVector2D zero = {{ -0.0f, 0 }};
	ExportLimitData_t limits = {};
	QString result;
	VMFOverlay( data, origin, IntVector3D( 0, 0, 1 ), IntVector3D( 0, 1, 0 ), zero, limits, &result );
	printf( "%s", result.Get() );
	PrintLimits( limits );
}

static void TestTags()
{
	for ( int i = 0; i < 39; ++i )
	{
		const ItemTypeToTag_t &rule = g_ItemsToTags[i];
		printf( "rule %s|%s|%d|%s\n", rule.strItemType.Get(), rule.strTag.Get(), rule.propertyType, rule.strPropertyValue.Get() );
		sender.m_pItemData->m_strType = receiver.m_pItemData->m_strType = rule.strItemType;
		if ( rule.propertyType != INVALID_ITEM_PROPERTY ) values[rule.propertyType] = rule.strPropertyValue;
		for ( int j = 0; j < 2; ++j )
		{
			window.m_puzzle.m_bIsCoop = j != 0;
			values[ITEM_PROPERTY_DROPPER_ENABLED] = QString( j ? "1" : "0" );
			CUtlVector<const char *> tags;
			EnumerateTagsForCurrentPuzzle( tags );
			for ( int k = 0; k < tags.Count(); ++k ) printf( "[%s]", tags[k] );
			printf( "\n" );
		}
	}
}

int main()
{
	CEditorItemFactory::ItemData a = {}, b = {};
	sender.m_pItemData = &a;
	receiver.m_pItemData = &b;
	sender.m_ID = 42;
	receiver.m_ID = 15;
	sender.m_ivVoxelPos.Init( -2, 1, 3 );
	sender.m_ivAng.Init( 90, 270, -180 );
	sender.m_vecLocalPos = QVector3D{{ 0.25f, -0.5f, 2 }};
	sender.m_vFacingOffset = QVector3D{{ 10, 0.5f, -1 }};
	a.m_ivExportOffset.Init( 1, 2, 3 );
	a.m_strTargetName = QString( "source" );
	b.m_strTargetName = QString( "dest" );
	a.m_instances.SetCount( 1 );
	a.m_instances[0].m_strName = QString( "instances/test.vmf" );
	a.m_instances[0].m_exportLimit = ExportLimitData_t{ 2, 3, 4, 5 };
	a.m_outputStrings.SetCount( CONNECTION_TYPE_COUNT );
	b.m_inputStrings.SetCount( CONNECTION_TYPE_COUNT );
	CEditorItemConnection connections[CONNECTION_TYPE_COUNT];
	for ( int i = 0; i < CONNECTION_TYPE_COUNT; ++i )
	{
		connections[i].SetSender( &sender );
		connections[i].SetReceiver( &receiver );
		connections[i].SetType( ConnectionType_t( i ) );
		sender.m_Outputs.AddToTail( connections + i );
		if ( i != 3 ) a.m_outputStrings[i].m_strActivate.Format( "on%d", i );
		a.m_outputStrings[i].m_strDeactivate.Format( "off%d", i );
		b.m_inputStrings[i].m_strActivate.Format( "start%d", i );
		if ( i != 5 ) b.m_inputStrings[i].m_strDeactivate.Format( "stop%d", i );
	}
	for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
	{
		if ( i != 5 ) properties[i].m_strExportName.Format( "test%d", i );
		if ( i != 8 ) values[i].Format( "v%d", i );
		a.m_iPropertyIndex[i] = i == 2 ? 0 : i + 1;
	}
	ExportLimitData_t limits = {};
	QString output;
	printf( "%s%s", VMFQVector3D( QString( "key" ), sender.m_vecLocalPos, 2 ).Get(),
		VMFIntVector3D( QString( "pos" ), sender.m_ivVoxelPos, 0 ).Get() );
	VMFInstanceDefault( &sender, limits, NULL, 0 );
	VMFInstanceDefault( &sender, limits, &output, 0 );
	VMFInstance( &sender, limits, &output, 0 );
	VMFInstance( &sender, limits, &output, 1 );
	printf( "%s", output.Get() );
	PrintLimits( limits );
	ExportLimitDetailedData_t &detail = g_ExportLimitDetailedData;
	detail.Reset();
	detail.GetItemExportLimit( QString( "second" ) ) = limits;
	PrintLimits( detail.GetItemExportLimit( 1u ) );
	detail.m_world = detail.m_antlines = limits;
	count = 3;
	detail.Reset();
	PrintLimits( detail.m_world );
	PrintLimits( detail.m_antlines );
	PrintLimits( detail.GetItemExportLimit( 1u ) );
	a.m_instances.AddToTail();
	a.m_instances[1].m_strName = QString( "instances/second.vmf" );
	a.m_instances[1].m_exportLimit = ExportLimitData_t{ 7, 5, 2, 1 };
	a.m_strTargetName = QString();
	sender.m_Outputs.RemoveAll();
	QString second;
	VMFInstanceDefault( &sender, limits, &second, 1 );
	VMFInstance( &sender, limits, NULL, 1 );
	VMFInstanceDefault( &receiver, limits, &second, 0 );
	printf( "%s", second.Get() );
	PrintLimits( limits );
	const QVector3D decimals = {{ -0.0f, -123.45678f, 0.000001f }};
	printf( "%s", VMFQVector3D( QString( "precision" ), decimals, -1 ).Get() );
	TestOverlays();
	receiver.m_Inputs.AddToTail( &connections[CONNECTION_TBEAM_POLARITY] );
	TestTags();
	receiver.m_Inputs.RemoveAll();
	TestButtons( a, receiver, values );
	TestLinkedItems( values );
	TestCubeDropper( a, values );
	TestCatapult( a, values );
	TestCube( a, values );
	TestPaint( a, values );
	TestSplat( a, values );
	TestLightStrip();
	TestBridgeAndStairs( a, values );
	TestPanels( a, values );
	TestPiston( a );
	TestRail( a, values );
	TestBarrier( a );
	TestHazard( a, values );
	TestBeams( a, values );
	TestAntLineTextures();
	TestDoorsAndGoo( a, values );
	TestAntLineRouting();
	TestSignPairs( a, b, values );
	TestTurret( a, b );
	TestBaseRenderable();
	TestConnectionView();
	return 0;
}
