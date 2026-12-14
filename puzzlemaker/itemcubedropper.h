#pragma once
#include "itembasedropper.h"

class CItemCubeDropper : public CItemBaseDropper
{
public:
	CItemCubeDropper();
	~CItemCubeDropper();
	void AddInput( CEditorItemConnection *, bool ) override;
	bool IsFullyFormed() const override;
	CEditorItemBase *GetPartner() override;
	void Copy( const CEditorItemBase * ) override;
	void SetValidPos( const IntVector3D &, const IntVector3D & ) override;
	void OnMoveStart() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnMoveEnd() override;
	void RenderOpaque() override;
	void RenderIcons() override;
	void Validate() override;
	void AnimationEvent( AnimationAction_t ) override;
	void LoadExtraData( CKeyValues * ) override;
	void OnPreExport() override;
	void OnPostExport() override;
	void Export( ExportLimitData_t &, QString * ) override;
	void OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) override;
	void CreateSubItems() override;
protected:
	void CopyItemData( const CEditorItemBase * ) override;
	void CheckValidStartingState() override;
private:
	CEditorItemBase *m_pCube;
	bool m_bVisible;
};

static_assert( sizeof( CItemCubeDropper ) == 528, "Unexpected Win32 cube dispenser layout" );
