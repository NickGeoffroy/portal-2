#pragma once
#include "../editoruimanager.h"
#include "../itembarrierhazard.h"

static int undoPoints, selections, removals, moves, menus, sounds, links;
static unsigned typeCount = 12;
static int lookup;
static bool findItem, blockSurface;
static QString shortcut;
static CEditorItemFactory::ItemData pieceData;
static CEditorItemConnection connection;
static CEditorItemBase *lastSender, *lastReceiver;
static IntVector3D createdAt;

class ProbePiece : public CEditorItemBase
{
public:
	void SetGroupValidPos( const IntVector3D &pos, const IntVector3D &up ) override
	{
		m_ivVoxelPos = pos;
		m_ivUp = up;
		++moves;
	}
	bool ItemSurfaceBetweenVoxels( const IntVector3D &from, const IntVector3D &to,
		float &distance, int mask ) const override
	{
		CHECK( distance == 0 && mask == 0x71 && to == from + directions[0] );
		return blockSurface && to.x() == 3;
	}
};
static ProbePiece other;

void CActionFactory::MarkUndoPointNow() { ++undoPoints; }
unsigned CEditorItemFactory::GetItemDataCount() const { return typeCount; }
unsigned CEditorItemFactory::GetItemDataIndexFromType( const QString &type ) const
{
	shortcut = type;
	return 5;
}
const CEditorItemFactory::ItemData &CEditorItemFactory::GetItemDataFromIndex( int index ) const
{
	lookup = index;
	return pieceData;
}
CEditorItemBase *CEditorItemFactory::CreateItem( const QString &type, const IntVector3D &pos, const IntVector3D &angles )
{
	CHECK( type == pieceData.m_strType && angles == origin );
	createdAt = pos;
	return &item;
}
void CEditorItemFactory::SetSelectedItem( CEditorItemBase *value )
{
	CHECK( value == &item && !deleted );
	++selections;
}
void CEditorItemBase::SetLocalPos( const QVector3D &pos ) { m_vecLocalPos = pos; }
void CEditorItemBase::SetConfigAction( int value ) { m_nConfig = value; }
CEditorItemBase *CEditorItemFactory::GetFirstItemAt( const IntVector3D &, const IntVector3D &up ) const
{
	if ( findItem ) CHECK( up == origin );
	return findItem ? &item : nullptr;
}
bool CEditorItemFactory::DeleteItemAt( const IntVector3D &pos )
{
	++removals;
	return pos == center;
}
CEditorItemBase *CEditorItemFactory::GetItemByID( unsigned id )
{
	CHECK( id == item.GetID() );
	return &item;
}
void CEditorItemFactory::GetItemsOfDataType( const QString &type, QVector<CEditorItemBase *> &out )
{
	if ( type == "ITEM_BARRIER" ) out.AddToTail( &item );
	else if ( type == "ITEM_LIGHT_BRIDGE" ) out.AddToTail( &other );
	else abort();
}
bool CItemBarrierHazard::IsPosOnExtents( const IntVector3D &, IntVector3D & ) { abort(); return false; }

CEditorUIManager::CEditorUIManager() = default;
CEditorUIManager::~CEditorUIManager() = default;
static CEditorUIManager ui;
CEditorUIManager *g_pUIManager = &ui;
bool CEditorItemBase::CanTakeInputs( bool ) { return this == &other; }
bool CEditorItemBase::CanGiveOutputs( bool ) { return this == &item; }
void CEditorItemFactory::EmitSound( EditorSoundEvent_t event )
{
	CHECK( event == SOUND_ADD_CONNECTION );
	++sounds;
}
void CEditorUIManager::ShowTBeamConnectionMenu( CEditorItemBase *sender, CEditorItemBase *receiver )
{
	CHECK( sender == &item && receiver == &other );
	++menus;
}
CEditorItemConnection *CEditorItemFactory::CreateConnection( CEditorItemBase *sender, CEditorItemBase *receiver,
	ConnectionType_t type, bool notify, bool update )
{
	CHECK( !notify && update );
	lastSender = sender;
	lastReceiver = receiver;
	connection.SetSender( sender );
	connection.SetReceiver( receiver );
	connection.SetType( type );
	connection.MarkAsDeleted( true );
	++links;
	return &connection;
}
bool CEditorItemFactory::MarkConnectionNotDeleted( CEditorItemConnection *link )
{
	CHECK( link == &connection );
	link->MarkAsDeleted( false );
	return true;
}
bool CEditorItemFactory::MarkConnectionDeleted( CEditorItemConnection *link )
{
	CHECK( link == &connection );
	link->MarkAsDeleted( true );
	return true;
}

static void Placement( CVoxelTestChamber &c )
{
	ResetGrid( c );
	c.m_carat.SetStartCarat( { origin, ORIENTATION_X_POS } );
	CHECK( c.AddPieceAtCarat( pieceData.m_strType ) == &item && createdAt == origin );
	Rewind();
	CHECK( deleted );
	const char *const types[] = { "ITEM_CUBE_WEIGHTED", "ITEM_BUTTON_PEDESTAL", "ITEM_CATAPULT",
		"ITEM_GOO", "ITEM_LASER_EMITTER_CENTER", "ITEM_FIZZLER", "ITEM_TBEAM", "ITEM_BARRIER", "ITEM_PANEL_STAIRS" };
	for ( int i = 1; i <= 9; ++i )
	{
		c.InsertPieceType( i );
		CHECK( shortcut == types[i - 1] && lookup == 5 && createdAt == origin );
		CHECK( undoPoints == i && selections == i && !deleted );
		Rewind();
	}
	c.InsertPieceType( 11 );
	CHECK( lookup == 11 );
	Rewind();
	for ( unsigned i = 0; i <= typeCount; ++i )
	{
		c.InsertPieceType( 0 );
		CHECK( lookup == int( i % typeCount ) );
		Rewind();
	}
	deleted = false;
	CHECK( !c.RemovePiece( center ) && !removals );
	findItem = true;
	CHECK( c.RemovePiece( center ) && !c.RemovePiece( origin ) && removals == 2 );
	findItem = false;
}

static void Movement( CVoxelTestChamber &c )
{
	ResetGrid( c );
	const QVector3D local = {{ 0.125f, -0.5f, 0.25f }};
	CHECK( !c.MovePiece( nullptr, center, local, directions[1] ) && !moves );
	for ( int i = 0; i < 2; ++i )
	{
		g_ItemManager.m_bItemsNeedUpdating = false;
		CHECK( !c.MovePiece( &other, center, local, directions[1] ) );
		CHECK( moves == 1 && g_ItemManager.m_bItemsNeedUpdating == ( i == 0 ) );
		CHECK( other.GetVoxelPos() == center && other.GetUp() == directions[1] );
		for ( int axis = 0; axis < 3; ++axis ) CHECK( other.GetLocalPos().v[axis] == local.v[axis] );
	}
	g_ItemManager.m_bItemsNeedUpdating = false;
	g_ItemManager.m_bDisableItemsNeedUpdating = true;
	CHECK( !c.MovePiece( &other, center, local, directions[2] ) );
	CHECK( !g_ItemManager.m_bItemsNeedUpdating && moves == 2 && other.GetUp() == directions[2] );
	g_ItemManager.m_bDisableItemsNeedUpdating = false;
	for ( int axis = 0; axis < 3; ++axis )
	for ( int sign = -1; sign <= 1; sign += 2 )
	{
		const int before = moves;
		QVector3D offset = {};
		other.SetLocalPos( offset );
		offset.v[axis] = sign * 0.01f;
		CHECK( !c.MovePiece( &other, center, offset, directions[2] ) && moves == before );
		offset.v[axis] = sign * 0.0101f;
		CHECK( !c.MovePiece( &other, center, offset, directions[2] ) && moves == before + 1 );
	}
	item.m_nConfig = 2;
	c.SetPieceConfigValue( nullptr, 3 );
	c.SetPieceConfigValue( &item, 2 );
	CHECK( submitted == 1 && !history.Count() );
	c.SetPieceConfigValue( &item, 7 );
	CHECK( item.m_nConfig == 7 );
	Rewind();
	CHECK( item.m_nConfig == 2 );
}

static void Connections( CVoxelTestChamber &c )
{
	ResetGrid( c );
	c.AddConnection( &item, &item, CONNECTION_STANDARD );
	CHECK( !links && !sounds && !menus );
	c.AddConnection( &other, &item, CONNECTION_STANDARD );
	CHECK( links == 1 && sounds == 1 && lastSender == &item && lastReceiver == &other );
	CHECK( !connection.IsMarkedAsDeleted() && connection.GetType() == CONNECTION_STANDARD );
	Rewind();
	CHECK( connection.IsMarkedAsDeleted() );
	CEditorItemFactory::ItemData beam;
	beam.m_strType = QString( "ITEM_TBEAM" );
	other.m_pItemData = &beam;
	c.AddConnection( &item, &other, CONNECTION_TBEAM_POLARITY );
	CHECK( links == 1 && sounds == 2 && menus == 1 && !submitted );
	other.m_pItemData = &pieceData;
}

static void PieceQueries( CVoxelTestChamber &c )
{
	ResetGrid( c );
	item.m_ivVoxelPos = center;
	item.m_ivUp = directions[0];
	IntVector3D hit;
	c.PieceAcrossFrom( &item, &hit, 0, false );
	CHECK( hit == IntVector3D( 4, 2, 2 ) );
	c.GetVoxel( 3, 2, 2 ).m_gooState = GOO_TOP;
	c.PieceAcrossFrom( &item, &hit, 0, true );
	CHECK( hit == center );
	c.PieceAcrossFrom( &item, &hit, 0, false );
	CHECK( hit == IntVector3D( 4, 2, 2 ) );
	blockSurface = true;
	c.PieceAcrossFrom( &item, &hit, 0x71, false );
	CHECK( hit == center );
	c.PieceAcrossFrom( &other, center, directions[0], &hit, 0x71, false );
	CHECK( hit == IntVector3D( 4, 2, 2 ) );
	blockSurface = false;

	c.chamberItems.AddToTail( &item );
	for ( int i = 0; i < 6; ++i )
	{
		const auto side = Orientation_t( i );
		const IntVector3D &normal = directions[i];
		item.m_ivUp = normal;
		CHECK( c.HasSmallGridItem( center - normal, side ) && !c.HasSmallGridItem( center, side ) );
		c.SetSolid( center + normal + normal, true );
		c.PieceAcrossFrom( &item, &hit, 0, false );
		CHECK( hit == center + normal );
	}
	c.chamberItems.RemoveAll();

	const IntVector3D border( -1, 0, 0 );
	auto &entries = c.m_extraVoxelData[c.GridOrigin - 1][c.GridOrigin][c.GridOrigin].entries;
	QVector<CollisionEntry_t> collisions;
	CEditorItemFactory::OccupiedVoxel voxel;
	CHECK( !c.ItemEmbedsAtVoxel( border, &item ) );
	entries = &collisions;
	collisions.AddToTail( { &item, &voxel } );
	CHECK( !c.ItemEmbedsAtVoxel( border, &item ) );
	voxel.m_bIsEmbedded = true;
	CHECK( c.ItemEmbedsAtVoxel( border, &item ) && !c.ItemEmbedsAtVoxel( border, &other ) );
	entries = nullptr;
}

static void DeletePieces( CVoxelTestChamber &c )
{
	ResetGrid( c );
	trackItem = removable = true;
	deleted = false;
	const int initial = disconnects;
	item.m_ivUp = directions[0];
	anchors[anchors.AddToTail()].m_ivPos = center;
	CHECK( c.SelectionItemCount() == 1 );
	anchors[0].m_ivPos = center + directions[0];
	CHECK( !c.SelectionItemCount() );
	c.SetSolid( center, true );
	c.DeleteSelection( true );
	CHECK( !deleted && c.IsSolid( center ) );
	c.m_carat.SetCurrentCarat( { center, ORIENTATION_X_NEG } );
	CHECK( !c.m_carat.IsSurfaceSelection() );
	g_ItemManager.m_bItemsNeedUpdating = false;
	c.DeleteSelection( true );
	CHECK( deleted && disconnects == initial + 1 && g_ItemManager.m_bItemsNeedUpdating );
	CHECK( c.IsSolid( center ) );
	Rewind();
	CHECK( !deleted );
	removable = false;
	c.DeleteSelection( false );
	CHECK( !deleted && !c.IsSolid( center ) && disconnects == initial + 1 );
	Rewind();
	CHECK( c.IsSolid( center ) );
	anchors.RemoveAll();
	trackItem = false;

	ResetGrid( c );
	c.SetSolid( center - directions[2], true );
	c.SetSolid( center - directions[2] + directions[0], true );
	c.OnDoubleClicked();
	CHECK( c.m_carat.GetMins() == center && c.m_carat.GetMaxs() == center + directions[0] );
	Rewind();
}

static void InvalidPieceInputs( CVoxelTestChamber &c )
{
	ResetGrid( c );
	const int previousUndo = undoPoints;
	typeCount = 0;
	c.InsertPieceType( 0 );
	CHECK( undoPoints == previousUndo && !submitted );
	typeCount = 12;
	const int previousSounds = sounds;
	c.AddConnection( nullptr, &item, CONNECTION_STANDARD );
	c.AddConnection( &item, nullptr, CONNECTION_STANDARD );
	CHECK( previousSounds == sounds && !submitted );
	IntVector3D hit = origin;
	c.PieceAcrossFrom( &item, center, origin, &hit, 0, false );
	CHECK( hit == center );
}

static void Pieces( CVoxelTestChamber &c )
{
	pieceData.m_strType = QString( "ITEM_CUBE_WEIGHTED" );
	item.m_pItemData = other.m_pItemData = &pieceData;
	Placement( c );
	Movement( c );
	Connections( c );
	PieceQueries( c );
	DeletePieces( c );
	InvalidPieceInputs( c );
	Rewind();
	item.m_pItemData = other.m_pItemData = nullptr;
}
