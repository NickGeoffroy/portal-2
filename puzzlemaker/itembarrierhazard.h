#pragma once
#include "itemVMFExport.h"

class CItemBarrierHazardExtent;
bool GetPosInAdjacentLine( const IntVector3D &, const IntVector3D &, const IntVector3D &, IntVector3D & );

class CItemBarrierHazard : public CEditorItemBase
{
public:
	CItemBarrierHazard();
	~CItemBarrierHazard();
	bool IsFullyFormed() const override;
	void OnDeleted() override;
	void OnCreated() override;
	void LoadExtraData( CKeyValues * ) override;
	void SetValidPos( const IntVector3D &, const IntVector3D & ) override;
	void OnMoveStart() override;
	void OnMoveEnd() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) override;
	void CopyItemData( const CEditorItemBase * ) override;
	void AddOutput( CEditorItemConnection * ) override;
	void RemoveInput( CEditorItemConnection * ) override;
	void CreateSubItems() override;
	void Validate() override;
	void RenderGhost() override;
	void RenderTranslucent() override;
	void Export( ExportLimitData_t &, QString * ) override;
	void UpdateExtentDistances( int &, int &, const IntVector3D & ) const;
	void GetExtentsInLine( const IntVector3D &, IntVector3D &, IntVector3D & );
	bool IsPosOnExtents( const IntVector3D &, IntVector3D & );
	bool ShouldRenderHandles();

protected:
	void SetConfig( int ) override;
	void RecomputeCollisionVoxels() override;
	bool ShouldHighlight() const override;

private:
	struct ExtentsInLine_t { IntVector3D m_ivBottom, m_ivTop; };
	IntVector3D GetAbsRight();
	void UpdateExtentPositions( int, int, bool );
	void GetAllExtents( QVector<ExtentsInLine_t> & );
	void SetHazardType( const QString & );
	bool AnyPartOfBarrierHazardSelected() const;
	void RenderHandleLines( bool );
	void RenderPlanes( bool );
	void CreateHazardModel( const QString &, const QVector3D &, const IntVector3D &, ExportLimitData_t &, QString * );
	void CreateHazardEntities( const QString &, const IntVector3D &, const IntVector3D &, const IntVector3D &,
		const IntVector3D &, const IntVector3D &, ExportLimitData_t &, QString * );
	void CreateFizzlerEntities( const QString &, const IntVector3D &, const IntVector3D &, const IntVector3D &,
		const IntVector3D &, const IntVector3D &, ExportLimitData_t &, QString * );
	void CreateLaserFieldEntities( const QString &, const IntVector3D &, const IntVector3D &, const IntVector3D &,
		const IntVector3D &, const IntVector3D &, ExportLimitData_t &, QString * );
	int m_nUpDist, m_nDownDist;
	bool m_bIsMoving;
	int m_eHazardType;
	CItemBarrierHazardExtent *m_pUpExtent, *m_pDownExtent;
};

class CItemBarrierHazardExtent : public CEditorItemBase
{
public:
	CItemBarrierHazardExtent();
	~CItemBarrierHazardExtent();
	bool IsFullyFormed() const override;
	void SetValidPos( const IntVector3D &, const IntVector3D & ) override;
	void OnMoveStart() override;
	void OnMoveEnd() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnUpdate() override;
	void OnWorldChanged() override;
	void AddInput( CEditorItemConnection *, bool ) override;
	void RenderOpaque() override;
	void RenderTranslucent() override;
	void RenderGhost() override;
	void RenderPickingHelpers() override;
	QVector3D GetRenderPos();

private:
	friend class CItemBarrierHazard;
	void UpdateRenderPos();
	void RenderModel();
	CItemBarrierHazard *m_pHazard;
	QVector3D m_vRenderPos;
};

static_assert( sizeof( CItemBarrierHazard ) == 540 && sizeof( CItemBarrierHazardExtent ) == 532,
	"Unexpected Win32 field layout" );
