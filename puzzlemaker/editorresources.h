#pragma once

#include "reader3ds.h"

#include "materialsystem/materialsystemutil.h"
#include "iclientrenderable.h"

class CPuzzleModel : public CDefaultClientRenderable
{
public:
	CPuzzleModel( const char *, bool );
	~CPuzzleModel() override;
	const Vector &GetRenderOrigin() override;
	const QAngle &GetRenderAngles() override;
	const model_t *GetModel() const override;
	bool ShouldDraw() override;
	int DrawModel( int, const RenderableInstance_t & ) override;
	const matrix3x4_t &RenderableToWorldTransform() override;
	void GetRenderBounds( Vector &, Vector & ) override;
	void GetRenderBoundsWorldspace( Vector &, Vector & ) override;
	bool SetupBones( matrix3x4a_t *, int, int, float ) override;

	void Render( bool wireframe, int sequence, float cycle );
	bool LoadModel();
	void UnloadModel();
	bool IsValid() const;
	void AddQuad( const Vector &, const Vector &, const Vector &, const Vector & );
	float GetSequenceCycleRate( int );
	bool IsSequenceLooping( int );

private:
	QString m_path;
	bool m_selection, m_handle, m_resolve, m_loaded;
	Vector m_origin;
	QAngle m_angles;
	int m_sequence;
	float m_cycle;
	const model_t *m_model;
	studiohwdata_t *m_hardware;
	CStudioHdr m_studio;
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
