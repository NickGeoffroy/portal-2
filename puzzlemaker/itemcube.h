#pragma once
#include "itemcubedropper.h"

enum CubeType_t { CUBE_STANDARD, CUBE_COMPANION, CUBE_REFLECTOR, CUBE_SPHERE, CUBE_FRANKENTURRET };

class CItemCube : public CEditorItemBase
{
public:
	CItemCube();
	~CItemCube();
	void Copy( const CEditorItemBase * ) override;
	bool IsFullyFormed() const override;
	void OnDeleted() override;
	void OnUnDeleted() override;
	void QueueAnimation( AnimationSequence_t ) override;
	void SetAnimation( AnimationSequence_t ) override;
	void AddOutput( CEditorItemConnection * ) override;
	CEditorItemBase *GetPartner() override;
	void RenderOpaque() override;
	void RenderTranslucent() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnUpdate() override;
	void OnWorldChanged() override;
	void Validate() override;
	void LoadExtraData( CKeyValues * ) override;
	HandleType_t GetHandleType() const override;
	void Export( ExportLimitData_t &, QString * ) override;
	void OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) override;
	void CreateSubItems() override;
	void RecomputeCollisionVoxels() override;

private:
	AnimationSequence_t RemapAnimation( AnimationSequence_t ) const;
	CubeType_t GetCubeType() const;
	CItemCubeDropper *CreateCubeDropper();
	void MoveDropper();
	void FindLandingVoxel();
	void RenderBox();
	void RenderRedirectionLine();
	void RenderLineFromDropperToBox();

	CItemCubeDropper *m_pDropper;
	bool m_bDropperEnabled;
	IntVector3D m_ivLandingVoxel;
	float m_flLandingOffset;
	bool m_bLandsEarly;
	CEditorItemFactory::OccupiedVoxel m_fallingCollisionTestVoxels[4];
};

static_assert( sizeof( CItemCube ) == 720 && sizeof( CollisionEntry_t ) == 8, "Unexpected Win32 cube layout" );
