#include "render_utils.h"
#include "utils.h"
#include "materialsystem/imaterialsystem.h"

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
