#include "../carat.h"
#include "../editoritemconnection.h"
#include <limits.h>
#include <stdio.h>

#include "carat_helpers.h"

static void PrintVec( const IntVector3D &v )
{
	printf( " %d,%d,%d", v.x(), v.y(), v.z() );
}

static void TestMath()
{
	const QMatrix4x4 transform = { { { 0, -1, 0, 3.5f }, { 1, 0, 0, -2.5f },
									  { 0, 0, 0.5f, 0 }, { 0, 0, 0, 1 } } };
	for ( int i = -40; i <= 40; ++i )
	{
		QVector3D v = { i * 0.125f, -i * 0.125f, i * 0.25f };
		IntVector3D a( v.v[0], v.v[1], v.v[2] );
		printf( "snap %d", i );
		PrintVec( a );
		PrintVec( IntVector3D::ApproximateQVector3D_Round( v ) );
		PrintVec( IntVector3D::ApproximateQVector3D_Truncate( v ) );
		PrintVec( IntVector3D::FromQVector3D( v ) );
		PrintVec( transform * a );
		const QVector3D back = a.ToQVector3D();
		printf( " %.0f,%.0f,%.0f\n", back.v[0], back.v[1], back.v[2] );
	}
	for ( int i = 0; i < 125; ++i )
	{
		IntVector3D a( i % 5 - 2, i / 5 % 5 - 2, i / 25 - 2 );
		const IntVector3D b( a.z(), -a.x(), a.y() );
		printf( "vector %d %d %d %d %d%d%d%d%d%d", i, a.isNull(), a.lengthSquared(),
				IntVector3D::dotProduct( a, b ), a == b, a != b, a < b, a <= b, a > b, a >= b );
		PrintVec( IntVector3D::crossProduct( a, b ) );
		PrintVec( -a );
		PrintVec( a + b );
		PrintVec( a - b );
		PrintVec( a += b );
		PrintVec( a -= b );
		PrintVec( a *= -3 );
		a.normalizeInPlace();
		PrintVec( a );
		printf( "\n" );
	}
}

static void TestBounds()
{
	CCarat selection;
	printf( "initial %d %d\n", selection.IsValid(), selection.IsSurfaceSelection() );
	const int delta[] = { -4, -1, 0, 1, 4 };
	for ( int start = 0; start < 6; ++start )
	{
		CaratData_t a = { IntVector3D( -2, 1, 0 ), start };
		selection.SetStartCarat( a );
		for ( int end = 0; end < 6; ++end )
		{
			for ( int i = 0; i < 125; ++i )
			{
				IntVector3D offset( delta[i % 5], delta[i / 5 % 5], delta[i / 25] );
				CaratData_t b = { a.m_ivVoxelPos + offset, end };
				selection.SetCurrentCarat( b );
				printf( "drag %d %d %d", selection.GetStartCarat().m_planeSide,
						selection.GetCurrentCarat().m_planeSide, i );
				PrintVec( selection.GetMins() );
				PrintVec( selection.GetMaxs() );
				printf( " %d %d\n", selection.IsSurfaceSelection(), selection.IsValid() );
			}
		}
	}
	CaratData_t invalid = { IntVector3D( -INT_MAX, -INT_MAX, -INT_MAX ), 0 };
	selection.SetStartCarat( invalid );
	selection.SetCurrentCarat( invalid );
	printf( "invalid %d\n", selection.IsValid() );
}

static void TestConnections()
{
	CEditorItemConnection connection;
	printf( "default %d %d %d %d %d\n", !connection.GetSender(), !connection.GetReceiver(),
			connection.GetType(), connection.IsMarkedAsDeleted(), connection.ShouldFrameUpdate() );
	int items[2] = {};
	auto *sender = reinterpret_cast<CEditorItemBase *>( &items[0] );
	auto *receiver = reinterpret_cast<CEditorItemBase *>( &items[1] );
	connection.SetSender( sender );
	connection.SetReceiver( receiver );
	for ( int i = INVALID_CONNECTION_TYPE; i <= CONNECTION_TYPE_ANY; ++i )
	{
		connection.SetType( (ConnectionType_t)i );
		connection.MarkAsDeleted( ( i & 1 ) != 0 );
		connection.OnUpdate();
		connection.FrameUpdate();
		printf( "connection %d %d %d %d\n", connection.GetType(), connection.GetSender() == sender,
				connection.GetReceiver() == receiver, connection.IsMarkedAsDeleted() );
	}
}

int main()
{
	TestMath();
	TestBounds();
	TestConnections();
	return 0;
}
