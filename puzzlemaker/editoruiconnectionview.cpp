#include "editoruiconnectionview.h"

CEditorUIConnectionView::CEditorUIConnectionView() :
	m_nStartX( 0 ), m_nStartY( 0 ), m_pStartItem( nullptr ), m_pEndItem( nullptr )
{
}

void CEditorUIConnectionView::SetStartItem( CEditorItemBase *item )
{
	m_pStartItem = item;
	ComputeStartPos();
}

void CEditorUIConnectionView::SetEndItem( CEditorItemBase *item ) { m_pEndItem = item; }
void CEditorUIConnectionView::FrameUpdate() { ComputeStartPos(); }

void CEditorUIConnectionView::ComputeStartPos()
{
	if ( !m_pStartItem ) return;
	// Move from the voxel origin to the center of the mounting face.
	auto pos = m_pStartItem->GetPos();
	const auto up = m_pStartItem->GetUp().ToQVector3D();
	for ( int i = 0; i < 3; ++i ) pos.v[i] = ( pos.v[i] + 0.5f ) - 0.5f * up.v[i];
	const auto screen = GetViewport()->ProjectPointToScreen( pos, true );
	m_nStartX = int( screen.v[0] );
	m_nStartY = int( screen.v[1] );
}

void CEditorUIConnectionView::Render()
{
	if ( !m_bEnabled || !m_bVisible || !m_pStartItem ) return;
	const bool valid = m_pEndItem && UTIL_CanConnectItems( m_pStartItem, m_pEndItem, false );
	const QColor color( valid ? 0xffd6d000u : 0xe6706a20u );
	const int width = valid ? 4 : 2;
	auto *view = GetViewport();
	if ( valid ) view->Draw2DQuadFilled( m_nStartX - 7, m_nStartY - 7, 14, 14, color );

	int x, y;
	g_pUIManager->GetMousePos( x, y );
	// Overlap the elbow and stop the vertical segment at the cursor marker.
	const int elbow = x > m_nStartX ? x + width : x;
	const int end = y > m_nStartY ? y - 6 : y + 8;
	view->Draw2DLineThickAxisAligned( m_nStartX, m_nStartY, elbow, m_nStartY, width, color );
	view->Draw2DLineThickAxisAligned( x, m_nStartY + 1, x, end, width, color );
	if ( valid )
	{
		view->Draw2DQuadFilled( x - 11, y - 11, 22, 22, color );
		return;
	}

	view->Draw2DLineThickAxisAligned( x - 7, y - 7, x - 7, y + 7, width, color );
	view->Draw2DLineThickAxisAligned( x - 7, y + 7, x + 7, y + 7, width, color );
	view->Draw2DLineThickAxisAligned( x + 7, y + 7 + width, x + 7, y - 7, width, color );
	view->Draw2DLineThickAxisAligned( x + 7, y - 7, x - 7, y - 7, width, color );
}
