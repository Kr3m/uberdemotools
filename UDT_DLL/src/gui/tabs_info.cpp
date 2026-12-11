#include "app.hpp"

#include <algorithm>


static const ImVec4 BestValueColor(1.0f, 0.85f, 0.35f, 1.0f);
static const char* const GameStateToolTip = "GameState Index";


//
// Table sources
//

struct DemoSource : public TableSource
{
	DemoSource() : CurrentDemo(NULL)
	{
	}

	const Demo* CurrentDemo; // Only valid during a draw call.

protected:
	const DemoData& GetData() const { return CurrentDemo->Data; }

	static void SetCutRange(CutRange& range, int gameStateIndex, int startTimeMs, int endTimeMs)
	{
		range.GameStateIndex = gameStateIndex;
		range.StartTimeMs = startTimeMs;
		range.EndTimeMs = endTimeMs;
	}
};

struct GeneralSource : public DemoSource
{
	virtual int GetRowCount() { return (int)Rows.size(); }

	virtual const std::vector<TableColumn>& GetColumns()
	{
		static const std::vector<TableColumn> columns = { { "Name", 170.0f, NULL }, { "Value", 400.0f, NULL } };
		return columns;
	}

	virtual std::string GetCell(int row, int column) { return column == 0 ? Rows[row].Name : Rows[row].Value; }
	virtual std::string GetRowText(int row) { return "\"" + Trim(Rows[row].Name) + "\": \"" + Rows[row].Value + "\""; }

	virtual void DrawMenuItems()
	{
		if(ImGui::MenuItem("Copy Values to Clipboard"))
		{
			CopyValues = true;
		}
	}

	std::vector<ConfigStringInfo> Rows;
	bool CopyValues = false;
};

struct ChatSource : public DemoSource
{
	virtual int GetRowCount() { return (int)GetData().ChatEvents.size(); }

	virtual const std::vector<TableColumn>& GetColumns()
	{
		static const std::vector<TableColumn> columns =
		{
			{ "GS", 35.0f, GameStateToolTip }, { "Time", 60.0f, NULL }, { "Scope", 50.0f, NULL }, { "Player Name", 130.0f, NULL }, { "Message", 400.0f, NULL }
		};
		return columns;
	}

	virtual std::string GetCell(int row, int column)
	{
		const ChatEventInfo& item = GetData().ChatEvents[row];
		switch(column)
		{
			case 0: return FormatString("%d", item.GameStateIndex);
			case 1: return FormatMinutesSecondsFromMs(item.TimeMs);
			case 2: return item.TeamChat ? "team" : "global";
			case 3: return item.Player;
			default: return item.Message;
		}
	}

	virtual std::string GetRowText(int row)
	{
		return "[" + GetCell(row, 1) + "] (" + GetCell(row, 2) + ") <" + GetCell(row, 3) + "> " + GetCell(row, 4);
	}

	virtual bool GetSortValue(int& value, int row, int column)
	{
		const ChatEventInfo& item = GetData().ChatEvents[row];
		value = column == 0 ? item.GameStateIndex : item.TimeMs;
		return column <= 1;
	}

	virtual bool GetCutRange(CutRange& range, int row)
	{
		const ChatEventInfo& item = GetData().ChatEvents[row];
		SetCutRange(range, item.GameStateIndex, item.TimeMs, item.TimeMs);
		return true;
	}
};

struct ObituarySource : public DemoSource
{
	virtual int GetRowCount() { return (int)GetData().FragEvents.size(); }

	virtual const std::vector<TableColumn>& GetColumns()
	{
		static const std::vector<TableColumn> columns =
		{
			{ "GS", 35.0f, GameStateToolTip }, { "Time", 60.0f, NULL }, { "Attacker", 155.0f, NULL }, { "Target", 155.0f, NULL }, { "Cause of Death", 155.0f, NULL }
		};
		return columns;
	}

	virtual std::string GetCell(int row, int column)
	{
		const FragEventInfo& item = GetData().FragEvents[row];
		switch(column)
		{
			case 0: return FormatString("%d", item.GameStateIndex);
			case 1: return FormatMinutesSecondsFromMs(item.TimeMs);
			case 2: return item.Attacker;
			case 3: return item.Victim;
			default: return item.MeanOfDeath;
		}
	}

	virtual std::string GetRowText(int row)
	{
		return "[" + GetCell(row, 1) + "] <" + GetCell(row, 2) + "> " + GetCell(row, 4) + " <" + GetCell(row, 3) + ">";
	}

	virtual bool GetSortValue(int& value, int row, int column)
	{
		const FragEventInfo& item = GetData().FragEvents[row];
		value = column == 0 ? item.GameStateIndex : item.TimeMs;
		return column <= 1;
	}

	virtual bool GetCutRange(CutRange& range, int row)
	{
		const FragEventInfo& item = GetData().FragEvents[row];
		SetCutRange(range, item.GameStateIndex, item.TimeMs, item.TimeMs);
		return true;
	}
};

struct CommandSource : public DemoSource
{
	virtual int GetRowCount() { return (int)GetData().Commands.size(); }

	virtual const std::vector<TableColumn>& GetColumns()
	{
		static const std::vector<TableColumn> columns =
		{
			{ "GS", 35.0f, GameStateToolTip }, { "Time", 60.0f, NULL }, { "Command", 75.0f, NULL }, { "Value", 500.0f, NULL }
		};
		return columns;
	}

	virtual std::string GetCell(int row, int column)
	{
		const CommandInfo& item = GetData().Commands[row];
		switch(column)
		{
			case 0: return FormatString("%d", item.GameStateIndex);
			case 1: return item.TimeMs == UDT_S32_MIN ? std::string() : FormatMinutesSecondsFromMs(item.TimeMs);
			case 2: return item.Command;
			default: return item.Value;
		}
	}

	virtual std::string GetRowText(int row)
	{
		const std::string time = GetCell(row, 1);
		return (time.empty() ? std::string() : "[" + time + "] ") + "(gs " + GetCell(row, 0) + ") " + GetCell(row, 2) + " " + GetCell(row, 3);
	}

	virtual bool GetSortValue(int& value, int row, int column)
	{
		const CommandInfo& item = GetData().Commands[row];
		value = column == 0 ? item.GameStateIndex : item.TimeMs;
		return column <= 1;
	}

	virtual bool GetCutRange(CutRange& range, int row)
	{
		const CommandInfo& item = GetData().Commands[row];
		SetCutRange(range, item.GameStateIndex, item.TimeMs, item.TimeMs);
		return item.TimeMs != UDT_S32_MIN;
	}
};

struct ScoreSource : public DemoSource
{
	virtual int GetRowCount() { return (int)GetData().Scores.size(); }

	virtual const std::vector<TableColumn>& GetColumns()
	{
		static const std::vector<TableColumn> teamColumns =
		{
			{ "GS", 35.0f, GameStateToolTip }, { "Time", 60.0f, NULL }, { "RED Team", 90.0f, NULL }, { "BLUE Team", 90.0f, NULL }
		};
		static const std::vector<TableColumn> wolfColumns =
		{
			{ "GS", 35.0f, GameStateToolTip }, { "Time", 60.0f, NULL }, { "Axis Team", 90.0f, NULL }, { "Allies Team", 90.0f, NULL }
		};
		static const std::vector<TableColumn> playerColumns =
		{
			{ "GS", 35.0f, GameStateToolTip }, { "Time", 60.0f, NULL }, { "Player 1", 175.0f, NULL }, { "Score 1", 75.0f, NULL }, { "Score 2", 75.0f, NULL }, { "Player 2", 175.0f, NULL }
		};

		return GetData().TeamMode ? (IsWolfensteinProtocol(CurrentDemo->Protocol) ? wolfColumns : teamColumns) : playerColumns;
	}

	virtual std::string GetCell(int row, int column)
	{
		const ScoreInfo& item = GetData().Scores[row];
		if(GetData().TeamMode && column >= 2)
		{
			++column;
		}
		switch(column)
		{
			case 0: return FormatString("%d", item.GameStateIndex);
			case 1: return FormatMinutesSecondsFromMs(item.TimeMs);
			case 2: return item.Name1;
			case 3: return FormatString("%d", item.Score1);
			case 4: return FormatString("%d", item.Score2);
			default: return item.Name2;
		}
	}

	virtual std::string GetRowText(int row)
	{
		const std::string start = "[" + GetCell(row, 0) + "] (" + GetCell(row, 1) + ") " + GetCell(row, 2) + " " + GetCell(row, 3);
		return GetData().TeamMode ? start : start + " - " + GetCell(row, 4) + " " + GetCell(row, 5);
	}

	virtual bool GetCutRange(CutRange& range, int row)
	{
		const ScoreInfo& item = GetData().Scores[row];
		SetCutRange(range, item.GameStateIndex, item.TimeMs, item.TimeMs);
		return true;
	}
};

struct CaptureSource : public DemoSource
{
	virtual int GetRowCount() { return (int)GetData().FlagCaptures.size(); }

	virtual const std::vector<TableColumn>& GetColumns()
	{
		static const std::vector<TableColumn> columns =
		{
			{ "GS", 35.0f, GameStateToolTip }, { "Times", 100.0f, NULL }, { "Duration", 75.0f, NULL }, { "BPU", 50.0f, "Base Pick-Up" }, { "Player", 175.0f, NULL }, { "Map", 175.0f, NULL }
		};
		return columns;
	}

	virtual std::string GetCell(int row, int column)
	{
		const FlagCaptureInfo& item = GetData().FlagCaptures[row];
		switch(column)
		{
			case 0: return FormatString("%d", item.GameStateIndex);
			case 1: return FormatMinutesSecondsFromMs(item.StartTimeMs) + " - " + FormatMinutesSecondsFromMs(item.EndTimeMs);
			case 2: return FormatString("%.3fs", (double)(item.EndTimeMs - item.StartTimeMs) / 1000.0);
			case 3: return item.BaseToBase ? "yes" : "no";
			case 4: return item.Player;
			default: return item.Map;
		}
	}

	virtual std::string GetRowText(int row)
	{
		return "[" + GetCell(row, 0) + "] (" + GetCell(row, 1) + ") " + GetCell(row, 2) + " " + GetCell(row, 4) + " " + GetCell(row, 5);
	}

	virtual bool GetCutRange(CutRange& range, int row)
	{
		const FlagCaptureInfo& item = GetData().FlagCaptures[row];
		SetCutRange(range, item.GameStateIndex, item.StartTimeMs, item.EndTimeMs);
		return true;
	}
};


//
// Stats
//

struct StatsRow
{
	std::string Name;
	std::vector<std::string> Values; // One per team or player.
	int BestIndex;
};

// The teams and players don't necessarily have the same fields.
static void BuildStatsRows(std::vector<StatsRow>& rows, const std::vector<StatsGroup>& groups, int fieldCount)
{
	rows.clear();
	for(int i = -1; i < fieldCount; ++i)
	{
		StatsRow row;
		row.Values.resize(groups.size());
		bool found = false;
		for(size_t j = 0; j < groups.size(); ++j)
		{
			const StatsField* const field = groups[j].FindField(i);
			if(field != NULL)
			{
				row.Name = field->Name;
				row.Values[j] = field->Value;
				found = true;
			}
		}
		if(found)
		{
			row.BestIndex = FindBestGroup(groups, i);
			rows.push_back(row);
		}
	}
}

static std::string FormatStatsRows(const std::vector<StatsRow>& rows, const std::vector<std::string>& names)
{
	std::string text;
	for(size_t i = 0; i < names.size(); ++i)
	{
		text += "\t" + names[i];
	}
	for(size_t i = 0; i < rows.size(); ++i)
	{
		text += "\n" + rows[i].Name;
		for(size_t j = 0; j < rows[i].Values.size(); ++j)
		{
			text += "\t" + rows[i].Values[j];
		}
	}

	return text;
}

static void DrawStatsTable(const char* title, const std::vector<StatsRow>& rows, const std::vector<std::string>& names)
{
	BeginGroupBox(title);
	const float scale = ImGui::GetFontSize() / 13.0f;
	const float height = ImGui::GetTextLineHeightWithSpacing() * (float)(rows.size() + 1) + ImGui::GetStyle().ScrollbarSize + 4.0f;
	const ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollX | ImGuiTableFlags_SizingFixedFit;
	// A table is limited to 512 columns, a match to 64 players.
	if(ImGui::BeginTable("Stats", (int)names.size() + 1, flags, ImVec2(0.0f, height)))
	{
		ImGui::TableSetupScrollFreeze(1, 0);
		ImGui::TableSetupColumn("##name", ImGuiTableColumnFlags_WidthFixed, 160.0f * scale);
		for(size_t i = 0; i < names.size(); ++i)
		{
			// Different players can have the same name.
			ImGui::TableSetupColumn(FormatString("%s##%d", names[i].c_str(), (int)i).c_str(), ImGuiTableColumnFlags_WidthFixed, 110.0f * scale);
		}
		ImGui::TableHeadersRow();
		for(size_t i = 0; i < rows.size(); ++i)
		{
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(rows[i].Name.c_str());
			for(size_t j = 0; j < rows[i].Values.size(); ++j)
			{
				if(!ImGui::TableNextColumn())
				{
					continue;
				}
				const bool best = (int)j == rows[i].BestIndex;
				if(best) ImGui::PushStyleColor(ImGuiCol_Text, BestValueColor);
				ImGui::TextUnformatted(rows[i].Values[j].c_str());
				if(best) ImGui::PopStyleColor();
			}
		}
		ImGui::EndTable();
	}
	if(ImGui::BeginPopupContextItem("StatsMenu"))
	{
		if(ImGui::MenuItem("Copy Table to Clipboard"))
		{
			ImGui::SetClipboardText(FormatStatsRows(rows, names).c_str());
		}
		ImGui::EndPopup();
	}
	EndGroupBox();
}


//
// Info tab
//

struct InfoTab::Data
{
	GeneralSource General;
	ChatSource Chat;
	ObituarySource Obituaries;
	CommandSource Commands;
	ScoreSource Scores;
	CaptureSource Captures;
	TableView GeneralView;
	TableView ChatView;
	TableView ObituaryView;
	TableView CommandView;
	TableView ScoreView;
	TableView CaptureView;
	std::vector<StatsRow> TeamRows;
	std::vector<StatsRow> PlayerRows;
	std::vector<std::string> TeamNames;
	std::vector<std::string> PlayerNames;
	int MatchIndex = 0;
	int BuiltMatchIndex = -1;

	void DrawStats(const Demo& demo);
	void BuildStats(const Demo& demo);
};

InfoTab::InfoTab() : _data(new Data())
{
	_data->ChatView.Sortable = true;
	_data->ObituaryView.Sortable = true;
	_data->CommandView.Sortable = true;
	_data->ChatView.CanCut = true;
	_data->ObituaryView.CanCut = true;
	_data->CommandView.CanCut = true;
	_data->ScoreView.CanCut = true;
	_data->CaptureView.CanCut = true;
}

InfoTab::~InfoTab()
{
}

void InfoTab::OnDemoChanged(App& app)
{
	_data->GeneralView.Reset();
	_data->ChatView.Reset();
	_data->ObituaryView.Reset();
	_data->CommandView.Reset();
	_data->ScoreView.Reset();
	_data->CaptureView.Reset();
	_data->MatchIndex = 0;
	_data->BuiltMatchIndex = -1;

	std::vector<ConfigStringInfo>& rows = _data->General.Rows;
	rows.clear();
	const Demo* const demo = app.GetCurrentDemo();
	if(demo == NULL)
	{
		return;
	}

	const ConfigStringInfo firstRows[] =
	{
		{ "Folder Path", GetDirectoryName(demo->FilePath) },
		{ "File Name", demo->FileName },
		{ "Protocol", GetProtocolDescription(demo->Protocol) }
	};
	rows.assign(firstRows, firstRows + 3);
	if(demo->Analyzed)
	{
		rows.insert(rows.end(), demo->Data.Generic.begin(), demo->Data.Generic.end());
	}
	else
	{
		const ConfigStringInfo row = { "", "This demo wasn't analyzed." };
		rows.push_back(row);
	}
}

void InfoTab::Data::BuildStats(const Demo& demo)
{
	const MatchStats& stats = demo.Data.Matches[MatchIndex];
	BuildStatsRows(TeamRows, stats.Teams, (int)udtTeamStatsField::Count);
	BuildStatsRows(PlayerRows, stats.Players, (int)udtPlayerStatsField::Count);
	const bool wolfenstein = IsWolfensteinProtocol(demo.Protocol);
	TeamNames.clear();
	TeamNames.push_back(wolfenstein ? "Axis" : "Red");
	TeamNames.push_back(wolfenstein ? "Allies" : "Blue");
	PlayerNames.clear();
	for(size_t i = 0; i < stats.Players.size(); ++i)
	{
		PlayerNames.push_back(stats.Players[i].Name);
	}
	BuiltMatchIndex = MatchIndex;
}

void InfoTab::Data::DrawStats(const Demo& demo)
{
	const std::vector<MatchStats>& matches = demo.Data.Matches;
	if(matches.empty())
	{
		ImGui::TextDisabled("No match stats were found in this demo.");
		return;
	}

	MatchIndex = std::min(std::max(MatchIndex, 0), (int)matches.size() - 1);
	if(matches.size() > 1)
	{
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("Selected Match:");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.0f);
		if(ImGui::BeginCombo("##match", FormatString("Match #%d", MatchIndex + 1).c_str()))
		{
			for(int i = 0; i < (int)matches.size(); ++i)
			{
				if(ImGui::Selectable(FormatString("Match #%d", i + 1).c_str(), i == MatchIndex))
				{
					MatchIndex = i;
				}
			}
			ImGui::EndCombo();
		}
	}
	if(BuiltMatchIndex != MatchIndex)
	{
		BuildStats(demo);
	}

	const MatchStats& stats = matches[MatchIndex];
	BeginGroupBox("Match Info");
	if(ImGui::BeginTable("Match", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit))
	{
		ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthFixed, 160.0f * ImGui::GetFontSize() / 13.0f);
		ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
		for(size_t i = 0; i < stats.Generic.size(); ++i)
		{
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(stats.Generic[i].Name.c_str());
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(stats.Generic[i].Value.c_str());
		}
		ImGui::EndTable();
	}
	if(ImGui::BeginPopupContextItem("MatchMenu"))
	{
		if(ImGui::MenuItem("Copy Table to Clipboard"))
		{
			std::string text;
			for(size_t i = 0; i < stats.Generic.size(); ++i)
			{
				text += (i > 0 ? "\n" : "") + stats.Generic[i].Name + "\t" + stats.Generic[i].Value;
			}
			ImGui::SetClipboardText(text.c_str());
		}
		ImGui::EndPopup();
	}
	EndGroupBox();

	if(stats.Teams.size() == 2)
	{
		DrawStatsTable("Team Scores and Stats", TeamRows, TeamNames);
	}
	if(!stats.Players.empty())
	{
		DrawStatsTable("Player Scores and Stats", PlayerRows, PlayerNames);
	}
}

static void DrawEvents(App& app, const Demo& demo, const char* title, DemoSource& source, TableView& view)
{
	if(!ImGui::BeginTabItem(title))
	{
		return;
	}
	if(demo.Analyzed)
	{
		source.CurrentDemo = &demo;
		view.Draw(title, source, ImVec2(0.0f, 0.0f), app);
		source.CurrentDemo = NULL;
	}
	else
	{
		ImGui::TextDisabled("This demo was not analyzed.");
	}
	ImGui::EndTabItem();
}

void InfoTab::Draw(App& app)
{
	const Demo* const demo = app.GetCurrentDemo();
	if(demo == NULL)
	{
		ImGui::TextDisabled("No demo is selected.");
		return;
	}

	if(!ImGui::BeginTabBar("InfoTabs"))
	{
		return;
	}
	if(ImGui::BeginTabItem("General"))
	{
		_data->General.CopyValues = false;
		_data->GeneralView.Draw("General", _data->General, ImVec2(0.0f, 0.0f), app);
		if(_data->General.CopyValues)
		{
			const std::vector<int> rows = _data->GeneralView.GetSelectedRows();
			std::vector<std::string> values;
			for(size_t i = 0; i < rows.size(); ++i)
			{
				values.push_back(_data->General.Rows[rows[i]].Value);
			}
			ImGui::SetClipboardText(Join(values, "\n").c_str());
		}
		ImGui::EndTabItem();
	}
	DrawEvents(app, *demo, "Chat", _data->Chat, _data->ChatView);
	DrawEvents(app, *demo, "Obituaries", _data->Obituaries, _data->ObituaryView);
	if(ImGui::BeginTabItem("Stats"))
	{
		ImGui::BeginChild("Stats");
		if(demo->Analyzed)
		{
			_data->DrawStats(*demo);
		}
		else
		{
			ImGui::TextDisabled("This demo was not analyzed.");
		}
		ImGui::EndChild();
		ImGui::EndTabItem();
	}
	DrawEvents(app, *demo, "Commands", _data->Commands, _data->CommandView);
	DrawEvents(app, *demo, "Scores", _data->Scores, _data->ScoreView);
	DrawEvents(app, *demo, "Captures", _data->Captures, _data->CaptureView);
	ImGui::EndTabBar();
}


//
// Search results tab
//

static std::string FormatPatterns(u32 patterns)
{
	static const std::vector<std::string> names = GetStringArray(udtStringArray::CutPatterns);

	std::vector<std::string> usedNames;
	for(size_t i = 0; i < names.size(); ++i)
	{
		if((patterns & ((u32)1 << i)) != 0)
		{
			usedNames.push_back(names[i]);
		}
	}

	return Join(usedNames, ", ");
}

struct SearchResultSource : public TableSource
{
	enum Action
	{
		None,
		Select,
		Cut,
		Reveal
	};

	virtual void DrawMenuItems()
	{
		if(ImGui::MenuItem("Select in Demo List")) RequestedAction = Select;
		if(ImGui::MenuItem("Apply Cut(s)")) RequestedAction = Cut;
		ImGui::Separator();
		if(ImGui::MenuItem("Reveal in File Browser")) RequestedAction = Reveal;
	}

	std::vector<std::string> FilePaths;
	Action RequestedAction = None;
};

struct FileResult
{
	u32 DemoIndex;
	u32 Patterns;
	int MatchCount;
};

struct FileResultSource : public SearchResultSource
{
	virtual int GetRowCount() { return (int)Results.size(); }

	virtual const std::vector<TableColumn>& GetColumns()
	{
		static const std::vector<TableColumn> columns = { { "File Name", 380.0f, NULL }, { "Cuts", 40.0f, NULL }, { "Patterns", 180.0f, NULL } };
		return columns;
	}

	virtual std::string GetCell(int row, int column)
	{
		const FileResult& result = Results[row];
		switch(column)
		{
			case 0: return GetFileNameWithoutExtension(FilePaths[result.DemoIndex]);
			case 1: return FormatString("%d", result.MatchCount);
			default: return FormatPatterns(result.Patterns);
		}
	}

	virtual std::string GetRowText(int row)
	{
		return GetCell(row, 0) + ": [" + GetCell(row, 1) + "] (" + GetCell(row, 2) + ")";
	}

	virtual bool GetSortValue(int& value, int row, int column)
	{
		value = Results[row].MatchCount;
		return column == 1;
	}

	std::vector<FileResult> Results;
};

struct CutResultSource : public SearchResultSource
{
	virtual int GetRowCount() { return (int)Results.size(); }

	virtual const std::vector<TableColumn>& GetColumns()
	{
		static const std::vector<TableColumn> columns =
		{
			{ "File Name", 330.0f, NULL }, { "GS", 40.0f, GameStateToolTip }, { "Start", 50.0f, NULL }, { "End", 50.0f, NULL }, { "Patterns", 130.0f, NULL }
		};
		return columns;
	}

	virtual std::string GetCell(int row, int column)
	{
		const PatternMatch& match = Results[row];
		switch(column)
		{
			case 0: return GetFileNameWithoutExtension(FilePaths[match.DemoIndex]);
			case 1: return FormatString("%d", match.GameStateIndex);
			case 2: return FormatMinutesSecondsFromMs(match.StartTimeMs);
			case 3: return FormatMinutesSecondsFromMs(match.EndTimeMs);
			default: return FormatPatterns(match.Patterns);
		}
	}

	virtual std::string GetRowText(int row)
	{
		return GetCell(row, 0) + ": [" + GetCell(row, 1) + "] " + GetCell(row, 2) + " - " + GetCell(row, 3) + " (" + GetCell(row, 4) + ")";
	}

	virtual bool GetSortValue(int& value, int row, int column)
	{
		const PatternMatch& match = Results[row];
		value = column == 1 ? match.GameStateIndex : (column == 2 ? match.StartTimeMs : match.EndTimeMs);
		return column >= 1 && column <= 3;
	}

	std::vector<PatternMatch> Results;
};

struct SearchResultsTab::Data
{
	FileResultSource Files;
	CutResultSource Cuts;
	TableView FileView;
	TableView CutView;
	bool ShowFiles = true;

	void ApplyCuts(App& app, const std::vector<PatternMatch>& matches);
};

SearchResultsTab::SearchResultsTab() : _data(new Data())
{
	_data->FileView.Sortable = true;
	_data->CutView.Sortable = true;
}

SearchResultsTab::~SearchResultsTab()
{
}

static bool CompareMatches(const PatternMatch& a, const PatternMatch& b)
{
	if(a.DemoIndex != b.DemoIndex) return a.DemoIndex < b.DemoIndex;
	if(a.GameStateIndex != b.GameStateIndex) return a.GameStateIndex < b.GameStateIndex;
	return a.StartTimeMs < b.StartTimeMs;
}

void SearchResultsTab::SetResults(const std::vector<PatternMatch>& matches, const std::vector<std::string>& filePaths)
{
	std::vector<PatternMatch>& cuts = _data->Cuts.Results;
	std::vector<FileResult>& files = _data->Files.Results;
	cuts.clear();
	files.clear();
	for(size_t i = 0; i < matches.size(); ++i)
	{
		if(matches[i].DemoIndex < filePaths.size())
		{
			cuts.push_back(matches[i]);
		}
	}
	std::stable_sort(cuts.begin(), cuts.end(), &CompareMatches);
	for(size_t i = 0; i < cuts.size(); ++i)
	{
		if(files.empty() || files.back().DemoIndex != cuts[i].DemoIndex)
		{
			FileResult result;
			result.DemoIndex = cuts[i].DemoIndex;
			result.Patterns = 0;
			result.MatchCount = 0;
			files.push_back(result);
		}
		files.back().Patterns |= cuts[i].Patterns;
		++files.back().MatchCount;
	}

	_data->Files.FilePaths = filePaths;
	_data->Cuts.FilePaths = filePaths;
	_data->FileView.Reset();
	_data->CutView.Reset();
}

static void IgnoreProgress(f32, void*)
{
}

void SearchResultsTab::Data::ApplyCuts(App& app, const std::vector<PatternMatch>& matches)
{
	struct FileCuts
	{
		std::string FilePath;
		std::vector<CutRange> Cuts;
	};

	std::vector<PatternMatch> sortedMatches = matches;
	std::stable_sort(sortedMatches.begin(), sortedMatches.end(), &CompareMatches);
	std::vector<FileCuts> files;
	for(size_t i = 0; i < sortedMatches.size(); ++i)
	{
		const PatternMatch& match = sortedMatches[i];
		const std::string& filePath = Cuts.FilePaths[match.DemoIndex];
		if(!IsProtocolWritable(udtGetProtocolByFilePath(filePath.c_str())))
		{
			continue;
		}
		if(files.empty() || files.back().FilePath != filePath)
		{
			files.push_back(FileCuts());
			files.back().FilePath = filePath;
		}
		const CutRange range = { match.GameStateIndex, match.StartTimeMs, match.EndTimeMs };
		files.back().Cuts.push_back(range);
	}
	if(files.empty())
	{
		App::LogError("No cut/file selected or none has a protocol that can be written");
		return;
	}

	app.StartJob([files](const JobSettings& job)
	{
		JobSettings fileJob = job;
		fileJob.ProgressCb = &IgnoreProgress;
		for(size_t i = 0; i < files.size() && *(const volatile s32*)job.CancelOperation == 0; ++i)
		{
			CutDemoByTimes(fileJob, files[i].FilePath, files[i].Cuts);
			(*job.ProgressCb)((f32)(i + 1) / (f32)files.size(), job.ProgressContext);
		}
	});
}

void SearchResultsTab::Draw(App& app)
{
	BeginGroupBox("Settings");
	if(ImGui::RadioButton("Display results as files", _data->ShowFiles)) _data->ShowFiles = true;
	if(ImGui::RadioButton("Display results as file cuts", !_data->ShowFiles)) _data->ShowFiles = false;
	EndGroupBox();

	ImGui::SeparatorText("Search Results");
	const std::vector<PatternMatch>& cuts = _data->Cuts.Results;
	const std::vector<FileResult>& files = _data->Files.Results;
	if(cuts.empty())
	{
		ImGui::TextUnformatted("Nothing was found!");
		return;
	}
	ImGui::TextUnformatted(FormatString("Found %d match%s in %d demo file%s.",
		(int)cuts.size(), cuts.size() > 1 ? "es" : "", (int)files.size(), files.size() > 1 ? "s" : "").c_str());

	const bool showFiles = _data->ShowFiles;
	SearchResultSource& source = showFiles ? (SearchResultSource&)_data->Files : (SearchResultSource&)_data->Cuts;
	TableView& view = showFiles ? _data->FileView : _data->CutView;
	source.RequestedAction = SearchResultSource::None;
	view.Draw(showFiles ? "Files" : "Cuts", source, ImVec2(0.0f, 0.0f), app);
	if(source.RequestedAction == SearchResultSource::None)
	{
		return;
	}

	std::vector<PatternMatch> matches;
	std::vector<std::string> filePaths;
	const std::vector<int> rows = view.GetSelectedRows();
	for(size_t i = 0; i < rows.size(); ++i)
	{
		if(showFiles)
		{
			const u32 demoIndex = files[rows[i]].DemoIndex;
			filePaths.push_back(source.FilePaths[demoIndex]);
			for(size_t j = 0; j < cuts.size(); ++j)
			{
				if(cuts[j].DemoIndex == demoIndex)
				{
					matches.push_back(cuts[j]);
				}
			}
		}
		else
		{
			filePaths.push_back(source.FilePaths[cuts[rows[i]].DemoIndex]);
			matches.push_back(cuts[rows[i]]);
		}
	}

	switch(source.RequestedAction)
	{
		case SearchResultSource::Select: app.SelectDemos(filePaths); break;
		case SearchResultSource::Cut: _data->ApplyCuts(app, matches); break;
		case SearchResultSource::Reveal: if(!filePaths.empty()) app.RevealFile(filePaths[0]); break;
		default: break;
	}
}
