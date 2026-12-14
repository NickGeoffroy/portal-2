#pragma once
#include "itemVMFExport.h"

class CItemBarrierExtent;
enum VoxelSideBarrierState_t : int;

class CItemBarrierAnchor : public CEditorItemBase
{
public:
	CItemBarrierAnchor();
	~CItemBarrierAnchor();
	bool IsFullyFormed() const override;
	void OnDeleted() override;
	void OnWorldChanged() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void CopyItemData( const CEditorItemBase * ) override;
	void AddOutput( CEditorItemConnection * ) override;
	void Validate() override;
	void CreateSubItems() override;
	bool VoxelWithinExtents( const IntVector3D & ) const;
	bool ItemSurfaceBetweenVoxels( const IntVector3D &, const IntVector3D &, float &, int ) const override;
	void RenderOpaque() override;
	void RenderGhost() override;
	void RenderTranslucent() override;
	void RenderPickingHelpers() override;
	void Export( ExportLimitData_t &, QString * ) override;
	static void ExportAllFrames( QString * );

protected:
	void SetConfig( int ) override;

private:
	friend class BarrierProbe;
	void RecomputeCollisionVoxels() override;
	bool ShouldHighlight() const override;
	virtual VoxelSideBarrierState_t GetBarrierType() const;
	bool IsGlass() const;
	bool HasExtents() const;
	bool AnyPartOfBarrierSelected() const;
	void GetExtentDistances( int *, const IntVector3D & ) const;
	void UpdateExtentPositions( int *, bool );
	void UpdateExtentBounds();
	int GetHandleIndexWithForward( const IntVector3D & ) const;
	void GetBarrierExtents( IntVector3D &, IntVector3D & ) const;
	float GetOffset() const;
	void RenderLines( bool );
	void RenderFrames();
	void RenderSurface();
	void ExportIndividualBrush( const IntVector3D &, ExportLimitData_t &, QString * );
	void ExportSurfaceBrushes( ExportLimitData_t &, QString * );
	CItemBarrierExtent *m_pHandles[3];
	IntVector3D m_ivMins, m_ivMaxs;
};

class CItemBarrierExtent : public CEditorItemBase
{
public:
	CItemBarrierExtent();
	~CItemBarrierExtent();
	void AddInput( CEditorItemConnection *, bool ) override;
	bool IsFullyFormed() const override;
	void OnMoveStart() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnMoveEnd() override;
	void OnUpdate() override;
	void SetValidPos( const IntVector3D &, const IntVector3D & ) override;
	void RenderPickingHelpers() override;
	void RenderOpaque() override;
	void RenderTranslucent() override;
	void RenderGhost() override;

private:
	void RenderModel();
	CItemBarrierAnchor *m_pAnchor;
};

static_assert( sizeof( CItemBarrierAnchor ) == 552 && sizeof( CItemBarrierExtent ) == 520,
	"Unexpected Win32 barrier layout" );
