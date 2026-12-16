#include "../itemVMFExport.h"
#include "../brushcreation.h"
#include "../editorfiles.h"
#include "item_base_probe.h"
#include "chamber_fixture.h"

static int checks, failures;
static void Check( bool ok, int line )
{
	++checks;
	if ( !ok && ++failures <= 8 ) printf( "Chamber VMF mismatch at line %d\n", line );
}
#define CHECK( value ) Check( ( value ), __LINE__ )

CEditorItemFactory g_ItemManager;
ExportLimitDetailedData_t g_ExportLimitDetailedData;
static CEditorItemBase low, high;
static CEditorItemFactory::ItemData data;
static int gooItems, columns;
static bool paint, embedded, small;

CQP2EditorMainWindow *GetMainWindow() { abort(); return nullptr; }
CQP2EditorViewport *GetViewport() { abort(); return nullptr; }
void CQP2EditorMainWindow::ChamberModified() { abort(); }
void CQP2EditorViewport::MarkVoxelDataDirty() { abort(); }
Orientation_t GetOppositeSide( Orientation_t side ) { return Orientation_t( ( side + 3 ) % 6 ); }
ConnectionType_t CEditorItemConnection::GetType() const { abort(); return ConnectionType_t( 0 ); }
unsigned CEditorItemBase::GetID() const { return m_ID; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
int QColor::red() const { return rgba & 255; }
int QColor::green() const { return ( rgba >> 8 ) & 255; }
int QColor::blue() const { return ( rgba >> 16 ) & 255; }

void ExportLimitDetailedData_t::Reset()
{
	m_items.SetCount( 2 );
	m_items[0] = m_items[1] = m_world = m_antlines = ExportLimitData_t();
	columns = 0;
}
ExportLimitData_t &ExportLimitDetailedData_t::GetItemExportLimit( unsigned i )
{
	return m_items[i];
}
ExportLimitData_t &ExportLimitDetailedData_t::GetItemExportLimit( const QString &type )
{
	CHECK( type == "ITEM_POINT_LIGHT" );
	return m_items[0];
}

bool CEditorItemFactory::HasPaintItems() const { return paint; }
void CEditorItemFactory::GetItemsOfDataType( const QString &type, QVector<CEditorItemBase *> &out )
{
	if ( type == "ITEM_LIGHT_PANEL" ) { CHECK( !out.Count() ); out.AddToTail( &low ); }
	else if ( type == "ITEM_BARRIER_HAZARD" ) { CHECK( out.Count() == 1 ); out.AddToTail( &high ); }
	else if ( type == "ITEM_GOO" )
	{
		if ( gooItems ) out.AddToTail( &low );
		if ( gooItems == 2 ) out.AddToTail( &high );
	}
	else CHECK( false );
}

bool CVoxelTestChamber::HasSmallGridItem( const IntVector3D &, Orientation_t ) { return small; }
bool CVoxelTestChamber::IsValidSolid( const IntVector3D &p )
{
	if ( !IsSolid( p ) ) return false;
	for ( int i = 0; i < 6; ++i )
		if ( !IsSolid( p + SurfaceNormal( Orientation_t( i ) ) ) ) return true;
	return false;
}
bool CEditorItemFactory::CheckIfItemEmbeds( int x, int y, int z ) const
{
	return embedded && x == -1 && y == 0 && z == 0;
}
bool CVoxelTestChamber::ShouldExportVoxel( int x, int y, int z )
{
	return IsValidSolid( IntVector3D( x, y, z ) ) && !g_ItemManager.CheckIfItemEmbeds( x, y, z );
}

void CEditorItemFactory::ExportWorldSolidsForItems( QString *out )
{
	if ( out ) *out += "world-items\n";
	g_ExportLimitDetailedData.m_items[0].m_nBrushCount += 2;
}
void CEditorItemFactory::ExportItemsToVMF( QString *out )
{
	if ( out ) *out += "items\n";
	g_ExportLimitDetailedData.m_items[0].m_nEntityCount += 3;
	g_ExportLimitDetailedData.m_antlines.m_nOverlayCount += 4;
}
void CreateGooSolid( const IntVector3D &top, const IntVector3D &bottom, bool surface, bool cheap,
	ExportLimitData_t &limits, QString *out )
{
	CHECK( &limits == &g_ExportLimitDetailedData.m_items[1] );
	CHECK( surface && cheap == ( gooItems == 2 ) );
	CHECK( top == ( columns ? high : low ).GetVoxelPos() );
	CHECK( bottom == IntVector3D( top.x(), top.y(), columns ? 1 : 0 ) );
	++columns;
	++limits.m_nBrushCount;
	limits.m_nBrushSideCount += 6;
	if ( out ) *out += "goo\n";
}
void VMFEntityGenericHeader( const QString &name, const QString &target, ExportLimitData_t &limits, QString *out )
{
	CHECK( name == "light" && !target.Length() );
	++limits.m_nEntityCount;
	if ( out ) *out += "entity\n{\n";
}

// FNV-1a fingerprints from the original Win32 exporter cover whitespace,
// winding order, material paths and ID allocation as well as field values.
static unsigned Hash( const QString &text )
{
	unsigned hash = 2166136261u;
	for ( const char *p = text.Get(); *p; ++p )
		hash = ( hash ^ static_cast<unsigned char>( *p ) ) * 16777619u;
	return hash;
}

// Capture the file payload without requiring an engine filesystem.
static QString expected;
static int closes;
QFile::QFile( const char *path ) : name( path ), isOpen( false ) {}
QFile::~QFile() { close(); }
bool QFile::open( QIODevice::OpenModeFlag access )
{
	CHECK( access == QIODevice::WriteOnly );
	isOpen = name == "test.vmf";
	return isOpen;
}
void QFile::close()
{
	if ( !isOpen ) return;
	isOpen = false;
	++closes;
	CHECK( expected.Length() == buffer.TellPut() &&
		memcmp( expected.Get(), buffer.Base(), expected.Length() ) == 0 );
}

struct ChamberProbe
{
	static void Materials( CVoxelTestChamber &c )
	{
		QString names;
		for ( int i = 0; i < 6; ++i )
		for ( int grid = 0; grid < 6; ++grid )
		for ( int white = 0; white <= 1; ++white )
		{
			names += c.GetSurfaceMaterial( Orientation_t( i ), white != 0, MaterialGridType_t( grid ) );
			names += "\n";
		}
		CHECK( Hash( names ) == 0xa0a120a5u );

		const IntVector3D pos( 0, 1, 0 );
		c.ResetExportID();
		const unsigned a = c.AddAdditionalFace( pos, ORIENTATION_X_POS );
		c.AddAdditionalFace( pos, ORIENTATION_X_NEG );
		c.AddAdditionalFace( IntVector3D( 1, 0, 0 ), ORIENTATION_X_POS );
		const unsigned b = c.AddAdditionalFace( pos, ORIENTATION_X_POS );
		QVector<unsigned> ids;
		ids.AddToTail( 17 );
		c.GetAllFaceIDsForSurface( pos, ORIENTATION_X_POS, ids );
		CHECK( ids.Count() == 4 && ids[0] == 17 && ids[1] == c.GetExportIDForVoxelSurface( 1, 1, 0, ORIENTATION_X_NEG ) );
		CHECK( a == 59054 && b == a + 3 && ids[2] == a && ids[3] == b );
	}

	static void Faces( CVoxelTestChamber &c )
	{
		c.SetChamberSize( IntVector3D( 3, 3, 3 ) );
		QString faces;
		for ( int side = 0; side < 6; ++side )
		for ( int flags = 0; flags < 8; ++flags )
		{
			small = ( flags & 1 ) != 0;
			faces += c.VMFFace( 1, 1, 1, Orientation_t( side ), ( flags & 2 ) != 0, ( flags & 4 ) != 0 );
		}
		small = false;
		c.voxels[0][1][1].m_gooState = GOO_TOP;
		const auto goo = c.VMFFace( 1, 1, 1, ORIENTATION_X_NEG, true, true );
		CHECK( strstr( goo.Get(), "metal/black_wall_metal_002b" ) );
		c.voxels[0][1][1].m_gooState = GOO_NONE;
		CHECK( Hash( faces ) == 0x9e237ea1u );
	}

	static void World( CVoxelTestChamber &c, int pass )
	{
		const auto &limits = g_ExportLimitDetailedData;
		gooItems = pass > 1 ? pass - 1 : 0;
		paint = pass > 0;
		embedded = pass == 1;
		c.SetChamberSize( pass ? IntVector3D( 3, 2, 4 ) : IntVector3D( 1, 1, 1 ) );
		if ( pass )
		{
			c.voxels[2][1][0].m_bSolid = true;
			c.SetPortalable( IntVector3D( 0, 0, 0 ), ORIENTATION_COUNT, true );
			c.SetPortalable( IntVector3D( 2, 1, 1 ), ORIENTATION_Z_POS, true );
		}
		if ( gooItems ) c.voxels[0][1][1].m_gooState = GOO_TOP;
		if ( gooItems == 2 ) c.voxels[2][1][2].m_gooState = GOO_TOP;
		QString text;
		c.GetVMFExportString( &text );
		CHECK( !c.additionalFaces.Count() && c.chamberItems.Count() == 2 && columns == gooItems );
		CHECK( strstr( text.Get(), paint ? "\"paintinmap\" \"1\"" : "\"paintinmap\" \"0\"" ) );
		CHECK( strstr( text.Get(), "}\nitems\ncameras\n" ) );
		static const unsigned fingerprints[] = { 0xc2ad14c6u, 0xde5c59e0u, 0x28d518d8u, 0x99809dafu };
		static const unsigned lastID[] = { 59090, 59346, 59352, 59352 };
		CHECK( Hash( text ) == fingerprints[pass] && c.nextExportID == lastID[pass] );
		const int brushes = limits.m_world.m_nBrushCount;
		CHECK( limits.m_world.m_nBrushSideCount == 6 * brushes );
		c.UpdateCachedExportLimit();
		CHECK( columns == gooItems && c.nextExportID == 59053 );
		CHECK( c.m_exportLimit.m_nBrushCount == brushes + 2 + gooItems );
		CHECK( c.m_exportLimit.m_nBrushSideCount == 6 * ( brushes + gooItems ) );
		CHECK( c.m_exportLimit.m_nEntityCount == 3 && c.m_exportLimit.m_nOverlayCount == 4 );
		QString repeated;
		c.GetVMFExportString( &repeated );
		CHECK( text == repeated );
	}

	static void Lights( CVoxelTestChamber &c )
	{
		g_ExportLimitDetailedData.Reset();
		c.SetChamberSize( IntVector3D( 6, 3, 3 ) );
		c.voxels[4][1][1].m_bSolid = true;
		QString text;
		c.AutoLightAmbient( &text );
		auto &limits = g_ExportLimitDetailedData.m_items[0];
		CHECK( limits.m_nEntityCount == 1 );
		CHECK( strstr( text.Get(), "\"origin\" \"192 192 192\"" ) );
		c.VMFLight( -1, 2, 0, QColor( 0xff030201u ), 99, limits, &text );
		CHECK( strstr( text.Get(), "\"_light\" \"1 2 3 99\"" ) );
		c.AutoLightAmbient( nullptr );
		CHECK( limits.m_nEntityCount == 3 );
		CHECK( Hash( text ) == 0x9702c568u );
	}
};

int main()
{
	data.m_nItemIndex = 1;
	low.m_pItemData = high.m_pItemData = &data;
	low.m_ivVoxelPos.Init( 0, 1, 1 );
	high.m_ivVoxelPos.Init( 2, 1, 2 );
	ChamberProbe::Materials( g_TestChamber );
	ChamberProbe::Faces( g_TestChamber );
	for ( int i = 0; i < 4; ++i ) ChamberProbe::World( g_TestChamber, i );
	g_TestChamber.GetVMFExportString( &expected );
	CHECK( !g_TestChamber.ExportVMFFile( QString( "fail.vmf" ) ) && !closes );
	CHECK( g_TestChamber.ExportVMFFile( QString( "test.vmf" ) ) && closes == 1 );
	CHECK( Hash( expected ) == 0x99809dafu );
	ChamberProbe::Lights( g_TestChamber );
	printf( "Chamber VMF checks %d, failures %d\n", checks, failures );
	return failures != 0;
}
