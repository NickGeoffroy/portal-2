#pragma once
#include "itemVMFExport.h"

class CItemGoo : public CEditorItemBase
{
public:
	CItemGoo();
	~CItemGoo();
	void OnCreated() override;
	void OnDeleted() override;
	void OnUnDeleted() override;
	void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & ) override;
	void OnWorldChanged() override;
	void Validate() override;
	void RenderOpaque() override;
	void RenderTranslucent() override;

private:
	void Flood( bool includeSelf );
};
