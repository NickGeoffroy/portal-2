#include "itemturret.h"
#include "beamrender.h"
#include "mathlib/vmatrix.h"

void glDepthMask( bool );
void glVertex3f( float, float, float );
void qglColor( const QColor & );

CItemTurret::CItemTurret() = default;
CItemTurret::~CItemTurret() = default;

void CItemTurret::SweepLine( int angle, int radius, QVector3D &inner, QVector3D &outer )
{
	VMatrix rotation;
	MatrixBuildRotationAboutAxis( rotation, Vector( 0, 0, 1 ), m_vFacingOffset.v[1] + angle );
	Vector delta = rotation * Vector( -float( radius ), 0, 0 );
	auto center = GetPos();
	center.v[0] += .5f;
	center.v[1] += .5f;
	center.v[2] += .1825f;
	for ( int i = 0; i < 3; ++i )
	{
		inner.v[i] = center.v[i] + delta[i] * .128f;
		outer.v[i] = center.v[i] + delta[i];
	}
}

namespace
{
	void PreviewEdge( const QColor &color, const QVector3D &a, const QVector3D &b )
	{
		qglColor( color );
		glVertex3f( a.v[0], a.v[1], a.v[2] );
		glVertex3f( b.v[0], b.v[1], b.v[2] );
	}
}

void CItemTurret::RenderTranslucent()
{
	if ( !( GetViewport()->m_iEnabledGeometryTypes & 8 ) ) return;
	auto *selected = g_ItemManager.GetSelectedItem();
	if ( !selected ) return;
	const bool active = selected == this;
	if ( !active && !( selected->m_pItemData->m_strType == m_pItemData->m_strType ) ) return;

	const QColor border = { active ? 0x821818ffu : 0x641818ffu };
	const QColor innerColor = { active ? 0x5f2c36ffu : 0x1e2c36ffu };
	const QColor outerColor = { active ? 0x1e2c36d7u : 0x0a2c36d7u };
	const int radius = 7, limit = 60, step = 5;
	glDepthMask( false );
	QVector3D prevInner, prevOuter;
	SweepLine( -limit, radius, prevInner, prevOuter );
	glBegin( 0x44415551, 4 * limit / step );
	for ( int angle = -limit + step; angle <= limit; angle += step )
	{
		QVector3D inner, outer;
		SweepLine( angle, radius, inner, outer );
		// The editor draws both windings so the preview is visible from below.
		PreviewEdge( innerColor, inner, prevInner );
		PreviewEdge( outerColor, prevOuter, outer );
		PreviewEdge( innerColor, prevInner, inner );
		PreviewEdge( outerColor, outer, prevOuter );
		prevInner = inner;
		prevOuter = outer;
	}
	glEnd();

	for ( int angle = -limit; angle <= limit; angle += 2 * limit )
	{
		QVector3D inner, outer;
		SweepLine( angle, radius, inner, outer );
		BeginBeamLines( active ? 2 : 1, 1 );
		DrawLine( inner, outer, border, border, true );
		glEnd();
	}
	glDepthMask( true );
}
