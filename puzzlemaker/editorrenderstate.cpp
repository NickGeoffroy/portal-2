#include "editorgraphics.h"

namespace
{
	// Four-character command identifiers used by the Win32 viewport.
	constexpr int Texture2D = 0x44325854, Fog = 0x5f474f46;
	constexpr int Less = 0x5353454c, Always = 0x59574c41;
	constexpr unsigned FogStart = 0x54534746, FogEnd = 0x44454746;
	constexpr unsigned SelectMode = 0x54434c53, RenderMode = 0x52444e52, ViewportQuery = 0x54505756;

	GLGlobalState &State() { return g_PuzzleMaker.GLState(); }

	void Enable( int capability, bool enabled )
	{
		if ( capability == Texture2D ) State().textured = enabled;
		if ( capability == Fog ) State().fog = enabled;
	}
}

void qglColor( const QColor &color ) { State().color = color; }
void qglClearColor( const QColor &color ) { State().clearColor = color; }
void glColor3ub( byte r, byte g, byte b ) { qglColor( QColor( r, g, b, 255 ) ); }
void glColor4ub( byte r, byte g, byte b, byte a ) { qglColor( QColor( r, g, b, a ) ); }

void glTexCoord2f( float u, float v )
{
	State().u = u;
	State().v = 1 - v;
}

void glBindTexture( int target, int texture )
{
	if ( target == Texture2D ) State().texture = texture;
}

void glEnable( int capability ) { Enable( capability, true ); }
void glDisable( int capability ) { Enable( capability, false ); }
void glDepthMask( bool write ) { State().depthWrite = write; }

void glDepthFunc( int test )
{
	if ( test == Less || test == Always ) State().depthTest = test == Less;
}

// The editor supports only linear fog and ignores quality hints.
void glFogi( unsigned, unsigned ) {}
void glHint( unsigned, unsigned ) {}

void glFogf( unsigned property, float value )
{
	if ( property == FogStart ) State().fogStart = value;
	if ( property == FogEnd ) State().fogEnd = value;
}

void glFogfv( unsigned, float *values )
{
	auto &color = State().fogColor;
	for ( int i = 0; i < 3; ++i ) color[i] = byte( int( values[i] * 255 ) );
	color[3] = 255;
}

void glBegin_RenderState()
{
	auto &state = State();
	if ( state.glow ) return;
	state.context->OverrideDepthEnable( true, state.depthWrite, state.depthTest );
	if ( state.fog )
	{
		state.context->FogColor3ub( state.fogColor[0], state.fogColor[1], state.fogColor[2] );
		state.context->FogStart( state.fogStart );
		state.context->FogEnd( state.fogEnd );
		state.context->FogMode( MATERIAL_FOG_LINEAR );
	}
}

void glEnd_RenderState()
{
	auto &state = State();
	if ( state.glow ) return;
	state.context->OverrideDepthEnable( false, true, true );
	if ( state.fog ) state.context->FogMode( MATERIAL_FOG_NONE );
}

void glClear( unsigned mask )
{
	auto &state = State();
	const bool color = ( mask & 0x4000 ) != 0, depth = ( mask & 0x100 ) != 0;
	if ( state.selecting || !( color || depth ) ) return;
	state.context->ClearColor3ub( state.clearColor.red(), state.clearColor.green(), state.clearColor.blue() );
	state.context->ClearBuffers( color, depth, false );
	state.colorClears += color;
	state.depthClears += depth;
}

void glGetIntegerv( unsigned query, int *values )
{
	if ( query != ViewportQuery ) return;
	values[0] = values[1] = 0;
	values[2] = State().width;
	values[3] = State().height;
}

void glInitNames() { State().nameDepth = 0; }

void glSelectBuffer( int size, unsigned *buffer )
{
	State().selectionSize = size;
	State().selectionBuffer = buffer;
}

void glLoadName( unsigned name )
{
	if ( State().selecting ) State().context->LoadSelectionName( name );
}

void glPushName( unsigned name )
{
	if ( !State().selecting ) return;
	State().context->PushSelectionName( name );
	++State().nameDepth;
}

void glPopName()
{
	if ( !State().selecting ) return;
	State().context->PopSelectionName();
	--State().nameDepth;
}

int glRenderMode( unsigned mode )
{
	auto &state = State();
	if ( mode == SelectMode )
	{
		state.selecting = true;
		glInitNames();
		state.context->SelectionBuffer( state.selectionBuffer, state.selectionSize );
		state.context->SelectionMode( true );
		state.context->ClearSelectionNames();
		state.pickTimer.Start();
		++state.pickCount;
	}
	else if ( mode == RenderMode )
	{
		glInitNames();
		state.selecting = false;
		const int hits = state.context->SelectionMode( false );
		glSelectBuffer( 0, nullptr );
		state.pickTimer.End();
		// Split the count to avoid a 64-bit conversion helper absent in the Win32 CRT.
		const uint64 cycles = state.pickTimer.GetDuration().GetLongCycles();
		const double elapsed = double( unsigned( cycles >> 32 ) ) * 4294967296.0 + unsigned( cycles );
		state.pickMilliseconds = float( state.pickMilliseconds + elapsed * g_ClockSpeedMillisecondsMultiplier );
		return hits;
	}
	return 0;
}
