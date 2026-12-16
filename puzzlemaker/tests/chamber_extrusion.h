#pragma once

// Chamber editing probe dependencies for moving the world and its anchors.
static CQP2EditorMainWindow window;
static int batches, shifts, pivots;
static bool inBatch;
static IntVector3D lastShift;
static QVector3D lastPivot;
static QVector<CEditorItemFactory::OccupiedVoxel> anchors;
static bool trackItem;

void CQP2EditorMainWindow::closeEvent( QEvent * ) { abort(); }
CQP2EditorMainWindow *GetMainWindow() { return &window; }
void CQP2EditorViewport::MoveMainCameraPivot( const QVector3D &delta )
{
	CHECK( this == &viewport );
	lastPivot = delta;
	++pivots;
}
void CEditorItemFactory::OnWorldMoved( const IntVector3D &delta )
{
	lastShift = delta;
	++shifts;
}
void CActionFactory::BeginBatch( ActionType_t type )
{
	CHECK( !inBatch && type == EXTRUSION_BATCH );
	inBatch = true;
	++batches;
}
void CActionFactory::EndBatch( bool clearRedo )
{
	CHECK( inBatch && clearRedo );
	inBatch = false;
}
int CEditorItemFactory::ItemCount() const { return trackItem ? 1 : 0; }
CEditorItemBase *CEditorItemFactory::GetItemAtIndex( int index ) const
{
	CHECK( trackItem && index == 0 );
	return &item;
}
const QVector<CEditorItemFactory::OccupiedVoxel> *CEditorItemBase::GetTransformedCollisionVoxels()
{
	return &anchors;
}
bool CEditorItemBase::IsBoundIntersectingWithAnchorPoint( const IntVector3D &low, const IntVector3D &high )
{
	for ( int i = 0; i < anchors.Count(); ++i )
		if ( anchors[i].m_bIsAnchor && anchors[i].m_ivPos >= low && anchors[i].m_ivPos <= high ) return true;
	return false;
}
void CEditorItemFactory::GetAnchoredItemsInBound( const IntVector3D &low, const IntVector3D &high,
	QVector<CEditorItemBase *> *out ) const
{
	if ( trackItem && item.IsBoundIntersectingWithAnchorPoint( low, high ) ) out->AddToTail( &item );
}

static void StartExtrusion( CVoxelTestChamber &c, const IntVector3D &pos, int side )
{
	ResetGrid( c );
	c.m_carat.SetStartCarat( { pos, side } );
	c.m_carat.SetCurrentCarat( { pos, side } );
	g_ItemManager.m_bItemsNeedUpdating = g_ItemManager.m_bWorldChanged = false;
	batches = shifts = pivots = 0;
}

static void PlanesAndLimits( CVoxelTestChamber &c, int side )
{
	StartExtrusion( c, center, side );
	const IntVector3D &normal = directions[side];
	const IntVector3D low( 1, 1, 1 ), high( 3, 3, 3 );
	IntVector3D frontLow, frontHigh, backLow, backHigh;
	c.GetVolumePlanes( low, high, normal, &frontLow, &frontHigh, &backLow, &backHigh );
	CHECK( frontLow - backLow == normal + normal && frontHigh - backHigh == normal + normal );
	CHECK( ( side < 3 ? frontHigh : backHigh ) == high && ( side < 3 ? backLow : frontLow ) == low );
	CHECK( IntVector3D::dotProduct( frontHigh - frontLow, normal ) == 0 );
	CHECK( c.GetCurrentMaxSizeOnAxis( normal ) == 5 && c.GetExtrudeOffset( center, normal ) == 2 );
	CHECK( !c.ExpandWorldSize( center, normal ) && !submitted );

	const IntVector3D edge = side < 3 ? origin : IntVector3D( 24, 24, 24 );
	c.SetChamberSize( IntVector3D( 25, 25, 25 ) );
	CHECK( !c.CanExpandWorld( edge, normal ) && !c.ExpandWorldSize( edge, normal ) );
	CHECK( c.CanExpandWorld( edge + normal, normal ) );
	c.m_carat.SetStartCarat( { edge, side } );
	c.m_carat.SetCurrentCarat( { edge, side } );
	CHECK( !c.ExtrudeVoid() && !batches && !submitted );
}

static void Resize( CVoxelTestChamber &c, int side )
{
	const IntVector3D &normal = directions[side];
	const IntVector3D edge = center - normal - normal;
	StartExtrusion( c, edge, side );
	const IntVector3D size = c.GetChamberSize(), axis = directions[side % 3];
	CHECK( c.ExpandWorldSize( edge, normal ) && c.GetChamberSize() == size + axis );
	CHECK( c.IsSolid( edge - normal + ( side < 3 ? axis : origin ) ) );
	CHECK( shifts == ( side < 3 ) && pivots == shifts );
	if ( shifts )
	{
		CHECK( lastShift == normal && c.IsAtCurrentCarat( edge + normal ) );
		CHECK( lastPivot.v[0] == normal.x() && lastPivot.v[1] == normal.y() && lastPivot.v[2] == normal.z() );
	}
	c.FixUpWorldSize();
	CHECK( c.GetChamberSize() == size && c.IsAtCurrentCarat( edge ) );
	CHECK( pivots == shifts && shifts == ( side < 3 ? 2 : 0 ) );
	if ( shifts ) CHECK( lastShift == -normal );
	Rewind();
	CHECK( c.GetChamberSize() == size && c.IsAtCurrentCarat( edge ) );
}

static void SurfaceAndVolume( CVoxelTestChamber &c, int side )
{
	StartExtrusion( c, center, side );
	const IntVector3D &normal = directions[side];
	c.SetSolid( center - normal, true );
	c.SetPortalable( center, Orientation_t( side ), true );
	CHECK( c.ExtrudeSolid() && c.IsSolid( center ) && c.IsAtCurrentCarat( center + normal ) );
	CHECK( c.IsPortalableSide( center + normal, Orientation_t( side ) ) );
	CHECK( batches == 1 && !inBatch && g_ItemManager.m_bItemsNeedUpdating && g_ItemManager.m_bWorldChanged );
	Rewind();
	CHECK( !c.IsSolid( center ) && c.IsAtCurrentCarat( center ) );
	CHECK( c.ExtrudeVoid() && !c.IsSolid( center - normal ) && c.IsAtCurrentCarat( center - normal ) );
	Rewind();
	CHECK( c.IsSolid( center - normal ) && c.IsAtCurrentCarat( center ) );

	StartExtrusion( c, center, side );
	c.SetSolid( center, true );
	c.m_carat.SetCurrentCarat( { center, ( side + 3 ) % 6 } );
	CHECK( c.ExtrudeVolume( normal ) && c.IsAtCurrentCarat( center + normal ) );
	CHECK( c.IsSolid( center + normal ) && !c.IsSolid( center ) && batches == 1 && !inBatch );
	Rewind();
	CHECK( c.IsSolid( center ) && !c.IsSolid( center + normal ) );
	c.SetSelectionAllVolume();
	CHECK( !c.ExtrudeSolid() && !c.ExtrudeVolume( normal ) && batches == 1 );
}

static void AnchorMovement( CVoxelTestChamber &c )
{
	StartExtrusion( c, center, 0 );
	CEditorItemFactory::ItemData data{};
	item.m_pItemData = &data;
	item.m_ivVoxelPos = center;
	item.m_ivUp = directions[0];
	trackItem = true;
	anchors[anchors.AddToTail()].m_ivPos = center;
	const IntVector3D &delta = directions[0];
	CHECK( c.CanExtrudeSolid() );
	c.SetSolid( center + delta, true );
	CHECK( !c.CanExtrudeSolid() && !c.ExtrudeSolid() && !batches );
	CHECK( c.CanMoveAnchoredItems( center, center, delta, delta ) );
	CHECK( !c.CanMoveAnchoredItems( center, center, directions[1], directions[1] ) );
	item.m_ivUp = directions[1];
	CHECK( !c.CanMoveAnchoredItems( center, center, directions[1], delta ) );
	c.SetSolid( center + delta, false );
	CHECK( c.CanMoveAnchoredItems( center, center, directions[1], delta ) );
	data.m_locked = true;
	c.MoveItems( center, center, delta, false, nullptr );
	CHECK( !submitted );
	c.MoveItems( origin, origin, delta, true, nullptr );
	CHECK( item.GetVoxelPos() == center + delta );
	Rewind();
	CHECK( item.GetVoxelPos() == center );
	data.m_locked = false;
	CHECK( c.ExtrudeSolid() && item.GetVoxelPos() == center + delta );
	Rewind();
	CHECK( item.GetVoxelPos() == center );
	anchors.RemoveAll();
	trackItem = false;
	item.m_pItemData = nullptr;
}

static void Extrusions( CVoxelTestChamber &c )
{
	window.m_pViewport = &viewport;
	for ( int i = 0; i < 6; ++i )
	{
		PlanesAndLimits( c, i );
		Resize( c, i );
		SurfaceAndVolume( c, i );
	}
	AnchorMovement( c );

	// Every face stays solid even after the last removable layer is gone.
	StartExtrusion( c, center, 0 );
	c.SetSelectionTo( origin, IntVector3D( 4, 4, 4 ), true, false, false );
	c.FixUpWorldSize();
	CHECK( c.GetChamberSize() == IntVector3D( 1, 1, 1 ) );
	CHECK( shifts == 12 && pivots == shifts && c.IsSolid( origin ) );
	Rewind();
	CHECK( c.GetChamberSize() == IntVector3D( 5, 5, 5 ) && !c.IsSolid( origin ) );
}
