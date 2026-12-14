#include "itemVMFExport.h"
#include "mathlib/vmatrix.h"

// The chamber, factory and connection formatter are supplied by the editor.
CQP2EditorMainWindow *GetMainWindow();
QString CreateConnectionString( const QString &event, const QString &target, const QString &action );
void VectorAngles( const IntVector3D &forward, const IntVector3D &up, IntVector3D &angles );
Orientation_t NormalSurface( const IntVector3D &normal );
void UTIL_GetSolidVoxelsBehindSurfaceBounds( const QVector3D &mins, const QVector3D &maxs,
	Orientation_t side, QVector<IntVector3D> &voxels );

ExportLimitDetailedData_t g_ExportLimitDetailedData;

void ExportLimitDetailedData_t::Reset()
{
	m_items.Purge();
	m_items.SetCount( g_ItemManager.GetItemDataCount() );
	for ( int i = 0; i < m_items.Count(); ++i )
		m_items[i] = ExportLimitData_t();
	m_world = m_antlines = ExportLimitData_t();
}

ExportLimitData_t &ExportLimitDetailedData_t::GetItemExportLimit( unsigned index )
{
	return m_items[index];
}

ExportLimitData_t &ExportLimitDetailedData_t::GetItemExportLimit( const QString &type )
{
	return GetItemExportLimit( g_ItemManager.GetItemDataIndexFromType( type ) );
}

static float VMFNumber( float value )
{
	// VMF writes both signs of floating point zero as "0".
	return value == 0 ? 0.0f : value;
}

static QString VectorField( const QString &name, const QString &value, int tabs )
{
	QString result;
	for ( int i = 0; i < tabs; ++i ) result += "\t";
	result += "\"";
	result += name;
	result += "\" \"";
	result += value;
	result += "\"\n";
	return result;
}

QString VMFQVector3D( const QString &name, const QVector3D &value, int tabs )
{
	QString text;
	text.Format( "%g %g %g", VMFNumber( value.v[0] ), VMFNumber( value.v[1] ), VMFNumber( value.v[2] ) );
	return VectorField( name, text, tabs );
}

QString VMFIntVector3D( const QString &name, const IntVector3D &value, int tabs )
{
	QString text;
	text.Format( "%d %d %d", value.x(), value.y(), value.z() );
	return VectorField( name, text, tabs );
}

static void Field( QString &out, const char *key, const QString &value )
{
	out += "\t\"";
	out += key;
	out += "\" \"";
	out += value;
	out += "\"\n";
}

void VMFEntityGenericHeader( const QString &classname, const QString &target, ExportLimitData_t &limits, QString *out )
{
	++limits.m_nEntityCount;
	if ( !out ) return;
	QString id;
	id.Format( "%u", g_TestChamber.GetNextExportID() );
	*out += "entity\n{\n";
	Field( *out, "id", id );
	Field( *out, "classname", classname );
	if ( target.Length() ) Field( *out, "targetname", target );
}

void VMFEntityInstanceHeader( const CEditorItemBase *item, int index, const QString &prefix, unsigned id,
	ExportLimitData_t &limits, QString *out )
{
	const auto &instance = item->m_pItemData->m_instances[index];
	QString target( prefix );
	if ( target.Length() )
	{
		QString suffix;
		suffix.Format( "%u", id );
		target += suffix;
	}
	VMFEntityGenericHeader( QString( "func_instance" ), target, limits, out );
	if ( out ) Field( *out, "file", instance.m_strName );

	// Count the contents of the instance in addition to its wrapper entity.
	const ExportLimitData_t &contents = instance.m_exportLimit;
	limits.m_nEntityCount += contents.m_nEntityCount;
	limits.m_nBrushCount += contents.m_nBrushCount;
	limits.m_nBrushSideCount += contents.m_nBrushSideCount;
	limits.m_nOverlayCount += contents.m_nOverlayCount;
}

QString VMFEntityOrigin( const CEditorItemBase *item )
{
	QVector3D pos = item->GetPos();
	const QVector3D offset = item->m_pItemData->m_ivExportOffset.ToQVector3D();
	for ( int i = 0; i < 3; ++i ) pos.v[i] = pos.v[i] * 128 + offset.v[i];
	return VMFQVector3D( QString( "origin" ), pos, 1 );
}

QString VMFEntityAngles( const CEditorItemBase *item )
{
	QVector3D angles = item->GetAngles().ToQVector3D();
	for ( int i = 0; i < 3; ++i ) angles.v[i] += item->m_vFacingOffset.v[i];
	return VMFQVector3D( QString( "angles" ), angles, 1 );
}

static QString ExportProperties( const CEditorItemBase *item, bool pedestal )
{
	QString text;
	if ( !item->GetItemPropertyCount() ) return text;
	for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
	{
		const auto property = ItemPropertyType_t( i );
		QString value = item->GetPropertyValue( property );
		const QString &key = g_ItemManager.GetItemPropertyData( property ).m_strExportName;
		int index = item->m_pItemData->m_iPropertyIndex[i];
		if ( !index || !key.Length() || !value.Length() ) continue;
		// The untimed pedestal uses a long delay in its instance, while
		// the editor stores a zero and other item types export it literally.
		if ( pedestal && property == ITEM_PROPERTY_TIMER_DELAY && value == "0" )
			value = QString( "99999999999" );
		QString field;
		field.Format( "\t\"replace%02d\" \"$", index );
		text += field;
		text += key;
		text += " ";
		text += value;
		text += "\"\n";
	}
	return text;
}

QString VMFEntityProperties( const CEditorItemBase *item )
{
	return ExportProperties( item, false );
}

QString VMFPedestalProperties( const CEditorItemBase *item )
{
	return ExportProperties( item, true );
}

static void AppendConnection( QString &text, const QString &event, const QString &target, const QString &input )
{
	if ( !event.Length() || !input.Length() ) return;
	text += "\t\t";
	text += CreateConnectionString( event, target, input );
	text += "\n";
}

QString VMFEntityOutputs( const CEditorItemBase *item )
{
	QString text( "\tconnections\n\t{\n" );
	const auto &connections = item->GetOutputs();
	for ( int i = 0; i < connections.Count(); ++i )
	{
		CEditorItemBase *receiver = connections[i]->GetReceiver();
		ConnectionType_t type = connections[i]->GetType();
		QString id;
		id.Format( "%u", receiver->GetID() );
		QString target( receiver->m_pItemData->m_strTargetName );
		target += id;
		// Polarity connections take the normal output but use a different input.
		const auto &events = item->m_pItemData->m_outputStrings[type == CONNECTION_TBEAM_POLARITY ? CONNECTION_STANDARD : type];
		const auto &inputs = receiver->m_pItemData->m_inputStrings[type];
		AppendConnection( text, events.m_strActivate, target, inputs.m_strActivate );
		AppendConnection( text, events.m_strDeactivate, target, inputs.m_strDeactivate );
	}
	text += "\t}\n";
	return text;
}

const QString &VMFEntityFooter()
{
	static const QString footer( "\teditor\n\t{\n\t\t\"color\" \"255 255 255\"\n\t\t\"visgroupshown\" \"1\"\n"
		"\t\t\"visgroupautoshown\" \"1\"\n\t\t\"logicalpos\" \"[0 0]\"\n\t}\n}\n" );
	return footer;
}

void VMFInstanceDefault( const CEditorItemBase *item, ExportLimitData_t &limits, QString *out, int index )
{
	if ( !item->m_pItemData->m_instances.IsValidIndex( index ) ) return;
	VMFEntityInstanceHeader( item, index, item->m_pItemData->m_strTargetName, item->GetID(), limits, out );
	if ( !out ) return;
	*out += VMFEntityOrigin( item );
	*out += VMFEntityAngles( item );
	if ( item->GetOutputs().Count() ) *out += VMFEntityOutputs( item );
	*out += VMFEntityProperties( item );
	*out += VMFEntityFooter();
}

void VMFInstance( const CEditorItemBase *item, ExportLimitData_t &limits, QString *out, int index )
{
	if ( !item->m_pItemData->m_instances.IsValidIndex( index ) ) return;
	VMFEntityInstanceHeader( item, index, QString(), item->GetID(), limits, out );
	if ( !out ) return;
	QVector3D origin = item->GetVoxelPos().ToQVector3D();
	for ( int i = 0; i < 3; ++i ) origin.v[i] = origin.v[i] * 128 + 64;
	*out += VMFQVector3D( QString( "origin" ), origin, 1 );
	*out += VMFQVector3D( QString( "angles" ), item->GetAngles().ToQVector3D(), 1 );
	*out += VMFEntityFooter();
}

static QString OverlayFaces( const IntVector3D &origin, const IntVector3D &normal,
	const IntVector3D &u, const IntVector3D &v, float halfWidth, float halfHeight )
{
	const QVector3D center = origin.ToQVector3D(), a = u.ToQVector3D(), b = v.ToQVector3D();
	QVector3D mins, maxs;
	for ( int i = 0; i < 3; ++i )
	{
		float extent = a.v[i] * halfWidth + b.v[i] * halfHeight;
		mins.v[i] = ( center.v[i] - fabsf( extent ) ) / 128;
		maxs.v[i] = ( center.v[i] + fabsf( extent ) ) / 128;
	}
	Orientation_t side = NormalSurface( normal );
	QVector<IntVector3D> voxels;
	UTIL_GetSolidVoxelsBehindSurfaceBounds( mins, maxs, side, voxels );
	QVector<unsigned> ids;
	for ( int i = 0; i < voxels.Count(); ++i )
		g_TestChamber.GetAllFaceIDsForSurface( voxels[i], side, ids );
	QString result;
	for ( int i = 0; i < ids.Count(); ++i )
	{
		QString id;
		id.Format( "%u", ids[i] );
		if ( i ) result += " ";
		result += id;
	}
	return result;
}

void VMFOverlay( const OverlayData_t &overlay, const IntVector3D &origin, const IntVector3D &normal,
	const IntVector3D &up, const QVector2D &repeat, ExportLimitData_t &limits, QString *out )
{
	VMFEntityGenericHeader( QString( "info_overlay" ), overlay.m_strTargetName, limits, out );
	++limits.m_nOverlayCount;
	if ( !out ) return;
	*out += "\t\"fademindist\" \"-1\"\n";
	Field( *out, "material", overlay.m_strMaterial );
	*out += VMFIntVector3D( QString( "origin" ), origin, 1 );
	*out += VMFIntVector3D( QString( "BasisOrigin" ), origin, 1 );

	VMatrix matrix;
	MatrixBuildRotationAboutAxis( matrix, Vector( normal.x(), normal.y(), normal.z() ), float( overlay.m_nRotation ) );
	QMatrix4x4 rotation;
	for ( int i = 0; i < 4; ++i )
		for ( int j = 0; j < 4; ++j ) rotation.m[i][j] = matrix[i][j];
	const IntVector3D u = rotation * IntVector3D::crossProduct( up, normal );
	const IntVector3D v = rotation * up;
	*out += VMFIntVector3D( QString( "BasisNormal" ), normal, 1 );
	*out += VMFIntVector3D( QString( "BasisU" ), u, 1 );
	*out += VMFIntVector3D( QString( "BasisV" ), v, 1 );
	IntVector3D angles;
	VectorAngles( u, normal, angles );
	*out += VMFIntVector3D( QString( "angles" ), angles, 1 );

	QString line;
	line.Format( "\t\"StartU\" \"0\"\n\t\"EndU\" \"%g\"\n\t\"StartV\" \"%g\"\n\t\"EndV\" \"0\"\n",
		VMFNumber( repeat.v[0] ), VMFNumber( repeat.v[1] ) );
	*out += line;
	const float w = overlay.m_ivDimensions.x() * 0.5f, h = overlay.m_ivDimensions.y() * 0.5f;
	Field( *out, "sides", OverlayFaces( origin, normal, u, v, w, h ) );
	for ( int i = 0; i < 4; ++i )
	{
		line.Format( "\t\"uv%d\" \"%g %g 0\"\n", i, VMFNumber( i < 2 ? -w : w ), VMFNumber( i == 0 || i == 3 ? -h : h ) );
		*out += line;
	}
	*out += VMFEntityFooter();
}

ItemTypeToTag_t g_ItemsToTags[39] =
{
	{ QString( "ITEM_BUTTON_PEDESTAL" ), QString( "Pedestal Button" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_BUTTON_FLOOR" ), QString( "Button" ), ITEM_PROPERTY_BUTTON_TYPE, QString( "0" ) },
	{ QString( "ITEM_BUTTON_FLOOR" ), QString( "Cube Button" ), ITEM_PROPERTY_BUTTON_TYPE, QString( "1" ) },
	{ QString( "ITEM_BUTTON_FLOOR" ), QString( "Sphere Button" ), ITEM_PROPERTY_BUTTON_TYPE, QString( "2" ) },
	{ QString( "ITEM_CUBE" ), QString( "Weighted Cube" ), ITEM_PROPERTY_CUBE_TYPE, QString( "0" ) },
	{ QString( "ITEM_CUBE" ), QString( "Companion Cube" ), ITEM_PROPERTY_CUBE_TYPE, QString( "1" ) },
	{ QString( "ITEM_CUBE" ), QString( "Reflector Cube" ), ITEM_PROPERTY_CUBE_TYPE, QString( "2" ) },
	{ QString( "ITEM_CUBE" ), QString( "Edgeless Safety Cube" ), ITEM_PROPERTY_CUBE_TYPE, QString( "3" ) },
	{ QString( "ITEM_CUBE" ), QString( "Franken Cube" ), ITEM_PROPERTY_CUBE_TYPE, QString( "4" ) },
	{ QString( "ITEM_TBEAM" ), QString( "Tractor Beam" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_CATAPULT" ), QString( "Faith Plate" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_LIGHT_BRIDGE" ), QString( "Light Bridge" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_BARRIER_HAZARD" ), QString( "Fizzler" ), ITEM_PROPERTY_BARRIER_HAZARD_TYPE, QString( "0" ) },
	{ QString( "ITEM_BARRIER_HAZARD" ), QString( "Laser Field" ), ITEM_PROPERTY_BARRIER_HAZARD_TYPE, QString( "1" ) },
	{ QString( "ITEM_BARRIER" ), QString( "Glass" ), ITEM_PROPERTY_BARRIER_TYPE, QString( "0" ) },
	{ QString( "ITEM_BARRIER" ), QString( "Grating" ), ITEM_PROPERTY_BARRIER_TYPE, QString( "1" ) },
	{ QString( "ITEM_PISTON_PLATFORM" ), QString( "Piston Platform" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_RAIL_PLATFORM" ), QString( "Rail Platform" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_LASER_EMITTER_CENTER" ), QString( "Laser Emitter" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_LASER_EMITTER_OFFSET" ), QString( "Laser Emitter" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_LASER_CATCHER_CENTER" ), QString( "Laser Catcher" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_LASER_CATCHER_OFFSET" ), QString( "Laser Catcher" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_LASER_RELAY_CENTER" ), QString( "Laser Relay" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_LASER_RELAY_OFFSET" ), QString( "Laser Relay" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_PANEL_CLEAR" ), QString( "Glass Panel" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_PANEL_ANGLED" ), QString( "Angled Panel" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_PANEL_FLIP" ), QString( "Flip Panel" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_PANEL_STAIRS" ), QString( "Stairs" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_TURRET" ), QString( "Turret" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_GOO" ), QString( "Goo" ), INVALID_ITEM_PROPERTY, QString( "" ) },
	{ QString( "ITEM_PAINT_SPLAT" ), QString( "Bounce Gel" ), ITEM_PROPERTY_PAINT_TYPE, QString( "0" ) },
	{ QString( "ITEM_PAINT_SPLAT" ), QString( "Speed Gel" ), ITEM_PROPERTY_PAINT_TYPE, QString( "1" ) },
	{ QString( "ITEM_PAINT_SPLAT" ), QString( "Conversion Gel" ), ITEM_PROPERTY_PAINT_TYPE, QString( "2" ) },
	{ QString( "ITEM_PAINT_SPLAT" ), QString( "Cleansing Gel" ), ITEM_PROPERTY_PAINT_TYPE, QString( "3" ) },
	{ QString( "ITEM_DROPPER_CUBE" ), QString( "Weighted Cube Dropper" ), ITEM_PROPERTY_CUBE_TYPE, QString( "0" ) },
	{ QString( "ITEM_DROPPER_CUBE" ), QString( "Companion Cube Dropper" ), ITEM_PROPERTY_CUBE_TYPE, QString( "1" ) },
	{ QString( "ITEM_DROPPER_CUBE" ), QString( "Reflector Cube Dropper" ), ITEM_PROPERTY_CUBE_TYPE, QString( "2" ) },
	{ QString( "ITEM_DROPPER_CUBE" ), QString( "Edgeless Safety Cube Dropper" ), ITEM_PROPERTY_CUBE_TYPE, QString( "3" ) },
	{ QString( "ITEM_DROPPER_CUBE" ), QString( "Franken Cube Dropper" ), ITEM_PROPERTY_CUBE_TYPE, QString( "4" ) },
};

void AddTag( CUtlVector<const char *> &tags, const char *tag )
{
	for ( int i = 0; i < tags.Count(); ++i )
		if ( !V_strcmp( tags[i], tag ) ) return;
	tags.AddToTail( tag );
}

void EnumerateTagsForCurrentPuzzle( CUtlVector<const char *> &tags )
{
	tags.AddToTail( GetMainWindow()->m_puzzle.m_bIsCoop ? "Cooperative" : "Singleplayer" );
	const int count = g_ItemManager.ItemCount();
	for ( int i = 0; i < count; ++i )
	{
		const CEditorItemBase *item = g_ItemManager.GetItemAtIndex( i );
		const QString &type = item->m_pItemData->m_strType;
		for ( const auto &rule : g_ItemsToTags )
		{
			if ( !( rule.strItemType == type ) ) continue;
			if ( type == "ITEM_DROPPER_CUBE" && !( item->GetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED ) == "1" ) ) continue;
			if ( type == "ITEM_TBEAM" && item->GetInputCountForType( CONNECTION_TBEAM_POLARITY ) > 0 )
				AddTag( tags, "Tractor Beam Polarity" );
			if ( rule.propertyType == INVALID_ITEM_PROPERTY || rule.strPropertyValue == item->GetPropertyValue( rule.propertyType ) )
				AddTag( tags, rule.strTag.Get() );
		}
	}
}
