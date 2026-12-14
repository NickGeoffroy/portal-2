// Included after the packed descriptor reader in vcollide_parse.cpp.

namespace
{
template <typename T>
void AppendPackedBytes( std::string &bytes, T value )
{
	bytes.append( reinterpret_cast<const char *>( &value ), sizeof( value ) );
}

bool ParsePackedInteger( const char *&token, int32_t &value )
{
	char *end;
	const long long parsed = strtoll( token, &end, 10 );
	if ( end == token || parsed < INT32_MIN || parsed > INT32_MAX )
		return false;
	token = end;
	value = static_cast<int32_t>( parsed );
	return true;
}

const char *SkipPackedWhitespace( const char *token )
{
	while ( *token && static_cast<unsigned char>( *token ) <= ' ' )
		++token;
	return token;
}

class PackedDescriptionWriter
{
public:
	bool Write( const char *text, std::string &output );

private:
	uint16_t AddString( const char *text );
	bool AddNumber( PackedValue type, const char *text, uint16_t &offset );
	void AddRecord( uint16_t kind, uint16_t block, uint16_t field = 0, uint16_t value = 0 );

	std::string m_records;
	std::string m_stringOffsets;
	std::string m_strings;
	std::string m_values;
	CUtlVector<uint16_t> m_blocks;
};

uint16_t PackedDescriptionWriter::AddString( const char *text )
{
	for ( size_t i = 0; i < m_stringOffsets.size(); i += sizeof( uint16_t ) )
	{
		const uint16_t offset = ReadPackedValue<uint16_t>( m_stringOffsets.data() + i );
		if ( !strcmp( m_strings.c_str() + offset, text ) )
			return static_cast<uint16_t>( i / sizeof( uint16_t ) );
	}
	const uint16_t index = static_cast<uint16_t>( m_stringOffsets.size() / sizeof( uint16_t ) );
	AppendPackedBytes( m_stringOffsets, static_cast<uint16_t>( m_strings.size() ) );
	m_strings.append( text, strlen( text ) + 1 );
	return index;
}

bool PackedDescriptionWriter::AddNumber( PackedValue type, const char *text, uint16_t &offset )
{
	std::string bytes;
	if ( type == PackedValue::Integer || type == PackedValue::Pair )
	{
		int32_t first;
		if ( !ParsePackedInteger( text, first ) )
			return false;
		if ( type == PackedValue::Integer )
			AppendPackedBytes( bytes, first );
		else
		{
			text = SkipPackedWhitespace( text );
			int32_t second;
			if ( *text++ != ',' || !ParsePackedInteger( text, second )
				|| first < INT16_MIN || first > INT16_MAX || second < INT16_MIN || second > INT16_MAX )
				return false;
			AppendPackedBytes( bytes, static_cast<int16_t>( first ) );
			AppendPackedBytes( bytes, static_cast<int16_t>( second ) );
		}
	}
	else
	{
		const int count = type == PackedValue::Plane ? 4 : ( type == PackedValue::Vector ? 3 : 1 );
		for ( int i = 0; i < count; ++i )
		{
			char *end;
			const float value = strtof( text, &end );
			if ( end == text || !IsFinite( value ) )
				return false;
			AppendPackedBytes( bytes, value );
			text = end;
		}
	}
	if ( *SkipPackedWhitespace( text ) )
		return false;

	for ( size_t i = 0; i + bytes.size() <= m_values.size(); i += sizeof( uint32_t ) )
	{
		if ( !memcmp( m_values.data() + i, bytes.data(), bytes.size() ) )
		{
			offset = static_cast<uint16_t>( i );
			return true;
		}
	}
	offset = static_cast<uint16_t>( m_values.size() );
	m_values += bytes;
	return true;
}

void PackedDescriptionWriter::AddRecord( uint16_t kind, uint16_t block, uint16_t field, uint16_t value )
{
	AppendPackedBytes( m_records, kind );
	AppendPackedBytes( m_records, block );
	AppendPackedBytes( m_records, field );
	AppendPackedBytes( m_records, value );
}

bool PackedDescriptionWriter::Write( const char *text, std::string &output )
{
	const char *end = text + strlen( text );
	char key[MAX_KEYVALUE + 1], value[MAX_KEYVALUE + 1];
	bool quoted;
	while ( ( text = ParseFile( text, key, &quoted ) ) != nullptr )
	{
		if ( text > end || strlen( key ) >= MAX_KEYVALUE )
			return false;
		if ( !quoted && !strcmp( key, "}" ) )
		{
			if ( m_blocks.Count() == 0 )
				return false;
			AddRecord( 2, m_blocks.Tail() );
			m_blocks.RemoveMultipleFromTail( 1 );
		}
		else
		{
			if ( ( !quoted && !strcmp( key, "{" ) )
				|| !( text = ParseFile( text, value, &quoted ) ) || text > end || strlen( value ) >= MAX_KEYVALUE )
				return false;
			if ( !quoted && !strcmp( value, "{" ) )
			{
				uint16_t block = kStringTableKey;
				for ( uint16_t i = 0; i < ARRAYSIZE( kPackedBlocks ); ++i )
				{
					if ( !Q_stricmp( kPackedBlocks[i].name, key ) )
					{
						block = i;
						break;
					}
				}
				AddRecord( 1, block, block == kStringTableKey ? AddString( key ) : 0 );
				m_blocks.AddToTail( block );
			}
			else
			{
				if ( m_blocks.Count() == 0 || ( !quoted && !strcmp( value, "}" ) ) )
					return false;
				uint16_t block = m_blocks.Tail();
				uint16_t field = 0;
				PackedValue type = PackedValue::String;
				if ( block != kStringTableKey )
				{
					const auto &definition = kPackedBlocks[block];
					while ( field < definition.count && Q_stricmp( definition.fields[field].name, key ) )
						++field;
					if ( field == definition.count )
						block = kStringTableKey;
					else
						type = definition.fields[field].type;
				}
				if ( block == kStringTableKey )
					field = AddString( key );
				uint16_t encoded;
				if ( type == PackedValue::String )
					encoded = AddString( value );
				else if ( !AddNumber( type, value, encoded ) )
					return false;
				AddRecord( 0, block, field, encoded );
			}
		}
		if ( kPackedHeaderSize + m_records.size() + m_stringOffsets.size() + m_strings.size() + m_values.size() > UINT16_MAX )
			return false;
	}
	if ( m_records.empty() || m_blocks.Count() )
		return false;

	const size_t stringsEnd = kPackedHeaderSize + m_records.size() + m_stringOffsets.size() + m_strings.size();
	const size_t padding = ( 4 - stringsEnd % 4 ) % 4;
	const size_t valuesStart = stringsEnd + padding;
	if ( valuesStart + m_values.size() > UINT16_MAX )
		return false;

	AppendPackedBytes( output, static_cast<uint32_t>( kPackedVersion ) );
	AppendPackedBytes( output, static_cast<uint16_t>( m_records.size() / kPackedRecordSize ) );
	AppendPackedBytes( output, static_cast<uint16_t>( m_stringOffsets.size() / sizeof( uint16_t ) ) );
	AppendPackedBytes( output, static_cast<uint16_t>( m_values.size() ) );
	AppendPackedBytes( output, static_cast<uint16_t>( valuesStart ) );
	output += m_records;
	output += m_stringOffsets;
	output += m_strings;
	output.append( padding, '\0' );
	output += m_values;
	return true;
}
}

void LoadPortalCollisionDescription( vcollide_t &model, const char *bytes, size_t size, bool swap )
{
	if ( size >= sizeof( uint32_t ) && ReadPackedValue<uint32_t>( bytes ) == kPackedVersion )
	{
		model.isPacked = true;
		model.descSize = size <= UINT16_MAX ? static_cast<uint16_t>( size ) : 0;
	}
	else if ( size && !swap )
	{
		const char *terminator = static_cast<const char *>( memchr( bytes, 0, size ) );
		const std::string text( bytes, terminator ? terminator - bytes : size );
		std::string packed;
		if ( PackedDescriptionWriter().Write( text.c_str(), packed ) )
		{
			model.pKeyValues = new char[packed.size()];
			memcpy( model.pKeyValues, packed.data(), packed.size() );
			model.isPacked = true;
			model.descSize = static_cast<uint16_t>( packed.size() );
			return;
		}
	}
	model.pKeyValues = new char[size + 1];
	memcpy( model.pKeyValues, bytes, size );
	model.pKeyValues[size] = '\0';
}
