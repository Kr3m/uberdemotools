#include "app.hpp"
#include "imgui/imgui_internal.h"

#include <algorithm>
#include <map>


static const ImVec4 InvalidInputColor(0.55f, 0.15f, 0.15f, 1.0f);


TableView::TableView()
	: Sortable(false)
	, CanCut(false)
	, _orderValid(false)
{
}

void TableView::Reset()
{
	_selection.Clear();
	_order.clear();
	_orderValid = false;
}

void TableView::SelectRow(int row)
{
	_selection.Clear();
	_selection.SetItemSelected((ImGuiID)(row + 1), true);
}

std::vector<int> TableView::GetSelectedRows()
{
	std::vector<int> rows;
	for(size_t i = 0; i < _order.size(); ++i)
	{
		if(_selection.Contains((ImGuiID)(_order[i] + 1)))
		{
			rows.push_back(_order[i]);
		}
	}

	return rows;
}

struct SortKey
{
	std::string Text;
	int Number;
	int Row;
};

void TableView::Sort(TableSource& source, int column, bool ascending)
{
	const int rowCount = source.GetRowCount();
	std::vector<SortKey> keys((size_t)rowCount);
	for(int i = 0; i < rowCount; ++i)
	{
		keys[i].Row = i;
		keys[i].Number = 0;
		if(!source.GetSortValue(keys[i].Number, i, column))
		{
			keys[i].Text = ToLower(source.GetCell(i, column));
		}
	}

	std::stable_sort(keys.begin(), keys.end(), [=](const SortKey& a, const SortKey& b)
	{
		const SortKey& x = ascending ? a : b;
		const SortKey& y = ascending ? b : a;
		return x.Number != y.Number ? x.Number < y.Number : x.Text < y.Text;
	});

	_order.resize((size_t)rowCount);
	for(int i = 0; i < rowCount; ++i)
	{
		_order[i] = keys[i].Row;
	}
	_orderValid = true;
}

void TableView::Draw(const char* id, TableSource& source, const ImVec2& size, App& app)
{
	const std::vector<TableColumn>& columns = source.GetColumns();
	const int rowCount = source.GetRowCount();
	if(!_orderValid || (int)_order.size() != rowCount)
	{
		_order.resize((size_t)rowCount);
		for(int i = 0; i < rowCount; ++i)
		{
			_order[i] = i;
		}
		_orderValid = true;
	}

	ImGuiTableFlags flags =
		ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersInnerV |
		ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit;
	if(Sortable)
	{
		flags |= ImGuiTableFlags_Sortable | ImGuiTableFlags_SortTristate;
	}
	if(!ImGui::BeginTable(id, (int)columns.size(), flags, size))
	{
		return;
	}

	const float scale = ImGui::GetFontSize() / 13.0f;
	ImGui::TableSetupScrollFreeze(0, 1);
	for(size_t i = 0; i < columns.size(); ++i)
	{
		ImGui::TableSetupColumn(columns[i].Title, ImGuiTableColumnFlags_WidthFixed, columns[i].Width * scale);
	}

	ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
	for(size_t i = 0; i < columns.size(); ++i)
	{
		if(ImGui::TableSetColumnIndex((int)i))
		{
			ImGui::TableHeader(columns[i].Title);
			if(columns[i].ToolTip != NULL)
			{
				SetItemToolTip(columns[i].ToolTip);
			}
		}
	}

	ImGuiTableSortSpecs* const sortSpecs = Sortable ? ImGui::TableGetSortSpecs() : NULL;
	if(sortSpecs != NULL && sortSpecs->SpecsDirty)
	{
		if(sortSpecs->SpecsCount > 0)
		{
			Sort(source, sortSpecs->Specs[0].ColumnIndex, sortSpecs->Specs[0].SortDirection == ImGuiSortDirection_Ascending);
		}
		else
		{
			for(int i = 0; i < rowCount; ++i)
			{
				_order[i] = i;
			}
		}
		sortSpecs->SpecsDirty = false;
	}

	_selection.UserData = this;
	_selection.AdapterIndexToStorageId = [](ImGuiSelectionBasicStorage* self, int index)
	{
		return (ImGuiID)(((const TableView*)self->UserData)->_order[index] + 1);
	};
	const ImGuiMultiSelectFlags selectFlags = ImGuiMultiSelectFlags_ClearOnEscape | ImGuiMultiSelectFlags_BoxSelect1d;
	ImGuiMultiSelectIO* selectIO = ImGui::BeginMultiSelect(selectFlags, _selection.Size, rowCount);
	_selection.ApplyRequests(selectIO);

	ImGuiListClipper clipper;
	clipper.Begin(rowCount);
	if(selectIO->RangeSrcItem != -1)
	{
		clipper.IncludeItemByIndex((int)selectIO->RangeSrcItem);
	}
	bool openMenu = false;
	while(clipper.Step())
	{
		for(int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
		{
			const int row = _order[i];
			ImGui::TableNextRow();
			ImGui::PushID(i);
			for(int j = 0; j < (int)columns.size(); ++j)
			{
				// The first column can't be skipped because it has the selectable.
				if(!ImGui::TableSetColumnIndex(j) && j > 0)
				{
					continue;
				}
				const std::string text = source.GetCell(row, j);
				if(j == 0)
				{
					ImGui::SetNextItemSelectionUserData(i);
					ImGui::Selectable("##row", _selection.Contains((ImGuiID)(row + 1)), ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap);
					openMenu = openMenu || (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right));
					ImGui::SameLine(0.0f, 0.0f);
				}
				ImGui::TextUnformatted(text.c_str(), text.c_str() + text.size());
				const float textWidth = ImGui::GetItemRectSize().x;
				if(textWidth > ImGui::GetColumnWidth() && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay))
				{
					SetItemToolTip(text.c_str());
				}
			}
			ImGui::PopID();
		}
	}

	selectIO = ImGui::EndMultiSelect();
	_selection.ApplyRequests(selectIO);

	bool copy = false;
	bool cut = false;
	if(ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) && _selection.Size > 0)
	{
		copy = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C);
		cut = CanCut && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_T);
	}
	if(openMenu)
	{
		ImGui::OpenPopup("RowMenu");
	}
	if(ImGui::BeginPopup("RowMenu"))
	{
		if(CanCut && ImGui::MenuItem("Cut by Time", "Ctrl+T", false, _selection.Size > 0))
		{
			cut = true;
		}
		if(ImGui::MenuItem("Copy to Clipboard", "Ctrl+C", false, _selection.Size > 0))
		{
			copy = true;
		}
		source.DrawMenuItems();
		ImGui::EndPopup();
	}
	ImGui::EndTable();

	if(copy)
	{
		std::string text;
		const std::vector<int> rows = GetSelectedRows();
		for(size_t i = 0; i < rows.size(); ++i)
		{
			text += (i > 0 ? "\n" : "") + source.GetRowText(rows[i]);
		}
		ImGui::SetClipboardText(text.c_str());
	}

	if(cut)
	{
		const std::vector<int> rows = GetSelectedRows();
		int gameStateIndex = -1;
		int startTimeMs = UDT_S32_MAX;
		int endTimeMs = UDT_S32_MIN;
		for(size_t i = 0; i < rows.size(); ++i)
		{
			CutRange range;
			if(!source.GetCutRange(range, rows[i]))
			{
				continue;
			}
			if(gameStateIndex == -1)
			{
				gameStateIndex = range.GameStateIndex;
			}
			// Server times start over with each gamestate.
			if(range.GameStateIndex == gameStateIndex)
			{
				startTimeMs = std::min(startTimeMs, range.StartTimeMs);
				endTimeMs = std::max(endTimeMs, range.EndTimeMs);
			}
		}
		if(gameStateIndex != -1)
		{
			app.CutByTime(gameStateIndex, startTimeMs, endTimeMs);
		}
	}
}

void SetItemToolTip(const char* text)
{
	if(ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled) && ImGui::BeginTooltip())
	{
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
		ImGui::TextUnformatted(text);
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}
}

void BeginGroupBox(const char* title)
{
	ImGui::BeginGroup();
	ImGui::SeparatorText(title);
	ImGui::PushID(title);
}

void EndGroupBox()
{
	ImGui::PopID();
	ImGui::EndGroup();
	ImGui::Spacing();
}

void DrawHelp(const char* text)
{
	BeginGroupBox("Help");
	ImGui::PushTextWrapPos(0.0f);
	ImGui::TextUnformatted(text);
	ImGui::PopTextWrapPos();
	EndGroupBox();
}

bool BeginForm(const char* id, float labelWidth)
{
	if(!ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingFixedFit))
	{
		return false;
	}
	ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, labelWidth * ImGui::GetFontSize() / 13.0f);
	ImGui::TableSetupColumn("control", ImGuiTableColumnFlags_WidthStretch);

	return true;
}

void FormRow(const char* label)
{
	ImGui::TableNextRow();
	ImGui::TableNextColumn();
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(label);
	ImGui::TableNextColumn();
}

void EndForm()
{
	ImGui::EndTable();
}

// The text being edited. Only one text box can be active at once.
struct EditedText
{
	ImGuiID Id;
	std::string Text;
};

static EditedText s_editedText;

// The text box shows the formatted value until it's being edited.
// The value is only changed when the text can be parsed.
static bool InputParsed(const char* id, const std::string& formattedValue, const char* toolTip, const std::function<bool(const std::string& text)>& parse)
{
	const ImGuiID itemId = ImGui::GetID(id);
	std::string text = s_editedText.Id == itemId ? s_editedText.Text : formattedValue;
	const bool invalid = s_editedText.Id == itemId && !parse(text);
	if(invalid)
	{
		ImGui::PushStyleColor(ImGuiCol_FrameBg, InvalidInputColor);
	}
	ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
	const bool edited = ImGui::InputText(id, &text);
	if(invalid)
	{
		ImGui::PopStyleColor();
	}

	bool changed = false;
	if(ImGui::IsItemActive())
	{
		changed = edited && parse(text);
		s_editedText.Id = itemId;
		s_editedText.Text = text;
	}
	else if(s_editedText.Id == itemId)
	{
		s_editedText.Id = 0;
	}
	if(toolTip != NULL)
	{
		SetItemToolTip(toolTip);
	}

	return changed;
}

bool InputInt(const char* id, int& value, int minValue, int maxValue, const char* toolTip)
{
	return InputParsed(id, FormatString("%d", value), toolTip, [&](const std::string& text)
	{
		char* end = NULL;
		const std::string trimmed = Trim(text);
		const long number = strtol(trimmed.c_str(), &end, 10);
		if(trimmed.empty() || *end != '\0' || number < (long)minValue || number > (long)maxValue)
		{
			return false;
		}
		value = (int)number;
		return true;
	});
}

bool InputFloat(const char* id, float& value, const char* toolTip)
{
	return InputParsed(id, FormatString("%g", value), toolTip, [&](const std::string& text)
	{
		char* end = NULL;
		const std::string trimmed = Trim(text);
		const float number = strtof(trimmed.c_str(), &end);
		if(trimmed.empty() || *end != '\0' || !(number >= -1000000.0f && number <= 1000000.0f))
		{
			return false;
		}
		value = number;
		return true;
	});
}

bool InputTimeMs(const char* id, int& valueMs)
{
	// The seconds must be kept as is when the value isn't a multiple of 1000.
	return InputParsed(id, FormatMinutesSeconds(valueMs / 1000), "seconds OR minutes:seconds", [&](const std::string& text)
	{
		int seconds = 0;
		if(!GetTimeSeconds(seconds, text) || seconds < 0 || seconds > UDT_S32_MAX / 1000)
		{
			return false;
		}
		if(seconds != valueMs / 1000)
		{
			valueMs = seconds * 1000;
		}
		return true;
	});
}

bool InputRange(const char* id, int& value, int minValue, int maxValue)
{
	bool changed = false;
	ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
	if(ImGui::BeginCombo(id, FormatString("%d", value).c_str()))
	{
		for(int i = minValue; i <= maxValue; ++i)
		{
			if(ImGui::Selectable(FormatString("%d", i).c_str(), i == value))
			{
				value = i;
				changed = true;
			}
		}
		ImGui::EndCombo();
	}

	return changed;
}

bool InputCheckList(const char* id, u64& mask, const std::vector<std::string>& names, int columnCount)
{
	const u64 oldMask = mask;
	const int count = std::min((int)names.size(), 64);
	ImGui::PushID(id);
	if(ImGui::Button("Check All"))
	{
		mask = ~(u64)0;
	}
	ImGui::SameLine();
	if(ImGui::Button("Uncheck All"))
	{
		mask = 0;
	}
	if(ImGui::BeginTable("##list", columnCount, ImGuiTableFlags_SizingStretchSame))
	{
		for(int i = 0; i < count; ++i)
		{
			ImGui::TableNextColumn();
			bool checked = (mask & ((u64)1 << i)) != 0;
			if(ImGui::Checkbox(Capitalize(names[i]).c_str(), &checked))
			{
				mask ^= (u64)1 << i;
			}
		}
		ImGui::EndTable();
	}
	ImGui::PopID();

	return mask != oldMask;
}

bool DrawOkCancel(bool& ok, bool okEnabled)
{
	const ImVec2 size(ImGui::GetFontSize() * 6.0f, 0.0f);
	ImGui::Spacing();
	ImGui::BeginDisabled(!okEnabled);
	const bool okPressed = ImGui::Button("OK", size) || (okEnabled && ImGui::IsKeyPressed(ImGuiKey_Enter, false));
	ImGui::EndDisabled();
	ImGui::SameLine();
	const bool cancelPressed = ImGui::Button("Cancel", size) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
	ok = okPressed;

	return okPressed || cancelPressed;
}

std::string Join(const std::vector<std::string>& strings, const char* separator)
{
	std::string result;
	for(size_t i = 0; i < strings.size(); ++i)
	{
		result += (i > 0 ? separator : "") + strings[i];
	}

	return result;
}
