#include "layer_group.h"

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/editor/editor.h>

#include <algorithm>

CLayerGroup::CLayerGroup(CEditorMap *pMap) :
	CMapObject(pMap)
{
	m_vpLayers.clear();
	m_aName[0] = 0;
	m_Visible = true;
	m_Collapse = false;
	m_GameGroup = false;
	m_OffsetX = 0;
	m_OffsetY = 0;
	m_ParallaxX = 100;
	m_ParallaxY = 100;

	m_UseClipping = 0;
	m_ClipX = 0;
	m_ClipY = 0;
	m_ClipW = 0;
	m_ClipH = 0;
}

void CLayerGroup::OnAttach(CEditorMap *pMap)
{
	CMapObject::OnAttach(pMap);
	for(const auto &pLayer : m_vpLayers)
	{
		pLayer->OnAttach(pMap);
	}
}

void CLayerGroup::Convert(CUIRect *pRect) const
{
	pRect->x += m_OffsetX;
	pRect->y += m_OffsetY;
}

CScreenRect CLayerGroup::Mapping() const
{
	float NormalParallaxZoom = std::clamp((float)std::max(m_ParallaxX, m_ParallaxY), 0.0f, 100.0f);
	float ParallaxZoom = Map()->m_PreviewZoom ? NormalParallaxZoom : 100.0f;

	CScreenRect ScreenRect = Graphics()->MapScreenToWorld(
		Editor()->MapView()->GetWorldOffset().x, Editor()->MapView()->GetWorldOffset().y,
		m_ParallaxX, m_ParallaxY, ParallaxZoom, m_OffsetX, m_OffsetY,
		Graphics()->ScreenAspect(), Editor()->MapView()->GetWorldZoom());

	ScreenRect = ScreenRect.Move(Editor()->MapView()->GetEditorOffset());
	return ScreenRect;
}

void CLayerGroup::MapScreen()
{
	CScreenRect ScreenRect = Mapping();
	Graphics()->MapScreen(ScreenRect);
}

void CLayerGroup::Render(const CEditorMap *pRenderMap)
{
	// TClient: MapScreen() used to recompute this mapping several times per
	// frame (once here, once per clipping layer). Reuse it and use it to skip
	// layers that are entirely outside the current view.
	const CScreenRect GroupScreenRect = Mapping();
	Graphics()->MapScreen(GroupScreenRect);

	if(m_UseClipping)
	{
		CScreenRect GameScreenRect = Map()->m_pGameGroup->Mapping();
		float ScreenWidth = GameScreenRect.Width();
		float ScreenHeight = GameScreenRect.Height();
		float Left = m_ClipX - GameScreenRect.m_TopLeft.x;
		float Top = m_ClipY - GameScreenRect.m_TopLeft.y;
		float Right = (m_ClipX + m_ClipW) - GameScreenRect.m_TopLeft.x;
		float Bottom = (m_ClipY + m_ClipH) - GameScreenRect.m_TopLeft.y;

		int ClipX = (int)std::round(Left * Graphics()->ScreenWidth() / ScreenWidth);
		int ClipY = (int)std::round(Top * Graphics()->ScreenHeight() / ScreenHeight);

		Graphics()->ClipEnable(
			ClipX,
			ClipY,
			(int)std::round(Right * Graphics()->ScreenWidth() / ScreenWidth) - ClipX,
			(int)std::round(Bottom * Graphics()->ScreenHeight() / ScreenHeight) - ClipY);
	}

	for(auto &pLayer : m_vpLayers)
	{
		if(pLayer->m_Visible && pLayer->IsVisibleInRect(GroupScreenRect))
		{
			if(pLayer->m_Type == LAYERTYPE_TILES)
			{
				std::shared_ptr<CLayerTiles> pTiles = std::static_pointer_cast<CLayerTiles>(pLayer);

				if(g_Config.m_EdShowIngameEntities &&
					(pLayer == Map()->m_pGameLayer || pLayer == Map()->m_pFrontLayer || pLayer == Map()->m_pSwitchLayer))
				{
					Editor()->RenderIngameEntities(*this, *pTiles);
				}

				if(pTiles->m_HasGame || pTiles->m_HasFront || pTiles->m_HasTele || pTiles->m_HasSpeedup || pTiles->m_HasTune || pTiles->m_HasSwitch)
					continue;
			}
			if(pRenderMap->m_ShowDetail || !(pLayer->m_Flags & LAYERFLAG_DETAIL))
				pLayer->Render(pRenderMap);
		}
	}

	for(auto &pLayer : m_vpLayers)
	{
		if(pLayer->m_Visible && pLayer->IsVisibleInRect(GroupScreenRect) && pLayer->m_Type == LAYERTYPE_TILES && !pLayer->IsEntitiesLayer())
		{
			std::shared_ptr<CLayerTiles> pTiles = std::static_pointer_cast<CLayerTiles>(pLayer);
			if(pTiles->m_HasGame || pTiles->m_HasFront || pTiles->m_HasTele || pTiles->m_HasSpeedup || pTiles->m_HasTune || pTiles->m_HasSwitch)
			{
				pLayer->Render(pRenderMap);
			}
		}
	}

	if(m_UseClipping)
		Graphics()->ClipDisable();
}

void CLayerGroup::AddLayer(const std::shared_ptr<CLayer> &pLayer)
{
	Map()->OnModify();
	m_vpLayers.push_back(pLayer);
}

void CLayerGroup::DeleteLayer(int Index)
{
	if(Index < 0 || Index >= (int)m_vpLayers.size())
		return;
	m_vpLayers.erase(m_vpLayers.begin() + Index);
	Map()->OnModify();
}

void CLayerGroup::DuplicateLayer(int Index)
{
	if(Index < 0 || Index >= (int)m_vpLayers.size())
		return;

	std::shared_ptr<CLayer> pDup = m_vpLayers[Index]->Duplicate();
	m_vpLayers.insert(m_vpLayers.begin() + Index + 1, pDup);

	Map()->OnModify();
}

void CLayerGroup::GetSize(float *pWidth, float *pHeight) const
{
	*pWidth = 0.0f;
	*pHeight = 0.0f;
	for(const auto &pLayer : m_vpLayers)
	{
		float LayerWidth, LayerHeight;
		pLayer->GetSize(&LayerWidth, &LayerHeight);
		*pWidth = std::max(*pWidth, LayerWidth);
		*pHeight = std::max(*pHeight, LayerHeight);
	}
}

int CLayerGroup::MoveLayer(int IndexFrom, int IndexTo)
{
	if(IndexFrom < 0 || IndexFrom >= (int)m_vpLayers.size())
		return IndexFrom;
	if(IndexTo < 0 || IndexTo >= (int)m_vpLayers.size())
		return IndexFrom;
	if(IndexFrom == IndexTo)
		return IndexFrom;
	Map()->OnModify();
	auto pMovedLayer = m_vpLayers[IndexFrom];
	m_vpLayers.erase(m_vpLayers.begin() + IndexFrom);
	m_vpLayers.insert(m_vpLayers.begin() + IndexTo, pMovedLayer);
	return IndexTo;
}

bool CLayerGroup::IsEmpty() const
{
	return m_vpLayers.empty();
}

void CLayerGroup::Clear()
{
	m_vpLayers.clear();
}

void CLayerGroup::ModifyImageIndex(const FIndexModifyFunction &IndexModifyFunction)
{
	for(auto &pLayer : m_vpLayers)
	{
		pLayer->ModifyImageIndex(IndexModifyFunction);
	}
}

bool CLayerGroup::IsImageAssigned(int ImageIndex) const
{
	for(const auto &pLayer : m_vpLayers)
	{
		if(!pLayer)
			continue;
		if(pLayer->m_Type == LAYERTYPE_QUADS)
		{
			if(std::static_pointer_cast<CLayerQuads>(pLayer)->m_Image == ImageIndex)
				return true;
		}
		else if(pLayer->m_Type == LAYERTYPE_TILES)
		{
			if(std::static_pointer_cast<CLayerTiles>(pLayer)->m_Image == ImageIndex)
				return true;
		}
	}
	return false;
}

void CLayerGroup::ModifyEnvelopeIndex(const FIndexModifyFunction &IndexModifyFunction)
{
	for(auto &pLayer : m_vpLayers)
	{
		pLayer->ModifyEnvelopeIndex(IndexModifyFunction);
	}
}

void CLayerGroup::ModifySoundIndex(const FIndexModifyFunction &IndexModifyFunction)
{
	for(auto &pLayer : m_vpLayers)
	{
		pLayer->ModifySoundIndex(IndexModifyFunction);
	}
}
