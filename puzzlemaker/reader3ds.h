#pragma once
#include "itemVMFExport.h"

class CUtlBuffer;

// Embedded by value in CPuzzleModel.
class Reader3DS
{
public:
	struct Vertex_t { float x, y, z, u, v; };
	struct Face_t { int a, b, c; };

	Reader3DS();
	bool SetFile( const QString &path );
	bool ReadFile();
	void UnloadFile();
	int TriArraySize();
	Vertex_t VertexCoordsAt( int index );
	QVector3D VertexPosAt( int index );
	Face_t FaceAt( int index );

private:
	friend class CPuzzleModel;
	bool ParseChunk();
	void CloseFile();

	// Keep the two original file and stream pointer slots. CUtlBuffer
	// supplies both storage and the read cursor.
	CUtlBuffer *file;
	void *reserved;
	QVector<float> x, y, z, u, v;
	QVector<unsigned short> a, b, c;
	unsigned version;
};
static_assert( sizeof( Reader3DS ) == 0xac, "Win32 selection mesh layout" );
