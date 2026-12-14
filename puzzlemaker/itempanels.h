#pragma once
#include "itemVMFExport.h"
#include "brushcreation.h"

enum AngledPanelType_t { ANGLED_PANEL_90, ANGLED_PANEL_60, ANGLED_PANEL_45, ANGLED_PANEL_30, ANGLED_PANEL_TYPE_COUNT };

Orientation_t NormalSurface( const IntVector3D & );

inline IntVector3D PanelSurfaceOrigin( IntVector3D behind, IntVector3D normal )
{
	behind *= 128;
	normal *= 64;
	return behind + IntVector3D( 64, 64, 64 ) + normal;
}

class CItemAngledPanel : public CEditorItemBase
{
public:
	CItemAngledPanel();
	~CItemAngledPanel();
	bool CanSurfaceChangePortalability() const override;
	void Validate() override;
	void AddInput( CEditorItemConnection *, bool ) override;
	void RemoveInput( CEditorItemConnection * ) override;
	void RenderOpaque() override;
	bool ItemSurfaceBetweenVoxels( const IntVector3D &, const IntVector3D &, float &, int ) const override;
	void OnCreated() override;
	void OnPortalabilityChanged() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void RenderPickingHelpers() override;
	void OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) override;
	void Export( ExportLimitData_t &, QString * ) override;
	void RecomputeCollisionVoxels() override;

private:
	bool IsPanelOnPortableSurface();
	void SetPortalable( bool );
	int GetModelIndex();
	bool ValidSurface() const;
	void SetAnimationName();
	void CreateAngledPanelBrush( ExportLimitData_t &, QString * );
};

class CItemPanelFlip : public CEditorItemBase
{
public:
	CItemPanelFlip();
	~CItemPanelFlip();
	void OnUpdate() override;
	void Export( ExportLimitData_t &, QString * ) override;
	void RecomputeCollisionVoxels() override;

private:
	bool IsPanelOnPortableSurface();
	bool m_bShowTarget;
};

static_assert( sizeof( CItemAngledPanel ) == 516 && sizeof( CItemPanelFlip ) == 520, "Unexpected Win32 panel layout" );
