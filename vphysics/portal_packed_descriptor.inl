// Included by the isolated wrapper's vcollide_parse.cpp.

static_assert( offsetof( fluid_t, params ) == 516, "Portal 2 fluid parser layout changed" );
static_assert( alignof( Vector4D ) == alignof( float ), "Portal 2 uses an unaligned base Vector4D" );

namespace
{
const size_t kPackedHeaderSize = 12;
const size_t kPackedRecordSize = 8;
const unsigned kPackedVersion = 0x100;
const unsigned kStringTableKey = 0xffff;

enum class PackedValue { Integer, Float, Vector, Plane, String, Pair, Ignore };
struct PackedField
{
	const char *name;
	PackedValue type;
};

const PackedField kSolidFields[] = {
	{ "index", PackedValue::Integer }, { "contents", PackedValue::Integer },
	{ "name", PackedValue::String }, { "parent", PackedValue::String },
	{ "mass", PackedValue::Float }, { "surfaceprop", PackedValue::String },
	{ "masscenteroverride", PackedValue::Vector }, { "damping", PackedValue::Float },
	{ "rotdamping", PackedValue::Float }, { "drag", PackedValue::Float },
	{ "rollingdrag", PackedValue::Ignore }, { "inertia", PackedValue::Float },
	{ "rotinertialimit", PackedValue::Float }, { "volume", PackedValue::Float },
};
const PackedField kFluidFields[] = {
	{ "index", PackedValue::Integer }, { "surfaceprop", PackedValue::String },
	{ "damping", PackedValue::Float }, { "surfaceplane", PackedValue::Plane },
	{ "currentvelocity", PackedValue::Vector }, { "contents", PackedValue::Integer },
};
const PackedField kConstraintFields[] = {
	{ "parent", PackedValue::Integer }, { "child", PackedValue::Integer },
	{ "xmin", PackedValue::Float }, { "xmax", PackedValue::Float }, { "xfriction", PackedValue::Float },
	{ "ymin", PackedValue::Float }, { "ymax", PackedValue::Float }, { "yfriction", PackedValue::Float },
	{ "zmin", PackedValue::Float }, { "zmax", PackedValue::Float }, { "zfriction", PackedValue::Float },
};
const PackedField kFrictionFields[] = {
	{ "animfrictionmin", PackedValue::Float }, { "animfrictionmax", PackedValue::Float },
	{ "animfrictiontimein", PackedValue::Float }, { "animfrictiontimeout", PackedValue::Float },
	{ "animfrictiontimehold", PackedValue::Float },
};
const PackedField kCollisionFields[] = {
	{ "selfcollisions", PackedValue::Integer }, { "collisionpair", PackedValue::Pair },
};
const struct
{
	const char *name;
	const PackedField *fields;
	size_t count;
} kPackedBlocks[] = {
	{ "solid", kSolidFields, ARRAYSIZE( kSolidFields ) },
	{ "fluid", kFluidFields, ARRAYSIZE( kFluidFields ) },
	{ "ragdollconstraint", kConstraintFields, ARRAYSIZE( kConstraintFields ) },
	{ "animatedfriction", kFrictionFields, ARRAYSIZE( kFrictionFields ) },
	{ "collisionrules", kCollisionFields, ARRAYSIZE( kCollisionFields ) },
	{ "staticsolid", kSolidFields, ARRAYSIZE( kSolidFields ) },
};

template <typename T>
T ReadPackedValue( const char *bytes )
{
	T value;
	memcpy( &value, bytes, sizeof( value ) );
	return value;
}

bool AppendPackedToken( std::string &text, const char *token, size_t length )
{
	if ( length >= MAX_KEYVALUE || memchr( token, '"', length ) )
		return false;
	text += '"';
	text.append( token, length );
	text += '"';
	return true;
}

bool AppendPackedString( std::string &text, const char *offsets, size_t count,
	const char *strings, size_t size, unsigned index )
{
	if ( index >= count )
		return false;
	const unsigned offset = ReadPackedValue< uint16_t >( offsets + index * 2 );
	if ( offset >= size )
		return false;
	const char *start = strings + offset;
	const char *end = static_cast<const char *>( memchr( start, 0, size - offset ) );
	return end && AppendPackedToken( text, start, end - start );
}

bool AppendPackedNumber( std::string &text, PackedValue type, const char *bytes, size_t available )
{
	char token[128];
	int length;
	if ( available < sizeof( uint32_t ) )
		return false;

	switch ( type )
	{
	case PackedValue::Integer:
		length = snprintf( token, sizeof( token ), "%d", ReadPackedValue< int32_t >( bytes ) );
		break;
	case PackedValue::Pair:
		length = snprintf( token, sizeof( token ), "%d,%d",
			ReadPackedValue< int16_t >( bytes ), ReadPackedValue< int16_t >( bytes + 2 ) );
		break;
	case PackedValue::Vector:
	case PackedValue::Plane:
	{
		const size_t elements = type == PackedValue::Vector ? 3 : 4;
		if ( available < elements * sizeof( float ) )
			return false;
		const float x = ReadPackedValue< float >( bytes );
		const float y = ReadPackedValue< float >( bytes + 4 );
		const float z = ReadPackedValue< float >( bytes + 8 );
		length = elements == 4
			? snprintf( token, sizeof( token ), "%.9g %.9g %.9g %.9g", x, y, z, ReadPackedValue< float >( bytes + 12 ) )
			: snprintf( token, sizeof( token ), "%.9g %.9g %.9g", x, y, z );
		break;
	}
	default:
		length = snprintf( token, sizeof( token ), "%.9g", ReadPackedValue< float >( bytes ) );
		break;
	}
	return length > 0 && static_cast<size_t>( length ) < sizeof( token ) && AppendPackedToken( text, token, length );
}

bool DecodePackedDescription( const char *bytes, size_t size, std::string &text )
{
	if ( size < kPackedHeaderSize || ReadPackedValue< uint32_t >( bytes ) != kPackedVersion )
		return false;
	const size_t recordCount = ReadPackedValue< uint16_t >( bytes + 4 );
	const size_t stringCount = ReadPackedValue< uint16_t >( bytes + 6 );
	const size_t valueSize = ReadPackedValue< uint16_t >( bytes + 8 );
	const size_t valueOffset = ReadPackedValue< uint16_t >( bytes + 10 );
	const size_t stringOffset = kPackedHeaderSize + recordCount * kPackedRecordSize + stringCount * 2;
	if ( valueOffset < stringOffset || valueOffset > size || valueSize > size - valueOffset )
		return false;

	const char *records = bytes + kPackedHeaderSize;
	const char *offsets = records + recordCount * kPackedRecordSize;
	const char *strings = bytes + stringOffset;
	const size_t stringSize = valueOffset - stringOffset;
	const char *values = bytes + valueOffset;
	size_t depth = 0;
	for ( size_t index = 0; index < recordCount; ++index )
	{
		const char *record = records + index * kPackedRecordSize;
		const unsigned kind = ReadPackedValue< uint16_t >( record );
		const unsigned block = ReadPackedValue< uint16_t >( record + 2 );
		const unsigned field = ReadPackedValue< uint16_t >( record + 4 );
		const unsigned value = ReadPackedValue< uint16_t >( record + 6 );
		if ( kind == 2 )
		{
			if ( depth == 0 )
				return false;
			--depth;
			text += "}\n";
			continue;
		}
		if ( kind > 1 || ( kind == 0 && depth == 0 ) )
			return false;

		PackedValue type = PackedValue::String;
		if ( block == kStringTableKey )
		{
			if ( !AppendPackedString( text, offsets, stringCount, strings, stringSize, field ) )
				return false;
		}
		else
		{
			if ( block >= ARRAYSIZE( kPackedBlocks ) )
				return false;
			const auto &definition = kPackedBlocks[block];
			if ( kind == 0 && field >= definition.count )
				return false;
			const char *name = kind == 1 ? definition.name : definition.fields[field].name;
			if ( kind == 0 )
			{
				type = definition.fields[field].type;
				if ( type == PackedValue::Ignore )
					continue;
			}
			if ( !AppendPackedToken( text, name, strlen( name ) ) )
				return false;
		}

		if ( kind == 1 )
		{
			++depth;
			text += "\n{\n";
			continue;
		}
		text += ' ';
		if ( type == PackedValue::String )
		{
			if ( !AppendPackedString( text, offsets, stringCount, strings, stringSize, value ) )
				return false;
		}
		else if ( value > valueSize || !AppendPackedNumber( text, type, values + value, valueSize - value ) )
		{
			return false;
		}
		text += '\n';
	}
	return depth == 0;
}
}

IVPhysicsKeyParser *CreatePortalPackedParser( const char *bytes, size_t size )
{
	std::string decoded;
	if ( !DecodePackedDescription( bytes, size, decoded ) )
		return nullptr;
	return new CVPhysicsParse( nullptr, true, std::move( decoded ) );
}
