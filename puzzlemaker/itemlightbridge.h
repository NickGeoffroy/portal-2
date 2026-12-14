#pragma once
#include "itemVMFExport.h"

class CItemLightBridge : public CEditorItemBase
{
public:
	CItemLightBridge();
	~CItemLightBridge();
	void OnDeleted() override;
	void OnUnDeleted() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnUpdate() override;
	void OnWorldChanged() override;
	void Validate() override;
	void AddInput( CEditorItemConnection *, bool ) override;
	void RemoveInput( CEditorItemConnection * ) override;
	bool ItemSurfaceBetweenVoxels( const IntVector3D &, const IntVector3D &, float &, int ) const override;
	void RenderTranslucent() override;
	void RenderPickingHelpers() override;

protected:
	float GetSurfaceOffset() const;
	void RenderBridgeSurface() const;
	void RecomputeCollisionVoxels() override;
	IntVector3D m_ivAcrossPos;
};

static_assert( sizeof( CItemLightBridge ) == 528, "Unexpected Win32 light bridge layout" );
