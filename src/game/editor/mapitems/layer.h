#ifndef GAME_EDITOR_MAPITEMS_LAYER_H
#define GAME_EDITOR_MAPITEMS_LAYER_H

#include <base/vmath.h>
#include <engine/graphics.h>
#include <game/client/ui.h>
#include <game/client/ui_rect.h>
#include <game/editor/map_object.h>
#include <game/mapitems.h>

#include <memory>
#include <vector>

using FIndexModifyFunction = std::function<void(int *pIndex)>;

class CLayerGroup;

// TClient: polygon helpers for the lasso selection tool. Coordinates are in
// the layer's local world space (the same space the selection rectangle uses).
namespace EditorPolygon
{
inline bool PointInPolygon(const std::vector<vec2> &vPolygon, vec2 Point)
{
	const size_t NumPoints = vPolygon.size();
	if(NumPoints < 3)
		return false;
	bool Inside = false;
	for(size_t i = 0, j = NumPoints - 1; i < NumPoints; j = i++)
	{
		const vec2 &A = vPolygon[i];
		const vec2 &B = vPolygon[j];
		if(((A.y > Point.y) != (B.y > Point.y)) &&
			(Point.x < (B.x - A.x) * (Point.y - A.y) / (B.y - A.y) + A.x))
		{
			Inside = !Inside;
		}
	}
	return Inside;
}

inline float Area2(const std::vector<vec2> &vPolygon)
{
	float Area = 0.0f;
	const size_t NumPoints = vPolygon.size();
	for(size_t i = 0; i < NumPoints; i++)
	{
		const vec2 &A = vPolygon[i];
		const vec2 &B = vPolygon[(i + 1) % NumPoints];
		Area += A.x * B.y - B.x * A.y;
	}
	return Area;
}
} // namespace EditorPolygon

// TClient: cheap conservative overlap test used by the editor to skip whole
// layers/groups that cannot be visible in the current view.
inline bool ScreenRectsOverlap(const CScreenRect &A, const CScreenRect &B)
{
	return !(A.m_BottomRight.x < B.m_TopLeft.x || A.m_TopLeft.x > B.m_BottomRight.x ||
		A.m_BottomRight.y < B.m_TopLeft.y || A.m_TopLeft.y > B.m_BottomRight.y);
}

class CLayer : public CMapObject
{
public:
	explicit CLayer(CEditorMap *pMap, int Type);
	CLayer(const CLayer &Other);

	virtual void BrushSelecting(CUIRect Rect) {}
	virtual int BrushGrab(CLayerGroup *pBrush, CUIRect Rect, const std::vector<vec2> *pPolygon = nullptr) { return 0; }
	virtual void FillSelection(bool Empty, CLayer *pBrush, CUIRect Rect, const std::vector<vec2> *pPolygon = nullptr) {}
	virtual void BrushDraw(CLayer *pBrush, vec2 WorldPos) {}
	virtual void BrushPlace(CLayer *pBrush, vec2 WorldPos) {}
	virtual void BrushFlipX() {}
	virtual void BrushFlipY() {}
	virtual void BrushRotate(float Amount) {}

	virtual bool IsEntitiesLayer() const { return false; }

	virtual void Render(const CEditorMap *pRenderMap) {}
	virtual CUi::EPopupMenuFunctionResult RenderProperties(CUIRect *pToolbox) { return CUi::POPUP_KEEP_OPEN; }

	// TClient: ScreenRect is in the group's local coordinates (the same space
	// layers are drawn in). Layers override this with a cheap bounds check so
	// the editor can skip rendering geometry that is completely offscreen.
	virtual bool IsVisibleInRect(const CScreenRect &ScreenRect) const { return true; }

	virtual bool IsEnvelopeUsed(int EnvelopeIndex) const { return false; }
	virtual bool IsImageUsed(int ImageIndex) const { return false; }
	virtual bool IsSoundUsed(int SoundIndex) const { return false; }

	virtual void ModifyImageIndex(const FIndexModifyFunction &IndexModifyFunction) {}
	virtual void ModifyEnvelopeIndex(const FIndexModifyFunction &IndexModifyFunction) {}
	virtual void ModifySoundIndex(const FIndexModifyFunction &IndexModifyFunction) {}

	virtual std::shared_ptr<CLayer> Duplicate() const = 0;
	virtual const char *TypeName() const = 0;

	virtual void GetSize(float *pWidth, float *pHeight)
	{
		*pWidth = 0;
		*pHeight = 0;
	}
	int m_Type;
	char m_aName[12] = "";
	int m_Flags = 0;

	bool m_Readonly = false;
	bool m_Visible = true;
};

#endif
