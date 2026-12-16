#include "../utils.h"
#include "../editorfiles.h"
#include "item_base_probe.h"

class IFileSystem;
IFileSystem *g_pFullFileSystem = nullptr;
double g_flCurTime;
#include "chamber_fixture.h"
CEditorItemFactory g_ItemManager;
static int blocking, capabilities;
static bool unbounded;
static bool connected;
static CEditorItemConnection input, output;
unsigned CEditorItemBase::GetID() const { return m_ID; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
const IntVector3D &CEditorItemBase::GetUp() const { return m_ivUp; }
const QVector<CEditorItemConnection *> &CEditorItemBase::GetInputs() const { return m_Inputs; }
const QVector<CEditorItemConnection *> &CEditorItemBase::GetOutputs() const { return m_Outputs; }
bool CEditorItemBase::CanTakeInputs( bool strict ) { return ( capabilities & ( 1 << ( 2*m_ID ) ) ) && ( !strict || m_ID ); }
bool CEditorItemBase::CanGiveOutputs( bool strict ) { return ( capabilities & ( 2 << ( 2*m_ID ) ) ) && ( !strict || !m_ID ); }
CEditorItemConnection *CEditorItemFactory::ConnectionExists( CEditorItemBase *a, CEditorItemBase *b )
{
	printf( "check %d %d ", a->m_ID, b->m_ID );
	return connected ? &input : nullptr;
}
bool CVoxelTestChamber::IsSolid( const IntVector3D &v )
{
	if ( unbounded ) return v.x() != 0;
	if ( abs( v.y() ) > 3 ) return true;
	return ( blocking & ( 1 << ( v.y() + 3 + v.x()*7 ) ) ) != 0;
}

static void Print( const IntVector3D &v ) { printf( " %d %d %d", v.x(), v.y(), v.z() ); }
static void Print( const QVector3D &v ) { printf( " %.7g %.7g %.7g", v.v[0], v.v[1], v.v[2] ); }
static void Strings()
{
	for ( int i = -1; i < 9; ++i )
	{
		QString index; index.Format( "%d", i );
		QString names[] = { GetAngledPanelTypeString( AngledPanelType_t(i) ), GetCubeTypeString( CubeType_t(i) ),
			GetHazardTypeString( BarrierHazardType_t(i) ), GetButtonTypeString( ButtonType_t(i) ),
			GetPaintFlowTypeString( PaintFlowType_t(i) ), GetPaintTypeString( PaintType_t(i) ),
			GetHandleStringFromType( HandleType_t(i) ), GetGridTypeString( MaterialGridType_t(i) ),
			GetDesiredFacingStringFromType( DesiredOrientation_t(i) ), GetOrientationString( Orientation_t(i) ),
			GetInvalidSurfacesString( i ), GetButtonItemTypeFromButtonType( ButtonType_t(i) ),
			GetCubeItemTypeFromCubeType( index ) };
		printf( "%d", i );
		for ( const auto &s : names ) printf( "|%s", s.Get() );
		puts( "" );
		printf( "%d %d %d %d %d %d %d %d %d %d %d\n", GetAngledPanelTypeFromString( names[0] ),
			GetCubeTypeFromString( names[1] ), GetHazardTypeFromString( names[2] ), GetButtonTypeFromString( names[3] ),
			GetPaintFlowTypeFromString( names[4] ), GetPaintTypeFromString( names[5] ), GetHandleTypeFromString( names[6] ),
			GetGridTypeFromString( names[7] ), GetDesiredFacingFromString( names[8] ), GetOrientationFromString( names[9] ),
			GetInvalidSurfacesFromString( names[10] ) );
	}
	const char *tokens[] = { "", "unknown", "companion", "HANDLE_8_POSITIONS", "COLLIDE_EVERYTHING", "COLLIDE_NOTHING",
		"COLLIDE_SOLID", "COLLIDE_PHYSICS", "COLLIDE_ANTLINES", "COLLIDE_FIZZLER", "COLLIDE_BRIDGE", "COLLIDE_GLASS", "COLLIDE_GRATING" };
	for ( auto token : tokens )
	{
		QString s( token );
		printf( "parse %s %d %d %d %d %d %d %d %d %d %d %d %d\n", token, GetVoxelCollisionFlagFromString( s ),
			GetAngledPanelTypeFromString( s ), GetCubeTypeFromString( s ), GetHazardTypeFromString( s ), GetButtonTypeFromString( s ),
			GetPaintFlowTypeFromString( s ), GetPaintTypeFromString( s ), GetHandleTypeFromString( s ), GetGridTypeFromString( s ),
			GetDesiredFacingFromString( s ), GetOrientationFromString( s ), GetInvalidSurfacesFromString( s ) );
	}
	const char *numbers[] = { "", "1", "-0 3.25", "  12.5  -6.5  4.25 ", "2 3 4 5", "bad 2 -3.1", "3\t4 6" };
	for ( auto number : numbers )
	{
		QString s( number );
		printf( "%s %s\n", QVector3DToString( QStringToQVector3D( s ) ).Get(), IntVector3DToString( QStringToIntVector3D( s ) ).Get() );
	}
	QString connection = CreateConnectionString( QString("OnPressed"), QString("target"), QString("Enable") );
	printf( "sep %d ", GetSpecialHammerCharacter().Get()[0] );
	QFile file( "memory" );
	file.mode = QIODevice::WriteOnly;
	QDataStream stream( &file );
	WriteRawStringToDataStream( stream, connection );
	WriteRawStringToDataStream( stream, QString("end") );
	for ( int i = 0; i < file.buffer.TellPut(); ++i ) printf( "%02x", ((unsigned char *)file.buffer.Base())[i] );
	puts( "" );
	PrintTab( 2, QString("utility test") );
}

static void Geometry()
{
	IntVector3D axes[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1}, {2,-3,4}, {0,0,0} };
	for ( int i = 0; i < 6; ++i )
	{
		auto side = Orientation_t( i );
		IntVector3D x,y;
		GetXYonPlane( side, x, y );
		printf( "plane %d %d", i, GetOppositeSide( side ) ); Print( x ); Print( y ); puts( "" );
		const float extents[] = { 0, .5f, 1, 1.009f, 1.011f, 3.5f };
		for ( float size : extents )
		{
			QVector3D low = {{ -2.25f, 0, 3.5f }}, high = {{ size, size, size+4 }};
			QVector<IntVector3D> voxels;
			voxels.AddToTail( {9,9,9} );
			UTIL_GetSolidVoxelsBehindSurfaceBounds( low, high, side, voxels );
			Print( SurfacePosToVoxelPos( low, side ) );
			for ( int j = 0; j < voxels.Count(); ++j ) Print( voxels[j] );
			puts( "" );
		}
	}
	for ( auto &a : axes )
	{
		auto p = a.ToQVector3D();
		printf( "normal %d %d %d", NormalSurface( a ), IsPositiveNormal( a ), IsPositiveNormal( p ) );
		Print( GetPositiveNormal( a ) ); Print( GetVoxelCenter( a ) ); Print( AddCenterVoxelOffset( p ) ); puts( "" );
		for ( auto &b : axes )
		{
			auto q = b.ToQVector3D();
			IntVector3D ang, f, r, u;
			QVector3D angles;
			VectorAngles( a, b, ang ); QVectorAngles( p, q, angles );
			AngleVectors( ang, &f, &r, &u );
			Print( ang ); Print( angles ); Print( f ); Print( r ); Print( u );
			QMatrix4x4 mat = {};
			VectorMatrix( a, b, mat );
			for ( auto &row : mat.m ) for ( float v : row ) printf( " %g", v );
			puts( "" );
			Print( GetMins( a,b ) ); Print( GetMaxs( a,b ) ); Print( GetMins( p,q ) ); Print( GetMaxs( p,q ) );
			Print( GetCenterOnPlane( a,b ) );
			auto dir = NormalSurface( b );
			if ( dir != INVALID_ORIENTATION ) Print( GetCenterOnPlane( a,dir ) );
			IntVector3D point( 0,0,0 );
			ClampIntVector3D( a,point,b ); Print( point );
			printf( " %d", IsPointWithinBounds( point,a,b ) );
			if ( a.lengthSquared() == 1 && b.lengthSquared() == 1 ) printf( " %g", AngleBetween( p,q ) );
			puts( "" );
		}
	}
	const float offsets[] = { -.002f,-.001f,0,.001f,.002f,.7f };
	for ( float x : offsets )
		for ( float y : offsets )
		{
			QVector3D angles;
			QVectorAngles( {{x,y,.9f}}, {{-.75f,.25f,0}}, angles );
			Print( angles );
			printf( " %.7g\n", AngleBetween( {{x,y,.9f}}, {{-.75f,.25f,0}} ) );
		}
	for ( int i = -180; i <= 180; i += 5 )
	{
		IntVector3D f,r,u;
		AngleVectors( { i,2*i,3*i }, &f,&r,&u ); Print( f ); Print( r ); Print( u ); puts( "" );
	}
}

static void Connections()
{
	CEditorItemBase a,b;
	a.m_ID = 0; b.m_ID = 1;
	input.SetSender( &b ); input.SetReceiver( &a ); output.SetSender( &a ); output.SetReceiver( &b );
	a.m_Inputs.AddToTail( &input ); a.m_Outputs.AddToTail( &output );
	for ( int i = 0; i < 16; ++i )
	{
		capabilities = i;
		CEditorItemBase *s = nullptr, *r = nullptr;
		UTIL_GetSenderReceiver( &a,&b,&s,&r );
		printf( "pair %d %d %d ", i, s ? s->m_ID : -1, r ? r->m_ID : -1 );
		for ( int flags = 0; flags < 4; ++flags )
		{
			connected = (flags & 2) != 0;
			printf( "%d ", UTIL_CanConnectItems( &a,&b,(flags & 1) != 0 ) );
		}
		puts( "" );
		input.SetType( ConnectionType_t( i % 4 ) );
		output.SetType( ConnectionType_t( i / 4 ) );
		for ( int kind = 0; kind <= CONNECTION_TYPE_ANY; ++kind )
		{
			auto *c = GetConnectionTypeItems( &a,&s,&r,ConnectionType_t( kind ) );
			printf( "link %d %d %d\n", c == &input ? 1 : c == &output ? 2 : 0, s ? s->m_ID : -1, r ? r->m_ID : -1 );
		}
	}
	for ( int i = -2; i < 4; ++i )
		for ( int j = 0; j < 2; ++j )
			printf( "opposite %d\n", IsSurfaceOppositeToItem( {0,j,i}, {0,0,-1}, &a ) );
	for ( blocking = 0; blocking < 16384; blocking += 13 )
	{
		IntVector3D pos;
		printf( "adjacent %d", GetPosInAdjacentLine( pos, {1,0,0}, {0,1,0}, pos ) ); Print( pos ); puts( "" );
	}
}

int main( int argc, char ** )
{
	if ( argc > 1 )
	{
		unbounded = true;
		IntVector3D result;
		if ( GetPosInAdjacentLine( {}, {1,0,0}, {}, result ) ) return 1;
		if ( GetPosInAdjacentLine( {}, {1,0,0}, {0,1,0}, result ) ) return 2;
		QVector<IntVector3D> voxels;
		UTIL_GetSolidVoxelsBehindSurfaceBounds( {}, {{1,1,1}}, INVALID_ORIENTATION, voxels );
		if ( voxels.Count() ) return 3;
		puts( "Stopped degenerate and unbounded line searches and rejected invalid surface" );
		return 0;
	}
	Strings();
	Geometry();
	Connections();
	for ( int i = 0; i < 33; ++i )
	{
		UI_MouseState_t mouse = { 0,0,{ bool(i&1),bool(i&2),bool(i&4) } };
		g_flCurTime = i / 8.0;
		printf( "ui %d %d %d %.6g %.6g\n", AnyButtonDown( mouse ), IsPointInQuad( 3,5,12,10,i,i ),
			NearEnough( float(i), 8, 2 ), GetPulsingAlpha(), CalcFovXFromFovY( 60.f+i, 1.6f ) );
	}
	return 0;
}
