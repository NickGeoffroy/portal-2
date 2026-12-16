#include "utils.h"
#include "editorfiles.h"
#include "tier1/strtools.h"
#include <math.h>

// The VC10 runtime lacks the newer compiler's precise SSE2 math helpers.
#pragma function( sin, cos, tan, atan, acos, sqrt )

extern double g_flCurTime;

namespace
{
const char *const panels[] = { "90", "60", "45", "30" };
const char *const cubes[] = { "Standard", "Companion", "Reflector", "Sphere" };
const char *const hazards[] = { "Fizzler", "Laser Field" };
const char *const buttons[] = { "Weighted", "Cube", "Sphere" };
const char *const buttonItems[] = { "ITEM_BUTTON_WEIGHTED", "ITEM_BUTTON_CUBE", "ITEM_BUTTON_SPHERE" };
const char *const flows[] = { "Light", "Medium", "Heavy", "Drip", "Bomb" };
const char *const paints[] = { "Bounce", "Speed", "Conversion", "Water" };
const char *const handles[] = { "HANDLE_NONE", "HANDLE_4_DIRECTIONS", "HANDLE_36_DIRECTIONS",
	"HANDLE_8_POSITIONS", "HANDLE_6_POSITIONS", "HANDLE_5_POSITIONS", "HANDLE_CATAPULT" };
const char *const grids[] = { "1x1", "2x1", "2x2", "4x4", "4x4_Checkered", "Grid_Default" };
const char *const facings[] = { "DESIRES_ANYTHING", "DESIRES_UP", "DESIRES_DOWN", "DESIRES_HORIZONTAL" };
const char *const sides[] = { "ORIENTATION_X_POS", "ORIENTATION_Y_POS", "ORIENTATION_Z_POS",
	"ORIENTATION_X_NEG", "ORIENTATION_Y_NEG", "ORIENTATION_Z_NEG" };
const IntVector3D normals[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };

template <size_t N>
int Lookup( const QString &value, const char *const (&names)[N], int fallback = 0 )
{
	for ( int i = 0; i < int( N ); ++i )
		if ( value == names[i] ) return i;
	return fallback;
}

template <size_t N>
QString Name( int index, const char *const (&names)[N], const char *fallback = nullptr )
{
	if ( unsigned( index ) < N ) return QString( names[index] );
	return QString( fallback ? fallback : names[0] );
}
}

AngledPanelType_t GetAngledPanelTypeFromString( const QString &s ) { return AngledPanelType_t( Lookup( s, panels ) ); }
QString GetAngledPanelTypeString( AngledPanelType_t type ) { return Name( type, panels ); }
CubeType_t GetCubeTypeFromString( const QString &s ) { return CubeType_t( Lookup( s, cubes ) ); }
QString GetCubeTypeString( CubeType_t type ) { return Name( type, cubes ); }
QString GetCubeItemTypeFromCubeType( const QString &s )
{
	const char *const indices[] = { "0", "1", "2", "3" };
	const char *const items[] = { "ITEM_CUBE_WEIGHTED", "ITEM_CUBE_COMPANION", "ITEM_CUBE_REFLECTOR", "ITEM_CUBE_SPHERE" };
	return Name( Lookup( s, indices, -1 ), items, "ITEM_CUBE_STANDARD" );
}

BarrierHazardType_t GetHazardTypeFromString( const QString &s ) { return BarrierHazardType_t( Lookup( s, hazards ) ); }
QString GetHazardTypeString( BarrierHazardType_t type ) { return Name( type, hazards ); }
ButtonType_t GetButtonTypeFromString( QString s ) { return ButtonType_t( Lookup( s, buttons ) ); }
QString GetButtonTypeString( ButtonType_t type ) { return Name( type, buttons ); }
QString GetButtonItemTypeFromButtonType( ButtonType_t type ) { return Name( type, buttonItems ); }
PaintFlowType_t GetPaintFlowTypeFromString( const QString &s ) { return PaintFlowType_t( Lookup( s, flows, PAINT_FLOW_MEDIUM ) ); }
QString GetPaintFlowTypeString( PaintFlowType_t type ) { return Name( type, flows, "" ); }
PaintType_t GetPaintTypeFromString( const QString &s ) { return PaintType_t( Lookup( s, paints, PAINT_WATER ) ); }
QString GetPaintTypeString( PaintType_t type ) { return Name( type, paints, "" ); }
HandleType_t GetHandleTypeFromString( const QString &s ) { return HandleType_t( Lookup( s, handles ) ); }
QString GetHandleStringFromType( HandleType_t type )
{
	// The Win32 editor accepts eight-position handles only on input.
	return Name( type == HANDLE_8_POSITIONS ? HANDLE_NONE : type, handles );
}
MaterialGridType_t GetGridTypeFromString( const QString &s ) { return MaterialGridType_t( Lookup( s, grids, GRID_DEFAULT ) ); }
QString GetGridTypeString( MaterialGridType_t type ) { return Name( type, grids, grids[GRID_DEFAULT] ); }
DesiredOrientation_t GetDesiredFacingFromString( QString s ) { return DesiredOrientation_t( Lookup( s, facings ) ); }
QString GetDesiredFacingStringFromType( DesiredOrientation_t type ) { return Name( type, facings ); }
Orientation_t GetOrientationFromString( const QString &s ) { return Orientation_t( Lookup( s, sides, INVALID_ORIENTATION ) ); }
QString GetOrientationString( Orientation_t side ) { return Name( side, sides, "UNKNOWN_ORIENTATION!" ); }

int GetVoxelCollisionFlagFromString( const QString &s )
{
	if ( s == "COLLIDE_EVERYTHING" ) return -1;
	const char *const flags[] = { "COLLIDE_SOLID", "COLLIDE_PHYSICS", "COLLIDE_ANTLINES", "COLLIDE_FIZZLER",
		"COLLIDE_BRIDGE", "COLLIDE_GLASS", "COLLIDE_GRATING" };
	int bit = Lookup( s, flags, -1 );
	return bit < 0 ? 0 : 1 << bit;
}

int GetInvalidSurfacesFromString( const QString &s )
{
	if ( s == "CEILING" ) return 2;
	if ( s == "WALL" ) return 4;
	return s == "FLOOR" ? 1 : 0;
}

QString GetInvalidSurfacesString( int flags )
{
	QString s;
	if ( flags & 2 ) s += "CEILING";
	if ( flags & 4 ) s += s.Length() ? " WALL" : "WALL";
	if ( flags & 1 ) s += s.Length() ? " FLOOR" : "FLOOR";
	return s;
}

QString QVector3DToString( const QVector3D &v )
{
	QString s;
	// Normalize negative zero before formatting.
	s.Format( "QVector3D( %g, %g, %g )", v.v[0] + 0.f, v.v[1] + 0.f, v.v[2] + 0.f );
	return s;
}

QString IntVector3DToString( const IntVector3D &v )
{
	QString s;
	s.Format( "IntVector3D( %d, %d, %d )", v.x(), v.y(), v.z() );
	return s;
}

QVector3D QStringToQVector3D( const QString &s )
{
	CSplitString parts( s.Get(), " " );
	QVector3D v = {};
	for ( int i = 0; i < 3 && i < parts.Count(); ++i ) v.v[i] = V_atof( parts[i] );
	return v;
}

IntVector3D QStringToIntVector3D( const QString &s )
{
	return IntVector3D::FromQVector3D( QStringToQVector3D( s ) );
}

const QString &GetSpecialHammerCharacter()
{
	static const QString separator( "\x1b" );
	return separator;
}

QString CreateConnectionString( const QString &event, const QString &target, const QString &action )
{
	const auto &sep = GetSpecialHammerCharacter();
	QString s( "\"" );
	s += event; s += "\" \""; s += target; s += sep; s += action;
	s += sep; s += sep; s += "0"; s += sep; s += "-1\"";
	return s;
}

void WriteRawStringToDataStream( QDataStream &stream, const QString &s )
{
	stream.file->buffer.Put( s.Get(), s.Length() );
}

void PrintTab( int tabs, const QString &s )
{
	// Preserve the original Append calls, including the VC10 tier1 behavior.
	QString line;
	for ( int i = 0; i < tabs; ++i ) line.Append( "\t" );
	line.Append( s.Get() );
	Msg( "[PORTAL2 PUZZLEMAKER]  %s\n", line.Get() );
}

bool AnyButtonDown( const UI_MouseState_t &state )
{
	for ( bool pressed : state.m_Buttons ) if ( pressed ) return true;
	return false;
}

bool IsPointInQuad( int x, int y, int width, int height, int px, int py )
{
	return px >= x && px < x + width && py >= y && py < y + height;
}

static float Sine( float x ) { return float( sin( double(x) ) ); }
static float Cosine( float x ) { return float( cos( double(x) ) ); }
static float Root( float x ) { return float( sqrt( double(x) ) ); }

static const float ToDegrees = 57.29577951308232f;
static const float ToRadians = 0.017453292519943295f;

float GetPulsingAlpha()
{
	float value = .5f + .5f * Cosine( float( g_flCurTime * 180 ) * ToRadians );
	return MAX( .5f, value );
}

float CalcFovXFromFovY( float fov, float aspect )
{
	return float( 2 * atan( tan( double( fov ) * ToRadians * .5 ) * aspect ) * ToDegrees );
}

static float Dot( const QVector3D &a, const QVector3D &b )
{
	return a.v[0]*b.v[0] + a.v[1]*b.v[1] + a.v[2]*b.v[2];
}

// Preserve the x87 result in the return register until the caller rounds it.
#pragma float_control( precise, off, push )
float AngleBetween( const QVector3D &a, const QVector3D &b )
{
	double dot = double(a.v[0])*b.v[0] + double(a.v[1])*b.v[1] + double(a.v[2])*b.v[2];
	return float( acos( dot ) * ToDegrees );
}

#pragma float_control( pop )

static float Degrees( float y, float x )
{
	return float( atan2( double(y), double(x) ) ) * ToDegrees;
}

void QVectorAngles( const QVector3D &forward, const QVector3D &up, QVector3D &out )
{
	const float x = forward.v[0], y = forward.v[1], z = forward.v[2];
	const float lx = up.v[1]*z - up.v[2]*y;
	const float ly = up.v[2]*x - up.v[0]*z;
	const float lz = up.v[0]*y - up.v[1]*x;
	const float length = Root( x*x + y*y );
	out.v[0] = Degrees( -z, length );
	out.v[1] = length > .001f ? Degrees( y,x ) : Degrees( -lx,ly );
	out.v[2] = length > .001f ? Degrees( lz, ly*x - lx*y ) : 0;
}

void VectorAngles( const IntVector3D &forward, const IntVector3D &up, IntVector3D &out )
{
	// Integer negatives of zero stay positive at the atan2 branch cut.
	const auto left = IntVector3D::crossProduct( up, forward );
	const int x = forward.x(), y = forward.y();
	const float length = Root( float(x)*x + float(y)*y );
	const float yaw = length > .001f ? Degrees( y,x ) : Degrees( -left.x(),left.y() );
	const float roll = length > .001f ? Degrees( left.z(), left.y()*x - left.x()*y ) : 0;
	out.Init( Degrees( -forward.z(), length ), yaw, roll );
}

void AngleVectors( const IntVector3D &angles, IntVector3D *forward, IntVector3D *right, IntVector3D *up )
{
	const float p = angles.x()*ToRadians, y = angles.y()*ToRadians, r = angles.z()*ToRadians;
	const float sp = Sine(p), sy = Sine(y), sr = Sine(r);
	const float cp = Cosine(p), cy = Cosine(y), cr = Cosine(r);
	if ( forward ) forward->Init( cp*cy, cp*sy, -sp );
	if ( right ) right->Init( cr*sy - sr*sp*cy, -cr*cy - sr*sp*sy, -sr*cp );
	if ( up ) up->Init( cr*sp*cy + sr*sy, cr*sp*sy - sr*cy, cr*cp );
}

void VectorMatrix( const IntVector3D &forward, const IntVector3D &up, QMatrix4x4 &matrix )
{
	const QVector3D basis[] = { forward.ToQVector3D(), IntVector3D::crossProduct( up,forward ).ToQVector3D(), up.ToQVector3D() };
	for ( int i = 0; i < 3; ++i )
		for ( int j = 0; j < 3; ++j ) matrix.m[i][j] = basis[j].v[i];
}

IntVector3D GetMins( const IntVector3D &a, const IntVector3D &b )
{
	return { MIN( a.x(),b.x() ), MIN( a.y(),b.y() ), MIN( a.z(),b.z() ) };
}

IntVector3D GetMaxs( const IntVector3D &a, const IntVector3D &b )
{
	return { MAX( a.x(),b.x() ), MAX( a.y(),b.y() ), MAX( a.z(),b.z() ) };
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

void ClampIntVector3D( const IntVector3D &low, IntVector3D &p, const IntVector3D &high )
{
	p = GetMins( GetMaxs( low,p ), high );
}

bool IsPointWithinBounds( const IntVector3D &p, const IntVector3D &low, const IntVector3D &high )
{
	return low <= p && p <= high;
}

Orientation_t NormalSurface( const IntVector3D &normal )
{
	const int components[] = { normal.x(), normal.y(), normal.z() };
	for ( int i = 0; i < 3; ++i )
	{
		if ( components[i] == 1 ) return Orientation_t( i );
		if ( components[i] == -1 ) return Orientation_t( i+3 );
	}
	return INVALID_ORIENTATION;
}

bool IsPositiveNormal( const IntVector3D &n ) { return n.x() + n.y() + n.z() > 0; }
bool IsPositiveNormal( const QVector3D &n ) { return n.v[0] + n.v[1] + n.v[2] > 0; }
IntVector3D GetPositiveNormal( const IntVector3D &n ) { return IsPositiveNormal( n ) ? n : -n; }
Orientation_t GetOppositeSide( Orientation_t side ) { return Orientation_t( ( side + 3 ) % 6 ); }

void GetXYonPlane( Orientation_t side, IntVector3D &x, IntVector3D &y )
{
	if ( unsigned(side) >= ORIENTATION_COUNT ) return;
	y = side == ORIENTATION_Z_POS ? normals[1] : side == ORIENTATION_Z_NEG ? normals[4] : normals[2];
	x = IntVector3D::crossProduct( y, normals[side] );
}

QVector3D AddCenterVoxelOffset( const QVector3D &p )
{
	return {{ p.v[0]+.5f, p.v[1]+.5f, p.v[2]+.5f }};
}
QVector3D GetVoxelCenter( const IntVector3D &p ) { return AddCenterVoxelOffset( p.ToQVector3D() ); }

QVector3D GetCenterOnPlane( const IntVector3D &p, const IntVector3D &normal )
{
	auto center = GetVoxelCenter( p );
	auto n = normal.ToQVector3D();
	for ( int i = 0; i < 3; ++i ) center.v[i] -= n.v[i] * .5f;
	return center;
}

QVector3D GetCenterOnPlane( const IntVector3D &p, Orientation_t side )
{
	return unsigned(side) < ORIENTATION_COUNT ? GetCenterOnPlane( p,normals[side] ) : GetVoxelCenter( p );
}

IntVector3D SurfacePosToVoxelPos( const QVector3D &pos, Orientation_t side )
{
	auto voxel = IntVector3D::ApproximateQVector3D_Truncate( pos );
	if ( unsigned(side) < ORIENTATION_COUNT && !IsPositiveNormal( normals[side] ) ) voxel += normals[side];
	return voxel;
}

static int LastCell( float extent )
{
	// A maximum on a grid boundary belongs to the preceding cell.
	float whole = floorf( extent );
	return int(whole) - ( NearEnough( extent,whole,.01f ) ? 1 : 0 );
}

void UTIL_GetSolidVoxelsBehindSurfaceBounds( const QVector3D &low, const QVector3D &high,
	Orientation_t side, QVector<IntVector3D> &voxels )
{
	if ( unsigned(side) >= ORIENTATION_COUNT ) return;
	IntVector3D u,v;
	GetXYonPlane( side,u,v );
	u = GetPositiveNormal( u );
	v = GetPositiveNormal( v );
	const auto first = SurfacePosToVoxelPos( low,side );
	auto span = first.ToQVector3D();
	for ( int i = 0; i < 3; ++i ) span.v[i] = high.v[i] - span.v[i];
	u *= LastCell( Dot( u.ToQVector3D(),span ) );
	v *= LastCell( Dot( v.ToQVector3D(),span ) );
	const auto last = first + u + v;
	for ( int x = first.x(); x <= last.x(); ++x )
		for ( int y = first.y(); y <= last.y(); ++y )
			for ( int z = first.z(); z <= last.z(); ++z )
				voxels.AddToTail( IntVector3D( x,y,z ) - normals[side] );
}

bool IsSurfaceOppositeToItem( const IntVector3D &pos, const IntVector3D &normal, CEditorItemBase *item )
{
	if ( !item || normal != -item->GetUp() ) return false;
	auto up = item->GetUp();
	const auto delta = pos - item->GetVoxelPos();
	int distance = IntVector3D::dotProduct( delta,up );
	if ( distance < 0 ) return false;
	up *= distance;
	return delta == up;
}

bool GetPosInAdjacentLine( const IntVector3D &pos, const IntVector3D &step, const IntVector3D &axis, IntVector3D &out )
{
	// Both sides are checked at each distance. The negative direction wins ties.
	IntVector3D result, offset;
	bool found = false;
	for ( int i = 0; i < CVoxelTestChamber::GridSize; ++i )
	{
		if ( g_TestChamber.IsSolid( pos+offset ) && g_TestChamber.IsSolid( pos-offset ) ) break;
		const auto plus = pos + offset + step;
		const auto minus = pos - offset + step;
		if ( !g_TestChamber.IsSolid( plus ) ) { found = true; result = plus; }
		if ( !g_TestChamber.IsSolid( minus ) ) { found = true; result = minus; }
		if ( found || axis.isNull() ) break;
		offset += axis;
	}
	out = result;
	return found;
}

void UTIL_GetSenderReceiver( CEditorItemBase *a, CEditorItemBase *b, CEditorItemBase **sender, CEditorItemBase **receiver )
{
	if ( a->CanGiveOutputs( false ) && b->CanTakeInputs( false ) )
	{
		*sender = a; *receiver = b;
	}
	else if ( b->CanGiveOutputs( false ) && a->CanTakeInputs( false ) )
	{
		*sender = b; *receiver = a;
	}
}

bool UTIL_CanConnectItems( CEditorItemBase *a, CEditorItemBase *b, bool check )
{
	if ( !( a->CanGiveOutputs( check ) && b->CanTakeInputs( check ) ) &&
		 !( b->CanGiveOutputs( check ) && a->CanTakeInputs( check ) ) ) return false;
	CEditorItemBase *sender = nullptr, *receiver = nullptr;
	UTIL_GetSenderReceiver( a,b,&sender,&receiver );
	return sender && receiver && !g_ItemManager.ConnectionExists( sender,receiver );
}

CEditorItemConnection *GetConnectionTypeItems( const CEditorItemBase *item, CEditorItemBase **sender,
	CEditorItemBase **receiver, ConnectionType_t type )
{
	CEditorItemConnection *match = nullptr;
	for ( int pass = 0; pass < 2 && !match; ++pass )
	{
		const auto &links = pass ? item->GetOutputs() : item->GetInputs();
		for ( int i = 0; i < links.Count(); ++i )
			if ( links[i]->GetType() == type ) { match = links[i]; break; }
	}
	if ( sender ) *sender = match ? match->GetSender() : nullptr;
	if ( receiver ) *receiver = match ? match->GetReceiver() : nullptr;
	return match;
}
