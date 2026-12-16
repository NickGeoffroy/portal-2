#include "../editorclient.h"
#include "../itemVMFExport.h"
#include "../editorresources.h"
#define PUZZLEMAKER_TEST_EDITOR_LEVELS
#include "service_fixture.h"
#include "editormodel_fixture.h"
#include <stdio.h>

// Replace the backend objects with recorders. The handle tables, name
// conversion, lookup and animation dispatch all run through the service.
static const char *expectedPath;
static CPuzzleModel *expectedModel;
static CPuzzleTexture *expectedTexture;
static int animationCalls;
static bool passed = true;
#define CHECK( value ) do { if ( !( value ) ) { printf( "Resource mismatch at line %d\n", __LINE__ ); passed = false; } } while ( 0 )

Reader3DS::Reader3DS() = default;

CPuzzleModel::CPuzzleModel( const char *name, bool flag )
{
	CHECK( flag && !strcmp( name, expectedPath ) );
	expectedModel = this;
}

CPuzzleTexture::~CPuzzleTexture() = default;

CPuzzleTexture::CPuzzleTexture( const char *name, bool flag )
{
	CHECK( flag && !strcmp( name, expectedPath ) );
	expectedTexture = this;
}

IMaterial *CPuzzleTexture::GetMaterial()
{
	CHECK( this == expectedTexture );
	return reinterpret_cast<IMaterial *>( this );
}

float CPuzzleModel::GetSequenceCycleRate( int sequence )
{
	CHECK( this == expectedModel && sequence == 7 && animationCalls++ == 0 );
	return 2.5f;
}

bool CPuzzleModel::IsSequenceLooping( int sequence )
{
	CHECK( this == expectedModel && sequence == 7 && animationCalls++ == 1 );
	return true;
}

static int transition;
bool CPuzzleModel::LoadModel() { CHECK( transition++ == ( this == expectedModel ? 1 : 0 ) ); return false; }
bool CPuzzleTexture::LoadTexture() { CHECK( transition++ == ( this == expectedTexture ? 3 : 2 ) ); return true; }
void CPuzzleMaker::ClientCmd( const char *cmd ) { CHECK( transition++ == 4 && !strcmp( cmd, "unpause nomsg" ) ); }
void CPuzzleModel::UnloadModel() { CHECK( transition++ == ( this == expectedModel ? 6 : 5 ) ); }
void CPuzzleTexture::UnloadTexture() { CHECK( transition++ == ( this == expectedTexture ? 8 : 7 ) ); }

struct EditorServiceProbe : CPuzzleMaker
{
	void Check()
	{
		const QString name( "models/Test.3DS.3ds" );
		expectedPath = "models/Test.mdl.mdl";
		CHECK( LoadOpenGLModel( name ) == 0 );
		CPuzzleModel *first = expectedModel;
		CHECK( LoadOpenGLModel( name ) == 1 );
		CHECK( !strcmp( name.Get(), "models/Test.3DS.3ds" ) );
		CHECK( first != expectedModel && GetOpenGLModel( 0 ) == first );
		CHECK( GetOpenGLModel( 1 ) == expectedModel );

		expectedPath = "tiles/Test";
		CHECK( LoadOpenGLTexture( QString( "tiles/Test.PNG.png" ) ) == 0 );
		CHECK( GetOpenGLTexture( 0 ) == reinterpret_cast<IMaterial *>( expectedTexture ) );
		expectedPath = "";
		CHECK( LoadOpenGLTexture( QString() ) == 1 );
		CHECK( GetOpenGLTexture( 1 ) == reinterpret_cast<IMaterial *>( expectedTexture ) );

		float rate = 0;
		bool looping = false;
		GetAnimationInfo( 1, 7, &rate, &looping );
		CHECK( rate == 2.5f && looping && animationCalls == 2 );
		const unsigned invalid[] = { 2, 0x80000000u, ~0u };
		for ( unsigned index : invalid )
		{
			CHECK( !GetOpenGLModel( index ) && !GetOpenGLTexture( index ) );
			rate = -1;
			looping = true;
			GetAnimationInfo( index, 7, &rate, &looping );
			CHECK( rate == 1 && !looping && animationCalls == 2 );
		}
		for ( int level = 0; level < 2; ++level )
		{
			transition = 0;
			LevelInitPreEntity();
			CHECK( transition == 4 );
			m_levelReady = true;
			LevelShutdownPostEntity();
			CHECK( transition == 9 && !m_levelReady && m_models.Count() == 2 && m_textures.Count() == 2 );
		}
		m_models.PurgeAndDeleteElements();
		m_textures.PurgeAndDeleteElements();
	}
};

int main()
{
	EditorServiceProbe service{};
	service.Check();
	if ( !passed ) return 1;
	puts( "Matched resource paths, independent handles, material lookup and animation defaults." );
	return 0;
}
