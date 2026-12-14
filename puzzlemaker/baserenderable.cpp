#include "baserenderable.h"
#include "beamrender.h"
#include "mathlib/vector.h"

CQP2EditorMainWindow *GetMainWindow();
extern double g_flDeltaTime;
void QVectorAngles( const QVector3D &, const QVector3D &, QVector3D & );
void glPushMatrix();
void glPopMatrix();
void glDepthFunc( int );
void glTranslatef( float, float, float );
void glRotateEulerAngles( const QVector3D & );
void glColor4ub( unsigned char, unsigned char, unsigned char, unsigned char );
void glCallList( int, int, float, bool );
void glDisable( int );

CBaseRenderable::CBaseRenderable()
{
	m_animation.current = {};
	m_animation.model = 0;
	m_animation.cycle = 0;
	m_animation.rate = 1;
	m_animation.looping = false;
}

CBaseRenderable::CBaseRenderable( CEditorItemFactory::RenderableData_t *data ) : CBaseRenderable()
{
	m_pData = data;
}

CBaseRenderable::CBaseRenderable( const CBaseRenderable &other ) : CBaseRenderable( other.m_pData )
{
	// A new instance has its own animation queue and completion callbacks.
	m_nModel = other.m_nModel;
	m_bVisible = other.m_bVisible;
	m_eFacingMethod = other.m_eFacingMethod;
	m_pParentItem = other.m_pParentItem;
	m_vPos = other.m_vPos;
	m_ivAngles = other.m_ivAngles;
}

CBaseRenderable::~CBaseRenderable() = default;

void CBaseRenderable::Initialize( CEditorItemFactory::RenderableData_t *data, CEditorItemBase *parent, FacingMethod_t facing )
{
	m_pData = data;
	m_pParentItem = parent;
	m_eFacingMethod = facing;
	m_animation.model = data->m_model.m_modelHandle.nRenderModel;
}

void CBaseRenderable::SetWorldPosition( QVector3D pos ) { m_vPos = pos; }
void CBaseRenderable::SetAngles( IntVector3D angles ) { m_ivAngles = angles; }
void CBaseRenderable::SetVisible( bool visible ) { m_bVisible = visible; }

void CBaseRenderable::Render()
{
	if ( !m_bVisible || !m_pData ) return;
	auto *viewport = GetMainWindow()->m_pViewport;
	QVector3D angles = {};
	if ( m_eFacingMethod == FACE_SAME_AS_PARENT )
	{
		angles = ( m_pParentItem ? m_pParentItem->GetAngles() : m_ivAngles ).ToQVector3D();
	}
	else if ( m_eFacingMethod == FACE_CAMERA )
	{
		QVector3D forward = {{ viewport->m_camera.cameraX, viewport->m_camera.cameraY, viewport->m_camera.cameraVertical }};
		QVectorAngles( forward, viewport->m_camera.cameraUp, angles );
	}
	else if ( m_eFacingMethod == FACE_CAMERA_XY_ONLY )
	{
		Vector forward( viewport->m_camera.cameraX, viewport->m_camera.cameraY, 0 );
		VectorNormalize( forward );
		QVectorAngles( {{ forward.x, forward.y, forward.z }}, {{ 0, 0, 1 }}, angles );
	}

	auto pos = m_vPos;
	if ( m_pParentItem )
	{
		auto parentPos = m_pParentItem->GetPos();
		for ( int i = 0; i < 3; ++i ) pos.v[i] += parentPos.v[i];
		const auto &up = m_pParentItem->GetUp();
		if ( !up.z() )
		{
			auto normal = up.ToQVector3D();
			for ( int i = 0; i < 3; ++i ) pos.v[i] -= .45f * normal.v[i];
		}
	}

	glPushMatrix();
	pos = AddCenterVoxelOffset( pos );
	glDepthFunc( 0x59574c41 );
	glTranslatef( pos.v[0], pos.v[1], pos.v[2] );
	glRotateEulerAngles( angles );
	glColor4ub( 255, 255, 255, 255 );
	glCallList( m_pData->m_model.m_modelHandle.nRenderModel, m_animation.current.sequence, m_animation.cycle, false );
	glDisable( 0x44325854 );
	glDepthFunc( 0x5353454c );
	glPopMatrix();
}

CBaseRenderable::Animation::Event CBaseRenderable::MakeEvent( AnimationSequence_t animation, bool hideAfter )
{
	return { m_pData->m_animToSequences[animation], this,
		hideAfter ? &CBaseRenderable::AnimationCallback : nullptr, ANIM_HIDE_AFTER_COMPLETE };
}

void CBaseRenderable::SetAnimation( AnimationSequence_t animation, bool hideAfter )
{
	m_bVisible = true;
	m_animation.queue.Purge();
	m_animation.Start( MakeEvent( animation, hideAfter ) );
}

void CBaseRenderable::QueueAnimation( AnimationSequence_t animation, bool hideAfter )
{
	m_animation.queue.AddToTail( MakeEvent( animation, hideAfter ) );
}

AnimationSequence_t CBaseRenderable::GetAnimation() const
{
	for ( int i = 0; i < ANIM_COUNT; ++i )
		if ( m_pData->m_animToSequences[i] == m_animation.current.sequence ) return AnimationSequence_t( i );
	return ANIM_COUNT;
}

void CBaseRenderable::AnimationCallback( AnimationAction_t action )
{
	if ( action == ANIM_HIDE_AFTER_COMPLETE ) SetVisible( false );
}

void CBaseRenderable::UpdateAnimation()
{
	m_animation.Advance( float( g_flDeltaTime ) );
}
