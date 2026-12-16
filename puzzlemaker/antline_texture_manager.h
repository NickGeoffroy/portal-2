#pragma once
#include "exportplane.h"

enum IndicatorDotType_t
{
	INDICATOR_DOT_FULL, INDICATOR_DOT_CORNER, INDICATOR_DOT_HOLLOW, INDICATOR_DOT_COUNT
};
enum IndicatorSignageType_t
{
	INDICATOR_SIGNAGE_BOX, INDICATOR_SIGNAGE_CROSS, INDICATOR_SIGNAGE_DOT, INDICATOR_SIGNAGE_MOON,
	INDICATOR_SIGNAGE_SLASH, INDICATOR_SIGNAGE_TRIANGLE, INDICATOR_SIGNAGE_SINE, INDICATOR_SIGNAGE_STAR,
	INDICATOR_SIGNAGE_CIRCLE, INDICATOR_SIGNAGE_WAVY, INDICATOR_SIGNAGE_NONE, INDICATOR_SIGNAGE_COUNT
};
enum IndicatorPanelType_t
{
	INDICATOR_PANEL_UNCHECKED, INDICATOR_PANEL_TIMER, INDICATOR_PANEL_NONE, INDICATOR_PANEL_COUNT
};
enum DoorSignage_t
{
	DOOR_SIGNAGE_STICKMAN, DOOR_SIGNAGE_ARROW, DOOR_SIGNAGE_COOP_ORANGE, DOOR_SIGNAGE_COOP_BLUE
};

class CAntLineTextureManager
{
public:
	CAntLineTextureManager();
	~CAntLineTextureManager();
	void LoadAntLineTextures();
	unsigned GetIndicatorDotTexture( IndicatorDotType_t ) const;
	unsigned GetIndicatorSignageTexture( IndicatorSignageType_t ) const;
	unsigned GetIndicatorPanelTexture( IndicatorPanelType_t ) const;
	unsigned GetDoorSignageTexture( DoorSignage_t ) const;
	QString GetIndicatorDotMaterial( IndicatorDotType_t ) const;
	QString GetIndicatorSignageMaterial( IndicatorSignageType_t ) const;
	QString GetDoorSignageMaterial( DoorSignage_t ) const;
	IndicatorSignageType_t GetIndicatorSignageType();
	void ResetIndicatorSignage() { m_nCurrentSignage = 0; }

private:
	unsigned m_indicatorDotTextures[INDICATOR_DOT_COUNT] = {};
	unsigned m_indicatorSignageTextures[INDICATOR_SIGNAGE_NONE] = {};
	unsigned m_indicatorPanelTextures[INDICATOR_PANEL_NONE] = {};
	unsigned m_doorSignageTextures[4] = {};
	QString m_indicatorDotMaterials[INDICATOR_DOT_COUNT];
	QString m_indicatorSignageMaterials[INDICATOR_SIGNAGE_NONE];
	QString m_doorSignageMaterials[4];
	int m_nCurrentSignage = 0;
};

static_assert( sizeof( CAntLineTextureManager ) == 352, "Unexpected Win32 indicator texture layout" );
extern CAntLineTextureManager g_AntLineTextureManager;
CAntLineTextureManager *GetAntLineTextureManager();
