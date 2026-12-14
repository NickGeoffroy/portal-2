#pragma once
#include "itemVMFExport.h"

class CItemRailPlatformExtent;

class CItemRailPlatform : public CEditorItemBase
{
public:
	CItemRailPlatform();
	~CItemRailPlatform();
	bool IsFullyFormed() const override;
	void OnDeleted() override;
	void OnMoveStart() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnMoveEnd() override;
	IntVector3D GetExtendedAxis() const;
	bool AnyPartOfPlatformSelected() const;
	bool ItemSurfaceBetweenVoxels( const IntVector3D &, const IntVector3D &, float &, int ) const override;
	void CopyItemData( const CEditorItemBase * ) override;
	void AddOutput( CEditorItemConnection * ) override;
	void RenderOpaque() override;
	void RenderPickingHelpers() override;
	void OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) override;
	void Export( ExportLimitData_t &, QString * ) override;
	void Validate() override;
	void CreateSubItems() override;
	void OnPreExport() override;

protected:
	void SetConfig( int ) override;
	void RecomputeConnectionPoints() override;
	bool ShouldHighlight() const override;
	void RecomputeCollisionVoxels() override;

private:
	bool HasExtents() const;
	void UpdateExtentDistances( int *, const IntVector3D & ) const;
	void UpdateExtentPosition( int *, bool );
	void GetMinsMaxs( IntVector3D &, IntVector3D & ) const;
	void ExportRail( int, const QString &, const IntVector3D &, const IntVector3D &,
		ExportLimitData_t &, QString *, bool ) const;
	void AddTransformedConnectionPoints( QVector<CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t> &,
		const IntVector3D &, const QVector3D &, const QVector3D &, const IntVector3D & );
	CItemRailPlatformExtent *m_pHandles[4];
	int m_nOffsets[4];
	bool m_bIsMoving;
};

class CItemRailPlatformExtent : public CEditorItemBase
{
public:
	CItemRailPlatformExtent();
	~CItemRailPlatformExtent();
	void AddInput( CEditorItemConnection *, bool ) override;
	bool IsFullyFormed() const override;
	void OnMoveStart() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnMoveEnd() override;
	void OnWorldChanged() override;
	void Validate() override;
	void SetValidPos( const IntVector3D &, const IntVector3D & ) override;
	void RenderPickingHelpers() override;
	void RenderOpaque() override;
	void RenderTranslucent() override;
	void RenderGhost() override;

private:
	bool InvalidVoxel( const IntVector3D & ) const;
	void RenderModel();
	CItemRailPlatform *m_pPlatform;
	bool m_bEnd;
};

static_assert( sizeof( CItemRailPlatform ) == 552 && sizeof( CItemRailPlatformExtent ) == 524,
	"Unexpected Win32 rail platform layout" );
