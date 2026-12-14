#pragma once
#include "itemVMFExport.h"

class CItemPistonPlatformExtent;
extern const float g_flPlatformHandleOffset;

class CItemPistonPlatform : public CEditorItemBase
{
public:
	CItemPistonPlatform();
	~CItemPistonPlatform();
	bool IsFullyFormed() const override;
	void OnDeleted() override;
	void OnMoveStart() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnMoveEnd() override;
	bool IsEndBelowStart() const;
	bool AnyPartOfPlatformSelected() const;
	bool ItemSurfaceBetweenVoxels( const IntVector3D &, const IntVector3D &, float &, int ) const override;
	void CopyItemData( const CEditorItemBase * ) override;
	void AddOutput( CEditorItemConnection * ) override;
	void RenderOpaque() override;
	void RenderPickingHelpers() override;
	void RenderGhost() override;
	void RenderTranslucent() override;
	void Validate() override;
	void CreateSubItems() override;
	void OnPreExport() override;

protected:
	bool ShouldHighlight() const override;
	void RecomputeCollisionVoxels() override;

private:
	void UpdateExtentDistances( int &, int &, const IntVector3D &, const IntVector3D & ) const;
	void UpdateExtentPosition( int, int, bool );
	void GetMinAndMaxHeight( int &, int & );
	void RenderHandles();
	bool m_bIsMoving;
	int m_nStartOffset, m_nEndOffset;
	CItemPistonPlatformExtent *m_pStartHandle, *m_pEndHandle;
};

class CItemPistonPlatformExtent : public CEditorItemBase
{
public:
	CItemPistonPlatformExtent();
	~CItemPistonPlatformExtent();
	void SetEnd( bool );
	bool IsEnd();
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
	void SaveExtraData( CKeyValues * ) const override;
	void LoadExtraData( CKeyValues * ) override;
	void RenderOpaque() override;
	void RenderTranslucent() override;
	void RenderGhost() override;

private:
	bool InvalidVoxel( IntVector3D ) const;
	void RenderModel();
	CItemPistonPlatform *m_pPlatform;
	bool m_bEnd;
};

static_assert( sizeof( CItemPistonPlatform ) == 536 && sizeof( CItemPistonPlatformExtent ) == 524,
	"Unexpected Win32 piston platform layout" );
