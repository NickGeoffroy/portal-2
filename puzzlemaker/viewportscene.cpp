#include "render_utils.h"
#include "utils.h"
#include "materialsystem/imaterialsystem.h"
#include <stdlib.h>

void qglColor( const QColor & );
void glMatrixMode( MaterialMatrixMode_t );
void glPushMatrix();
void glPopMatrix();
void glTranslatef( float, float, float );
void glRotatef( float, float, float, float );
void glEnable( int );
void glDisable( int );
void glBindTexture( int, int );
void glLoadName( unsigned );
void glPushName( unsigned );
void glPopName();
void glCallList( int, int, float, bool );

static_assert( offsetof( CQP2EditorViewport, m_selectionMeshes ) == 0x3c1 &&
	offsetof( CQP2EditorViewport, m_previewModel ) == 0x3d0, "Win32 model display state" );

namespace
{
	const int texture2D = 0x44325854;
	const GeometryTypeFlag_t mainPass = GeometryTypeFlag_t( 8 ), pickPass = GeometryTypeFlag_t( 32 );

	void EndModel()
	{
		glDisable( texture2D );
		glMatrixMode( MATERIAL_MODEL );
		glPopMatrix();
		glMatrixMode( MATERIAL_VIEW );
	}
}

void CQP2EditorViewport::DrawDisplayList( unsigned list, unsigned texture, const QColor &color,
	const QVector3D &pos, const IntVector3D &angles, unsigned name, unsigned id, int sequence, float cycle, bool debug )
{
	glMatrixMode( MATERIAL_MODEL );
	glPushMatrix();
	const auto center = AddCenterVoxelOffset( pos );
	glTranslatef( center.x(), center.y(), center.z() );
	glRotateEulerAngles( angles );
	glEnable( texture2D );
	glBindTexture( texture2D, texture );
	qglColor( color );

	// PickFace reads the item ID, uncentered voxel coordinates, offset and side override.
	glLoadName( name );
	glPushName( id );
	glPushName( int( pos.x() ) );
	glPushName( int( pos.y() ) );
	glPushName( int( pos.z() ) );
	glPushName( 0 );
	glPushName( ~0u );
	glCallList( list, sequence, cycle, debug );
	for ( int i = 0; i < 6; ++i ) glPopName();
	EndModel();
}

void CQP2EditorViewport::DrawDisplayListModel( ModelHandle_t model, const QColor &color,
	const QVector3D &pos, const IntVector3D &angles, unsigned name, unsigned id, int sequence, float cycle )
{
	if ( IsGeometryEnabled( pickPass ) )
	{
		DrawDisplayList( model.nSelectModel, model.nTexture, color, pos, angles, name, id, sequence, cycle, false );
		return;
	}
	if ( IsGeometryEnabled( mainPass ) && m_selectionMeshes )
		DrawDisplayList( model.nSelectModel, model.nTexture, QColor( 0xff0000ff ), pos, angles, name, id, sequence, cycle, true );
	DrawDisplayList( model.nRenderModel, model.nTexture, color, pos, angles, name, id, sequence, cycle, false );
}

void CQP2EditorViewport::DrawDisplayListModelScreenSpace( unsigned list, unsigned texture, const QPoint &mouse )
{
	if ( !IsGeometryEnabled( GeometryTypeFlag_t( 1 ) ) || !m_previewModel.nRenderModel ) return;
	glMatrixMode( MATERIAL_MODEL );
	glPushMatrix();
	const float zoom = ( cameraDistance - minCameraDistance ) / ( maxCameraDistance - minCameraDistance );
	const auto point = ProjectMousePointToWorld( mouse, 15 + zoom * 50, true );
	glTranslatef( point.x(), point.y(), point.z() + 0.5f );
	glRotatef( -m_camera.yaw, 0, 0, 1 );
	glRotatef( 45 - m_camera.pitch, 1, 0, 0 );
	glRotatef( m_animationAngle, 0, 0, 1 );
	qglColor( QColor( 255, 247, 219, int( 157 + 98 * m_pulse ) ) );
	glEnable( texture2D );
	glBindTexture( texture2D, texture );
	glCallList( list, 0, 0, false );
	EndModel();
}

namespace ShadowTweaks
{
	extern float flDimLight, flDimDark;
}

unsigned CQP2EditorViewport::RandMaterial( bool )
{
	const float roll = rand() * ( 1.0f / RAND_MAX );
	return roll > 0.9 ? 2 : roll > 0.6 ? 1 : 0;
}

bool CQP2EditorViewport::RandDK()
{
	return rand() * ( 1.0f / RAND_MAX ) < 0.9;
}

QColor CQP2EditorViewport::SetSurfaceColor( const IntVector3D &cell, Orientation_t side,
	const QColor &, const QColor &base, bool light )
{
	auto *item = g_ItemManager.GetSelectedItem();
	const bool placing = g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK;
	const auto normal = FaceNormal( side );
	if ( placing && item && item->ShouldHighlightValidPlacementSurface( cell, normal ) )
		return QColor( 0xfff0fff0 );

	auto &carat = g_TestChamber.m_carat;
	const auto &start = carat.GetStartCarat();
	const auto &current = carat.GetCurrentCarat();
	// A volume can touch either side of the face. A surface selection has one orientation.
	const bool selected = carat.IsSurfaceSelection() ?
		side == start.m_planeSide && g_TestChamber.IsInSelectionBoundary( cell, side ) :
		g_TestChamber.IsInSelection( cell ) || g_TestChamber.IsInSelection( cell - normal );

	QColor color = base;
	if ( selected && !g_PuzzleMaker.IsTakingScreenshotASyncNotAutoSave() )
	{
		const bool active = placing || g_nOpState == VWPT_SELECT || g_nOpState == VWPT_EXTEND_SELECTION ||
			g_nOpState == VWPT_DRAG_EXTRUDE || g_nOpState == VWPT_CREATE_ITEM || g_nOpState == VWPT_PALETTE_SUPPRESSED;
		const QColor endpoint( 0xff77bdd3 ), fill( 0xff94dfea );
		if ( cell == current.m_ivVoxelPos && side == current.m_planeSide )
			color = active ? endpoint : endpoint.lighter( 105 );
		else if ( active && cell == start.m_ivVoxelPos && side == start.m_planeSide )
			color = endpoint.lighter( 110 );
		else if ( g_nOpState == VWPT_SELECT ) color = fill.lighter( 105 );
		else if ( g_nOpState == VWPT_DRAG_EXTRUDE ) color = fill.lighter( 100 );
		else color = fill.lighter( m_nHoverState == RENDER_NAME_HANDLE_EXTRUDE ? 115 : 110 );
	}
	if ( m_verticalCue )
		color = color.lighter( int( 100 - 1.3 * g_TestChamber.m_ivChamberSize.z() + 2 * cell.z() ) );
	if ( ShadowsEnabled() )
		color = color.lighter( int( 100 * ( light ? ShadowTweaks::flDimLight : ShadowTweaks::flDimDark ) ) );
	return color;
}

int CQP2EditorViewport::HighlightDashPixels( bool dotted )
{
	if ( !dotted ) return 0;
	const float pixels = 8 - GetZoomFactor() / maxCameraDistance * 5;
	return int( pixels < 0 ? pixels - 0.5f : pixels + 0.5f );
}

void CQP2EditorViewport::DrawBoundingQuadsInner( const QVector3D &low, const QVector3D &high,
	const QColor &color, float pad, int width, bool dotted )
{
	DrawLineAABB( low, high, color, pad, width, HighlightDashPixels( dotted ) );
}

void CQP2EditorViewport::DrawFaceHighlight( const QVector3D &low, const QVector3D &high,
	const QColor &color, float pad, int width, bool dotted )
{
	const int side = g_TestChamber.m_carat.GetCurrentCarat().m_planeSide;
	if ( unsigned( side ) >= ORIENTATION_COUNT ) return;
	// Expand within the selected plane. Preserve the starting corner for dotted loops.
	QVector3D margin( pad, pad, pad );
	margin.v[side % 3] = 0;
	const auto a = low - margin, b = high + margin;
	static const int corners[6][4] = {
		{ 0, 2, 6, 4 }, { 1, 0, 4, 5 }, { 0, 1, 3, 2 },
		{ 1, 5, 7, 3 }, { 2, 3, 7, 6 }, { 4, 6, 7, 5 }
	};
	QVector3D points[4];
	for ( int i = 0; i < 4; ++i )
	{
		const int bits = corners[side][i];
		points[i] = QVector3D( bits & 1 ? b.x() : a.x(), bits & 2 ? b.y() : a.y(), bits & 4 ? b.z() : a.z() );
	}
	DrawLineLoop( points[0], points[1], points[2], points[3], color, width, HighlightDashPixels( dotted ) );
}
