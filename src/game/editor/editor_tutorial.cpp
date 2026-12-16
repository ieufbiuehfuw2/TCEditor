#include "editor_tutorial.h"

#include "editor.h"
#include "editor_ui.h"

#include <base/color.h>
#include <base/math.h>
#include <base/str.h>

#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/lineinput.h>
#include <game/client/ui.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

	constexpr int NUM_PAGES = 8;

	struct STutorialPage
	{
		const char *m_pTitle;
		const char *m_apBullets[6];
	};

	const STutorialPage s_aPages[NUM_PAGES] = {
		{
			"Welcome to TCEditor",
			{
				"Layers and groups live on the left; tools and properties fill the main window.",
				"Ctrl+P opens Quick Actions: search and run any editor command.",
				"Right-click a group, layer, image or sound for its context menu.",
				"Ctrl+F5 reopens this tour at any time; Esc closes it.",
				"Use Enter or the arrow keys to move through the pages.",
				nullptr,
			},
		},
		{
			"Tiles, brush & fill",
			{
				"LMB paints with the brush; RMB samples tiles from the map.",
				"Lasso (E) selects a freehand polygon and turns off after selecting.",
				"Line tool: hold Ctrl+LMB to draw straight; wheel changes thickness.",
				"F toggles Bucket fill; Bucket E fills inside/outside border layers.",
				"G clears the recorded test path; Shift+G hides or shows game layers.",
				nullptr,
			},
		},
		{
			"Quads & scaling",
			{
				"Alt+LMB drag the green pivot to scale selected quads up or down.",
				"Shift+LMB drag the pivot to move it without moving the quad.",
				"Arrow keys nudge selected quads; R rotates them.",
				"Ctrl+C / Ctrl+V copies and pastes the selection.",
				"Ctrl+Z / Ctrl+Y undo and redo changes.",
				nullptr,
			},
		},
		{
			"Images, sounds & GIF",
			{
				"Shift+LMB selects a range of images or sounds; RMB opens bulk actions.",
				"Bulk actions export, compress or delete every selected item at once.",
				"Compress and Crop are in the image context menu.",
				"Crop: draw a polygon in the preview, Enter applies it, Esc cancels.",
				"Adding a .gif imports its frames as an animated quad layer.",
				nullptr,
			},
		},
		{
			"Groups & layers",
			{
				"Alt+LMB on the selected group cycles its color; Ctrl+Alt+LMB resets it.",
				"Ctrl+LMB toggles groups in a multi-selection; Shift+LMB selects a range.",
				"Right-click a group or layer to duplicate it, or use bulk actions.",
				"Search filters groups, layers, images and sounds.",
				"Envelope editor has Save / Load preset buttons for reusing curves.",
				nullptr,
			},
		},
		{
			"Maps, saving & testing",
			{
				"Ctrl+S saves, Ctrl+Shift+S saves as, Ctrl+Shift+Alt+S saves a copy.",
				"Ctrl+L or Ctrl+O opens a map; Ctrl+A merges another map; Ctrl+N is new.",
				"Ctrl+F4 closes the current map; Esc exits the editor.",
				"Open maps and camera positions are restored on the next launch.",
				"Path shows tee movement from local tests; Map optimization speeds up far zoom.",
				nullptr,
			},
		},
		{
			"Tilesets, automapper & look",
			{
				"Tilesets downloads community mapres from teedata.net inside the editor.",
				"Automapper opens a visual rule builder for tileset rules (WIP).",
				"Layer search highlights layers that use a matching image or sound.",
				"Settings -> Map optimization toggles far-zoom performance mode.",
				"Switch Dark / Light UI in Settings; the accent follows the theme.",
				nullptr,
			},
		},
		{
			"Hotkeys & help",
			{
				"Ctrl+P quick actions | F1 or Ctrl+F1 opens the mapping wiki.",
				"Ctrl+Q adds a quad or sound | Ctrl+I shows tile info.",
				"Tab hides the UI | Home focuses the map | Numpad +/-/* zooms.",
				"Mouse wheel zooms; Shift+wheel zooms faster | Space opens brush picker.",
				"Ctrl+F5 reopens this tutorial | Esc closes dialogs and this tour.",
				nullptr,
			},
		},
	};

	void DrawGrid(IGraphics *pGraphics, const CUIRect &Area, int Cols, int Rows, ColorRGBA Color)
	{
		pGraphics->TextureClear();
		pGraphics->LinesBegin();
		pGraphics->SetColor(Color);
		IGraphics::CLineItem aLines[64];
		int Num = 0;
		for(int i = 1; i < Cols && Num < (int)std::size(aLines); i++)
		{
			const float x = Area.x + Area.w * (float)i / (float)Cols;
			aLines[Num++] = IGraphics::CLineItem(x, Area.y, x, Area.y + Area.h);
		}
		for(int i = 1; i < Rows && Num < (int)std::size(aLines); i++)
		{
			const float y = Area.y + Area.h * (float)i / (float)Rows;
			aLines[Num++] = IGraphics::CLineItem(Area.x, y, Area.x + Area.w, y);
		}
		if(Num > 0)
			pGraphics->LinesDraw(aLines, Num);
		pGraphics->LinesEnd();
	}
}

void CEditorTutorial::OnInit(CEditor *pEditor)
{
	CEditorComponent::OnInit(pEditor);
}

void CEditorTutorial::OnReset()
{
	m_Page = 0;
	m_AnimTime = 0.0f;
	m_OpenTime = 0.0f;
	m_PageTime = 0.0f;
}

bool CEditorTutorial::Active() const
{
	return Editor()->m_Dialog == DIALOG_TUTORIAL;
}

void CEditorTutorial::Open()
{
	if(Editor()->m_Dialog != DIALOG_NONE)
		return;
	m_Page = 0;
	m_AnimTime = 0.0f;
	m_OpenTime = 0.0f;
	m_PageTime = 0.0f;
	Editor()->m_Dialog = DIALOG_TUTORIAL;
	Ui()->ClosePopupMenus();
	Ui()->SetActiveItem(nullptr);
}

void CEditorTutorial::Close()
{
	if(Editor()->m_Dialog == DIALOG_TUTORIAL)
		Editor()->OnDialogClose();
	g_Config.m_EdTutorialShown = 1;
}

void CEditorTutorial::SetPage(int Page)
{
	m_Page = std::clamp(Page, 0, NUM_PAGES - 1);
	m_PageTime = 0.0f;
}

void CEditorTutorial::NextPage()
{
	if(m_Page + 1 >= NUM_PAGES)
		Close();
	else
		SetPage(m_Page + 1);
}

void CEditorTutorial::PrevPage()
{
	if(m_Page > 0)
		SetPage(m_Page - 1);
}

void CEditorTutorial::OnUpdate()
{
	const float Dt = std::min(Client()->RenderFrameTime(), 0.1f);
	m_AnimTime += Dt;
	m_OpenTime += Dt;
	m_PageTime += Dt;
}

bool CEditorTutorial::OnInput(const IInput::CEvent &Event)
{
	if(Active())
	{
		if((Event.m_Flags & IInput::FLAG_PRESS) != 0 && (Event.m_Flags & IInput::FLAG_RELEASE) == 0)
		{
			if(Event.m_Key == KEY_ESCAPE)
				Close();
			else if(Event.m_Key == KEY_RETURN || Event.m_Key == KEY_KP_ENTER || Event.m_Key == KEY_RIGHT || Event.m_Key == KEY_PAGEDOWN)
				NextPage();
			else if(Event.m_Key == KEY_LEFT || Event.m_Key == KEY_PAGEUP)
				PrevPage();
			else if(Event.m_Key == KEY_HOME)
				SetPage(0);
			else if(Event.m_Key == KEY_END)
				SetPage(NUM_PAGES - 1);
		}
		return true;
	}

	if(Editor()->m_Dialog == DIALOG_NONE &&
		CLineInput::GetActiveInput() == nullptr &&
		Event.m_Key == KEY_F5 &&
		(Event.m_Flags & IInput::FLAG_PRESS) != 0 &&
		(Event.m_Flags & IInput::FLAG_REPEAT) == 0 &&
		Input()->ModifierIsPressed())
	{
		Open();
		return true;
	}
	return false;
}

void CEditorTutorial::RenderAnimation(const CUIRect &Rect)
{
	IGraphics *pGraphics = Graphics();
	const ColorRGBA Accent = EditorTheme::AccentColor();
	const float T = m_AnimTime;

	CUIRect Area = Rect;
	Area.Margin(10.0f, &Area);

	auto DrawDisc = [&](float X, float Y, float Radius, ColorRGBA Color) {
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor(Color);
		pGraphics->DrawCircle(X, Y, Radius, 24);
		pGraphics->QuadsEnd();
	};

	auto DrawLine = [&](float X0, float Y0, float X1, float Y1, ColorRGBA Color) {
		const IGraphics::CLineItem Line(X0, Y0, X1, Y1);
		pGraphics->TextureClear();
		pGraphics->LinesBegin();
		pGraphics->SetColor(Color);
		pGraphics->LinesDraw(&Line, 1);
		pGraphics->LinesEnd();
	};

	switch(m_Page)
	{
	case 0:
	{
		DrawGrid(pGraphics, Area, 6, 4, ColorRGBA(1.0f, 1.0f, 1.0f, 0.08f));
		const float CellW = Area.w / 6.0f;
		const float CellH = Area.h / 4.0f;
		for(int Row = 0; Row < 4; Row++)
		{
			for(int Col = 0; Col < 6; Col++)
			{
				const float Wave = 0.5f + 0.5f * std::sin(T * 1.5f - (float)(Col + Row) * 0.55f);
				CUIRect Cell = {Area.x + Col * CellW + 1.0f, Area.y + Row * CellH + 1.0f, CellW - 2.0f, CellH - 2.0f};
				Cell.Draw(Accent.WithAlpha(0.06f + 0.14f * Wave), IGraphics::CORNER_ALL, 2.0f);
			}
		}
		const vec2 Center = Area.Center();
		const float Cx = Center.x + std::cos(T * 1.1f) * Area.w * 0.24f;
		const float Cy = Center.y + std::sin(T * 1.7f) * Area.h * 0.20f;
		CUIRect Cursor = {Cx - 8.0f, Cy - 8.0f, 16.0f, 16.0f};
		Cursor.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.12f), IGraphics::CORNER_ALL, 3.0f);
		Cursor.DrawOutline(ColorRGBA(1.0f, 1.0f, 1.0f, 0.85f));
		CUIRect Core = {Cx - 2.0f, Cy - 2.0f, 4.0f, 4.0f};
		Core.Draw(Accent.WithAlpha(0.95f), IGraphics::CORNER_ALL, 2.0f);
		break;
	}
	case 1:
	{
		CUIRect GridArea, BucketArea;
		Area.HSplitTop(Area.h * 0.64f, &GridArea, &BucketArea);
		BucketArea.HSplitTop(10.0f, nullptr, &BucketArea);

		const int Filled = (int)std::fmod(T * 5.0f, 34.0f);
		const int Current = Filled < 24 ? Filled : -1;
		const float CellW = GridArea.w / 6.0f;
		const float CellH = GridArea.h / 4.0f;
		DrawGrid(pGraphics, GridArea, 6, 4, ColorRGBA(1.0f, 1.0f, 1.0f, 0.08f));
		for(int Idx = 0; Idx < 24; Idx++)
		{
			const int Col = Idx % 6;
			const int Row = Idx / 6;
			CUIRect Cell = {GridArea.x + Col * CellW + 1.0f, GridArea.y + Row * CellH + 1.0f, CellW - 2.0f, CellH - 2.0f};
			if(Idx < Filled)
				Cell.Draw(Accent.WithAlpha(0.55f), IGraphics::CORNER_ALL, 2.0f);
			else
				Cell.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.05f), IGraphics::CORNER_ALL, 2.0f);

			if(Idx == Current)
			{
				CUIRect Brush = Cell;
				Brush.Margin(-1.0f, &Brush);
				Brush.DrawOutline(ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f));
			}
		}

		BucketArea.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.06f), IGraphics::CORNER_ALL, 4.0f);
		const float Level = 0.5f + 0.32f * std::sin(T * 1.6f);
		CUIRect Fill = BucketArea;
		Fill.h = BucketArea.h * Level;
		Fill.y = BucketArea.y + BucketArea.h - Fill.h;
		Fill.Draw(Accent.WithAlpha(0.5f), IGraphics::CORNER_ALL, 4.0f);
		break;
	}
	case 2:
	{
		DrawGrid(pGraphics, Area, 6, 5, ColorRGBA(1.0f, 1.0f, 1.0f, 0.06f));
		vec2 Center = Area.Center();
		Center.y -= 4.0f;
		const float Scale = 1.0f + 0.30f * std::sin(T * 1.5f);
		const float HalfW = Area.w * 0.19f * Scale;
		const float HalfH = Area.h * 0.17f * Scale;
		const vec2 P0 = {Center.x - HalfW, Center.y - HalfH};
		const vec2 P1 = {Center.x + HalfW, Center.y - HalfH};
		const vec2 P2 = {Center.x + HalfW, Center.y + HalfH};
		const vec2 P3 = {Center.x - HalfW, Center.y + HalfH};

		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor(Accent.WithAlpha(0.28f));
		const IGraphics::CFreeformItem QuadItem(P0, P1, P2, P3);
		pGraphics->QuadsDrawFreeform(&QuadItem, 1);
		pGraphics->QuadsEnd();

		const IGraphics::CLineItem aOutline[] = {
			IGraphics::CLineItem(P0.x, P0.y, P1.x, P1.y),
			IGraphics::CLineItem(P1.x, P1.y, P2.x, P2.y),
			IGraphics::CLineItem(P2.x, P2.y, P3.x, P3.y),
			IGraphics::CLineItem(P3.x, P3.y, P0.x, P0.y),
		};
		pGraphics->TextureClear();
		pGraphics->LinesBegin();
		pGraphics->SetColor(ColorRGBA(1.0f, 1.0f, 1.0f, 0.85f));
		pGraphics->LinesDraw(aOutline, std::size(aOutline));
		pGraphics->LinesEnd();

		const vec2 Handle = {(P1.x + P2.x) * 0.5f, (P1.y + P2.y) * 0.5f};
		DrawLine(Center.x, Center.y, Handle.x, Handle.y, ColorRGBA(0.35f, 0.9f, 0.4f, 0.85f));
		DrawDisc(Center.x, Center.y, 5.0f, ColorRGBA(0.3f, 0.85f, 0.35f, 0.95f));
		const float Pulse = 0.5f + 0.5f * std::sin(T * 4.0f);
		DrawDisc(Handle.x, Handle.y, 3.5f + Pulse, ColorRGBA(1.0f, 1.0f, 1.0f, 0.9f));
		DrawDisc(P0.x, P0.y, 2.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.7f));
		DrawDisc(P1.x, P1.y, 2.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.7f));
		DrawDisc(P2.x, P2.y, 2.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.7f));
		DrawDisc(P3.x, P3.y, 2.0f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.7f));
		break;
	}
	case 3:
	{
		CUIRect ImageArea, Frames;
		Area.HSplitBottom(26.0f, &ImageArea, &Frames);
		Frames.HSplitTop(8.0f, nullptr, &Frames);

		ImageArea.Draw(ColorRGBA(0.12f, 0.13f, 0.16f, 1.0f), IGraphics::CORNER_ALL, 6.0f);
		CUIRect CheckArea = ImageArea;
		CheckArea.Margin(3.0f, &CheckArea);
		const int CheckCols = 6;
		const int CheckRows = 5;
		const float CheckW = CheckArea.w / CheckCols;
		const float CheckH = CheckArea.h / CheckRows;
		for(int Row = 0; Row < CheckRows; Row++)
		{
			for(int Col = 0; Col < CheckCols; Col++)
			{
				CUIRect Cell = {CheckArea.x + Col * CheckW, CheckArea.y + Row * CheckH, CheckW, CheckH};
				const bool Light = ((Row + Col) % 2) == 0;
				Cell.Draw(Light ? ColorRGBA(0.20f, 0.21f, 0.25f, 0.9f) : ColorRGBA(0.15f, 0.16f, 0.19f, 0.9f), IGraphics::CORNER_NONE, 0.0f);
			}
		}

		const vec2 Center = CheckArea.Center();
		const float Rx = CheckArea.w * 0.30f;
		const float Ry = CheckArea.h * 0.28f;
		const vec2 Poly[4] = {
			{Center.x - Rx * 0.9f + std::sin(T * 1.3f) * 4.0f, Center.y - Ry * 0.8f},
			{Center.x + Rx * 0.8f, Center.y - Ry * 0.85f + std::cos(T * 1.1f) * 4.0f},
			{Center.x + Rx * 0.9f + std::sin(T * 0.9f) * 3.0f, Center.y + Ry * 0.75f},
			{Center.x - Rx * 0.75f, Center.y + Ry * 0.9f + std::cos(T * 1.4f) * 3.0f},
		};
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor(Accent.WithAlpha(0.32f));
		const IGraphics::CFreeformItem CropItem(Poly[0], Poly[1], Poly[2], Poly[3]);
		pGraphics->QuadsDrawFreeform(&CropItem, 1);
		pGraphics->QuadsEnd();

		const IGraphics::CLineItem aCropOutline[] = {
			IGraphics::CLineItem(Poly[0].x, Poly[0].y, Poly[1].x, Poly[1].y),
			IGraphics::CLineItem(Poly[1].x, Poly[1].y, Poly[2].x, Poly[2].y),
			IGraphics::CLineItem(Poly[2].x, Poly[2].y, Poly[3].x, Poly[3].y),
			IGraphics::CLineItem(Poly[3].x, Poly[3].y, Poly[0].x, Poly[0].y),
		};
		pGraphics->TextureClear();
		pGraphics->LinesBegin();
		pGraphics->SetColor(ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f));
		pGraphics->LinesDraw(aCropOutline, std::size(aCropOutline));
		pGraphics->LinesEnd();
		for(const vec2 &Point : Poly)
			DrawDisc(Point.x, Point.y, 2.5f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.95f));

		const int CurrentFrame = ((int)(T * 4.0f)) % 3;
		const float FrameW = (Frames.w - 12.0f) / 3.0f;
		for(int i = 0; i < 3; i++)
		{
			CUIRect Frame = {Frames.x + i * (FrameW + 6.0f), Frames.y, FrameW, Frames.h};
			if(i == CurrentFrame)
				Frame.Draw(Accent.WithAlpha(0.7f), IGraphics::CORNER_ALL, 4.0f);
			else
				Frame.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.08f), IGraphics::CORNER_ALL, 4.0f);
		}
		break;
	}
	case 4:
	{
		Area.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.25f), IGraphics::CORNER_ALL, 6.0f);
		const int NumRows = 4;
		const float RowH = (Area.h - 12.0f) / NumRows;
		const int ColorIndex = (int)(T * 1.4f) % EditorTheme::NUM_GROUP_COLORS;
		for(int i = 0; i < NumRows; i++)
		{
			CUIRect Row = {Area.x + 6.0f, Area.y + 6.0f + i * RowH, Area.w - 12.0f, RowH - 6.0f};
			const bool Selected = i == 1;
			if(Selected)
				Row.Draw(Accent.WithAlpha(0.22f), IGraphics::CORNER_ALL, 4.0f);
			else
				Row.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.055f), IGraphics::CORNER_ALL, 4.0f);

			if(i == 2)
			{
				CUIRect Stripe = {Row.x, Row.y, 4.0f, Row.h};
				Stripe.Draw(EditorTheme::GROUP_COLORS[ColorIndex], IGraphics::CORNER_ALL, 2.0f);
			}

			CUIRect Bar = {Row.x + 12.0f, Row.y + Row.h * 0.5f - 2.0f, Row.w * 0.45f, 4.0f};
			Bar.Draw(Selected ? ColorRGBA(1.0f, 1.0f, 1.0f, 0.7f) : ColorRGBA(1.0f, 1.0f, 1.0f, 0.25f), IGraphics::CORNER_ALL, 2.0f);

			const float Vis = 0.6f + 0.4f * std::sin(T * 2.0f + i * 1.1f);
			CUIRect Toggle = {Row.x + Row.w - 18.0f, Row.y + Row.h * 0.5f - 4.0f, 8.0f, 8.0f};
			Toggle.Draw(i == 0 ? Accent.WithAlpha(0.8f) : ColorRGBA(1.0f, 1.0f, 1.0f, 0.25f + 0.25f * Vis), IGraphics::CORNER_ALL, 2.0f);
		}
		break;
	}
	case 5:
	{
		CUIRect StackArea = Area;
		StackArea.Margin(10.0f, &StackArea);
		StackArea.HSplitBottom(34.0f, &StackArea, nullptr);

		for(int i = 2; i >= 0; i--)
		{
			CUIRect Card = StackArea;
			Card.w = StackArea.w * 0.68f;
			Card.h = StackArea.h * 0.62f;
			Card.x = StackArea.x + (StackArea.w - Card.w) * 0.5f + i * 6.0f;
			Card.y = StackArea.y + (StackArea.h - Card.h) * 0.42f - i * 6.0f;
			if(i == 0)
			{
				CUIRect Border = Card;
				Border.Margin(-1.0f, &Border);
				Border.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.18f), IGraphics::CORNER_ALL, 6.0f);
				Card.Draw(ColorRGBA(0.12f, 0.13f, 0.17f, 1.0f), IGraphics::CORNER_ALL, 5.0f);

				for(int k = 0; k < 3; k++)
				{
					CUIRect Line = {Card.x + 10.0f, Card.y + 12.0f + k * 10.0f, Card.w - 20.0f - k * 8.0f, 3.0f};
					Line.Draw(k == 0 ? Accent.WithAlpha(0.85f) : ColorRGBA(1.0f, 1.0f, 1.0f, 0.22f), IGraphics::CORNER_ALL, 1.5f);
				}
			}
			else
			{
				Card.Draw(ColorRGBA(0.09f, 0.10f, 0.13f, 1.0f), IGraphics::CORNER_ALL, 5.0f);
			}
		}

		const float Progress = std::fmod(T * 0.35f, 1.0f);
		CUIRect Bar = {StackArea.x + 4.0f, StackArea.y + StackArea.h - 2.0f, StackArea.w - 8.0f, 6.0f};
		Bar.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.1f), IGraphics::CORNER_ALL, 3.0f);
		CUIRect Fill = {Bar.x, Bar.y, Bar.w * Progress, Bar.h};
		Fill.Draw(Accent, IGraphics::CORNER_ALL, 3.0f);

		const float Pulse = 0.5f + 0.5f * std::sin(T * 3.0f);
		DrawDisc(Area.x + Area.w - 14.0f, Area.y + 14.0f, 4.0f + Pulse * 2.0f, Accent.WithAlpha(0.85f));
		break;
	}
	case 6:
	{
		CUIRect Grids, ToggleArea;
		Area.HSplitBottom(46.0f, &Grids, &ToggleArea);
		Grids.HSplitTop(6.0f, nullptr, &Grids);
		Grids.HSplitBottom(6.0f, &Grids, nullptr);

		const float Gap = 28.0f;
		const float GW = (Grids.w - Gap) * 0.5f;
		CUIRect Left = {Grids.x, Grids.y, GW, Grids.h};
		CUIRect Right = {Grids.x + GW + Gap, Grids.y, GW, Grids.h};

		const int Filled = (int)std::fmod(T * 5.0f, 14.0f);
		auto DrawMiniGrid = [&](const CUIRect &Grid, bool RightSide) {
			const float CellW = Grid.w / 3.0f;
			const float CellH = Grid.h / 3.0f;
			DrawGrid(pGraphics, Grid, 3, 3, ColorRGBA(1.0f, 1.0f, 1.0f, 0.08f));
			for(int Idx = 0; Idx < 9; Idx++)
			{
				const int Col = Idx % 3;
				const int Row = Idx / 3;
				CUIRect Cell = {Grid.x + Col * CellW + 1.5f, Grid.y + Row * CellH + 1.5f, CellW - 3.0f, CellH - 3.0f};
				bool Active = false;
				if(RightSide)
					Active = Idx < Filled && Idx < 9;
				else
					Active = Idx == 4 || Idx == 5;
				Cell.Draw(Active ? Accent.WithAlpha(RightSide ? 0.55f : 0.25f) : ColorRGBA(1.0f, 1.0f, 1.0f, 0.06f), IGraphics::CORNER_ALL, 2.0f);
			}
		};
		DrawMiniGrid(Left, false);
		DrawMiniGrid(Right, true);

		const float Y = Grids.y + Grids.h * 0.5f;
		DrawLine(Left.x + Left.w + 4.0f, Y, Right.x - 4.0f, Y, ColorRGBA(1.0f, 1.0f, 1.0f, 0.35f));
		const float P = std::fmod(T * 0.8f, 1.0f);
		const float DotX = (Left.x + Left.w + 4.0f) + (Right.x - 4.0f - (Left.x + Left.w + 4.0f)) * P;
		DrawDisc(DotX, Y, 3.0f, Accent.WithAlpha(0.95f));

		const float K = 0.5f + 0.5f * std::sin(T * 1.2f);
		CUIRect Toggle = {ToggleArea.x + (ToggleArea.w - 54.0f) * 0.5f, ToggleArea.y + ToggleArea.h * 0.5f - 10.0f, 54.0f, 20.0f};
		Toggle.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.10f), IGraphics::CORNER_ALL, 10.0f);
		CUIRect Knob = {Toggle.x + 3.0f + (Toggle.w - 6.0f - 14.0f) * K, Toggle.y + 3.0f, 14.0f, 14.0f};
		Knob.Draw(Accent, IGraphics::CORNER_ALL, 7.0f);
		break;
	}
	case 7:
	default:
	{
		const char *apKeys[] = {"Ctrl+P", "Ctrl+S", "Ctrl+Z", "Ctrl+F4", "Tab", "Home", "F1", "Ctrl+F5"};
		const int NumKeys = (int)std::size(apKeys);
		const int Cols = 2;
		const int Rows = 4;
		const float GapX = 8.0f;
		const float GapY = 10.0f;
		const float KeyW = (Area.w - GapX) / Cols;
		const float KeyH = 30.0f;
		const float TotalH = Rows * KeyH + (Rows - 1) * GapY;
		const float StartY = Area.y + std::max(0.0f, (Area.h - TotalH) * 0.5f);
		const int Current = ((int)(T * 1.8f)) % NumKeys;

		for(int Idx = 0; Idx < NumKeys; Idx++)
		{
			const int Col = Idx % Cols;
			const int Row = Idx / Cols;
			CUIRect Key = {Area.x + Col * (KeyW + GapX), StartY + Row * (KeyH + GapY), KeyW, KeyH};
			if(Idx == Current)
			{
				CUIRect Glow = Key;
				Glow.Margin(-2.0f, &Glow);
				Glow.Draw(Accent.WithAlpha(0.30f), IGraphics::CORNER_ALL, 7.0f);
				Key.Draw(Accent.WithAlpha(0.80f), IGraphics::CORNER_ALL, 5.0f);
			}
			else
			{
				Key.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.07f), IGraphics::CORNER_ALL, 5.0f);
			}
			SLabelProperties Props;
			Props.SetColor(Idx == Current ? ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f) : ColorRGBA(0.82f, 0.84f, 0.90f, 0.85f));
			Ui()->DoLabel(&Key, apKeys[Idx], 8.0f, TEXTALIGN_MC, Props);
		}
		break;
	}
	}
}

void CEditorTutorial::Render()
{
	if(!Active())
		return;

	// Prevent UI elements below the tutorial from receiving clicks.
	Ui()->SetHotItem(this);
	Ui()->MapScreen();

	const CUIRect *pScreen = Ui()->Screen();
	const ColorRGBA Accent = EditorTheme::AccentColor();
	const float Entrance = std::clamp(m_OpenTime / 0.22f, 0.0f, 1.0f);
	const float Eased = 1.0f - (1.0f - Entrance) * (1.0f - Entrance);

	CUIRect Overlay = *pScreen;
	Overlay.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.55f * Eased), IGraphics::CORNER_NONE, 0.0f);

	const float PanelW = std::min(pScreen->w - 32.0f, 604.0f);
	const float PanelH = std::min(pScreen->h - 28.0f, 486.0f);
	CUIRect Panel = {
		pScreen->x + (pScreen->w - PanelW) * 0.5f,
		pScreen->y + (pScreen->h - PanelH) * 0.5f + (1.0f - Eased) * 12.0f,
		PanelW,
		PanelH,
	};
	CUIRect Border = Panel;
	Border.Margin(-1.0f, &Border);
	Border.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.14f), IGraphics::CORNER_ALL, 11.0f);
	Panel.Draw(ColorRGBA(0.062f, 0.066f, 0.082f, 0.985f), IGraphics::CORNER_ALL, 10.0f);

	CUIRect Inner = Panel;
	Inner.Margin(14.0f, &Inner);

	CUIRect Header, HeaderRest;
	Inner.HSplitTop(22.0f, &Header, &HeaderRest);

	SLabelProperties HeaderProps;
	HeaderProps.SetColor(ColorRGBA(1.0f, 1.0f, 1.0f, 0.55f));
	Ui()->DoLabel(&Header, "TCEDITOR - QUICK TOUR", 9.0f, TEXTALIGN_ML, HeaderProps);

	SLabelProperties CounterProps;
	CounterProps.SetColor(Accent.WithAlpha(0.95f));
	char aCounter[32];
	str_format(aCounter, sizeof(aCounter), "%d / %d", m_Page + 1, NUM_PAGES);
	Ui()->DoLabel(&Header, aCounter, 9.0f, TEXTALIGN_MR, CounterProps);

	CUIRect ContentArea, Footer;
	HeaderRest.HSplitTop(8.0f, nullptr, &ContentArea);
	ContentArea.HSplitBottom(30.0f, &ContentArea, &Footer);
	ContentArea.HSplitBottom(10.0f, nullptr, &ContentArea);

	const float AnimWidth = std::clamp(ContentArea.w * 0.40f, 170.0f, 224.0f);
	CUIRect AnimRect, ContentRight;
	ContentArea.VSplitLeft(AnimWidth, &AnimRect, &ContentRight);
	ContentRight.VSplitLeft(14.0f, nullptr, &ContentRight);

	AnimRect.Draw(ColorRGBA(0.035f, 0.038f, 0.050f, 0.95f), IGraphics::CORNER_ALL, 8.0f);
	Ui()->ClipEnable(&AnimRect);
	RenderAnimation(AnimRect);
	Ui()->ClipDisable();

	CUIRect TitleRect, Body;
	ContentRight.HSplitTop(24.0f, &TitleRect, &Body);
	Body.HSplitTop(8.0f, nullptr, &Body);

	const STutorialPage &Page = s_aPages[m_Page];
	SLabelProperties TitleProps;
	TitleProps.SetColor(ColorRGBA(1.0f, 1.0f, 1.0f, 0.96f));
	TitleProps.m_MaxWidth = TitleRect.w;
	Ui()->DoLabel(&TitleRect, Page.m_pTitle, 14.0f, TEXTALIGN_ML, TitleProps);
	CUIRect TitleBar = {TitleRect.x, TitleRect.y + TitleRect.h - 3.0f, 38.0f, 2.5f};
	TitleBar.Draw(Accent, IGraphics::CORNER_ALL, 1.25f);

	int NumBullets = 0;
	while(NumBullets < 6 && Page.m_apBullets[NumBullets] != nullptr)
		NumBullets++;

	if(NumBullets > 0)
	{
		const float SlotH = std::min(56.0f, Body.h / (float)NumBullets);
		Body.y += std::max(0.0f, (Body.h - SlotH * NumBullets) * 0.30f);
		for(int i = 0; i < NumBullets; i++)
		{
			CUIRect Line;
			Body.HSplitTop(SlotH, &Line, &Body);
			CUIRect Dot = {Line.x + 1.0f, Line.y + 8.0f, 4.0f, 4.0f};
			Dot.Draw(Accent.WithAlpha(0.9f), IGraphics::CORNER_ALL, 2.0f);

			CUIRect LineText = Line;
			LineText.x += 12.0f;
			LineText.w -= 12.0f;
			LineText.y += 3.0f;
			LineText.h -= 3.0f;
			SLabelProperties BulletProps;
			BulletProps.SetColor(ColorRGBA(0.86f, 0.88f, 0.92f, 0.95f));
			BulletProps.m_MaxWidth = LineText.w;
			Ui()->DoLabel(&LineText, Page.m_apBullets[i], 10.0f, TEXTALIGN_TL, BulletProps);
		}
	}

	CUIRect BackRect, NextRect, SkipRect, DotsRect;
	Footer.VSplitLeft(72.0f, &BackRect, &Footer);
	Footer.VSplitRight(92.0f, &Footer, &NextRect);
	Footer.VSplitRight(8.0f, &Footer, nullptr);
	Footer.VSplitRight(64.0f, &Footer, &SkipRect);
	Footer.VSplitRight(10.0f, &Footer, nullptr);
	DotsRect = Footer;

	static int s_BackButton = 0;
	static int s_NextButton = 0;
	static int s_SkipButton = 0;

	const bool FirstPage = m_Page == 0;
	const bool LastPage = m_Page == NUM_PAGES - 1;
	if(Editor()->DoButton_Editor(&s_BackButton, "Back", FirstPage ? -1 : 0, &BackRect, BUTTONFLAG_LEFT, nullptr))
		PrevPage();
	if(Editor()->DoButton_Editor(&s_SkipButton, "Skip", 0, &SkipRect, BUTTONFLAG_LEFT, nullptr))
	{
		Close();
		return;
	}
	if(Editor()->DoButton_Editor(&s_NextButton, LastPage ? "Finish" : "Next", 0, &NextRect, BUTTONFLAG_LEFT, nullptr))
	{
		NextPage();
		if(!Active())
			return;
	}

	const float DotSpacing = 14.0f;
	const float TotalDotsW = (NUM_PAGES - 1) * DotSpacing + 6.0f;
	const float StartX = DotsRect.x + (DotsRect.w - TotalDotsW) * 0.5f;
	const float DotY = DotsRect.y + DotsRect.h * 0.5f - 3.0f;
	for(int i = 0; i < NUM_PAGES; i++)
	{
		const bool Current = i == m_Page;
		CUIRect Dot = {StartX + i * DotSpacing - (Current ? 1.0f : 0.0f), DotY - (Current ? 1.0f : 0.0f), Current ? 8.0f : 6.0f, Current ? 8.0f : 6.0f};
		Dot.Draw(Current ? Accent : ColorRGBA(1.0f, 1.0f, 1.0f, 0.22f), IGraphics::CORNER_ALL, Current ? 4.0f : 3.0f);
	}
}
