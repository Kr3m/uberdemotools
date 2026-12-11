#include "app.hpp"

#include <algorithm>


static ImVec2 GetButtonSize()
{
	return ImVec2(ImGui::GetFontSize() * 9.0f, 0.0f);
}

// For wide forms that would be hard to read when the window is maximized.
static float GetWideInputWidth()
{
	return std::min(ImGui::GetFontSize() * 30.0f, ImGui::GetContentRegionAvail().x * 0.7f);
}


//
// Manage
//

void DrawManageTab(App& app)
{
	const ImVec2 size = GetButtonSize();

	BeginGroupBox("Demo List Actions");
	if(ImGui::Button("Add File(s)", size)) app.OpenDemoFiles();
	ImGui::SameLine();
	if(ImGui::Button("Add Folder", size)) app.OpenDemoFolder();
	ImGui::SameLine();
	if(ImGui::Button("Remove", size)) app.RemoveSelectedDemos();
	EndGroupBox();

	BeginGroupBox("Multi-demo Actions");
	if(ImGui::Button("Analyze", size)) app.AnalyzeSelectedDemos();
	SetItemToolTip("Read the demos for information used to populate the Info tab");
	ImGui::SameLine();
	if(ImGui::Button("=> *.dm_68", size)) app.ConvertSelectedDemos((u32)udtProtocol::Dm68);
	SetItemToolTip("Convert Q3 *.dm3 and *.dm_48 demos to Q3 *.dm_68 demos");
	ImGui::SameLine();
	if(ImGui::Button("=> *.dm_91", size)) app.ConvertSelectedDemos((u32)udtProtocol::Dm91);
	SetItemToolTip("Convert QL *.dm_73 and *.dm_90 demos to QL *.dm_91 demos");
	if(ImGui::Button("Merge", size)) app.MergeSelectedDemos();
	SetItemToolTip("Merge multiple demos into a single output demo\nThis is for demos of the same match only");
	ImGui::SameLine();
	if(ImGui::Button("=> .JSON", size)) app.ExportSelectedDemosToJSON();
	SetItemToolTip("Export demo analysis data to .JSON files\nYou can enable/disable analyzers in the Settings tab");
	EndGroupBox();

	BeginGroupBox("Per-demo Actions");
	if(ImGui::Button("Split", size)) app.SplitSelectedDemo();
	EndGroupBox();

	BeginGroupBox("Extra Stuff");
	if(ImGui::Button("Steam Info...", size)) app.ShowDialog(CreateSteamDialog());
	SetItemToolTip("Display Steam information: user accounts, Q3 and QL demos paths");
	EndGroupBox();

	DrawHelp(
		"In UDT, splitting means creating one file per GameState message when there is more than one.\n"
		"\nIn Quake's network protocol, the GameState message is sent to the client when a map is (re-)loaded."
		"\nThe usual case is that the demo only contains one GameState message at the very beginning of the file."
		"\nBecause that specific message is never delta-encoded or dependent on previous data, demo content can be copied as-is without any advanced parsing nor processing.\n"
		"\nOn the other hand, cutting at specific timestamps does require that all messages be decoded in order and re-encoded accordingly and is therefore a much more costly operation.");
}


//
// Cut by time
//

CutByTimeTab::CutByTimeTab()
	: _startTime("00:00")
	, _endTime("00:20")
	, _matchTime("00:00")
	, _gameStateIndex(0)
	, _matchIndex(0)
	, _clockGoesUp(true)
	, _inOvertime(false)
{
}

void CutByTimeTab::OnDemoChanged(App&)
{
	_matchIndex = 0;
}

void CutByTimeTab::SetFields(int gameStateIndex, int startTimeSec, int endTimeSec)
{
	_gameStateIndex = gameStateIndex;
	_startTime = FormatMinutesSeconds(startTimeSec);
	_endTime = FormatMinutesSeconds(endTimeSec);
}

void CutByTimeTab::StartCut(App& app)
{
	const Demo* const demo = app.GetCurrentDemo();
	if(demo == NULL)
	{
		App::LogError("No demo was selected. Please select one to proceed.");
		return;
	}
	if(!IsProtocolWritable(demo->Protocol))
	{
		App::LogError("Can't write demos of that protocol");
		return;
	}

	int startTime = 0;
	int endTime = 0;
	if(!GetTimeSeconds(startTime, _startTime))
	{
		App::LogError("Invalid start time. Format must be (seconds) or (minutes:seconds)");
		return;
	}
	if(!GetTimeSeconds(endTime, _endTime))
	{
		App::LogError("Invalid end time. Format must be (seconds) or (minutes:seconds)");
		return;
	}
	if(startTime >= endTime)
	{
		App::LogError("Invalid times. Start time must be strictly inferior to end time.");
		return;
	}
	if(endTime > UDT_S32_MAX / 1000)
	{
		App::LogError("Invalid times. The end time is too large.");
		return;
	}

	u32 fileOffset = 0;
	const int gameStateCount = demo->Analyzed ? (int)demo->Data.GameStateFileOffsets.size() : 0;
	if(gameStateCount == 0)
	{
		if(_gameStateIndex != 0)
		{
			App::LogError("You selected a non-0 GameState index but UDT doesn't know the file offset of it, if it even exists. Please analyze the demo first to proceed.");
			return;
		}
	}
	else
	{
		if(gameStateCount == 1 && _gameStateIndex != 0)
		{
			_gameStateIndex = 0;
			App::LogWarning("Invalid GameState index. The only valid value for this demo is 0. UDT set it right for you.");
		}
		if(_gameStateIndex < 0 || _gameStateIndex >= gameStateCount)
		{
			App::LogError(FormatString("Invalid GameState index. Valid range for this demo: 0-%d", gameStateCount - 1));
			return;
		}
		const TimeRange& times = demo->Data.GameStateTimes[_gameStateIndex];
		if(startTime > times.EndTimeMs / 1000)
		{
			App::LogError("Invalid start time: it comes after the last snapshot of that GameState.");
			return;
		}
		if(endTime < times.StartTimeMs / 1000)
		{
			App::LogError("Invalid end time: it comes before the first snapshot of that GameState.");
			return;
		}
		fileOffset = demo->Data.GameStateFileOffsets[_gameStateIndex];
	}

	const CutRange range = { _gameStateIndex, startTime * 1000, endTime * 1000 };
	const std::vector<CutRange> cuts(1, range);
	const std::string filePath = demo->FilePath;
	const int gameStateIndex = _gameStateIndex;
	app.StartJob([=](const JobSettings& job)
	{
		CutDemoByTimes(job, filePath, cuts, fileOffset, gameStateIndex);
	});
}

void CutByTimeTab::DrawCalculator(App& app)
{
	const Demo* const demo = app.GetCurrentDemo();
	const std::vector<MatchTimeInfo>* const matches = demo != NULL ? &demo->Data.MatchTimes : NULL;
	const bool matchValid = matches != NULL && _matchIndex >= 0 && _matchIndex < (int)matches->size();

	BeginGroupBox("Match Time to Server Time Converter");
	ImGui::TextDisabled("Round-based game types are not supported.\nOvertimes with the clock going down are not supported.");
	const char* error = NULL;
	int serverTimeMs = 0;
	if(BeginForm("Form", 140.0f))
	{
		FormRow("Match");
		ImGui::SetNextItemWidth(GetWideInputWidth());
		const auto formatMatch = [&](int index)
		{
			const MatchTimeInfo& match = (*matches)[index];
			return FormatString("Match #%d (GS %d, %s - %s)", index + 1, match.GameStateIndex,
				FormatMinutesSecondsFromMs(match.StartTimeMs).c_str(), FormatMinutesSecondsFromMs(match.EndTimeMs).c_str());
		};
		if(ImGui::BeginCombo("##match", matchValid ? formatMatch(_matchIndex).c_str() : "none"))
		{
			for(int i = 0; matches != NULL && i < (int)matches->size(); ++i)
			{
				ImGui::PushID(i);
				if(ImGui::Selectable(formatMatch(i).c_str(), i == _matchIndex))
				{
					_matchIndex = i;
				}
				ImGui::PopID();
			}
			ImGui::EndCombo();
		}
		FormRow("Match Time");
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
		ImGui::InputText("##time", &_matchTime);
		SetItemToolTip("Format: seconds OR minutes:seconds");
		FormRow("Clock Goes Up?");
		ImGui::Checkbox("Is the timestamp for the game clock going up?", &_clockGoesUp);
		FormRow("In Overtime?");
		ImGui::Checkbox("Was the game in overtime at that timestamp?", &_inOvertime);

		CalculatorInput input;
		input.MatchTimeSec = 0;
		input.ClockGoesUp = _clockGoesUp;
		input.InOvertime = _inOvertime;
		if(demo == NULL)
		{
			error = "no demo selected";
		}
		else if(_matchIndex < 0 || _matchIndex >= (int)matches->size())
		{
			error = "invalid match index";
		}
		else if(!GetTimeSeconds(input.MatchTimeSec, _matchTime))
		{
			error = "invalid match time format";
		}
		else
		{
			error = ConvertMatchTimeToServerTime(serverTimeMs, (*matches)[_matchIndex], input);
		}

		FormRow("Server Time");
		ImGui::TextUnformatted(error == NULL ? FormatMinutesSecondsFromMs(serverTimeMs).c_str() : "?");
		FormRow("Error");
		ImGui::TextUnformatted(error == NULL ? "none" : error);
		EndForm();
	}
	ImGui::BeginDisabled(error != NULL);
	if(ImGui::Button("Fill Values", GetButtonSize()))
	{
		app.CutByTime((*matches)[_matchIndex].GameStateIndex, serverTimeMs, serverTimeMs);
	}
	ImGui::EndDisabled();
	SetItemToolTip("Fill in the fields of the Cut Configuration group box above using your settings?");
	EndGroupBox();
}

void CutByTimeTab::Draw(App& app)
{
	BeginGroupBox("Cut Configuration");
	if(BeginForm("Form", 140.0f))
	{
		const float width = ImGui::GetFontSize() * 6.0f;
		FormRow("Start Time");
		ImGui::SetNextItemWidth(width);
		ImGui::InputText("##start", &_startTime);
		SetItemToolTip("Format: seconds OR minutes:seconds");
		FormRow("End Time");
		ImGui::SetNextItemWidth(width);
		ImGui::InputText("##end", &_endTime);
		SetItemToolTip("Format: seconds OR minutes:seconds");
		FormRow("GameState Index");
		InputInt("##gamestate", _gameStateIndex, 0, 1000000, "The 0-based index of the last GameState message that comes before the content you want to cut");
		EndForm();
	}
	EndGroupBox();

	BeginGroupBox("Actions");
	if(ImGui::Button("Cut!", GetButtonSize())) StartCut(app);
	EndGroupBox();

	DrawCalculator(app);

	DrawHelp(
		"The times UDT uses are server times, not match times."
		"\nThe time format is either (seconds) or (minutes:seconds)."
		"\n\nThe GameState index is the 0-based index of the last GameState message that comes before the content you want to cut."
		"\n\nTo see the range of usable time values for a specific GameState index, check out the \"Server Time Range\" row(s) in the \"General\" tab under \"Info\".");
}


//
// Pattern search
//

static void StartPatternJob(App& app, bool search)
{
	const std::vector<int> selection = search ? app.GetSelectedDemos() : app.GetSelectedWritableDemos(false);
	if(selection.empty())
	{
		if(search)
		{
			App::LogError("No demo was selected");
		}
		return;
	}

	const Config config = app.Settings;
	const SessionConfig session = app.Session;
	const u32 patterns = (u32)config.PatternsSelectionBitMask & (((u32)1 << (u32)udtPatternType::Count) - 1);
	const std::string error = ValidatePatterns(config, session, patterns);
	if(!error.empty())
	{
		App::LogError(error);
		return;
	}

	const std::vector<std::string> filePaths = app.GetFilePaths(selection);
	if(!search)
	{
		app.StartJob([=](const JobSettings& job)
		{
			CutDemosByPattern(job, filePaths, config, session, patterns);
		});
		return;
	}

	App* const appPointer = &app;
	const std::shared_ptr<std::vector<PatternMatch> > matches = std::make_shared<std::vector<PatternMatch> >();
	app.StartJob([=](const JobSettings& job)
	{
		FindPatterns(*matches, job, filePaths, config, session, patterns);
	},
	[=]()
	{
		appPointer->SearchResultsTabUI.SetResults(*matches, filePaths);
		appPointer->ShowTab(MainTab::SearchResults);
	});
}

void DrawPatternSearchTab(App& app)
{
	static const std::vector<std::string> patternNames = GetStringArray(udtStringArray::CutPatterns);
	SessionConfig& session = app.Session;

	BeginGroupBox("Cut Patterns");
	u64 mask = (u64)(u32)app.Settings.PatternsSelectionBitMask;
	if(InputCheckList("Patterns", mask, patternNames, 2))
	{
		app.Settings.PatternsSelectionBitMask = (int)(u32)mask;
	}
	EndGroupBox();

	BeginGroupBox("Player Selection");
	ImGui::RadioButton("First Person Player", &session.PlayerSelectionMode, PlayerSelection::FirstPerson);
	SetItemToolTip("Whoever is being followed in first-person in the demo");
	ImGui::RadioButton("Demo Taker", &session.PlayerSelectionMode, PlayerSelection::DemoTaker);
	SetItemToolTip("The player who recorded the demo");
	const float offset = ImGui::GetFontSize() * 11.0f;
	ImGui::AlignTextToFramePadding();
	ImGui::RadioButton("This Player Index", &session.PlayerSelectionMode, PlayerSelection::Index);
	ImGui::SameLine(offset);
	if(InputRange("##index", session.PlayerIndex, 0, 63))
	{
		session.PlayerSelectionMode = PlayerSelection::Index;
	}
	ImGui::RadioButton("This Player Name", &session.PlayerSelectionMode, PlayerSelection::Name);
	ImGui::SameLine(offset);
	ImGui::SetNextItemWidth(ImGui::GetFontSize() * 16.0f);
	if(ImGui::InputText("##name", &session.PlayerName))
	{
		session.PlayerSelectionMode = PlayerSelection::Name;
	}
	SetItemToolTip("Name comparisons are case insensitive and color codes are ignored");
	EndGroupBox();

	BeginGroupBox("Actions");
	if(ImGui::Button("Cut!", GetButtonSize())) StartPatternJob(app, false);
	SetItemToolTip("Write a new demo for each cut section that is found in the selected demos");
	ImGui::SameLine();
	if(ImGui::Button("Search!", GetButtonSize())) StartPatternJob(app, true);
	SetItemToolTip("List the matches found in the selected demos in the Search Results tab");
	EndGroupBox();

	DrawHelp(
		"UDT will create a cut section for each pattern match during parsing. "
		"When parsing is done, overlapping cut sections get merged together and a new parsing pass is applied to do the actual cutting."
		"\n\nNote: The \"Player Selection\" settings are respected by all filters except \"Chat\". "
		"In other words, it will use every chat message to look for matches."
		"\n\nExample of cut section merging: suppose we have 2 matches, the first at 1:27 and the second at 1:30 with "
		"start and end time offsets 10 and 8. "
		"UDT will create 2 cut sections: 1:17-1:35 and 1:20-1:38, which then get merged into one: 1:17-1:38.");
}


//
// Patterns
//

static int s_selectedChatRule = -1;

static void EditSelectedChatRule(App& app)
{
	std::vector<ChatRule>& rules = app.Settings.ChatRules;
	const size_t index = (size_t)s_selectedChatRule;
	app.ShowDialog(CreateChatRuleDialog(rules[index], [&rules, index](const ChatRule& rule)
	{
		if(index < rules.size())
		{
			rules[index] = rule;
		}
	}));
}

static void DrawChatPattern(App& app)
{
	std::vector<ChatRule>& rules = app.Settings.ChatRules;
	if(s_selectedChatRule >= (int)rules.size())
	{
		s_selectedChatRule = -1;
	}

	BeginGroupBox("Chat Rules");
	const ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable;
	if(ImGui::BeginTable("Rules", 5, flags, ImVec2(0.0f, ImGui::GetFontSize() * 12.0f)))
	{
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn("Operator", ImGuiTableColumnFlags_WidthStretch, 1.0f);
		ImGui::TableSetupColumn("Pattern", ImGuiTableColumnFlags_WidthStretch, 2.5f);
		ImGui::TableSetupColumn("Case Sens.", ImGuiTableColumnFlags_WidthStretch, 1.0f);
		ImGui::TableSetupColumn("No Colors", ImGuiTableColumnFlags_WidthStretch, 1.0f);
		ImGui::TableSetupColumn("Team", ImGuiTableColumnFlags_WidthStretch, 0.8f);
		ImGui::TableHeadersRow();
		for(int i = 0; i < (int)rules.size(); ++i)
		{
			const ChatRule& rule = rules[i];
			ImGui::PushID(i);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			if(ImGui::Selectable((rule.Operator + "###rule").c_str(), i == s_selectedChatRule, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
			{
				s_selectedChatRule = i;
				if(ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
				{
					EditSelectedChatRule(app);
				}
			}
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(rule.Value.c_str());
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(rule.CaseSensitive ? "yes" : "no");
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(rule.IgnoreColors ? "yes" : "no");
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(rule.SearchTeamMessages ? "yes" : "no");
			ImGui::PopID();
		}
		ImGui::EndTable();
	}

	const ImVec2 size = GetButtonSize();
	if(ImGui::Button("Add", size))
	{
		app.ShowDialog(CreateChatRuleDialog(ChatRule(), [&rules](const ChatRule& rule)
		{
			rules.push_back(rule);
		}));
	}
	ImGui::SameLine();
	ImGui::BeginDisabled(s_selectedChatRule < 0);
	if(ImGui::Button("Edit", size)) EditSelectedChatRule(app);
	ImGui::SameLine();
	if(ImGui::Button("Remove", size))
	{
		rules.erase(rules.begin() + s_selectedChatRule);
		s_selectedChatRule = -1;
	}
	ImGui::EndDisabled();
	EndGroupBox();

	DrawHelp(
		"A cut section is created if the chat message matches any of the rules."
		"\nIn other words, rules are logically ORed, not ANDed:"
		"\ncreate_cut = match(message, rule_1) OR match(message, rule_2) OR ... OR match(message, rule_N)");
}

static void DrawFragSequencePattern(App& app)
{
	static const std::vector<std::string> meansOfDeath = GetStringArray(udtStringArray::PlayerMeansOfDeath);
	Config& config = app.Settings;

	BeginGroupBox("Frag Rules");
	if(BeginForm("Form", 190.0f))
	{
		FormRow("Min. Frag Count");
		InputInt("##count", config.FragCutMinFragCount, 2, 1000);
		FormRow("Max. Time Between Frags [s]");
		InputInt("##time", config.FragCutTimeBetweenFrags, 1, 3600);
		FormRow("Allow Self Kills?");
		ImGui::Checkbox("##self", &config.FragCutAllowSelfKills);
		SetItemToolTip("Self kills are suicides where the player shot himself with a weapon");
		FormRow("Allow Any Death?");
		ImGui::Checkbox("##death", &config.FragCutAllowAnyDeath);
		SetItemToolTip("This includes suicides where the killer is the world: lava, fall damage, hurt triggers, etc");
		FormRow("Allow Team Kills?");
		ImGui::Checkbox("##team", &config.FragCutAllowTeamKills);
		EndForm();
	}
	EndGroupBox();

	BeginGroupBox("Cause of Death Filters");
	InputCheckList("Filters", app.Session.AllowedMeansOfDeath, meansOfDeath, 3);
	EndGroupBox();

	DrawHelp(
		"Self-kills are suicides where the player shot himself with a weapon."
		"\nDeaths can include 'suicides' where the killer is the world: lava, fall damage, hurt triggers, etc.");
}

static void DrawMidAirPattern(App& app)
{
	Config& config = app.Settings;

	BeginGroupBox("Frag Rules");
	if(BeginForm("Form", 140.0f))
	{
		FormRow("Allow Rockets?");
		ImGui::Checkbox("##rocket", &config.MidAirCutAllowRocket);
		FormRow("Allow BFG?");
		ImGui::Checkbox("##bfg", &config.MidAirCutAllowBFG);
		FormRow("Allow Grenades?");
		ImGui::Checkbox("##grenade", &config.MidAirCutAllowGrenade);
		FormRow("Allow Panzerfaust?");
		ImGui::Checkbox("##panzerfaust", &config.MidAirCutAllowPanzerfaust);
		FormRow("Min. Distance");
		InputInt("##distance", config.MidAirCutMinDistance, 0, 1000000,
			"The minimum distance between the position where the projectile was shot from and the impact position. Setting it to 0 will not filter based on distance.");
		FormRow("Min. Air Time [ms]");
		InputInt("##airtime", config.MidAirCutMinAirTimeMs, 0, 1000000,
			"The minimum amount of time the victim was in the air prior to the hit, in milli-seconds.");
		EndForm();
	}
	EndGroupBox();

	DrawHelp(
		"Recommended minimum value for victim air time: 300 ms"
		"\nRecommended minimum value for projectile distance: 300 \"Quake units\""
		"\n\nIf you set a low min. distance like 300, it would be recommended to set the air time to be at least 600."
		"\nAlternatively, if you set a low min. air time like 300, it would be recommended to set the min. distance to at least 600."
		"\n\nMin. distance is ignored for grenades, so be sure to adjust the air time and weapon list accordingly."
		"\n\nNote that the Rocket Launcher is the Allied version of the Panzerfaust in RtCW.");
}

static void DrawMultiRailPattern(App& app)
{
	BeginGroupBox("Frag Rules");
	if(BeginForm("Form", 140.0f))
	{
		FormRow("Min. Frag Count");
		InputRange("##count", app.Settings.MultiRailCutMinFragCount, 2, 8);
		EndForm();
	}
	EndGroupBox();

	DrawHelp("A \"multi-frag rail\" is a railgun shot that kills at least 2 players.");
}

static void DrawFlagCapturePattern(App& app)
{
	Config& config = app.Settings;

	BeginGroupBox("Capture Rules");
	if(BeginForm("Form", 140.0f))
	{
		FormRow("Min. Carry Time");
		InputTimeMs("##min", config.FlagCaptureMinCarryTimeMs);
		FormRow("Max. Carry Time");
		InputTimeMs("##max", config.FlagCaptureMaxCarryTimeMs);
		FormRow("Base Pick-ups?");
		ImGui::Checkbox("Allow flag pick-ups from the flag's return position?", &config.FlagCaptureAllowBaseToBase);
		FormRow("Non-base Pick-ups?");
		ImGui::Checkbox("Allow flag pick-ups not from the flag's return position?", &config.FlagCaptureAllowMissingToBase);
		EndForm();
	}
	EndGroupBox();
}

static void DrawFlickRailPattern(App& app)
{
	Config& config = app.Settings;

	BeginGroupBox("Flick Rail Rules");
	if(BeginForm("Form", 150.0f))
	{
		FormRow("Min. Speed");
		InputFloat("##speed", config.FlickRailMinSpeed, "Angular velocity threshold, in degrees per second.");
		FormRow("Speed Snapshots");
		InputRange("##speedsnaps", config.FlickRailMinSpeedSnaps, 2, 4);
		FormRow("Min. Angle Delta");
		InputFloat("##angle", config.FlickRailMinAngleDelta, "Absolute angle difference threshold, in degrees.");
		FormRow("Angle Delta Snapshots");
		InputRange("##anglesnaps", config.FlickRailMinAngleDeltaSnaps, 2, 4);
		EndForm();
	}
	EndGroupBox();

	DrawHelp(
		"Recommended minimum value for angular velocity:"
		"\n- 800 degrees/second for a fast flick shot"
		"\n- 500 degrees/second for a reasonably fast flick shot"
		"\n\nRecommended minimum angle delta for a good flick shot:"
		"\n- 50 degrees if over the duration of 2 snapshots in Quake 3 (snapshot duration: usually 33 ms)"
		"\n- 37 degrees if over the duration of 2 snapshots in Quake Live (snapshot duration: 25 ms)"
		"\n\nNote that:"
		"\n- Min. Angle Delta is linearly dependent on Angle Delta Snapshots"
		"\n- Min. Speed is independent of Speed Snapshots"
		"\n\nIf you don't care about the minimum angle, set Min. Angle Delta to 0 and just tune the Min. Speed value.");
}

static void DrawMatchPattern(App& app)
{
	BeginGroupBox("Match Cut Rules");
	if(BeginForm("Form", 140.0f))
	{
		FormRow("Start Time Offset");
		InputTimeMs("##start", app.Settings.MatchCutStartTimeOffsetMs);
		FormRow("End Time Offset");
		InputTimeMs("##end", app.Settings.MatchCutEndTimeOffsetMs);
		EndForm();
	}
	EndGroupBox();

	DrawHelp(
		"This cut filter is there to help create a new demo for every match in the demo.\n\n"
		"The 'Start Time Offset' field is only applied if no pre-match count-down is found.\n"
		"The 'End Time Offset' field is only applied if no post-match intermission is found.");
}

void DrawPatternsTab(App& app)
{
	static const struct { const char* Name; void (*Draw)(App& app); } Tabs[] =
	{
		{ "Chat", &DrawChatPattern },
		{ "Frag Sequences", &DrawFragSequencePattern },
		{ "Mid-Air Frags", &DrawMidAirPattern },
		{ "Multi-Frag Rails", &DrawMultiRailPattern },
		{ "Flag Captures", &DrawFlagCapturePattern },
		{ "Flick Rails", &DrawFlickRailPattern },
		{ "Matches", &DrawMatchPattern }
	};

	if(!ImGui::BeginTabBar("PatternTabs"))
	{
		return;
	}
	for(size_t i = 0; i < sizeof(Tabs) / sizeof(Tabs[0]); ++i)
	{
		if(ImGui::BeginTabItem(Tabs[i].Name))
		{
			ImGui::BeginChild("Pattern");
			(*Tabs[i].Draw)(app);
			ImGui::EndChild();
			ImGui::EndTabItem();
		}
	}
	ImGui::EndTabBar();
}


//
// Modifiers
//

static void DrawTimeShift(App& app)
{
	BeginGroupBox("Settings");
	if(BeginForm("Form", 140.0f))
	{
		FormRow("Snapshot Count");
		InputRange("##count", app.Settings.TimeShiftSnapshotCount, 1, 8);
		EndForm();
	}
	EndGroupBox();

	BeginGroupBox("Actions");
	if(ImGui::Button("Go!", GetButtonSize()))
	{
		const std::vector<int> selection = app.GetSelectedWritableDemos(false);
		if(!selection.empty())
		{
			const std::vector<std::string> filePaths = app.GetFilePaths(selection);
			const int snapshotCount = std::min(std::max(app.Settings.TimeShiftSnapshotCount, 1), 8);
			app.StartJob([=](const JobSettings& job)
			{
				TimeShiftDemos(job, filePaths, snapshotCount);
			});
		}
	}
	EndGroupBox();

	DrawHelp(
		"This modifier will move the position of the non-first-person view players back in time by the specified amount of snapshots.\n"
		"The main purpose of this is to make the demo look more like what the player whose view was recorded in first-person actually saw, which is desirable for movie-making.\n"
		"\n"
		"For LG tracking, 1 snapshot should do.\n"
		"For rail shots, 1 + (first-person player ping / snapshot duration) should do.\n"
		"Depending on cpma/q3mme doing the playback and cg_smoothClients being on/off, you might want to add 1 to the snapshot count.");
}

void DrawModifiersTab(App& app)
{
	if(!ImGui::BeginTabBar("ModifierTabs"))
	{
		return;
	}
	if(ImGui::BeginTabItem("Time Shift"))
	{
		DrawTimeShift(app);
		ImGui::EndTabItem();
	}
	ImGui::EndTabBar();
}


//
// Settings
//

static void InputFolder(App& app, const char* id, std::string& path, const char* title, bool enabled)
{
	ImGui::PushID(id);
	ImGui::BeginDisabled(!enabled);
	ImGui::SetNextItemWidth(GetWideInputWidth());
	ImGui::InputText("##path", &path);
	ImGui::SameLine();
	if(ImGui::Button("..."))
	{
		// The settings live as long as the application.
		std::string* const pathPointer = &path;
		app.ShowDialog(CreateFileDialog(FileDialogMode::OpenFolder, title, DirectoryExists(path) ? path : GetHomeDirectory(), std::vector<FileFilter>(), [=](const std::vector<std::string>& paths)
		{
			*pathPointer = paths[0];
		}));
	}
	SetItemToolTip(title);
	ImGui::SameLine();
	if(ImGui::Button("Open") && (!DirectoryExists(path) || !OpenInDesktop(path)))
	{
		App::LogError("Failed to open the folder: " + path);
	}
	ImGui::EndDisabled();
	ImGui::PopID();
}

static bool MaskCheckbox(const std::string& name, u32& mask, u32 bitIndex)
{
	bool checked = (mask & ((u32)1 << bitIndex)) != 0;
	if(!ImGui::Checkbox(Capitalize(name).c_str(), &checked))
	{
		return false;
	}
	mask ^= (u32)1 << bitIndex;

	return true;
}

void DrawSettingsTab(App& app)
{
	static const std::vector<std::string> plugInNames = GetStringArray(udtStringArray::PlugInNames);
	static const std::vector<std::string> perfStatsNames = GetStringArray(udtStringArray::PerfStatsNames);
	Config& config = app.Settings;

	BeginGroupBox("Settings");
	if(BeginForm("Form", 150.0f))
	{
		FormRow("Output Mode");
		ImGui::Checkbox("Output cut demos to the input demos' folders?", &config.OutputToInputFolder);
		FormRow("=> Output Folder");
		InputFolder(app, "output", config.OutputFolder, "Browse for the folder the processed demos will get written to", !config.OutputToInputFolder);
		FormRow("Chat/Death History");
		ImGui::Checkbox("Skip the 'Cut Offsets' dialog?", &config.SkipChatOffsetsDialog);
		FormRow("Recursive Scan");
		ImGui::Checkbox("Skip the dialog asking if folder scanning should be recursive?", &config.SkipScanFoldersRecursivelyDialog);
		FormRow("=> Recursive");
		ImGui::BeginDisabled(!config.SkipScanFoldersRecursivelyDialog);
		ImGui::Checkbox("Scan subfolders recursively?", &config.ScanFoldersRecursively);
		ImGui::EndDisabled();
		FormRow("Max Thread Count");
		InputInt("##threads", config.MaxThreadCount, 1, 64,
			"The maximum number of threads that you allow UDT to use during batch process operations\n"
			"Only set this to a number greater than 1 if you read your demo files from an SSD\n"
			"Otherwise, performance will decrease");
		FormRow("Browsing Location");
		ImGui::Checkbox("Use input folder as default browsing location?", &config.UseInputFolderAsDefaultBrowsingLocation);
		FormRow("Open on Start-up");
		ImGui::Checkbox("Open demos from input folder on application start-up?", &config.OpenDemosFromInputFolderOnStartUp);
		FormRow("=> Input Folder");
		InputFolder(app, "input", config.InputFolder, "Browse for the folder demos will be read or searched from",
			config.UseInputFolderAsDefaultBrowsingLocation || config.OpenDemosFromInputFolderOnStartUp);
		FormRow("Analyze on Load");
		ImGui::Checkbox("Analyze demos when loading them into the list?", &config.AnalyzeOnLoad);
		SetItemToolTip("You can always launch the analysis pass from the \"Manage\" tab.");
		FormRow("Start Time Offset [s]");
		InputInt("##start", config.CutStartOffset, 0, 1000000, "How many seconds before the (first) pattern matching event do we start the cut?");
		FormRow("End Time Offset [s]");
		InputInt("##end", config.CutEndOffset, 0, 1000000, "How many seconds after the (last) pattern matching event do we end the cut?");
		FormRow("Merge Cut Sections");
		ImGui::Checkbox("Merge overlapping cut sections matched by different pattern types?", &config.MergeCutSectionsFromDifferentPatterns);
		FormRow("Color Log Messages");
		ImGui::Checkbox("Color the log window's warning and error messages?", &config.ColorLogWarningsAndErrors);
		EndForm();
	}
	EndGroupBox();

	BeginGroupBox("Performance Logging");
	if(ImGui::BeginTable("Stats", 2, ImGuiTableFlags_SizingStretchSame))
	{
		ImGui::TableNextColumn();
		MaskCheckbox("duration with GUI overhead", config.CSharpPerfStatsEnabled, 0);
		ImGui::TableNextColumn();
		MaskCheckbox("file count", config.CSharpPerfStatsEnabled, 1);
		for(u32 i = 0; i < (u32)perfStatsNames.size() && i < 32; ++i)
		{
			ImGui::TableNextColumn();
			ImGui::PushID((int)i);
			MaskCheckbox(perfStatsNames[i], config.PerfStatsEnabled, i);
			ImGui::PopID();
		}
		ImGui::EndTable();
	}
	EndGroupBox();

	BeginGroupBox("JSON Export");
	if(ImGui::BeginTable("PlugIns", 2, ImGuiTableFlags_SizingStretchSame))
	{
		for(u32 i = 0; i < (u32)plugInNames.size() && i < 32; ++i)
		{
			ImGui::TableNextColumn();
			MaskCheckbox(plugInNames[i], config.JSONPlugInsEnabled, i);
		}
		ImGui::EndTable();
	}
	EndGroupBox();
}
