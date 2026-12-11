#include "platform.hpp"
#include "imgui/imgui_internal.h"


static const float FontSize = 14.0f;

static void ApplyStyle(float scale)
{
	ImGuiStyle& style = ImGui::GetStyle();
	style = ImGuiStyle();
	ImGui::StyleColorsDark(&style);
	style.WindowPadding = ImVec2(8.0f, 6.0f);
	style.FramePadding = ImVec2(6.0f, 3.0f);
	style.ItemSpacing = ImVec2(8.0f, 5.0f);
	style.ScrollbarSize = 14.0f;
	style.FrameRounding = 2.0f;
	style.PopupRounding = 2.0f;
	style.ScrollbarRounding = 2.0f;
	style.SeparatorTextBorderSize = 1.0f;
	style.Colors[ImGuiCol_WindowBg] = ImVec4(0.11f, 0.11f, 0.12f, 1.0f);
	style.Colors[ImGuiCol_PopupBg] = ImVec4(0.14f, 0.14f, 0.15f, 1.0f);
	style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.5f);
	style.ScaleAllSizes(scale);
	style.FontSizeBase = FontSize;
	style.FontScaleDpi = scale;
}

static std::string FindFont()
{
	static const char* const FileName = "deja_vu_sans.ttf";

	const std::string folder = GetExecutableDirectory();
	const std::string candidates[] =
	{
		JoinPath(folder, FileName),
		JoinPath(JoinPath(folder, "viewer_data"), FileName),
		"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
		"/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
		"/usr/share/fonts/TTF/DejaVuSans.ttf"
	};
	for(size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i)
	{
		if(FileExists(candidates[i]))
		{
			return candidates[i];
		}
	}

	return std::string();
}

void InitImGui()
{
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = NULL;
	io.LogFilename = NULL;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

	const std::string fontPath = FindFont();
	if(fontPath.empty() || io.Fonts->AddFontFromFileTTF(fontPath.c_str(), FontSize) == NULL)
	{
		App::LogWarning("Couldn't load deja_vu_sans.ttf: some characters won't be displayed");
		io.Fonts->AddFontDefault();
	}
	ApplyStyle(1.0f);
}

void SetUIScale(float scale)
{
	static float currentScale = 1.0f;

	scale = scale < 0.5f ? 0.5f : (scale > 4.0f ? 4.0f : scale);
	if(scale != currentScale)
	{
		currentScale = scale;
		ApplyStyle(scale);
	}
}

static int s_redrawCount = 0;

bool IsRedrawNeeded()
{
	return s_redrawCount > 0;
}

void OnBeforeFrame()
{
	// Dear ImGui needs a few frames to settle after an input event.
	if(ImGui::GetCurrentContext()->InputEventsQueue.Size > 0)
	{
		s_redrawCount = 3;
	}
	else if(s_redrawCount > 0)
	{
		--s_redrawCount;
	}
}
