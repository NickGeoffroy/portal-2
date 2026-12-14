#include "itemVMFExport.h"
#include "antline_texture_manager.h"
#include "editoruimanager.h"

void qglClearColor( const QColor & );
void glEnable( int );
void glFogi( unsigned, unsigned );
void glFogfv( unsigned, float * );
void glFogf( unsigned, float );
void glHint( unsigned, unsigned );

static_assert( offsetof( CQP2EditorViewport, m_widgetWidth ) == 4 &&
	offsetof( CQP2EditorViewport, gridStorage ) == 0x29c &&
	sizeof( QVector<unsigned> ) == 20, "Win32 viewport grid textures" );
static_assert( offsetof( CQP2EditorViewport, modelStorage ) == 0x2cc &&
	offsetof( CQP2EditorViewport, textureStorage ) == 0x2e8 &&
	sizeof( CQP2EditorViewport::ResourceMap ) == 28, "Win32 viewport resource maps" );
static_assert( offsetof( CQP2EditorViewport, gripSphere ) == 0x304 &&
	offsetof( CQP2EditorViewport, gripResize ) == 0x388 &&
	offsetof( CQP2EditorViewport, uiStorage ) == 0x3ec &&
	offsetof( CQP2EditorViewport, m_nCurWidth ) == 0x9ac, "Win32 viewport resources" );

void CQP2EditorViewport::resizeGL( int width, int height )
{
	m_widgetWidth = width;
	m_widgetHeight = height < 1 ? 1 : height;
}

unsigned CQP2EditorViewport::LoadOpenGLTexture( const QString &name )
{
	auto &textures = *reinterpret_cast<ResourceMap *>( textureStorage );
	const auto index = textures.Find( name );
	if ( index != textures.InvalidIndex() ) return textures[index];
	const unsigned handle = g_PuzzleMaker.LoadOpenGLTexture( name );
	textures.InsertOrReplace( name, handle );
	return handle;
}

unsigned CQP2EditorViewport::LoadOpenGLModel( const QString &name )
{
	auto &models = *reinterpret_cast<ResourceMap *>( modelStorage );
	const auto index = models.Find( name );
	if ( index != models.InvalidIndex() ) return models[index];
	const unsigned handle = g_PuzzleMaker.LoadOpenGLModel( name );
	models.InsertOrReplace( name, handle );
	return handle;
}

ModelHandle_t CQP2EditorViewport::LoadOpenGLModel( const QString &name, const QString & )
{
	// The Win32 editor loads a matching selection mesh and leaves the texture unset.
	ModelHandle_t handle = {};
	handle.nRenderModel = LoadOpenGLModel( name );
	QString selection( "selection_" );
	selection += name;
	handle.nSelectModel = LoadOpenGLModel( selection );
	return handle;
}

void CQP2EditorViewport::initializeGL()
{
	QColor clear;
	clear = QColor( 128, 32, 32, 255 );
	qglClearColor( clear );
	// The editor's GL wrappers use four-character codes.
	glEnable( 0x5453545a ); // ZTST
	glEnable( 0x4c4c5543 ); // CULL

	gratingTexture = LoadOpenGLTexture( QString( "grate_surface.png" ) );
	static const char *const grids[2][4] = {
		{ "grid0.png", "grid1.png", "grid2.png", "grid3.png" },
		{ "grid0b.png", "grid1b.png", "grid2b.png", "grid3b.png" }
	};
	for ( int i = 0; i < 2; ++i )
	{
		auto &textures = *reinterpret_cast<QVector<unsigned> *>( gridStorage[i] );
		for ( const char *name : grids[i] )
			textures.AddToTail( LoadOpenGLTexture( QString( name ) ) );
	}
	logoTexture = LoadOpenGLTexture( QString( "aperturelogo.png" ) );

	const unsigned count = g_ItemManager.GetItemDataCount();
	for ( unsigned i = 0; i < count; ++i )
	{
		const auto &item = g_ItemManager.GetItemDataFromIndex( i );
		for ( int j = 0; j < item.subtypes.Count(); ++j )
		{
			const auto &models = item.subtypes[j].models;
			for ( int k = 0; k < models.Count(); ++k )
			{
				const auto &model = models[k];
				g_ItemManager.SetRenderInfoForItemData( i, j, k,
					LoadOpenGLModel( model.m_strModelName, model.m_strTextureName ) );
			}
		}
	}
	g_ItemManager.PrecacheSounds();
	g_ItemManager.LoadRenderableModels();
	GetAntLineTextureManager()->LoadAntLineTextures();

	const QString texture( "buttonweight.png" );
	auto load = [&]( const char *name ) { return LoadOpenGLModel( QString( name ), texture ); };
	gripSphere = load( "handle_grip_sphere.3ds" );
	gripDiamond = load( "handle_grip_diamond.3ds" );
	gripSquare = load( "handle_grip_square.3ds" );
	gripArrow = load( "handle_grip_arrow.3ds" );
	position4Way = load( "handle_pos_4way.3ds" );
	rotation = load( "rotation.3ds" );
	rotation45 = load( "rotation45.3ds" );
	rotationGrip = load( "rotationgrip.3ds" );
	handle5Way = load( "handle5way.3ds" );
	handle6Way = load( "handle6way.3ds" );
	grip6Way = load( "handle6waygrip.3ds" );
	gripResize = load( "handle_grip_resize.3ds" );

	m_lastWidth = m_nCurWidth = m_widgetWidth;
	m_lastHeight = m_nCurHeight = m_widgetHeight;
	g_pUIManager = reinterpret_cast<CEditorUIManager *>( uiStorage );
	g_pUIManager->Initialize( m_nCurWidth, m_nCurHeight );

	float fogColor[] = { 0.1f, 0.1f, 0.1f, 1.0f };
	glFogi( 0x444d4746, 0x524e494c ); // mode, linear
	glFogfv( 0x4c434746, fogColor );
	glFogf( 0x4e444746, 1.0f ); // density
	glHint( 0x54484746, 0x4543494e ); // fog hint, nicest
	glFogf( 0x54534746, 50.0f ); // start
	glFogf( 0x44454746, 200.0f ); // end
}

QColor::QColor( int r, int g, int b, int a )
	: rgba( ( r & 255 ) | ( ( g & 255 ) << 8 ) | ( ( b & 255 ) << 16 ) | ( unsigned( a ) << 24 ) ) {}

int QColor::red() const { return rgba & 255; }
int QColor::green() const { return ( rgba >> 8 ) & 255; }
int QColor::blue() const { return ( rgba >> 16 ) & 255; }
int QColor::alpha() const { return rgba >> 24; }
float QColor::redF() const { return red() * ( 1.0f / 255 ); }
float QColor::greenF() const { return green() * ( 1.0f / 255 ); }
float QColor::blueF() const { return blue() * ( 1.0f / 255 ); }
float QColor::alphaF() const { return alpha() * ( 1.0f / 255 ); }

void QColor::setAlphaF( float value )
{
	// Win32 truncates to a byte and maps exactly 1.0 to 255.
	rgba = ( rgba & 0x00ffffff ) | ( unsigned( int( value * 255.999f ) ) << 24 );
}

QColor QColor::lighter( int factor ) const
{
	const float scale = factor * 0.01f;
	auto channel = [scale]( int c ) {
		const int value = int( c * scale + 0.5f );
		return value < 0 ? 0 : value > 255 ? 255 : value;
	};
	return QColor( channel( red() ), channel( green() ), channel( blue() ), alpha() );
}
