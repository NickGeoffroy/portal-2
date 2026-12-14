#include "exportplane.h"
#include "mathlib/vmatrix.h"
#include <math.h>

Orientation_t NormalSurface( const IntVector3D &normal );

// The order used to break ties on bevels differs from the orientation enum.
IntVector3D FaceNormals[] = { {0,0,1}, {0,0,-1}, {0,-1,0}, {0,1,0}, {-1,0,0}, {1,0,0} };
IntVector3D RightVectors[] = { {0,1,0}, {1,0,0}, {1,0,0}, {0,1,0}, {1,0,0}, {1,0,0} };
IntVector3D DownVectors[] = { {0,0,-1}, {0,0,-1}, {0,-1,0}, {0,0,-1}, {0,0,-1}, {0,-1,0} };

static Vector AsVector( const float *v ) { return Vector( v[0], v[1], v[2] ); }
static IntVector3D Snap( const Vector &v ) { return IntVector3D( v.x, v.y, v.z ); }

CExportPlane::CExportPlane() : m_eAlignmentType( ALIGN_TOP_LEFT ), m_vecPlanePoints(),
	m_Texture(), m_vecNormal(), m_uiFaceID( 0 ), m_nSmoothingGroup( 0 )
{
	m_Texture.width = m_Texture.height = 512;
	m_Texture.scale[0] = m_Texture.scale[1] = 0.25f;
}

void CExportPlane::SetMaterial( const QString &material, PlaneTextureAlignment_t alignment )
{
	m_Texture.strMaterial = material;
	m_eAlignmentType = alignment;
}

void CExportPlane::ComputeNormalFromPoints()
{
	Vector center = AsVector( m_vecPlanePoints[1].v );
	Vector n = ( AsVector( m_vecPlanePoints[0].v ) - center ).Cross( AsVector( m_vecPlanePoints[2].v ) - center );
	VectorNormalize( n );
	n.CopyToArray( m_vecNormal.v );
}

Orientation_t CExportPlane::GetOrientation() const
{
	static const Orientation_t order[] = { ORIENTATION_Z_POS, ORIENTATION_Z_NEG, ORIENTATION_Y_NEG,
		ORIENTATION_Y_POS, ORIENTATION_X_NEG, ORIENTATION_X_POS };
	Orientation_t result = INVALID_ORIENTATION;
	float best = 0;
	for ( int i = 0; i < 6; ++i )
	{
		float dot = AsVector( m_vecNormal.v ).Dot( AsVector( FaceNormals[i].ToQVector3D().v ) );
		if ( dot >= best )
		{
			result = order[i];
			best = dot;
		}
	}
	return result;
}

void CExportPlane::GetFaceExtents( QVector3D *const points ) const
{
	// Keep the full vertex at each extreme for projection onto rotated axes.
	for ( int axis = 0; axis < 3; ++axis )
	{
		QVector3D &lo = points[axis * 2], &hi = points[axis * 2 + 1];
		lo = hi = m_vecPlanePoints[0];
		for ( int i = 1; i < 4; ++i )
		{
			const QVector3D &p = m_vecPlanePoints[i];
			if ( p.v[axis] < lo.v[axis] ) lo = p;
			if ( p.v[axis] > hi.v[axis] ) hi = p;
		}
	}
}

void CExportPlane::GetTextureExtents( QVector3D *const points, QVector2D &mins, QVector2D &maxs ) const
{
	for ( int axis = 0; axis < 2; ++axis )
	{
		Vector dir = AsVector( axis ? m_Texture.VAxis : m_Texture.UAxis );
		for ( int i = 0; i < 6; ++i )
		{
			float d = dir.Dot( AsVector( points[i].v ) ) / m_Texture.scale[axis];
			if ( !i || d < mins.v[axis] ) mins.v[axis] = d;
			if ( !i || d > maxs.v[axis] ) maxs.v[axis] = d;
		}
	}
}

void CExportPlane::NormalizeTextureShifts()
{
	for ( int i = 0; i < 2; ++i )
	{
		float *axis = i ? m_Texture.VAxis : m_Texture.UAxis;
		for ( int j = 0; j < 4; ++j )
		{
			float nearest = float( int( axis[j] + ( axis[j] > 0 ? 0.5f : -0.5f ) ) );
			if ( fabsf( nearest - axis[j] ) < 0.001 ) axis[j] = nearest;
		}
		float period = i ? m_Texture.height : m_Texture.width;
		if ( period ) axis[3] = fmodf( axis[3], period );
		// Avoid writing "-0" when a negative offset wraps by a whole tile.
		if ( axis[3] == 0 ) axis[3] = 0.0f;
	}
}

void CExportPlane::JustifyTextureUsingExtents( TextureJustification_t mode, QVector3D *const points )
{
	ExportTexture &t = m_Texture;
	if ( mode == TEXTURE_JUSTIFY_FIT ) t.scale[0] = t.scale[1] = 1;
	QVector2D lo, hi;
	GetTextureExtents( points, lo, hi );
	switch ( mode )
	{
	case TEXTURE_JUSTIFY_TOP: t.VAxis[3] = -lo.v[1]; break;
	case TEXTURE_JUSTIFY_BOTTOM: t.VAxis[3] = t.height - hi.v[1]; break;
	case TEXTURE_JUSTIFY_LEFT: t.UAxis[3] = -lo.v[0]; break;
	case TEXTURE_JUSTIFY_RIGHT: t.UAxis[3] = t.width - hi.v[0]; break;
	case TEXTURE_JUSTIFY_CENTER:
		t.UAxis[3] = t.width * 0.5f - ( hi.v[0] + lo.v[0] ) * 0.5f;
		t.VAxis[3] = t.height * 0.5f - ( hi.v[1] + lo.v[1] ) * 0.5f;
		break;
	case TEXTURE_JUSTIFY_FIT:
		t.scale[0] = ( hi.v[0] - lo.v[0] ) / t.width;
		t.scale[1] = ( hi.v[1] - lo.v[1] ) / t.height;
		JustifyTextureUsingExtents( TEXTURE_JUSTIFY_TOP, points );
		JustifyTextureUsingExtents( TEXTURE_JUSTIFY_LEFT, points );
		break;
	default: break;
	}
	NormalizeTextureShifts();
}

void CExportPlane::RotateTextureAxes( float degrees )
{
	ExportTexture &t = m_Texture;
	Vector u = AsVector( t.UAxis ), v = AsVector( t.VAxis );
	VMatrix rotation;
	MatrixBuildRotationAboutAxis( rotation, AsVector( Snap( v.Cross( u ) ).ToQVector3D().v ), degrees );
	( rotation * u ).CopyToArray( t.UAxis );
	( rotation * v ).CopyToArray( t.VAxis );
	t.UAxis[3] = t.VAxis[3] = 0;
}

void CExportPlane::Initialize( const QVector3D &a, const QVector3D &b, const QVector3D &c, const QVector3D &d )
{
	m_vecPlanePoints[0] = a;
	m_vecPlanePoints[1] = b;
	m_vecPlanePoints[2] = c;
	m_vecPlanePoints[3] = d;
	m_uiFaceID = g_TestChamber.GetNextExportID();
	QVector3D points[6];
	GetFaceExtents( points );
	ComputeNormalFromPoints();
	Orientation_t orientation = GetOrientation();
	ExportTexture &t = m_Texture;
	Vector normal = AsVector( m_vecNormal.v );
	Vector up = AsVector( d.v ) - AsVector( a.v );
	VectorNormalize( up );
	AsVector( RightVectors[orientation].ToQVector3D().v ).CopyToArray( t.UAxis );
	AsVector( DownVectors[orientation].ToQVector3D().v ).CopyToArray( t.VAxis );
	t.UAxis[3] = t.VAxis[3] = 0;
	switch ( m_eAlignmentType )
	{
	case ALIGN_GLASS:
		t.rotate = 45;
		RotateTextureAxes( t.rotate );
		t.scale[0] = t.scale[1] = 0.15f;
		return;
	case ALIGN_GRATING:
		t.scale[0] = t.scale[1] = 0.25f;
		return;
	case ALIGN_DOOR_EDGE:
		if ( up.z != 0 || ( up.x == 0 && normal.z != 0 ) )
		{
			t.rotate = 90;
			RotateTextureAxes( t.rotate );
		}
		t.scale[0] = 0.15f;
		JustifyTextureUsingExtents( TEXTURE_JUSTIFY_LEFT, points );
		return;
	case ALIGN_BEVELED_EDGE:
		if ( normal.Dot( AsVector( t.VAxis ) ) != 0 )
		{
			t.rotate = 90;
			RotateTextureAxes( t.rotate );
		}
		t.scale[0] = 0.15f;
		break;
	case ALIGN_FIZZLER:
	case ALIGN_LASER_FIELD:
		{
			Orientation_t side = NormalSurface( Snap( up.Cross( normal ) ) );
			t.rotate = 0;
			if ( side == ORIENTATION_Z_POS || side == ORIENTATION_Z_NEG )
				t.rotate = m_eAlignmentType == ALIGN_FIZZLER ? 270 : 90;
			else if ( side == ORIENTATION_Y_POS || side == ORIENTATION_Y_NEG )
			{
				Orientation_t face = NormalSurface( Snap( normal ) );
				if ( face == ORIENTATION_Z_POS || face == ORIENTATION_Z_NEG ) t.rotate = 90;
			}
			RotateTextureAxes( t.rotate );
			JustifyTextureUsingExtents( TEXTURE_JUSTIFY_FIT, points );
			if ( m_eAlignmentType == ALIGN_LASER_FIELD ) t.VAxis[3] += 256;
			return;
		}
	case ALIGN_FIT:
		JustifyTextureUsingExtents( TEXTURE_JUSTIFY_FIT, points );
		return;
	case ALIGN_PEDESTAL:
		RotateTextureAxes( t.rotate );
		break;
	default: break;
	}
	JustifyTextureUsingExtents( TEXTURE_JUSTIFY_TOP, points );
	JustifyTextureUsingExtents( TEXTURE_JUSTIFY_LEFT, points );
	if ( m_eAlignmentType == ALIGN_BEVELED_EDGE ) t.UAxis[3] += 17;
	if ( m_eAlignmentType == ALIGN_GOO ) t.scale[0] = t.scale[1] = 1;
}

QString CExportPlane::Export()
{
	const ExportTexture &t = m_Texture;
	const float *a = m_vecPlanePoints[0].v, *b = m_vecPlanePoints[1].v, *c = m_vecPlanePoints[2].v;
	const float *u = t.UAxis, *v = t.VAxis;
	QString output;
	output.Format( "\t\tside\n\t\t{\n\t\t\t\"id\" \"%u\"\n"
		"\t\t\t\"plane\" \"(%g %g %g) (%g %g %g) (%g %g %g)\"\n"
		"\t\t\t\"material\" \"%s\"\n\t\t\t\"uaxis\" \"[%g %g %g %g] %g\"\n"
		"\t\t\t\"vaxis\" \"[%g %g %g %g] %g\"\n\t\t\t\"rotation\" \"%g\"\n"
		"\t\t\t\"lightmapscale\" \"16\"\n\t\t\t\"smoothing_groups\" \"%d\"\n\t\t}\n",
		m_uiFaceID, a[0], a[1], a[2], b[0], b[1], b[2], c[0], c[1], c[2], t.strMaterial.Get(),
		u[0], u[1], u[2], u[3], t.scale[0], v[0], v[1], v[2], v[3], t.scale[1], t.rotate, m_nSmoothingGroup );
	return output;
}
