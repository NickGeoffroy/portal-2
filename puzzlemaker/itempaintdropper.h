#pragma once
#include "itembasedropper.h"

enum PaintFlowType_t { PAINT_FLOW_LIGHT, PAINT_FLOW_MEDIUM, PAINT_FLOW_HEAVY, PAINT_FLOW_DRIP, PAINT_FLOW_BOMB };
int GetNumBlobsPerSecond( PaintFlowType_t );
int GetAmbientSoundIndex( PaintFlowType_t );

class CItemPaintDropper;

class CItemPaintSplat : public CEditorItemBase
{
	friend class CItemPaintDropper;
public:
	CItemPaintSplat();
	~CItemPaintSplat();
	void Copy( const CEditorItemBase * ) override;
	bool IsFullyFormed() const override;
	CEditorItemBase *GetPartner() override;
	void OnMoveStart() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnMoveEnd() override;
	void OnWorldChanged() override;
	void AddOutput( CEditorItemConnection * ) override;
	void OnDeleted() override;
	void OnUnDeleted() override;
	void RenderOpaque() override;
	void Export( ExportLimitData_t &, QString * ) override;
	void OnPreExport() override;
	void OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) override;
	bool ShouldHighlightValidPlacementSurface( const IntVector3D &, const IntVector3D & ) override;
	void SetGroupValidPos( const IntVector3D &, const IntVector3D & ) override;
	void Validate() override;
	void CreateSubItems() override;
	void RecomputeCollisionVoxels() override;

protected:
	void CopyItemData( const CEditorItemBase * ) override;

private:
	void RememberDropper();
	void GetPredictedDropperPosition( IntVector3D &, IntVector3D & );
	bool IsSurfaceInValidWallPaintDropperRange( const IntVector3D &, const IntVector3D & );
	void MoveDropper();

	CItemPaintDropper *m_pDropper;
	IntVector3D m_ivPreviousDropperPos, m_ivPreviousDropperUp;
};

class CItemPaintDropper : public CItemBaseDropper
{
	friend class CItemPaintSplat;
public:
	CItemPaintDropper();
	~CItemPaintDropper();
	void Copy( const CEditorItemBase * ) override;
	bool IsFullyFormed() const override;
	CEditorItemBase *GetPartner() override;
	void OnMoveStart() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnWorldChanged() override;
	void OnMoveEnd() override;
	void RecomputeBlobSpeed();
	void SetGroupValidPos( const IntVector3D &, const IntVector3D & ) override;
	void RenderOpaque() override;
	void RenderTranslucent() override;
	void RenderIcons() override;
	void CreateSubItems() override;
	void AddInput( CEditorItemConnection *, bool ) override;
	void RemoveInput( CEditorItemConnection * ) override;
	void OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) override;
	void Validate() override;
	bool ShouldHighlightValidPlacementSurface( const IntVector3D &, const IntVector3D & ) override;
	void LoadExtraData( CKeyValues * ) override;
	void OnPreExport() override;
	void OnPostExport() override;
	void Export( ExportLimitData_t &, QString * ) override;

protected:
	void CopyItemData( const CEditorItemBase * ) override;

private:
	void RememberSplat();
	void GetPredictedPaintSplat( IntVector3D &, IntVector3D &, bool wall );
	float GetMaxBlobSpeed();
	float GetBombSpeed();
	void MoveSplat();
	bool IsValidSurfaceForWallPaintDropper( const IntVector3D &, const IntVector3D & );
	void CreateCatapultTrigger( const QString &, const QString &, ExportLimitData_t &, QString * );

	CItemPaintSplat *m_pPaintSplat;
	CEditorItemBase *m_pPlacementHelper;
	bool m_bShouldRecomputeSpeed;
	float m_flMaxBlobSpeed, m_flTotalTime;
	IntVector3D m_ivPreviousSplatPos, m_ivPreviousSplatUp;
};

void SetPaintExportType( CEditorItemBase *item );
static_assert( sizeof( CItemPaintDropper ) == 564 && sizeof( CItemPaintSplat ) == 544, "Unexpected Win32 paint layout" );
