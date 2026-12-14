#pragma once
#include "itemVMFExport.h"

class CItemCatapultTarget;

class CItemCatapult : public CEditorItemBase
{
	friend class CItemCatapultTarget;
	void MoveTarget();
	void CreateCatapultTarget();
	void RenderArc();
	float GetCatapultSpeed( float height, bool player );
	void CreateCatapultTriggerTarget( const QString &, const QString &, ExportLimitData_t &, QString * );
	void CreateCatapultTriggerHelper( const QString &, const QString &, ExportLimitData_t &, QString * );
protected:
	void CopyItemData( const CEditorItemBase * ) override;
public:
	CItemCatapult();
	~CItemCatapult();
	bool IsFullyFormed() const override;
	CEditorItemBase *GetPartner() override;
	void AddOutput( CEditorItemConnection * ) override;
	void Validate() override;
	void OnDeleted() override;
	void OnMoveStart() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnMoveEnd() override;
	void OnUpdate() override;
	void OnWorldChanged() override;
	void OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) override;
	void SaveExtraData( CKeyValues * ) const override;
	void LoadExtraData( CKeyValues * ) override;
	void RenderTranslucent() override;
	void RenderGhost() override;
	void Export( ExportLimitData_t &, QString * ) override;
	void AdjustCatapultWithHeight( float *height );
	QVector3D GetCatapultHandlePosition();
	float ComputeCatapultApexHeightFromHandle( const QVector3D & );

	CItemCatapultTarget *m_pTarget;
	float m_flCatapultHeight, m_flPreviousCatapultHeight;
};

class CItemCatapultTarget : public CEditorItemBase
{
public:
	CItemCatapultTarget();
	~CItemCatapultTarget();
	void AddInput( CEditorItemConnection *, bool ) override;
	bool IsFullyFormed() const override;
	CEditorItemBase *GetPartner() override;
	void OnDeleted() override;
	void OnMoveStart() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnMoveEnd() override;
	void OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) override;
	void Validate() override;
	void Export( ExportLimitData_t &, QString * ) override;
	void CopyItemData( const CEditorItemBase * ) override;

private:
	void CreateCatapult();
	CItemCatapult *m_pCatapult;
};

bool IsSurfaceOppositeToItem( const IntVector3D &pos, const IntVector3D &normal, CEditorItemBase *item );

static_assert( sizeof( CItemCatapultTarget ) == 520 && sizeof( CItemCatapult ) == 528, "Unexpected Win32 catapult layout" );
