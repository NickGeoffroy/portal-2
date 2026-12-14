#include "itemcube.h"
#include "editoractions.h"
#include "tier1/strtools.h"
#include "mathlib/vmatrix.h"

Orientation_t NormalSurface( const IntVector3D & );
void GetXYonPlane( Orientation_t, IntVector3D &, IntVector3D & );
extern int g_glLineWidth;
void glBegin( int, int );
void glEnd();
void DrawLine( const QVector3D &, const QVector3D &, const QColor &, const QColor &, bool );
void DrawDottedLine( const QVector3D &, const QVector3D &, const QColor &, const QColor &, int, int );

inline bool CEditorItemFactory::OccupiedVoxel::Intersects( const OccupiedVoxel &other ) const
{
	if ( m_ivPos != other.m_ivPos ) return false;
	if ( !( ( m_fCollisionFlags & other.m_fCollisionTypeFlags ) || ( m_fCollisionTypeFlags & other.m_fCollisionFlags ) ||
		m_bIsEmbedded || other.m_bIsEmbedded ) ) return false;
	if ( m_bOccupiesEntireVoxel || other.m_bOccupiesEntireVoxel ||
		!m_occupiedSurfaces.Count() || !other.m_occupiedSurfaces.Count() ) return true;
	for ( int i = 0; i < m_occupiedSurfaces.Count(); ++i )
	for ( int j = 0; j < other.m_occupiedSurfaces.Count(); ++j )
	{
		const auto &a = m_occupiedSurfaces[i], &b = other.m_occupiedSurfaces[j];
		if ( a.m_ivPos == b.m_ivPos && a.m_ivNormal == b.m_ivNormal ) return true;
	}
	return false;
}

CItemCube::CItemCube() : m_pDropper( nullptr ), m_bDropperEnabled( false ),
	m_ivLandingVoxel( 0, 0, 0 ), m_flLandingOffset( 0 ), m_bLandsEarly( false )
{
	// Each slice covers the central four positions of a 4x4 cross section.
	IntVector3D x, y;
	GetXYonPlane( NormalSurface( m_ivUp ), x, y );
	const IntVector3D positive( 1, 1, 1 );
	if ( IntVector3D::dotProduct( x, positive ) < 0 ) x = -x;
	if ( IntVector3D::dotProduct( y, positive ) < 0 ) y = -y;
	for ( int i = 0; i < 4; ++i )
	{
		auto &slice = m_fallingCollisionTestVoxels[i];
		slice.m_fCollisionFlags = ~0u;
		for ( int a = 1; a <= 2; ++a )
		for ( int b = 1; b <= 2; ++b )
		{
			IntVector3D up = m_ivUp, right = x, forward = y;
			up *= i;
			right *= a;
			forward *= b;
			slice.MarkEntirePosition( up + right + forward );
		}
	}
}

CItemCube::~CItemCube() = default;
bool CItemCube::IsFullyFormed() const { return m_pDropper != nullptr; }
CEditorItemBase *CItemCube::GetPartner() { return m_pDropper; }

void CItemCube::Copy( const CEditorItemBase *from )
{
	CEditorItemBase::Copy( from );
	auto *source = static_cast<const CItemCube *>( from );
	if ( m_pDropper && source->m_pDropper )
		static_cast<CEditorItemBase *>( m_pDropper )->CopyItemData( source->m_pDropper );
	m_bDropperEnabled = source->m_bDropperEnabled;
}

void CItemCube::AddOutput( CEditorItemConnection *c )
{
	CEditorItemBase::AddOutput( c );
	if ( c->GetType() == CONNECTION_BOX_DROPPER )
		m_pDropper = static_cast<CItemCubeDropper *>( c->GetReceiver() );
}

CItemCubeDropper *CItemCube::CreateCubeDropper()
{
	IntVector3D pos;
	g_TestChamber.PieceAcrossFrom( this, &pos, 0, false );
	auto *dropper = static_cast<CItemCubeDropper *>( g_ItemManager.CreateItem(
		QString( "ITEM_DROPPER_CUBE" ), pos, IntVector3D( 0, 180, 180 ) ) );
	if ( !dropper ) return nullptr;
	if ( pos == GetVoxelPos() )
	{
		g_TestChamber.PieceAcrossFrom( dropper, &pos, -1, false );
		SetValidPos( pos, GetUp() );
	}
	dropper->SetPropertyValue( ITEM_PROPERTY_CUBE_TYPE, GetPropertyValue( ITEM_PROPERTY_CUBE_TYPE ), true );
	auto *connection = g_ItemManager.CreateConnection( this, dropper, CONNECTION_BOX_DROPPER, false, true );
	auto *added = new CAddObject( true, dropper );
	auto *placed = new CPlaceConnection( connection, true );
	CActionFactory::Get()->AddAction( added );
	CActionFactory::Get()->AddAction( placed );
	dropper->Validate();
	const ItemPropertyType_t properties[] = { ITEM_PROPERTY_AUTO_DROP_CUBE, ITEM_PROPERTY_AUTO_RESPAWN_CUBE,
		ITEM_PROPERTY_DROPPER_ENABLED };
	for ( auto p : properties )
		dropper->SetPropertyValue( p, GetPropertyValue( p ), p == ITEM_PROPERTY_DROPPER_ENABLED );
	SetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED, GetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED ), true );
	return dropper;
}

void CItemCube::CreateSubItems() { m_pDropper = CreateCubeDropper(); }

void CItemCube::OnDeleted()
{
	CEditorItemBase::OnDeleted();
	if ( !m_pDropper ) return;
	m_pDropper->m_bEnabled = false;
	m_pDropper->DeleteAllConnectionsOfType( CONNECTION_STANDARD );
	CActionFactory::Get()->AddAction( new CAddObject( false, m_pDropper ) );
}

void CItemCube::OnUnDeleted()
{
	CEditorItemBase::OnUnDeleted();
	if ( m_pDropper ) m_pDropper->m_bEnabled = m_bDropperEnabled;
}

void CItemCube::MoveDropper()
{
	if ( !m_pDropper ) return;
	IntVector3D pos;
	g_TestChamber.PieceAcrossFrom( this, &pos, 0, false );
	auto *move = new CMoveObject( m_pDropper, false );
	m_pDropper->SetValidPos( pos, -m_ivUp );
	move->SetEndData();
	CActionFactory::Get()->AddAction( move );
}

void CItemCube::FindLandingVoxel()
{
	m_bLandsEarly = false;
	m_flLandingOffset = 0;
	if ( !m_pDropper ) return;
	IntVector3D pos = m_pDropper->GetVoxelPos();
	IntVector3D step = m_ivVoxelPos - pos;
	if ( step.isNull() ) return;
	step.normalizeInPlace();

	// Search from the dispenser downwards, checking the top slice first.
	for ( int cells = 0; cells < CVoxelTestChamber::GridSize; ++cells, pos += step )
	{
		auto *list = g_TestChamber.CollisionEntries( pos );
		for ( int i = 0; list && i < list->Count(); ++i )
		{
			const auto &entry = (*list)[i];
			if ( entry.m_pItem == this || entry.m_pItem == m_pDropper ) continue;
			for ( int slice = 3; slice >= 0; --slice )
			{
				auto &test = m_fallingCollisionTestVoxels[slice];
				test.m_ivPos = pos;
				if ( !test.Intersects( *entry.m_pVox ) ) continue;
				m_bLandsEarly = true;
				m_ivLandingVoxel = pos;
				m_flLandingOffset = .25f * slice;
				return;
			}
		}
		if ( pos == m_ivVoxelPos ) break;
	}
}

void CItemCube::OnMoved( const IntVector3D &a, const QVector3D &b, const IntVector3D &c,
	const IntVector3D &d, const QVector3D &e, const IntVector3D &f )
{
	CEditorItemBase::OnMoved( a, b, c, d, e, f );
	MoveDropper();
	FindLandingVoxel();
}

void CItemCube::OnWorldChanged()
{
	CEditorItemBase::OnWorldChanged();
	MoveDropper();
	FindLandingVoxel();
}

void CItemCube::OnUpdate()
{
	CEditorItemBase::OnUpdate();
	FindLandingVoxel();
}

void CItemCube::Validate()
{
	ValidateVoxelPlacement();
}

void CItemCube::RecomputeCollisionVoxels()
{
	QVector<CEditorItemFactory::OccupiedVoxel> voxels;
	TransformCollisionVoxelStandard( voxels );
	for ( int i = 0; i < voxels.Count(); ++i )
		voxels[i].m_fCollisionFlags = voxels[i].m_fCollisionTypeFlags = m_bDropperEnabled ? 0 : 2;
	SetTransformedCollisionVoxels( voxels );
}

void CItemCube::LoadExtraData( CKeyValues *data )
{
	CEditorItemBase::LoadExtraData( data );
	m_bDropperEnabled = GetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED ) == "1";
	if ( m_bDropperEnabled ) SetAnimation( ANIM_FALLING_IDLE );
}

AnimationSequence_t CItemCube::RemapAnimation( AnimationSequence_t sequence ) const
{
	if ( m_bDropperEnabled && sequence >= ANIM_IDLE && sequence <= ANIM_EDITING_DEACTIVATE )
		return AnimationSequence_t( ANIM_FALLING_IDLE + sequence );
	return sequence;
}

void CItemCube::QueueAnimation( AnimationSequence_t sequence ) { CEditorItemBase::QueueAnimation( RemapAnimation( sequence ) ); }
void CItemCube::SetAnimation( AnimationSequence_t sequence ) { CEditorItemBase::SetAnimation( RemapAnimation( sequence ) ); }

void CItemCube::OnPropertyChanged( ItemPropertyType_t property, const QString &, const QString &value )
{
	if ( !m_pDropper ) return;
	if ( property != ITEM_PROPERTY_CUBE_TYPE && property != ITEM_PROPERTY_DROPPER_ENABLED &&
		property != ITEM_PROPERTY_AUTO_DROP_CUBE && property != ITEM_PROPERTY_AUTO_RESPAWN_CUBE ) return;
	if ( !( m_pDropper->GetPropertyValue( property ) == value ) )
		m_pDropper->SetPropertyValue( property, value, true );
	if ( property == ITEM_PROPERTY_CUBE_TYPE ) return;

	bool enabled = m_pDropper->GetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED ) == "1";
	if ( enabled == m_bDropperEnabled ) return;
	m_bDropperEnabled = enabled;
	auto current = GetAnimation();
	bool editing = current == ANIM_EDITING_ACTIVATE || current == ANIM_FALLING_EDITING_ACTIVATE ||
		current == ANIM_FALLING_TO_GROUND_EDITING || current == ANIM_GROUND_TO_FALLING_EDITING;
	auto transition = enabled ? ( editing ? ANIM_GROUND_TO_FALLING_EDITING : ANIM_GROUND_TO_FALLING )
		: ( editing ? ANIM_FALLING_TO_GROUND_EDITING : ANIM_FALLING_TO_GROUND );
	m_animation.queue.Purge();
	if ( RemapAnimation( transition ) != current ) QueueAnimation( transition );
}

CubeType_t CItemCube::GetCubeType() const
{
	return CubeType_t( V_atoi( GetPropertyValue( ITEM_PROPERTY_CUBE_TYPE ).Get() ) );
}

HandleType_t CItemCube::GetHandleType() const
{
	if ( m_bDropperEnabled ) return HANDLE_NONE;
	return GetCubeType() == CUBE_REFLECTOR ? HANDLE_36_DIRECTIONS : m_pItemData->m_handleType;
}

void CItemCube::Export( ExportLimitData_t &limits, QString *out )
{
	if ( !m_bDropperEnabled ) VMFInstanceDefault( this, limits, out, GetCubeType() );
}

void CItemCube::RenderBox()
{
	auto *view = GetViewport();
	auto color = GetRenderColor();
	int index = m_bDropperEnabled && ( view->m_iEnabledGeometryTypes & 32 ) ? 1 : 0;
	auto angles = m_ivAng + IntVector3D::ApproximateQVector3D_Round( m_vFacingOffset );
	view->DrawDisplayListModel( GetModel( index ), color, GetPos(), angles, 9, m_ID, m_animation.current.sequence, m_animation.cycle );
}

void CItemCube::RenderOpaque() { RenderBox(); }

void CItemCube::RenderTranslucent()
{
	if ( !( GetViewport()->m_iEnabledGeometryTypes & 8 ) || !m_pDropper ) return;
	if ( m_bDropperEnabled ) RenderLineFromDropperToBox();
	else if ( GetCubeType() == CUBE_REFLECTOR && g_ItemManager.GetSelectedItem() == this ) RenderRedirectionLine();
}

static void BeginLines( int count )
{
	g_glLineWidth = 2;
	glBegin( 0x44415551, count );
}

void CItemCube::RenderLineFromDropperToBox()
{
	bool selected = GetSelectState() == SELECT_STATE_SOLE_SELECTION || m_pDropper->GetSelectState() == SELECT_STATE_SOLE_SELECTION;
	const QColor color{ selected ? 0x8073e1e1u : 0x4b737373u };
	auto top = m_pDropper->GetVoxelPos().ToQVector3D(), bottom = GetPos();
	auto hit = m_ivLandingVoxel.ToQVector3D(), up = m_ivUp.ToQVector3D();
	for ( int i = 0; i < 3; ++i )
	{
		top.v[i] += .5f;
		bottom.v[i] += .5f;
		hit.v[i] += .5f + up.v[i] * ( m_flLandingOffset - .15f );
	}
	BeginLines( 1 );
	DrawLine( top, m_bLandsEarly ? hit : bottom, color, color, true );
	glEnd();
	if ( !m_bLandsEarly ) return;
	DrawDottedLine( hit, bottom, color, color, 2, 10 );
	auto right = GetRight().ToQVector3D(), forward = m_ivForward.ToQVector3D();
	BeginLines( 2 );
	for ( int sign = 1; sign >= -1; sign -= 2 )
	{
		QVector3D a, b;
		for ( int i = 0; i < 3; ++i )
		{
			a.v[i] = hit.v[i] + right.v[i] * .15f + forward.v[i] * (.15f * sign);
			b.v[i] = hit.v[i] - right.v[i] * .15f - forward.v[i] * (.15f * sign);
		}
		DrawLine( a, b, color, color, true );
	}
	glEnd();
}

void CItemCube::RenderRedirectionLine()
{
	const auto &size = g_TestChamber.m_ivChamberSize;
	VMatrix rotation;
	MatrixBuildRotationAboutAxis( rotation, Vector( 0, 0, 1 ), m_vFacingOffset.v[1] );
	Vector ray = rotation * Vector( -float( MAX( size.x(), size.y() ) ), 0, 0 );
	auto start = GetPos(), end = start;
	for ( int i = 0; i < 3; ++i )
	{
		float center = start.v[i] + ( i == 2 ? .1625f : .5f );
		start.v[i] = center + ray[i] * .0095f;
		end.v[i] = center + ray[i];
	}
	const QColor color{ 0x6e1818e1 };
	BeginLines( 1 );
	DrawLine( start, end, color, color, true );
	glEnd();
}
