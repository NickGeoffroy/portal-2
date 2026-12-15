#pragma once

#include "reader3ds.h"

class CStudioHdr;
struct model_t;
#include "materialsystem/materialsystemutil.h"

// Model construction and rendering still use the Win32 backend.
class CPuzzleModel
{
public:
	CPuzzleModel( const char *, bool );
	bool LoadModel();
	void UnloadModel();
	bool IsValid() const;
	void AddQuad( const Vector &, const Vector &, const Vector &, const Vector & );
	float GetSequenceCycleRate( int );
	bool IsSequenceLooping( int );

private:
	CStudioHdr &Studio() const;
	alignas(8) unsigned char renderable[12];
	QString m_path;
	bool m_selection, m_prop, m_resolve, m_loaded;
	Vector m_origin;
	QAngle m_angles;
	int m_sequence;
	float m_cycle;
	const model_t *m_model;
	void *m_modelState;
	alignas(4) mutable unsigned char m_studio[0x64];
	Reader3DS m_mesh;
};

class CPuzzleTexture
{
public:
	CPuzzleTexture( const char *, bool );
	virtual ~CPuzzleTexture();
	bool LoadTexture();
	void UnloadTexture();
	IMaterial *GetMaterial();

private:
	QString m_path;
	bool m_resolve;
	CMaterialReference m_unlit, m_lit;
};

static_assert( sizeof( CPuzzleModel ) == 0x158 && sizeof( CPuzzleTexture ) == 0x20,
	"Win32 resource allocation sizes" );
