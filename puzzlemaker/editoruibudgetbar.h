#pragma once
#include "editoruipanel.h"

class CEditorUIBudgetBar : public CEditorUIPanel
{
public:
	CEditorUIBudgetBar();
	~CEditorUIBudgetBar();
	void LoadResources() override;
	void UpdateSize( int width, int height ) override;
	void FrameUpdate() override;
	void Render() override;
	bool IsOverLimits() const;

private:
	void UpdateWarnings( const float *usage, float peak );
	float m_flProgress;
	int m_nBarX, m_nBarY, m_nBarWidth, m_nBarHeight;
	// The UI manager owns the panel and all labels.
	CEditorUIPanel *m_pLimitPanel;
	unsigned m_uiLimitTexture[2];
	CEditorUILabel *m_pLimitLabels[4];
	QString m_strLimitStrings[2][4];
	CEditorUILabel *m_pBudgetLabels[4];
	CEditorUILabel *m_pAverageLabel, *m_pProgressLabel;
};

static_assert( sizeof( CEditorUIBudgetBar ) == 304, "Win32 budget bar" );
