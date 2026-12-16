#ifndef GAME_EDITOR_EDITOR_TUTORIAL_H
#define GAME_EDITOR_EDITOR_TUTORIAL_H

#include "component.h"

class CEditorTutorial : public CEditorComponent
{
	int m_Page = 0;
	float m_AnimTime = 0.0f;
	float m_OpenTime = 0.0f;
	float m_PageTime = 0.0f;

	void SetPage(int Page);
	void NextPage();
	void PrevPage();
	void RenderAnimation(const CUIRect &Rect);

public:
	void OnInit(CEditor *pEditor) override;
	void OnReset() override;
	bool OnInput(const IInput::CEvent &Event) override;
	void OnUpdate() override;

	void Open();
	void Close();
	bool Active() const;
	void Render();
};

#endif
