#ifndef GAME_EDITOR_MAPITEMS_ENVELOPE_EVALUATOR_H
#define GAME_EDITOR_MAPITEMS_ENVELOPE_EVALUATOR_H

#include <base/color.h>

#include <game/editor/map_object.h>
#include <game/map/render_interfaces.h>

#include <map>

class CMapEnvelopeEvaluator : public CMapObject, public IEnvelopeEval
{
public:
	explicit CMapEnvelopeEvaluator(CEditorMap *pMap);

	void EnvelopeEval(int TimeOffsetMillis, int EnvelopeIndex, ColorRGBA &Result, size_t Channels) const override;

	// TClient: cheap per-frame memoization. Envelope values do not change while
	// one editor frame is rendered, but quads/sounds often share the same
	// envelope, offset and channel count.
	void ResetFrameCache() { m_FrameCache.clear(); }

	bool m_Animate = false;
	float m_AnimateStart = 0.0f;
	float m_AnimateTime = 0.0f;
	float m_AnimateSpeed = 1.0f;
	bool m_AnimateUpdatePopup = false;

private:
	struct SCacheKey
	{
		int m_EnvelopeIndex;
		int m_TimeOffsetMillis;
		size_t m_Channels;

		bool operator<(const SCacheKey &Other) const
		{
			if(m_EnvelopeIndex != Other.m_EnvelopeIndex)
				return m_EnvelopeIndex < Other.m_EnvelopeIndex;
			if(m_TimeOffsetMillis != Other.m_TimeOffsetMillis)
				return m_TimeOffsetMillis < Other.m_TimeOffsetMillis;
			return m_Channels < Other.m_Channels;
		}
	};

	mutable std::map<SCacheKey, ColorRGBA> m_FrameCache;
};

#endif
