#pragma once
#include "itemVMFExport.h"
#include "antline_texture_manager.h"

// The chamber owns the surface. Routing only reads its leading side field.
struct AntLineSurface_t { Orientation_t m_side; };
struct AntLineNode_t
{
	int m_nCost;
	bool m_bProcessed;
	Orientation_t m_fromDir;
	AntLineNode_t *m_pFrom;
	bool m_bAntLineX, m_bAntLineY;
	AntLineNode_t *m_neighborNodes[4];
	AntLineSurface_t *m_pParentSurface;
	QVector3D m_vPos;
};

struct AntLinePath_t
{
	QVector3D m_vStart, m_vEnd;
	Orientation_t m_surfaceSide;
	IndicatorDotType_t m_indicatorDotType;
};

struct SignagePanel_t
{
	void Reset();
	void Init( IndicatorSignageType_t, IndicatorPanelType_t, const QVector3D &, const QVector3D &,
		const IntVector3D &, Orientation_t, const IntVector3D & );
	IndicatorSignageType_t m_indicatorSignageType = INDICATOR_SIGNAGE_NONE;
	IndicatorPanelType_t m_indicatorPanelType = INDICATOR_PANEL_NONE;
	IntVector3D m_ivPanelVoxelPos;
	Orientation_t m_panelPlane = INVALID_ORIENTATION, m_SignagePlane = INVALID_ORIENTATION;
	QVector3D m_signageQuad[4] = {}, m_panelQuad[4] = {};
};

class CEditorItemConnectionAntLine : public CEditorItemConnection
{
public:
	CEditorItemConnectionAntLine();
	~CEditorItemConnectionAntLine();
	void OnUpdate() override;
	bool ShouldFrameUpdate() const override;
	void FrameUpdate() override;
	void Render() override;
	void Export( ExportLimitData_t &, QString * ) override;
	void OnWorldMoved( const IntVector3D & );
	void Highlight( bool );
	bool IsReady() { return m_bDoneFloodMap; }
	IndicatorPanelType_t GetEndPanelIndicatorType() const;
	CEditorItemBase *CreateIndicatorPanelItem();

private:
	friend class AntLineRoutingProbe;
	void ResetAntLine();
	void RecomputeAntLine();
	ConnectionVisibility_t GetConnectionVisibility() const;
	IndicatorPanelType_t GetIndicatorPanelType();
	void ComputeAntLinePath();
	void ComputeRenderPath();
	void AddAntLinePathSegment( const QVector3D &, const QVector3D &, Orientation_t, IndicatorDotType_t );
	void DrawAntLine( const AntLinePath_t &, const QColor & );
	void DrawSignage( const SignagePanel_t & );
	void ExportIndicatorDotOverlay( const AntLinePath_t &, const QString &, ExportLimitData_t &, QString * );
	void ExportIndicatorSignageOverlay( const SignagePanel_t &, const QString &, ExportLimitData_t &, QString * );
	void FloodMap();

protected:
	QVector<AntLinePath_t> m_AntLinePath, m_RenderPath;
	bool m_bNeedsRecomputeAntLine, m_bDoneFloodMap;
	int m_nCurrentPriority, m_nCurrentQueueIndex;
	QVector<QVector<AntLineNode_t *>> m_queueVector;
	bool m_bHighlight;
	SignagePanel_t m_senderPanel, m_receiverPanel;
	int m_nIteration;
};

static_assert( sizeof( AntLineNode_t ) == 52 && sizeof( AntLinePath_t ) == 32 &&
	sizeof( SignagePanel_t ) == 124 && sizeof( CEditorItemConnectionAntLine ) == 364,
	"Unexpected Win32 indicator connection layout" );
