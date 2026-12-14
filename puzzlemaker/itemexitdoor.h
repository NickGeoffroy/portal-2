#pragma once
#include "itemVMFExport.h"

#include "antline_texture_manager.h"
extern bool g_bIsDevPreview;

class CItemBaseDoor : public CEditorItemBase
{
public:
	~CItemBaseDoor() = default;
	int GetInstanceID() const;
	void OnCreated() override;
	void LoadExtraData( CKeyValues * ) override;
	void SaveExtraData( CKeyValues * ) const override;
	void OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) override;
	void CreateSubItems() override;
	bool IsFullyFormed() const override;
	void AddOutput( CEditorItemConnection * ) override;
	void Validate() override;
	void RenderOpaque() override;

protected:
	CItemBaseDoor();
	void Export( ExportLimitData_t &, QString * ) override;
	void RecomputeConnectionPoints() override;
	void RecomputeCollisionVoxels() override;
	virtual int GetNumDoorInstances() const = 0;
	virtual int GetFrameIndex() const = 0;
	virtual const char *GetOtherDoorName() const = 0;
	virtual void VMFInstanceElevators( ExportLimitData_t &, QString * );
	bool IsEnabled() const;
	void TransferConnections();
	void ExportInstance( ExportLimitData_t &, QString *, bool entrance );

private:
	void GetNewInstanceID();
	int m_nInstanceID;
	CItemBaseDoor *m_pOtherDoor;
	bool m_bEnabled;
};

class CItemEntranceDoor : public CItemBaseDoor
{
public:
	void Export( ExportLimitData_t &, QString * ) override;
private:
	int GetNumDoorInstances() const override;
	int GetFrameIndex() const override;
protected:
	const char *GetOtherDoorName() const override { return "ITEM_COOP_ENTRY_DOOR"; }
};

class CItemCoopEntranceDoor : public CItemBaseDoor
{
public:
	void Export( ExportLimitData_t &, QString * ) override;
protected:
	int GetNumDoorInstances() const override { return 1; }
	int GetFrameIndex() const override { return 1; }
	const char *GetOtherDoorName() const override { return "ITEM_ENTRY_DOOR"; }
	void VMFInstanceElevators( ExportLimitData_t &, QString * ) override;
};

class CItemExitDoorBase : public CItemBaseDoor
{
protected:
	CItemExitDoorBase();
	~CItemExitDoorBase();
	int GetFrameIndex() const override;
	void InvalidateTransforms() override;
	void OnWorldChanged() override;
	void ConnectItemToConnectionPoint( CEditorItemBase *, int, int ) override;
	void RenderOpaque() override;
	void Export( ExportLimitData_t &, QString * ) override;
	virtual void DrawExitSignage();
	virtual void ExportDoorSignage( ExportLimitData_t &, QString * );
	bool IsConnectionReady();
	void FindExitSignagePoints();

private:
	bool m_bStartsOpen, m_bInvalidateSignagePoints;
	CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t m_signs[2];
};

class CItemExitDoor : public CItemExitDoorBase
{
protected:
	int GetNumDoorInstances() const override;
	const char *GetOtherDoorName() const override { return "ITEM_COOP_EXIT_DOOR"; }
	void AddInput( CEditorItemConnection *, bool ) override;
	void RemoveInput( CEditorItemConnection * ) override;
};

class CItemCoopExitDoor : public CItemExitDoorBase
{
public:
	void DrawExitSignage() override;
	void ExportDoorSignage( ExportLimitData_t &, QString * ) override {}
protected:
	int GetNumDoorInstances() const override;
	const char *GetOtherDoorName() const override { return "ITEM_EXIT_DOOR"; }
	void AddInput( CEditorItemConnection *, bool ) override;
	void RemoveInput( CEditorItemConnection * ) override;
};

static_assert( sizeof( CItemBaseDoor ) == 528 && sizeof( CItemExitDoorBase ) == 732, "Unexpected Win32 door layout" );
