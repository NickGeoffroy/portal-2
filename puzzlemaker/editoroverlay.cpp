#include "editorgraphics.h"
#include "editoruimanager.h"
#include "interfaces/interfaces.h"
#include "vgui/ISurface.h"
#include "materialsystem/imaterial.h"

extern IMaterialSystem *materials;

void CPuzzleMaker::UpdateSnapshot( ITexture *snapshot )
{
	if ( !m_renderWorld ) return;
	CMatRenderContextPtr context( materials );
	context->CopyRenderTargetToTextureEx( snapshot, 0, nullptr, nullptr );
	m_renderWorld = false;
}

void CPuzzleMaker::RenderPuzzleMakerUI( int x, int y )
{
	{
		CGLStateScope scope;
		m_window->m_pViewport->DrawForeground();
	}

	// VGUI draws the text after the foreground restores the engine matrices.
	if ( g_pUIManager )
	{
		const auto &text = g_pUIManager->GetTextData();
		for ( int i = 0; i < text.Count(); ++i )
		{
			const TextRenderData_t &entry = text[i];
			g_pVGuiSurface->DrawSetTextFont( g_pUIManager->GetFont( entry.font ).GetHandle() );
			const QColor &color = entry.color;
			g_pVGuiSurface->DrawSetTextColor( color.red(), color.green(), color.blue(), color.alpha() );
			g_pVGuiSurface->DrawSetTextPos( x + entry.x, y + entry.y );
			g_pVGuiSurface->DrawUnicodeString( entry.text );
		}
	}

	if ( m_visibility < 1 )
	{
		int width, height;
		g_pVGuiSurface->GetScreenSize( width, height );
		const float fade = 1 - m_visibility;
		m_freezeFrame->AlphaModulate( fade );
		m_freezeFrame->ColorModulate( fade, fade, fade );

		const float dx = ( m_zoomRatio - 1 ) * width;
		const float dy = dx * ( float( height ) / width );
		CMatRenderContextPtr context( materials );
		context->DrawScreenSpaceRectangle( m_freezeFrame, 0, 0, width, height,
			-dx, -dy, width - 1 + dx, height - 1 + dy, width, height );
	}

	auto &state = g_PuzzleMaker.GLState();
	static bool spew = false;
	if ( spew )
		Msg( "[PORTAL2 PUZZLEMAKER] last frame used %d OGL batches, %d depth clears, %d colour clears, %.1fms in %d picking calls\n",
			state.batchCount, state.depthClears, state.colorClears, state.pickMilliseconds, state.pickCount );
	state.batchCount = state.depthClears = state.colorClears = 0;
	state.pickMilliseconds = 0;
	state.pickCount = 0;
}
