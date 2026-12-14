#include "itemVMFExport.h"
#include "editoractions.h"
#include "editoritemconnectionantline.h"
#include "utils.h"
#include "brushcreation.h"
#include "vbsp_test.h"
#include "tier1/KeyValues.h"
#include "Color.h"
#include "itembarrier.h"
#include "itembarrierhazard.h"
#include "itembeams.h"
#include "itembuttons.h"
#include "itemcatapulttarget.h"
#include "itemcube.h"
#include "itemcubedropper.h"
#include "itemexitdoor.h"
#include "itemgoo.h"
#include "itemlightbridge.h"
#include "itemlightstrip.h"
#include "itempaintdropper.h"
#include "itempanels.h"
#include "itempistonplatform.h"
#include "itemrailplatform.h"
#include "itemstairs.h"
#include "itemturret.h"

CQP2EditorMainWindow *GetMainWindow();

// The Win32 loader writes a single-inheritance member pointer into each ItemData.
using Factory = CEditorItemFactory;
static_assert( sizeof( Factory::CreateFunc ) == 4 && offsetof( Factory, m_nextItemID ) == 0x1c &&
	offsetof( Factory, m_items ) == 0x24 && offsetof( Factory, m_connections ) == 0x38 &&
	offsetof( Factory, m_deletedItems ) == 0x4c && offsetof( Factory, m_deletedConnections ) == 0x60 &&
	offsetof( Factory, m_itemData ) == 0x74 && offsetof( Factory, m_renderables ) == 0x88 &&
	offsetof( Factory, m_sounds ) == 0x9c && offsetof( Factory, m_errorQueued ) == 0x1fc &&
	offsetof( Factory, m_properties ) == 0x200 && offsetof( Factory, m_connectionNames ) == 0xdb0 &&
	offsetof( Factory, m_bItemsNeedUpdating ) == 0xe40, "Win32 factory layout" );
static_assert( offsetof( CEditorItemBase, m_bConnectionPointsNeedTransform ) == 0x1d0, "Win32 connection state" );

// The editor's file reader uses the game filesystem and the Win32 KeyValues layout.
class CKeyValues : public KeyValues
{
public:
	explicit CKeyValues( const char *name ) : KeyValues( name ) {}
	bool LoadFromFile( const char *path );
};
extern QString datapath;

// Optional check for a VMF instance in the local SDK content tree.
extern QString basepath;
void VerifyInstanceData( const Factory::ItemData::InstanceData_t &instance, const QString &type )
{
	if ( !instance.m_strName.Length() ) return;
	QString path( basepath );
	path += "sdk_content/maps/";
	path += instance.m_strName;
	auto *root = new CKeyValues( "InstanceData" );
	if ( root->LoadFromFile( path.Get() ) )
	{
		auto check = [&]( const char *label, int expected, int actual )
		{
			if ( expected != actual )
				Warning( "%s count mismatch for %s with %d from editoritems.txt and %d from %s\n",
					label, type.Get(), expected, actual, instance.m_strName.Get() );
		};
		const auto &limits = instance.m_exportLimit;
		check( "Entity", limits.m_nEntityCount, GetKeyNameCountFromKeyValues( root, QString( "entity" ), true ) );
		check( "Brush", limits.m_nBrushCount, GetKeyNameCountFromKeyValues( root, QString( "solid" ), true ) );
		check( "Brush side", limits.m_nBrushSideCount, GetBrushSideCountFromInstance( root ) );
	}
	root->deleteThis();
}

static_assert( sizeof( Factory::Model ) == 44 && offsetof( Factory::Model, m_modelHandle ) == 32 &&
	offsetof( Factory::ItemData::SubType, sequences ) == 64 &&
	offsetof( Factory::ItemData, m_connectionPriorities ) == 0x1b8, "Win32 item assets" );

void Factory::SetRenderInfoForItemData( unsigned index, int subtype, int model, ModelHandle_t handle )
{
	if ( index >= GetItemDataCount() || !m_itemData[index].subtypes.IsValidIndex( subtype ) ) return;
	auto &models = m_itemData[index].subtypes[subtype].models;
	if ( models.IsValidIndex( model ) ) models[model].m_modelHandle = handle;
}

ModelHandle_t Factory::GetModelHandleFromIndex( int index, int subtype )
{
	if ( !m_itemData.IsValidIndex( index ) || !m_itemData[index].subtypes.IsValidIndex( subtype ) ) return {};
	const auto &models = m_itemData[index].subtypes[subtype].models;
	return models.Count() ? models[0].m_modelHandle : ModelHandle_t{};
}

void Factory::LoadRenderableModels()
{
	for ( int i = 0; i < m_renderables.Count(); ++i )
	{
		auto &model = m_renderables[i].m_model;
		model.m_modelHandle.nRenderModel = GetViewport()->LoadOpenGLModel( model.m_strModelName );
	}
}

Factory::RenderableData_t *Factory::GetRenderableData( QString type )
{
	for ( int i = 0; i < m_renderables.Count(); ++i )
		if ( type == m_renderables[i].m_strType ) return &m_renderables[i];
	return nullptr;
}

CBaseRenderable *Factory::CreateRenderable( const QString &type )
{
	return new CBaseRenderable( GetRenderableData( type ) );
}

void Factory::AddConnectionPoint( const QVector3D &pos, const IntVector3D &dir, const QVector3D &signage,
	int priority, int group, ItemData &item )
{
	if ( priority < 0 || priority == INT_MAX ) return;
	item.m_connectionPriorities.EnsureCount( priority + 1 );
	auto &points = item.m_connectionPriorities[priority];
	points.AddToTail( ItemConnectionPoint_t{ pos, dir, signage, group } );
}

namespace
{
	void ReadSequences( KeyValues *keys, int (&sequences)[ANIM_COUNT], int fallback )
	{
		static const char *const names[] = {
			"ANIM_IDLE", "ANIM_EDITING_ACTIVATE", "ANIM_EDITING_DEACTIVATE", "ANIM_ICON_SHOW",
			"ANIM_ICON_IDLE", "ANIM_ICON_HIDE", "ANIM_ICON_HEART_BREAK", "ANIM_ICON_HEART_SUCCESS",
			"ANIM_ICON_HEART_HAPPY_IDLE", "ANIM_FALLING_IDLE", "ANIM_FALLING_EDITING_ACTIVATE",
			"ANIM_FALLING_EDITING_DEACTIVATE", "ANIM_FALLING_TO_GROUND", "ANIM_GROUND_TO_FALLING",
			"ANIM_FALLING_TO_GROUND_EDITING", "ANIM_GROUND_TO_FALLING_EDITING", "ANIM_DISAPPEAR", "ANIM_REAPPEAR"
		};
		static_assert( ARRAYSIZE( names ) == ANIM_COUNT, "Animation key count" );
		for ( int i = 0; i < ANIM_COUNT; ++i ) sequences[i] = keys->GetInt( names[i], fallback );
	}

	void ReadSubtype( KeyValues *keys, Factory::ItemData::SubType &sub )
	{
		sub.name = QString( keys->GetString( "Name" ) );
		for ( auto *key = keys->GetFirstSubKey(); key; key = key->GetNextKey() )
		{
			const QString name( key->GetName() );
			if ( name == "Model" )
			{
				auto &m = sub.models[sub.models.AddToTail()];
				m.m_strModelName = QString( key->GetString( "ModelName", "error.mdl" ) );
				m.m_strTextureName = QString( key->GetString( "TextureName", "error.png" ) );
				m.m_modelHandle = {};
			}
			else if ( name == "Animations" ) ReadSequences( key, sub.sequences, ANIM_COUNT );
			else if ( name == "Palette" )
			{
				sub.paletteName = QString( key->GetString( "Tooltip" ) );
				sub.paletteIcon = QString( key->GetString( "Image" ) );
				sub.palettePos = QStringToIntVector3D( QString( key->GetString( "Position" ) ) );
			}
			else if ( name == "Sounds" )
			{
				// The shipped editor spells the selection key SELETED.
				static const char *const events[] = { "SOUND_CREATED", "SOUND_EDITING_ACTIVATE",
					"SOUND_EDITING_DEACTIVATE", "SOUND_DELETED", "SOUND_SELETED", "SOUND_DESELECTED" };
				for ( int i = 0; i < 6; ++i ) sub.sounds[i] = QString( key->GetString( events[i] ) );
			}
		}
	}

	unsigned ReadFlags( const char *text, int (*decode)( const QString & ), unsigned fallback )
	{
		if ( !*text ) return fallback;
		CSplitString words( text, " " );
		unsigned flags = 0;
		for ( int i = 0; i < words.Count(); ++i ) flags |= decode( QString( words[i] ) );
		return flags;
	}

	IntVector3D ReadIntVector( KeyValues *key, const char *name )
	{
		return QStringToIntVector3D( QString( key->GetString( name ) ) );
	}

	void ReadOccupiedVoxel( KeyValues *key, Factory::OccupiedVoxel &voxel )
	{
		voxel.m_ivPos = ReadIntVector( key, "Pos" );
		voxel.m_fCollisionTypeFlags = ReadFlags( key->GetString( "CollideType" ), GetVoxelCollisionFlagFromString, ~0u );
		voxel.m_fCollisionFlags = ReadFlags( key->GetString( "CollideAgainst" ), GetVoxelCollisionFlagFromString, ~0u );
		voxel.m_bIsAnchor = key->GetInt( "Anchor", 1 ) != 0;
		for ( auto *face = key->FindKey( "Surface" ); face; face = face->GetNextKey() )
		{
			const bool pos = face->FindKey( "Pos" ) != nullptr, normal = face->FindKey( "Normal" ) != nullptr;
			if ( pos && normal )
			{
				voxel.m_bOccupiesEntireVoxel = false;
				voxel.m_occupiedSurfaces.AddToTail( Factory::OccupiedSubSurface{
					ReadIntVector( face, "Normal" ), ReadIntVector( face, "Pos" ) } );
			}
			else if ( normal ) voxel.MarkEntireSurface( ReadIntVector( face, "Normal" ) );
			else if ( pos ) voxel.MarkEntirePosition( ReadIntVector( face, "Pos" ) );
		}
	}

	void ReadEmbeddedVoxels( KeyValues *key, Factory::ItemData &item )
	{
		const QString name( key->GetName() );
		if ( name != "Volume" && name != "Voxel" ) return;
		const auto first = ReadIntVector( key, name == "Volume" ? "Pos1" : "Pos" );
		const auto last = name == "Volume" ? ReadIntVector( key, "Pos2" ) : first;
		const auto lo = GetMins( first, last ), hi = GetMaxs( first, last );
		for ( int x = lo.x(); x <= hi.x(); ++x )
		for ( int y = lo.y(); y <= hi.y(); ++y )
		for ( int z = lo.z(); z <= hi.z(); ++z )
		{
			auto &v = item.m_occupiedVoxels[item.m_occupiedVoxels.AddToTail()];
			v.m_ivPos.Init( x, y, z - 1 );
			v.m_bIsAnchor = false;
			v.m_bIsEmbedded = true;
			v.m_fCollisionFlags = v.m_fCollisionTypeFlags = 0;
		}
	}
}

void Factory::LoadItemData()
{
	QString path( datapath );
	path += "editoritems.txt";
	auto *root = new CKeyValues( "ItemData" );
	if ( !root->LoadFromFile( path.Get() ) )
	{
		root->deleteThis();
		return;
	}
	for ( auto *entry = root->GetFirstSubKey(); entry; entry = entry->GetNextKey() )
	{
		const QString name( entry->GetName() );
		if ( name == "Renderables" )
		{
			for ( auto *key = entry->GetFirstSubKey(); key; key = key->GetNextKey() )
			{
				if ( QString( key->GetName() ) != "Item" ) continue;
				auto &r = m_renderables[m_renderables.AddToTail()];
				r.m_strType = QString( key->GetString( "Type" ) );
				r.m_model.m_strModelName = QString( key->GetString( "Model" ) );
				r.m_model.m_modelHandle = {};
				memset( r.m_animToSequences, 0, sizeof( r.m_animToSequences ) );
				if ( auto *anim = key->FindKey( "Animations" ) ) ReadSequences( anim, r.m_animToSequences, 0 );
			}
			continue;
		}
		const QString type( entry->GetString( "Type" ) );
		if ( name != "Item" || !type.Length() ) continue;
		const int index = m_itemData.AddToTail();
		ItemData &item = m_itemData[index];
		item.m_nItemIndex = index;
		item.m_strType = type;
		QString creator( entry->GetString( "ItemClass", "ItemBase" ) );
		if ( creator.Length() )
		{
			item.m_strItemClass = creator;
			creator.ToLower();
			const auto id = m_creators.Find( creator );
			if ( id != m_creators.InvalidIndex() ) item.m_pItemCreateFunc = m_creators[id];
		}

		if ( auto *editor = entry->FindKey( "Editor" ) )
		{
			for ( auto *key = editor->GetFirstSubKey(); key; key = key->GetNextKey() )
				if ( QString( key->GetName() ) == "SubType" )
					ReadSubtype( key, item.subtypes[item.subtypes.AddToTail()] );
			if ( item.subtypes.Count() > 1 )
				item.m_subTypeProperty = GetPropertyTypeFromName( QString( editor->GetString( "SubTypeProperty" ) ) );
			item.m_canDelete = editor->GetInt( "Deletable", 1 );
			item.m_canCopy = editor->GetInt( "Copyable", 1 );
			item.m_locked = editor->GetInt( "PseudoHandle" );
			item.m_handleType = GetHandleTypeFromString( QString( editor->GetString( "MovementHandle", "HANDLE_NONE" ) ) );
			item.m_desiredOrientation = GetDesiredFacingFromString( QString( editor->GetString( "DesiredFacing", "DESIRES_ANYTHING" ) ) );
			item.m_color = editor->GetColor( "RenderColor", Color( 240, 240, 240, 255 ) ).GetRawColor();
			item.m_bCanAnchorOnBarriers = editor->GetInt( "CanAnchorOnBarriers" );
			item.m_occupiesVoxel = editor->GetInt( "OccupiesVoxel", 1 );
			item.m_canAnchorOnGoo = editor->GetInt( "CanAnchorOnGoo" );
			item.m_invalidSurfaces = ReadFlags( editor->GetString( "InvalidSurface" ), GetInvalidSurfacesFromString, 0 );
		}

		if ( auto *properties = entry->FindKey( "Properties" ) )
		{
			for ( auto *key = properties->GetFirstSubKey(); key; key = key->GetNextKey() )
			{
				const auto prop = GetPropertyTypeFromName( QString( key->GetName() ) );
				if ( prop == INVALID_ITEM_PROPERTY ) continue;
				const char *fallback = m_properties[prop].m_strDefaultValue.Get();
				item.m_defaultProperties.InsertOrReplace( prop, QString( key->GetString( "DefaultValue", fallback ) ) );
				item.m_iPropertyIndex[prop] = key->GetInt( "Index" );
			}
		}

		auto *exporting = entry->FindKey( "Exporting" );
		if ( !exporting ) continue;
		if ( auto *instances = exporting->FindKey( "Instances" ) )
		{
			for ( auto *key = instances->GetFirstSubKey(); key; key = key->GetNextKey() )
			{
				auto &inst = item.m_instances[item.m_instances.AddToTail()];
				inst.m_strName = QString( key->GetString( "Name" ) );
				inst.m_exportLimit = { key->GetInt( "EntityCount" ), key->GetInt( "BrushCount" ), key->GetInt( "BrushSideCount" ), 0 };
			}
		}
		item.m_strTargetName = QString( exporting->GetString( "TargetName" ) );
		item.m_ivExportOffset = ReadIntVector( exporting, "Offset" );
		for ( auto *key = exporting->GetFirstSubKey(); key; key = key->GetNextKey() )
		{
			const QString section( key->GetName() );
			if ( section == "Overlay" )
			{
				auto &overlay = item.m_overlays[item.m_overlays.AddToTail()];
				overlay.m_strMaterial = QString( key->GetString( "Material" ) );
				overlay.m_strTargetName = QString( key->GetString( "TargetName" ) );
				overlay.m_ivCenter = ReadIntVector( key, "Center" );
				overlay.m_ivDimensions = ReadIntVector( key, "Dimensions" );
				overlay.m_nRotation = key->GetInt( "Rotation" );
				continue;
			}
			for ( auto *child = key->GetFirstSubKey(); child; child = child->GetNextKey() )
			{
				const QString kind( child->GetName() );
				if ( section == "OccupiedVoxels" && kind == "Voxel" )
					ReadOccupiedVoxel( child, item.m_occupiedVoxels[item.m_occupiedVoxels.AddToTail()] );
				else if ( section == "EmbeddedVoxels" ) ReadEmbeddedVoxels( child, item );
				else if ( section == "EmbedFace" && kind == "Solid" )
				{
					auto &solid = item.m_embedSolids[item.m_embedSolids.AddToTail()];
					solid.m_ivCenter = ReadIntVector( child, "Center" );
					solid.m_ivDimensions = ReadIntVector( child, "Dimensions" );
					solid.m_grid = GetGridTypeFromString( QString( child->GetString( "Grid" ) ) );
				}
				else if ( section == "Inputs" || section == "Outputs" )
				{
					const auto connection = GetConnectionTypeFromName( kind );
					if ( connection == INVALID_CONNECTION_TYPE ) continue;
					auto &io = ( section == "Inputs" ? item.m_inputStrings : item.m_outputStrings )[connection];
					io.m_strActivate = QString( child->GetString( "Activate" ) );
					io.m_strDeactivate = QString( child->GetString( "Deactivate" ) );
				}
				else if ( section == "ConnectionPoints" && kind == "Point" )
				{
					AddConnectionPoint( QStringToQVector3D( QString( child->GetString( "Pos" ) ) ),
						ReadIntVector( child, "Dir" ), QStringToQVector3D( QString( child->GetString( "SignageOffset" ) ) ),
						child->GetInt( "Priority" ), child->GetInt( "GroupID" ), item );
				}
			}
		}
	}
	root->deleteThis();
}

void CEditorItemFactory::Init()
{
	ClearData();
	SetUpItemCreationFunctions();
	SetUpItemPropertyData();
	SetUpConnectionNames();
	LoadItemData();
}

CEditorItemBase *CEditorItemFactory::CreateBaseItem() { return new CEditorItemBase; }
CEditorItemBase *CEditorItemFactory::CreateAngledPanel() { return new CItemAngledPanel; }
CEditorItemBase *CEditorItemFactory::CreateCatapult() { return new CItemCatapult; }
CEditorItemBase *CEditorItemFactory::CreateCatapultTarget() { return new CItemCatapultTarget; }
CEditorItemBase *CEditorItemFactory::CreateCube() { return new CItemCube; }
CEditorItemBase *CEditorItemFactory::CreateCubeDropper() { return new CItemCubeDropper; }
CEditorItemBase *CEditorItemFactory::CreateExitDoor() { return new CItemExitDoor; }
CEditorItemBase *CEditorItemFactory::CreateEntranceDoor() { return new CItemEntranceDoor; }
CEditorItemBase *CEditorItemFactory::CreateBarrierHazard() { return new CItemBarrierHazard; }
CEditorItemBase *CEditorItemFactory::CreateGoo() { return new CItemGoo; }
CEditorItemBase *CEditorItemFactory::CreateLaserEmitter() { return new CItemLaserEmitter; }
CEditorItemBase *CEditorItemFactory::CreateLightBridge() { return new CItemLightBridge; }
CEditorItemBase *CEditorItemFactory::CreateLightStrip() { return new CItemLightStrip; }
CEditorItemBase *CEditorItemFactory::CreatePaintSplat() { return new CItemPaintSplat; }
CEditorItemBase *CEditorItemFactory::CreatePaintDropper() { return new CItemPaintDropper; }
CEditorItemBase *CEditorItemFactory::CreatePedestalButton() { return new CItemPedestalButton; }
CEditorItemBase *CEditorItemFactory::CreateStairs() { return new CItemStairs; }
CEditorItemBase *CEditorItemFactory::CreateTBeam() { return new CItemTBeam; }
CEditorItemBase *CEditorItemFactory::CreateBarrier() { return new CItemBarrierAnchor; }
CEditorItemBase *CEditorItemFactory::CreateBarrierExtent() { return new CItemBarrierExtent; }
CEditorItemBase *CEditorItemFactory::CreateBarrierHazardExtent() { return new CItemBarrierHazardExtent; }
CEditorItemBase *CEditorItemFactory::CreatePistonPlatform() { return new CItemPistonPlatform; }
CEditorItemBase *CEditorItemFactory::CreatePistonPlatformExtent() { return new CItemPistonPlatformExtent; }
CEditorItemBase *CEditorItemFactory::CreateRailPlatform() { return new CItemRailPlatform; }
CEditorItemBase *CEditorItemFactory::CreateRailPlatformExtent() { return new CItemRailPlatformExtent; }
CEditorItemBase *CEditorItemFactory::CreatePanelFlip() { return new CItemPanelFlip; }
CEditorItemBase *CEditorItemFactory::CreateButtonFloor() { return new CItemButtonFloor; }
CEditorItemBase *CEditorItemFactory::CreateTurret() { return new CItemTurret; }
CEditorItemBase *CEditorItemFactory::CreateCoopExitDoor() { return new CItemCoopExitDoor; }
CEditorItemBase *CEditorItemFactory::CreateCoopEntranceDoor() { return new CItemCoopEntranceDoor; }

void CEditorItemFactory::SetUpItemCreationFunctions()
{
	m_creators.InsertOrReplace( QString( "itembase" ), &CEditorItemFactory::CreateBaseItem );
	m_creators.InsertOrReplace( QString( "itemangledpanel" ), &CEditorItemFactory::CreateAngledPanel );
	m_creators.InsertOrReplace( QString( "itemcatapult" ), &CEditorItemFactory::CreateCatapult );
	m_creators.InsertOrReplace( QString( "itemcatapulttarget" ), &CEditorItemFactory::CreateCatapultTarget );
	m_creators.InsertOrReplace( QString( "itemcube" ), &CEditorItemFactory::CreateCube );
	m_creators.InsertOrReplace( QString( "itemcubedropper" ), &CEditorItemFactory::CreateCubeDropper );
	m_creators.InsertOrReplace( QString( "itemexitdoor" ), &CEditorItemFactory::CreateExitDoor );
	m_creators.InsertOrReplace( QString( "itementrancedoor" ), &CEditorItemFactory::CreateEntranceDoor );
	m_creators.InsertOrReplace( QString( "itembarrierhazard" ), &CEditorItemFactory::CreateBarrierHazard );
	m_creators.InsertOrReplace( QString( "itemgoo" ), &CEditorItemFactory::CreateGoo );
	m_creators.InsertOrReplace( QString( "itemlaseremitter" ), &CEditorItemFactory::CreateLaserEmitter );
	m_creators.InsertOrReplace( QString( "itemlightbridge" ), &CEditorItemFactory::CreateLightBridge );
	m_creators.InsertOrReplace( QString( "itemlightstrip" ), &CEditorItemFactory::CreateLightStrip );
	m_creators.InsertOrReplace( QString( "itempaintsplat" ), &CEditorItemFactory::CreatePaintSplat );
	m_creators.InsertOrReplace( QString( "itempaintdropper" ), &CEditorItemFactory::CreatePaintDropper );
	m_creators.InsertOrReplace( QString( "itempedestalbutton" ), &CEditorItemFactory::CreatePedestalButton );
	m_creators.InsertOrReplace( QString( "itemstairs" ), &CEditorItemFactory::CreateStairs );
	m_creators.InsertOrReplace( QString( "itemtbeam" ), &CEditorItemFactory::CreateTBeam );
	m_creators.InsertOrReplace( QString( "itembarrier" ), &CEditorItemFactory::CreateBarrier );
	m_creators.InsertOrReplace( QString( "itembarrierextent" ), &CEditorItemFactory::CreateBarrierExtent );
	m_creators.InsertOrReplace( QString( "itembarrierhazardextent" ), &CEditorItemFactory::CreateBarrierHazardExtent );
	m_creators.InsertOrReplace( QString( "itempistonplatform" ), &CEditorItemFactory::CreatePistonPlatform );
	m_creators.InsertOrReplace( QString( "itempistonplatformextent" ), &CEditorItemFactory::CreatePistonPlatformExtent );
	m_creators.InsertOrReplace( QString( "itemrailplatform" ), &CEditorItemFactory::CreateRailPlatform );
	m_creators.InsertOrReplace( QString( "itemrailplatformextent" ), &CEditorItemFactory::CreateRailPlatformExtent );
	m_creators.InsertOrReplace( QString( "itempanelflip" ), &CEditorItemFactory::CreatePanelFlip );
	m_creators.InsertOrReplace( QString( "itembuttonfloor" ), &CEditorItemFactory::CreateButtonFloor );
	m_creators.InsertOrReplace( QString( "itemturret" ), &CEditorItemFactory::CreateTurret );
	m_creators.InsertOrReplace( QString( "itemcoopexitdoor" ), &CEditorItemFactory::CreateCoopExitDoor );
	m_creators.InsertOrReplace( QString( "itemcoopentrancedoor" ), &CEditorItemFactory::CreateCoopEntranceDoor );
}

void CEditorItemFactory::SetUpItemPropertyData()
{
	// Indexed by ItemPropertyType_t. Save keys and editoritems.txt names differ.
	static const struct Property
	{
		const char *save, *exportName, *data, *initial;
		unsigned flags;
	} properties[] = {
		{ "ITEM_PROPERTY_CONNECTION_COUNT", "connectioncount", "ConnectionCount", "0", 1 },
		{ "ITEM_PROPERTY_CONNECTION_COUNT_POLARITY", "connectioncount_polarity", "ConnectionCountPolarity", "0", 0 },
		{ "ITEM_PROPERTY_BUTTON_TYPE", "", "ButtonType", "0", 0 },
		{ "ITEM_PROPERTY_ANGLED_PANEL_TYPE", "", "AngledPanelType", "2", 0 },
		{ "ITEM_PROPERTY_PAINT_TYPE", "", "PaintType", "3", 0 },
		{ "ITEM_PROPERTY_BARRIER_HAZARD_TYPE", "", "HazardType", "0", 0 },
		{ "ITEM_PROPERTY_CUBE_TYPE", "cube_type", "CubeType", "0", 0 },
		{ "ITEM_PROPERTY_DROPPER_ENABLED", "", "DropperEnabled", "1", ~0u },
		{ "ITEM_PROPERTY_ALLOW_STREAK_PAINT", "", "AllowStreak", "1", 0 },
		{ "ITEM_PROPERTY_DROPPER_FALL_STRAIGHT_DOWN", "item_fall_straight_down", "ItemFallStraightDown", "1", 0 },
		{ "ITEM_PROPERTY_PAINT_FLOW_TYPE", "", "PaintFlowType", "1", 0 },
		{ "ITEM_PROPERTY_START_ENABLED", "start_enabled", "StartEnabled", "0", 1 },
		{ "ITEM_PROPERTY_START_DEPLOYED", "start_deployed", "StartDeployed", "1", 1 },
		{ "ITEM_PROPERTY_START_OPEN", "start_open", "StartOpen", "1", 1 },
		{ "ITEM_PROPERTY_START_REVERSED", "start_reversed", "StartReversed", "0", 0 },
		{ "ITEM_PROPERTY_AUTO_DROP_CUBE", "disable_autodrop", "AutoDrop", "0", 0 },
		{ "ITEM_PROPERTY_AUTO_RESPAWN_CUBE", "disable_autorespawn", "AutoRespawn", "0", 0 },
		{ "ITEM_PROPERTY_TIMER_DELAY", "timer_delay", "TimerDelay", "3", 0 },
		{ "ITEM_PROPERTY_TIMER_SOUND", "timer_sound", "TimerSound", "0", 0 },
		{ "ITEM_PROPERTY_CATAPULT_SPEED", "catapult_speed", "CatapultSpeed", "500", 0 },
		{ "ITEM_PROPERTY_TARGET_NAME", "target_name", "TargetName", "0", 0 },
		{ "ITEM_PROPERTY_PORTALABLE", "", "Portalable", "0", 0 },
		{ "ITEM_PROPERTY_INDICATOR_NAME", "indicator_name", "IndicatorName", "", 0 },
		{ "ITEM_PROPERTY_ANGLED_PANEL_ANIMATION", "animation", "AngledPanelAnimation", "ramp_45_deg_open", 0 },
		{ "ITEM_PROPERTY_PISTON_LIFT_BOTTOM_LEVEL", "bottom_level", "BottomLevel", "0", 0 },
		{ "ITEM_PROPERTY_PISTON_LIFT_TOP_LEVEL", "top_level", "TopLevel", "1", 0 },
		{ "ITEM_PROPERTY_PISTON_LIFT_START_UP", "start_up", "StartUp", "1", 0 },
		{ "ITEM_PROPERTY_VERTICAL_ALIGNMENT", "", "VerticalAlignment", "0", 0 },
		{ "ITEM_PROPERTY_RAIL_OSCILLATE", "", "Oscillate", "1", 0 },
		{ "ITEM_PROPERTY_RAIL_STARTING_POSITION", "starting_position", "StartingPosition", "0", 0 },
		{ "ITEM_PROPERTY_RAIL_TRAVEL_DISTANCE", "travel_distance", "TravelDistance", "0", 0 },
		{ "ITEM_PROPERTY_RAIL_SPEED", "speed", "Speed", "100", 0 },
		{ "ITEM_PROPERTY_RAIL_TRAVEL_DIRECTION", "travel_direction", "TravelDirection", "1", 0 },
		{ "ITEM_PROPERTY_RAIL_START_ACTIVE", "start_active", "StartActive", "0", 0 },
		{ "ITEM_PROPERTY_PAINT_EXPORT_TYPE", "paint_type", "PaintExportType", "4", 0 },
		{ "ITEM_PROPERTY_IS_PANEL_TIMER", "is_timer", "IsTimer", "0", 0 },
		{ "ITEM_PROPERTY_BARRIER_TYPE", "", "BarrierType", "0", 3 },
		{ "ITEM_PROPERTY_HELPER_RADIUS", "helper_radius", "HelperRadius", "64", 0 },
		{ "ITEM_PROPERTY_USE_HELPER_ANGLES", "use_helper_angles", "UseHelperAngles", "0", 0 },
		{ "ITEM_PROPERTY_FORCE_PLACEMENT", "force_placement", "ForcePlacement", "0", 0 },
		{ "ITEM_PROPERTY_PISTON_ALLOW_AUTO_TRIGGER", "allow_auto_trigger", "AutoTrigger", "1", 0 },
		{ "ITEM_PROPERTY_DOOR_INSTANCE_ID", "door_instance_id", "DoorInstanceID", "-1", 0 },
		{ "ITEM_PROPERTY_DOOR_IS_COOP", "", "CoopDoor", "0", 0 },
		{ "ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED", "start_locked", "StartLocked", "0", 0 },
	};
	static_assert( ARRAYSIZE( properties ) == ITEM_PROPERTY_COUNT, "Missing item property" );
	for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
	{
		ItemPropertyData &out = m_properties[i];
		const Property &p = properties[i];
		out.m_strSaveFileName = QString( p.save );
		out.m_strExportName = QString( p.exportName );
		out.m_strDataFileName = QString( p.data );
		out.m_strDefaultValue = QString( p.initial );
		out.m_fUpdateFlags = p.flags;
	}
}

void CEditorItemFactory::SetUpConnectionNames()
{
	m_connectionNames[CONNECTION_STANDARD] = QString( "CONNECTION_STANDARD" );
	m_connectionNames[CONNECTION_CATAPULT_TARGET] = QString( "CONNECTION_CATAPULT_TARGET" );
	m_connectionNames[CONNECTION_BOX_DROPPER] = QString( "CONNECTION_BOX_DROPPER" );
	m_connectionNames[CONNECTION_PAINT_DROPPER] = QString( "CONNECTION_PAINT_DROPPER" );
	m_connectionNames[CONNECTION_HAZARD] = QString( "CONNECTION_HAZARD" );
	m_connectionNames[CONNECTION_HAZARD_MODEL] = QString( "CONNECTION_HAZARD_MODEL" );
	m_connectionNames[CONNECTION_HAZARD_BRUSH] = QString( "CONNECTION_HAZARD_BRUSH" );
	m_connectionNames[CONNECTION_BARRIER_ANCHOR_TO_EXTENT] = QString( "CONNECTION_BARRIER_ANCHOR_TO_EXTENT" );
	m_connectionNames[CONNECTION_TBEAM_POLARITY] = QString( "CONNECTION_TBEAM_POLARITY" );
}

void CEditorItemFactory::PrecacheSounds()
{
	static const char *const sounds[] = {
		"P2Editor.OnEditorStartup",
		"P2Editor.ConnectItems",
		"P2Editor.DisconnectItems",
		"P2Editor.ExtrudeGeo",
		"P2Editor.CarveGeo",
		"P2Editor.Error",
		"P2Editor.MenuFocus",
		"P2Editor.MenuSelect",
		"P2Editor.MenuIncrement",
		"P2Editor.MenuDecrement",
		"P2Editor.RaisePanel",
		"P2Editor.LowerPanel",
		"P2Editor.Config4WayChanged",
		"P2Editor.Config5WayChanged",
		"P2Editor.Config8WayChanged",
		"P2Editor.Config36WayChanged",
		"P2Editor.ConfigPseudoHandleChanged",
		"P2Editor.correction",
		"P2Editor.tilepick",
		"P2Editor.TileDoubleClick",
		"P2Editor.DropperEnabled",
		"P2Editor.DropperDisabled",
	};
	static_assert( ARRAYSIZE( sounds ) == EDITOR_SOUND_COUNT, "Missing editor sound" );
	for ( int i = 0; i < EDITOR_SOUND_COUNT; ++i ) m_sounds[i] = QString( sounds[i] );
	g_PuzzleMaker.PrecacheSounds();
}

void CEditorItemFactory::EmitSound( const QString &name )
{
	CQP2EditorMainWindow *window = GetMainWindow();
	if ( window && window->CanPlaySounds() ) g_PuzzleMaker.PlaySound( name.Get() );
}

void CEditorItemFactory::EmitSound( EditorSoundEvent_t event )
{
	if ( unsigned( event ) < EDITOR_SOUND_COUNT && m_sounds[event].Length() ) EmitSound( m_sounds[event] );
}

void CEditorItemFactory::QueueErrorSound() { m_errorQueued = true; }
void CEditorItemFactory::QueueErrorCorrectedSound() { m_correctionQueued = true; }

const Factory::ItemPropertyData &CEditorItemFactory::GetItemPropertyData( ItemPropertyType_t type ) const
{
	return m_properties[type];
}

ItemPropertyType_t CEditorItemFactory::GetPropertyTypeFromName( const QString &name )
{
	for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
		if ( name == m_properties[i].m_strDataFileName ) return ItemPropertyType_t( i );
	Msg( "[PORTAL2 PUZZLEMAKER] Unrecognised property type: %s\n", name.Get() );
	return INVALID_ITEM_PROPERTY;
}

ConnectionType_t CEditorItemFactory::GetConnectionTypeFromName( const QString &name )
{
	for ( int i = 0; i < CONNECTION_TYPE_COUNT; ++i )
		if ( name == m_connectionNames[i] ) return ConnectionType_t( i );
	Msg( "[PORTAL2 PUZZLEMAKER] Unrecognised connection type: %s\n", name.Get() );
	return INVALID_CONNECTION_TYPE;
}

unsigned CEditorItemFactory::GetItemDataCount() const { return m_itemData.Count(); }
unsigned CEditorItemFactory::GetNextItemID() { return m_nextItemID++; }

unsigned CEditorItemFactory::GetItemDataIndexFromType( const QString &type ) const
{
	for ( int i = 0; i < m_itemData.Count(); ++i )
		if ( m_itemData[i].m_strType == type ) return i;
	Msg( "[PORTAL2 PUZZLEMAKER] Unrecognised item type: %s\n", type.Get() );
	return ~0u;
}

bool CEditorItemFactory::IsValidItemType( const QString &type ) const
{
	return GetItemDataIndexFromType( type ) != ~0u;
}

const Factory::ItemData &CEditorItemFactory::GetItemDataFromIndex( int index ) const
{
	// The first entry is the loader's fallback for an unknown item type.
	if ( !m_itemData.Count() )
	{
		static const ItemData empty = {};
		return empty;
	}
	return m_itemData[m_itemData.IsValidIndex( index ) ? index : 0];
}

const Factory::ItemData &CEditorItemFactory::GetItemDataFromType( const QString &type ) const
{
	return GetItemDataFromIndex( GetItemDataIndexFromType( type ) );
}

CEditorItemBase *CEditorItemFactory::CreateItemFromItemIndex( int index, const IntVector3D &pos, const IntVector3D &angles )
{
	if ( !m_itemData.IsValidIndex( index ) ) return nullptr;
	CreateFunc create = m_itemData[index].m_pItemCreateFunc;
	if ( !create ) return nullptr;
	CEditorItemBase *item = (this->*create)();
	if ( !item ) return nullptr;
	item->Initialize( GetNextItemID(), pos, angles, &m_itemData[index] );
	m_items.AddToTail( item );
	// OnCreated can look up this item and create other items in the same chamber.
	item->OnCreated();
	g_ItemManager.ItemsNeedUpdating();
	return item;
}

CEditorItemBase *CEditorItemFactory::CreateItem( const QString &type, const IntVector3D &pos, const IntVector3D &angles )
{
	return CreateItemFromItemIndex( GetItemDataIndexFromType( type ), pos, angles );
}

CEditorItemBase *CEditorItemFactory::CreateItemFromPalette( int index, int subtype, const IntVector3D &pos )
{
	CEditorItemBase *item = CreateItemFromItemIndex( index, pos, IntVector3D( 0, 0, 0 ) );
	if ( !item ) return nullptr;
	item->CreateSubItemsBase();
	item->SetDroppedIn( false );
	if ( item->m_pItemData->subtypes.Count() > 1 )
	{
		QString value;
		value.Format( "%d", subtype );
		item->SetPropertyValue( item->m_pItemData->m_subTypeProperty, value, true );
	}
	return item;
}

void CEditorItemFactory::Transmute( CEditorItemBase *item, const QString &type )
{
	unsigned index = GetItemDataIndexFromType( type );
	if ( item && index < GetItemDataCount() ) item->SetNewItemType( &m_itemData[index] );
}

int CEditorItemFactory::ItemCount() const { return m_items.Count(); }
int CEditorItemFactory::ConnectionCount() const { return m_connections.Count(); }
CEditorItemBase *CEditorItemFactory::GetSelectedItem() { return m_pSelectedItem; }

CEditorItemBase *CEditorItemFactory::GetItemAtIndex( int index ) const
{
	return m_items.IsValidIndex( index ) ? m_items[index] : nullptr;
}

CEditorItemConnection *CEditorItemFactory::GetConnectionAtIndex( int index ) const
{
	return m_connections.IsValidIndex( index ) ? m_connections[index] : nullptr;
}

int CEditorItemFactory::GetItemIndex( CEditorItemBase *item )
{
	return item && !item->IsMarkedAsDeleted() ? m_items.Find( item ) : -1;
}

int CEditorItemFactory::GetConnectionIndex( CEditorItemConnection *connection )
{
	return connection ? m_connections.Find( connection ) : -1;
}

CEditorItemBase *CEditorItemFactory::GetItemByID( unsigned id )
{
	for ( int i = 0; i < m_items.Count(); ++i )
		if ( m_items[i]->GetID() == id ) return m_items[i];
	return nullptr;
}

CEditorItemConnection *CEditorItemFactory::ConnectionExists( CEditorItemBase *sender, CEditorItemBase *receiver )
{
	for ( int i = 0; i < m_connections.Count(); ++i )
	{
		CEditorItemConnection *link = m_connections[i];
		if ( link->GetSender() == sender && link->GetReceiver() == receiver ) return link;
	}
	return nullptr;
}

void CEditorItemFactory::EndConnectingItems( CEditorItemBase *sender, CEditorItemBase *receiver )
{
	if ( receiver && UTIL_CanConnectItems( sender, receiver, false ) )
		receiver->SetHeartAnimation( ANIM_ICON_HEART_SUCCESS, true );
}

static bool OccupiesVoxel( CEditorItemBase *item, const IntVector3D &pos )
{
	return item->IsVoxelWithinExtents( pos ) || pos == item->GetVoxelPos();
}

CEditorItemBase *CEditorItemFactory::GetFirstItemAt( const IntVector3D &pos, const IntVector3D &up ) const
{
	for ( int i = 0; i < m_items.Count(); ++i )
	{
		CEditorItemBase *item = m_items[i];
		if ( OccupiesVoxel( item, pos ) && ( up.isNull() || item->GetUp() == up ) ) return item;
	}
	return nullptr;
}

void CEditorItemFactory::GetItemsAt( const IntVector3D &pos, QVector<CEditorItemBase *> *out ) const
{
	for ( int i = 0; i < m_items.Count(); ++i )
		if ( OccupiesVoxel( m_items[i], pos ) ) out->AddToTail( m_items[i] );
}

void CEditorItemFactory::GetItemsOfDataType( const QString &type, QVector<CEditorItemBase *> &out )
{
	const unsigned index = g_ItemManager.GetItemDataIndexFromType( type );
	for ( int i = 0; i < m_items.Count(); ++i )
		if ( m_items[i]->m_pItemData->m_nItemIndex == index ) out.AddToTail( m_items[i] );
}

bool CEditorItemFactory::CheckIfItemEmbeds( int x, int y, int z ) const
{
	const IntVector3D pos( x, y, z );
	for ( int i = 0; i < m_items.Count(); ++i )
		if ( m_items[i]->CheckEmbedsHere( pos ) ) return true;
	return false;
}

namespace
{
	CKeyValues *AppendChild( KeyValues *parent, const char *name )
	{
		auto *child = new CKeyValues( name );
		parent->AddSubKey( child );
		return child;
	}

	void WriteIntVector( KeyValues *key, const char *name, const IntVector3D &v )
	{
		QString value;
		value.Format( "%d %d %d", v.x(), v.y(), v.z() );
		key->SetString( name, value.Get() );
	}
}

void Factory::WriteDataToKeyValues( CKeyValues *root )
{
	if ( !root ) return;
	if ( ItemCount() )
	{
		auto *items = AppendChild( root, "Items" );
		for ( int i = 0; i < ItemCount(); ++i )
		{
			auto *item = m_items[i];
			auto *key = AppendChild( items, "Item" );
			key->SetInt( "Index", i );
			key->SetString( "Type", item->m_pItemData->m_strType.Get() );
			key->SetInt( "Deletable", item->IsDeletable() );
			WriteIntVector( key, "VoxelPos", item->GetVoxelPos() );
			const auto &pos = item->GetLocalPos();
			QString local;
			local.Format( "%g %g %g", pos.v[0], pos.v[1], pos.v[2] );
			key->SetString( "LocalPos", local.Get() );
			WriteIntVector( key, "Angles", item->GetAngles() );

			const auto &props = item->GetProperties();
			for ( int p = 0; p < ITEM_PROPERTY_COUNT; ++p )
			{
				auto id = props.Find( ItemPropertyType_t( p ) );
				if ( id != props.InvalidIndex() )
					key->SetString( m_properties[p].m_strSaveFileName.Get(), props[id].Get() );
			}
			item->SaveExtraData( key );
		}
	}
	if ( ConnectionCount() )
	{
		auto *connections = AppendChild( root, "Connections" );
		for ( int i = 0; i < ConnectionCount(); ++i )
		{
			auto *link = m_connections[i];
			auto *key = AppendChild( connections, "Connection" );
			key->SetInt( "Sender", GetItemIndex( link->GetSender() ) );
			key->SetInt( "Receiver", GetItemIndex( link->GetReceiver() ) );
			key->SetString( "Type", m_connectionNames[link->GetType()].Get() );
		}
	}
}

void Factory::ReadDataFromKeyValues( CKeyValues *root )
{
	if ( !root ) return;
	ClearData();
	// File indices can be sparse or out of order. Creation callbacks may also
	// insert items, so the active vector cannot stand in for the saved indices.
	CUtlMap<int, CEditorItemBase *> byIndex( DefLessFunc( int ) );
	if ( auto *items = root->FindKey( "Items" ) )
	{
		for ( auto *key = items->GetFirstSubKey(); key; key = key->GetNextKey() )
		{
			if ( QString( key->GetName() ) != "Item" ) continue;
			auto *item = CreateItem( QString( key->GetString( "Type" ) ),
				ReadIntVector( key, "VoxelPos" ), ReadIntVector( key, "Angles" ) );
			if ( !item ) continue;
			item->SetLocalPos( QStringToQVector3D( QString( key->GetString( "LocalPos" ) ) ) );
			const auto &props = item->GetProperties();
			for ( int p = 0; p < ITEM_PROPERTY_COUNT; ++p )
			{
				const auto type = ItemPropertyType_t( p );
				if ( props.Find( type ) == props.InvalidIndex() ) continue;
				const auto &def = m_properties[p];
				const char *value = key->GetString( def.m_strSaveFileName.Get(), def.m_strDefaultValue.Get() );
				item->SetPropertyValue( type, QString( value ), false );
			}
			item->LoadExtraData( reinterpret_cast<CKeyValues *>( key ) );
			byIndex.InsertOrReplace( key->GetInt( "Index" ), item );
		}
	}
	if ( auto *connections = root->FindKey( "Connections" ) )
	{
		for ( auto *key = connections->GetFirstSubKey(); key; key = key->GetNextKey() )
		{
			if ( QString( key->GetName() ) != "Connection" ) continue;
			const auto type = GetConnectionTypeFromName( QString( key->GetString( "Type" ) ) );
			if ( type < 0 || type >= CONNECTION_TYPE_COUNT ) continue;
			const int sender = key->GetInt( "Sender", -1 ), receiver = key->GetInt( "Receiver", -1 );
			const auto from = byIndex.Find( sender ), to = byIndex.Find( receiver );
			const bool haveFrom = sender >= 0 && from != byIndex.InvalidIndex();
			const bool haveTo = receiver >= 0 && to != byIndex.InvalidIndex();
			if ( !haveFrom ) Msg( "[PORTAL2 PUZZLEMAKER] Invalid sender in connection! Sender: %d\n", sender );
			if ( !haveTo ) Msg( "[PORTAL2 PUZZLEMAKER] Invalid receiver in connection! Receiver: %d\n", receiver );
			if ( haveFrom && haveTo ) CreateConnection( byIndex[from], byIndex[to], type, true, true );
		}
	}
	VerifyAllItems();
	for ( int i = 0; i < ItemCount(); ++i ) m_items[i]->InvalidateTransforms();
	ItemsNeedUpdating();
}

static_assert( offsetof( CVoxelTestChamber, voxels ) == 96 &&
	offsetof( CVoxelTestChamber, m_ivChamberSize ) == 4273284 &&
	offsetof( ExportLimitDetailedData_t, m_antlines ) == 36, "Win32 chamber export layout" );

void Factory::CreateGooTriggers( const IntVector3D &first, const IntVector3D &last,
	ExportLimitData_t &limits, QString *out )
{
	const IntVector3D origin( ( first.x() + .5f ) * 128, ( first.y() + .5f ) * 128, ( first.z() + .5f ) * 128 );
	VMFEntityGenericHeader( QString( "trigger_hurt" ), QString(), limits, out );
	if ( out )
	{
		*out += "\t\"damage\" \"1000\"\n\t\"damagecap\" \"1000\"\n\t\"damagemodel\" \"0\"\n"
			"\t\"damagetype\" \"262144\"\n\t\"nodmgforce\" \"0\"\n\t\"spawnflags\" \"4097\"\n\t\"StartDisabled\" \"0\"\n";
		*out += VMFIntVector3D( QString( "origin" ), origin, 1 );
	}
	CreateGooTrigger( first, last, .4f, limits, out );
	if ( out ) *out += "}\n";

	VMFEntityGenericHeader( QString( "trigger_multiple" ), QString(), limits, out );
	if ( out )
	{
		*out += "\t\"spawnflags\" \"4104\"\n\t\"StartDisabled\" \"0\"\n\t\"wait\" \"0.1\"\n";
		*out += VMFIntVector3D( QString( "origin" ), origin, 1 );
		*out += "\tconnections\n\t{\n"
			"\t\t\"OnStartTouch\" \"!activator\x1bSilentDissolve\x1b\x1b" "0\x1b-1\"\n"
			"\t\t\"OnStartTouch\" \"!activator\x1bKill\x1b\x1b" "0.1\x1b-1\"\n\t}\n";
	}
	CreateGooTrigger( first, last, .8f, limits, out );
	if ( out ) *out += "}\n";
}

void Factory::AddLightInstanceItem( int x, int y, int z, QVector<CEditorItemBase *> &lights )
{
	if ( x % 4 || y % 4 || z % 4 ) return;
	const unsigned bound = CVoxelTestChamber::ChamberSize;
	if ( unsigned( x ) >= bound || unsigned( y ) >= bound || unsigned( z ) >= bound ) return;
	if ( g_TestChamber.voxels[x][y][z].m_bSolid ) return;
	if ( auto *light = CreateItem( QString( "ITEM_POINT_LIGHT" ), IntVector3D( x, y, z ), IntVector3D( 0, 0, 0 ) ) )
		lights.AddToTail( light );
}

void Factory::AddIndicatorItems( QVector<CEditorItemBase *> &indicators )
{
	const int count = ItemCount();
	for ( int i = 0; i < count; ++i )
	{
		auto *item = m_items[i];
		if ( !item->GetOutputCountForType( CONNECTION_STANDARD ) &&
			!item->GetOutputCountForType( CONNECTION_TBEAM_POLARITY ) ) continue;
		auto *toggle = CreateItem( QString( "ITEM_INDICATOR_TOGGLE" ), item->GetVoxelPos(), IntVector3D( 0, 0, 0 ) );
		if ( !toggle ) continue;
		indicators.AddToTail( toggle );
		CreateConnection( item, toggle, CONNECTION_STANDARD, false, false );
		QString name;
		name.Format( "@%s%u_indicator", item->m_pItemData->m_strTargetName.Get(), item->GetID() );
		toggle->SetPropertyValue( ITEM_PROPERTY_INDICATOR_NAME, name, true );
	}

	for ( int i = 0; i < ConnectionCount(); ++i )
	{
		auto *link = m_connections[i];
		if ( link->GetType() != CONNECTION_STANDARD && link->GetType() != CONNECTION_TBEAM_POLARITY ) continue;
		auto *panel = static_cast<CEditorItemConnectionAntLine *>( link )->CreateIndicatorPanelItem();
		if ( !panel ) continue;
		indicators.AddToTail( panel );
		CreateConnection( link->GetSender(), panel, CONNECTION_STANDARD, false, false );
	}
}

void Factory::ExportItemsToVMF( QString *out )
{
	// A null output still runs the export passes to calculate the chamber budget.
	const bool wasDisabled = m_bDisableItemsNeedUpdating;
	m_bDisableItemsNeedUpdating = true;
	QVector<CEditorItemBase *> lights, indicators, goo;
	const IntVector3D size = g_TestChamber.m_ivChamberSize;
	GetItemsOfDataType( QString( "ITEM_GOO" ), goo );
	auto &limits = g_ExportLimitDetailedData;
	auto *gooLimits = goo.Count() ? &limits.GetItemExportLimit( QString( "ITEM_GOO" ) ) : nullptr;
	for ( int z = 0; z < size.z(); ++z )
	for ( int x = 0; x < size.x(); ++x )
	{
		// Each uninterrupted row of surface goo shares one pair of triggers.
		int start = -1;
		for ( int y = 0; y < size.y(); ++y )
		{
			if ( gooLimits && g_TestChamber.voxels[x][y][z].m_gooState == GOO_TOP )
			{
				if ( start < 0 ) start = y;
			}
			else if ( start >= 0 )
			{
				CreateGooTriggers( IntVector3D( x, start, z ), IntVector3D( x, y - 1, z ), *gooLimits, out );
				start = -1;
			}
			AddLightInstanceItem( x, y, z, lights );
		}
		if ( start >= 0 )
			CreateGooTriggers( IntVector3D( x, start, z ), IntVector3D( x, size.y() - 1, z ), *gooLimits, out );
	}
	AddIndicatorItems( indicators );

	// Partner items rely on the entire chamber finishing each pass in order.
	for ( int i = 0; i < ItemCount(); ++i )
		if ( m_items[i] && !m_items[i]->IsMarkedAsDeleted() ) m_items[i]->OnPreExport();
	for ( int i = 0; i < ItemCount(); ++i )
	{
		auto *item = m_items[i];
		if ( !item || item->IsMarkedAsDeleted() ) continue;
		auto &budget = limits.GetItemExportLimit( item->m_pItemData->m_nItemIndex );
		item->Export( budget, out );
		item->ExportOverlays( budget, out );
	}
	for ( int i = 0; i < ItemCount(); ++i )
		if ( m_items[i] && !m_items[i]->IsMarkedAsDeleted() ) m_items[i]->OnPostExport();
	CItemBarrierAnchor::ExportAllFrames( out );

	// Temporary inputs must be detached before exporting the real connection list.
	for ( int i = indicators.Count() - 1; i >= 0; --i )
	{
		auto *item = indicators[i];
		const auto &inputs = item->GetInputs();
		for ( int j = inputs.Count() - 1; j >= 0; --j ) DeleteConnection( inputs[j] );
		DeleteItem( item, false );
	}
	for ( int i = 0; i < ConnectionCount(); ++i )
		if ( m_connections[i] ) m_connections[i]->Export( limits.m_antlines, out );
	for ( int i = lights.Count() - 1; i >= 0; --i ) DeleteItem( lights[i], false );
	m_bDisableItemsNeedUpdating = wasDisabled;
}

void CEditorItemFactory::ExportWorldSolidsForItems( QString *out )
{
	for ( int i = 0; i < m_items.Count(); ++i )
	{
		CEditorItemBase *item = m_items[i];
		auto &limits = g_ExportLimitDetailedData.GetItemExportLimit( item->m_pItemData->m_nItemIndex );
		item->ExportWorldSolidsForItem( limits, out );
	}
}

namespace
{
	// These base classes have non-virtual destructors in the Win32 ABI.
	// Cubes own extra collision vectors and indicator lines own routing data.
	void DestroyItem( CEditorItemBase *item )
	{
		if ( !item ) return;
		if ( auto *cube = dynamic_cast<CItemCube *>( item ) )
		{
			delete cube;
			return;
		}
		// The other item types keep all owned resources in the base subobject.
		item->~CEditorItemBase();
		::operator delete( item );
	}

	void DestroyConnection( CEditorItemConnection *link )
	{
		if ( auto *line = dynamic_cast<CEditorItemConnectionAntLine *>( link ) ) delete line;
		else delete link;
	}

	void DetachConnection( CEditorItemConnection *link )
	{
		if ( auto *sender = link->GetSender() ) sender->RemoveOutput( link );
		if ( auto *receiver = link->GetReceiver() ) receiver->RemoveInput( link );
	}

	void ChangeItemDeletion( CEditorItemBase *item, bool deleted,
		QVector<CEditorItemBase *> &from, QVector<CEditorItemBase *> &to )
	{
		if ( !item ) return;
		const bool previous = item->IsMarkedAsDeleted();
		// A dispenser may disable itself instead. Callbacks can also remove
		// other items, so look up the item again after the virtual call.
		item->MarkAsDeleted( deleted );
		if ( previous != item->IsMarkedAsDeleted() && from.FindAndRemove( item ) )
			to.AddToTail( item );
	}
}

void CEditorItemFactory::ClearData()
{
	// Clearing a whole chamber skips endpoint callbacks. The items go first.
	for ( int i = 0; i < m_items.Count(); ++i ) DestroyItem( m_items[i] );
	m_items.Purge();
	for ( int i = 0; i < m_deletedItems.Count(); ++i ) DestroyItem( m_deletedItems[i] );
	m_deletedItems.Purge();
	for ( int i = 0; i < m_connections.Count(); ++i ) DestroyConnection( m_connections[i] );
	m_connections.Purge();
	for ( int i = 0; i < m_deletedConnections.Count(); ++i ) DestroyConnection( m_deletedConnections[i] );
	m_deletedConnections.Purge();
	m_pSelectedItem = nullptr;
	m_nextItemID = 0;
}

void CEditorItemFactory::MarkItemDeleted( CEditorItemBase *item )
{
	ChangeItemDeletion( item, true, m_items, m_deletedItems );
}

void CEditorItemFactory::MarkItemNotDeleted( CEditorItemBase *item )
{
	ChangeItemDeletion( item, false, m_deletedItems, m_items );
}

bool CEditorItemFactory::DeleteItem( CEditorItemBase *item, bool force )
{
	if ( !item || ( !force && !item->IsDeletable() ) ) return false;
	if ( !m_deletedItems.FindAndRemove( item ) )
	{
		const int index = GetItemIndex( item );
		if ( index < 0 ) return false;
		m_items.Remove( index );
	}
	if ( m_pSelectedItem == item ) m_pSelectedItem = nullptr;
	DestroyItem( item );
	return true;
}

bool CEditorItemFactory::DeleteItemAt( const IntVector3D &pos )
{
	return DeleteItem( GetFirstItemAt( pos, IntVector3D( 0, 0, 0 ) ), false );
}

CEditorItemConnection *CEditorItemFactory::CreateConnection( CEditorItemBase *sender,
	CEditorItemBase *receiver, ConnectionType_t type, bool notify, bool updateLines )
{
	if ( !sender || !receiver ) return nullptr;
	const bool indicator = type == CONNECTION_STANDARD || type == CONNECTION_TBEAM_POLARITY;
	CEditorItemConnection *link = indicator ? new CEditorItemConnectionAntLine : new CEditorItemConnection;
	if ( !link ) return nullptr;
	link->SetType( type );
	if ( indicator && updateLines ) g_TestChamber.AntLineNeedsUpdate();
	link->SetSender( sender );
	link->SetReceiver( receiver );
	sender->AddOutput( link );
	receiver->AddInput( link, notify );
	m_connections.AddToTail( link );
	link->OnUpdate();
	return link;
}

bool CEditorItemFactory::MarkConnectionDeleted( CEditorItemConnection *link )
{
	if ( !link || !m_connections.FindAndRemove( link ) ) return false;
	m_deletedConnections.AddToTail( link );
	link->MarkAsDeleted( true );
	DetachConnection( link );
	return true;
}

bool CEditorItemFactory::MarkConnectionNotDeleted( CEditorItemConnection *link )
{
	if ( !link || !m_deletedConnections.FindAndRemove( link ) ) return false;
	m_connections.AddToTail( link );
	link->MarkAsDeleted( false );
	link->GetSender()->AddOutput( link );
	// Replay must not trigger another user-initiated connection action.
	link->GetReceiver()->AddInput( link, false );
	return true;
}

void CEditorItemFactory::DeleteConnection( CEditorItemConnection *link )
{
	if ( !link ) return;
	if ( !link->IsMarkedAsDeleted() ) DetachConnection( link );
	if ( m_deletedConnections.FindAndRemove( link ) || m_connections.FindAndRemove( link ) )
		DestroyConnection( link );
}

void CEditorItemFactory::OnWorldMoved( const IntVector3D &offset )
{
	for ( int i = 0; i < m_connections.Count(); ++i )
	{
		auto *link = m_connections[i];
		if ( link->GetType() == CONNECTION_STANDARD || link->GetType() == CONNECTION_TBEAM_POLARITY )
			CActionFactory::Get()->AddAction( new CMoveAntLine( static_cast<CEditorItemConnectionAntLine *>( link ), offset ) );
	}
}

// Defined with the other factory helpers in editoritemfactory.cpp.
int DepthTest( CEditorItemBase *const *, CEditorItemBase *const * );

void CEditorItemFactory::GetBackToFrontSortedItems( QVector<CEditorItemBase *> &out )
{
	out.Purge();
	out.AddVectorToTail( m_items );
	out.Sort( DepthTest );
}

bool CEditorItemFactory::HasPaintItems() const
{
	const unsigned paint = GetItemDataIndexFromType( QString( "ITEM_PAINT_SPLAT" ) );
	if ( paint == ~0u ) return false;
	for ( int i = 0; i < m_items.Count(); ++i )
		if ( m_items[i]->m_pItemData->m_nItemIndex == paint ) return true;
	return false;
}

bool CEditorItemFactory::DoesItemIntersectWithOtherItems( CEditorItemBase *item ) const
{
	const auto &voxels = *item->GetTransformedCollisionVoxels();
	for ( int i = 0; i < voxels.Count(); ++i )
	{
		const auto *entries = g_TestChamber.CollisionEntries( voxels[i].m_ivPos );
		if ( !entries ) continue;
		for ( int j = 0; j < entries->Count(); ++j )
		{
			const auto &entry = (*entries)[j];
			if ( entry.m_pItem != item && entry.m_pVox && voxels[i].Intersects( *entry.m_pVox ) )
				return true;
		}
	}
	return false;
}

void CEditorItemFactory::GetAnchoredItemsInBound( const IntVector3D &mins, const IntVector3D &maxs,
	QVector<CEditorItemBase *> *out ) const
{
	// Preserve traversal order and any entries the caller has already collected.
	const int low = -CVoxelTestChamber::GridOrigin;
	const int high = CVoxelTestChamber::GridSize + low - 1;
	for ( int x = MAX( mins.x(), low ); x <= MIN( maxs.x(), high ); ++x )
	for ( int y = MAX( mins.y(), low ); y <= MIN( maxs.y(), high ); ++y )
	for ( int z = MAX( mins.z(), low ); z <= MIN( maxs.z(), high ); ++z )
	{
		const IntVector3D pos( x, y, z );
		if ( !g_TestChamber.IsPositionInBound( pos ) ) continue;
		const auto *entries = g_TestChamber.CollisionEntries( pos );
		if ( !entries ) continue;
		for ( int i = 0; i < entries->Count(); ++i )
		{
			const auto &entry = (*entries)[i];
			if ( entry.m_pVox && entry.m_pVox->m_bIsAnchor && out->Find( entry.m_pItem ) < 0 )
				out->AddToTail( entry.m_pItem );
		}
	}
}

void CEditorItemFactory::SelectItemsInCarat()
{
	if ( g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK ) return;
	auto &carat = g_TestChamber.m_carat;
	const int side = carat.GetCurrentCarat().m_planeSide;
	const bool surface = carat.IsSurfaceSelection();
	if ( surface && unsigned( side ) >= ORIENTATION_COUNT ) return;
	auto *history = CActionFactory::Get();
	CEditorItemBase *first = nullptr;
	int count = 0;
	for ( int i = 0; i < m_items.Count(); ++i )
	{
		auto *item = m_items[i];
		if ( item->m_pItemData->m_locked ) continue;
		if ( ( surface && NormalSurface( item->GetUp() ) != side ) ||
			!item->IsBoundIntersectingWithAnchorPoint( carat.GetMins(), carat.GetMaxs() ) )
		{
			history->AddAction( new CSelectItem( item, SELECT_STATE_UNSELECTED ) );
			continue;
		}
		// Defer the first hit until we know whether this is a group selection.
		if ( !count++ ) first = item;
		else history->AddAction( new CSelectItem( item, SELECT_STATE_ONE_OF_MANY ) );
	}
	if ( count == 1 ) SetSelectedItem( first );
	else if ( first ) history->AddAction( new CSelectItem( first, SELECT_STATE_ONE_OF_MANY ) );
}

namespace
{
	void RemoveIncompleteItems( Factory &factory, const QVector<CEditorItemBase *> &items )
	{
		// Multiple invalid parents can report the same child. Check membership
		// before touching a pointer which a previous iteration may have released.
		for ( int i = items.Count() - 1; i >= 0; --i )
		{
			auto *item = items[i];
			if ( factory.m_items.Find( item ) < 0 ) continue;
			while ( auto *link = item->GetFirstConnectionOfType( CONNECTION_TYPE_ANY ) )
				factory.DeleteConnection( link );
			factory.DeleteItem( item, true );
		}
	}
}

bool CEditorItemFactory::VerifyAllItems()
{
	QVector<CEditorItemBase *> incomplete;
	for ( int i = 0; i < m_items.Count(); ++i )
	{
		auto *item = m_items[i];
		if ( item->IsFullyFormed() ) continue;
		Msg( "[PORTAL2 PUZZLEMAKER] Loaded item, %s , is not fully formed!  DELETING\n",
			item->m_pItemData->m_strType.Get() );
		incomplete.AddToTail( item );
		item->GetSubItems( incomplete );
	}
	RemoveIncompleteItems( *this, incomplete );
	return !incomplete.Count();
}

bool CEditorItemFactory::AllItemsValid()
{
	if ( GetViewport()->IsItemBeingCreated() ) return false;
	// Verification removes incomplete groups. Only the survivors determine validity.
	VerifyAllItems();
	bool valid = true;
	for ( int i = 0; i < m_items.Count(); ++i )
	{
		auto *item = m_items[i];
		if ( item->IsValid() ) continue;
		const auto &pos = item->GetVoxelPos();
		Msg( "[PORTAL2 PUZZLEMAKER] INVALID ITEM:  %s \t( %d , %d , %d )\n",
			item->m_pItemData->m_strTargetName.Get(), pos.x(), pos.y(), pos.z() );
		valid = false;
	}
	return valid;
}

CEditorItemBase *CEditorItemFactory::CopyItem( const CEditorItemBase *source )
{
	if ( !source || !source->m_pItemData ) return nullptr;
	auto *history = CActionFactory::Get();
	const int pending = history->m_pending.Count() ? history->m_pending.Tail()->Count() : 0;
	const bool selection = !pending || history->m_pending.Tail()->IsSelection();
	const int firstNew = m_items.Count();
	auto *copy = CreateItem( source->m_pItemData->m_strType, source->GetVoxelPos(), source->GetAngles() );
	if ( !copy ) return nullptr;
	copy->Copy( source );
	history->AddAction( new CAddObject( true, copy ) );
	copy->SetDroppedIn( false );
	if ( copy->IsFullyFormed() ) return copy;

	// Copy can create child items and record actions for them. Discard only
	// this attempt's actions before destroying the objects they reference.
	Msg( "[PORTAL2 PUZZLEMAKER] Copied item, %s , is not fully formed!  DELETING\n",
		copy->m_pItemData->m_strType.Get() );
	if ( history->m_pending.Count() )
	{
		auto *batch = history->m_pending.Tail();
		while ( batch->Count() > pending ) batch->RemoveActionAtIndex( batch->Count() - 1 );
		batch->m_selection = selection;
	}
	QVector<CEditorItemBase *> incomplete;
	for ( int i = firstNew; i < m_items.Count(); ++i ) incomplete.AddToTail( m_items[i] );
	RemoveIncompleteItems( *this, incomplete );
	return nullptr;
}

void CEditorItemFactory::SetSelectedItem( CEditorItemBase *item )
{
	if ( m_pSelectedItem == item ) return;
	for ( int i = 0; i < m_items.Count(); ++i )
	{
		CEditorItemBase *prior = m_items[i];
		if ( prior->GetSelectState() != SELECT_STATE_UNSELECTED )
			CActionFactory::Get()->AddAction( new CSelectItem( prior, SELECT_STATE_UNSELECTED ) );
	}
	if ( item ) CActionFactory::Get()->AddAction( new CSelectItem( item, SELECT_STATE_SOLE_SELECTION ) );
}

void CEditorItemFactory::SetItemProperty( CEditorItemBase *item, ItemPropertyType_t property, const QString &value )
{
	CActionFactory::Get()->AddAction( new CSetItemProperty( item, property, value ) );
}

void CEditorItemFactory::SetSelectedItemProperty( ItemPropertyType_t property, const QString &value )
{
	if ( m_pSelectedItem ) SetItemProperty( m_pSelectedItem, property, value );
}

void CEditorItemFactory::ItemsOnWorldChanged()
{
	for ( int i = 0; i < m_items.Count(); ++i ) m_items[i]->OnWorldChanged();
}

void CEditorItemFactory::UpdateItems()
{
	g_TestChamber.ClearAllCollisioEntries();
	for ( int i = 0; i < m_items.Count(); ++i ) m_items[i]->UpdateCollisionTransforms();
	for ( int i = 0; i < m_items.Count(); ++i ) m_items[i]->OnUpdate();
	if ( m_errorQueued )
	{
		EmitSound( SOUND_ERROR );
		m_errorQueued = false;
	}
	if ( m_correctionQueued )
	{
		EmitSound( SOUND_ERROR_CORRECTED );
		m_correctionQueued = false;
	}
}

void CEditorItemFactory::UpdateConnections()
{
	for ( int i = 0; i < m_items.Count(); ++i ) m_items[i]->m_bConnectionPointsNeedTransform = true;
	for ( int i = 0; i < m_connections.Count(); ++i ) m_connections[i]->OnUpdate();
}

void CEditorItemFactory::FrameUpdate()
{
	if ( m_bWorldChanged )
	{
		m_bWorldChanged = false;
		ItemsOnWorldChanged();
		g_TestChamber.AntLineNeedsUpdate();
	}
	if ( m_bItemsNeedUpdating )
	{
		m_bItemsNeedUpdating = false;
		UpdateItems();
	}
	if ( m_bConnectionsNeedUpdating )
	{
		m_bConnectionsNeedUpdating = false;
		UpdateConnections();
	}

	// Process only the first pending connection each frame.
	for ( int i = 0; i < m_connections.Count(); ++i )
	{
		if ( !m_connections[i]->ShouldFrameUpdate() ) continue;
		m_connections[i]->FrameUpdate();
		break;
	}
	for ( int i = 0; i < m_items.Count(); ++i ) m_items[i]->UpdateAnimations();
}
