#include "core.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// Usage: gui_tests <demo_files folder> <empty output folder>
// Without arguments, only the tests that don't need files run.


static int s_checkCount = 0;
static int s_failureCount = 0;
static int s_errorMessageCount = 0;

#define CHECK(Condition) Check(Condition, #Condition, __LINE__)
#define CHECK_EQUAL(A, B) CheckEqual(A, B, #A, __LINE__)

static bool Check(bool success, const char* expression, int line)
{
	++s_checkCount;
	if(!success)
	{
		++s_failureCount;
		printf("FAILED line %d: %s\n", line, expression);
	}

	return success;
}

static std::string ToText(const std::string& value) { return value; }
static std::string ToText(int value) { return FormatString("%d", value); }

template<typename A, typename B>
static void CheckEqual(const A& a, const B& b, const char* expression, int line)
{
	if(!Check(ToText(a) == ToText(b), expression, line))
	{
		printf("  got      '%s'\n  expected '%s'\n", ToText(a).c_str(), ToText(b).c_str());
	}
}


static void TestText()
{
	int seconds = -1;
	CHECK(GetTimeSeconds(seconds, "75") && seconds == 75);
	CHECK(GetTimeSeconds(seconds, " 1:15 ") && seconds == 75);
	CHECK(GetTimeSeconds(seconds, "120:00") && seconds == 7200);
	seconds = 42;
	CHECK(!GetTimeSeconds(seconds, ""));
	CHECK(!GetTimeSeconds(seconds, "-5"));
	CHECK(!GetTimeSeconds(seconds, "1:2:3"));
	CHECK(!GetTimeSeconds(seconds, "12a"));
	CHECK(!GetTimeSeconds(seconds, "99999999999999999999"));
	CHECK(!GetTimeSeconds(seconds, "99999999:00"));
	CHECK(!ParseMinutesSeconds(seconds, "12"));
	CHECK_EQUAL(seconds, 42);

	CHECK_EQUAL(FormatMinutesSeconds(75), "1:15");
	CHECK_EQUAL(FormatMinutesSeconds(3605), "60:05");
	CHECK_EQUAL(FormatMinutesSecondsFromMs(UDT_S32_MIN), "?");
	CHECK_EQUAL(FormatProgressTime(3661), "1h 1m 1s");
	CHECK_EQUAL(Capitalize("chat messages"), "Chat messages");
	CHECK_EQUAL(ReplaceAll("a\nb\n", "\n", "\\n"), "a\\nb\\n");
	CHECK_EQUAL(Trim(" \t x y \r\n"), "x y");
}

static void TestPaths()
{
	CHECK_EQUAL(GetExtension("/a.b/c.DM_68"), ".DM_68");
	CHECK_EQUAL(GetExtension("/a.b/c"), "");
	CHECK_EQUAL(GetFileNameWithoutExtension("/a/b.c.dm_68"), "b.c");
	CHECK_EQUAL(GetFileName("/a/b.dm_68"), "b.dm_68");
	CHECK(IsDemoFilePath("x.DM_68"));
	CHECK(IsDemoFilePath("x.dm3"));
	CHECK(!IsDemoFilePath("x.dm_99"));
	CHECK(!IsDemoFilePath("dm_68"));
#if !defined(_WIN32)
	CHECK_EQUAL(GetDirectoryName("/a/b"), "/a");
	CHECK_EQUAL(GetDirectoryName("/a"), "/");
	CHECK_EQUAL(GetDirectoryName("/"), "/");
	CHECK_EQUAL(JoinPath("/", "a"), "/a");
#endif
	CHECK(!DirectoryExists(""));
	CHECK(!FileExists(""));
}

static void TestConfig()
{
	// The shape of what the .NET GUI writes.
	static const char* const DotNetFile =
		"\xEF\xBB\xBF<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
		"<UdtConfig xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" xmlns:xsd=\"http://www.w3.org/2001/XMLSchema\">\r\n"
		"  <ChatRules>\r\n"
		"    <ChatRule>\r\n"
		"      <Operator>StartsWith</Operator>\r\n"
		"      <Value>&lt;a&gt; &amp; \"b\" ^1\xC3\xA9</Value>\r\n"
		"      <CaseSensitive>true</CaseSensitive>\r\n"
		"      <IgnoreColors>false</IgnoreColors>\r\n"
		"      <SearchTeamMessages>true</SearchTeamMessages>\r\n"
		"    </ChatRule>\r\n"
		"  </ChatRules>\r\n"
		"  <CutStartOffset>12</CutStartOffset>\r\n"
		"  <OutputToInputFolder>false</OutputToInputFolder>\r\n"
		"  <OutputFolder>C:\\demos &amp; co</OutputFolder>\r\n"
		"  <InputFolder />\r\n"
		"  <FlickRailMinSpeed>812.5</FlickRailMinSpeed>\r\n"
		"  <JSONPlugInsEnabled>4294967295</JSONPlugInsEnabled>\r\n"
		"  <MaxThreadCount>lots</MaxThreadCount>\r\n"
		"  <FromTheFuture><Nested>1</Nested></FromTheFuture>\r\n"
		"</UdtConfig>";

	Config config;
	CHECK(ParseConfig(config, DotNetFile));
	CHECK_EQUAL(config.CutStartOffset, 12);
	CHECK_EQUAL(config.CutEndOffset, 10);
	CHECK(!config.OutputToInputFolder);
	CHECK_EQUAL(config.OutputFolder, "C:\\demos & co");
	CHECK_EQUAL(config.InputFolder, "");
	CHECK(config.FlickRailMinSpeed == 812.5f);
	CHECK(config.JSONPlugInsEnabled == 0xFFFFFFFFu);
	CHECK_EQUAL(config.MaxThreadCount, 1);
	if(CHECK(config.ChatRules.size() == 1))
	{
		CHECK_EQUAL(config.ChatRules[0].Operator, "StartsWith");
		CHECK_EQUAL(config.ChatRules[0].Value, "<a> & \"b\" ^1\xC3\xA9");
		CHECK(config.ChatRules[0].CaseSensitive);
		CHECK(!config.ChatRules[0].IgnoreColors);
		CHECK(config.ChatRules[0].SearchTeamMessages);
	}

	const std::string text = FormatConfig(config);
	Config copy;
	CHECK(ParseConfig(copy, text));
	CHECK_EQUAL(FormatConfig(copy), text);

	// Hostile input: no crash, no hang and the config is left alone.
	Config untouched;
	const std::string defaults = FormatConfig(untouched);
	for(size_t i = 0; i + 1 < text.size(); ++i)
	{
		Config truncated;
		if(ParseConfig(truncated, text.substr(0, i)))
		{
			CHECK(i >= text.rfind("</UdtConfig>") + 12);
		}
		else if(FormatConfig(truncated) != defaults)
		{
			CHECK(!"a failed parse changed the config");
		}
	}
	std::string deep;
	for(int i = 0; i < 200000; ++i)
	{
		deep += "<a>";
	}
	CHECK(!ParseConfig(untouched, deep));
	CHECK(!ParseConfig(untouched, "<UdtConfig>" + deep));
	CHECK(!ParseConfig(untouched, "<Other></Other>"));
	CHECK(!ParseConfig(untouched, "<UdtConfig><CutStartOffset>&#xFFFFFFFFFF;</CutStartOffset>"));
	CHECK(!ParseConfig(untouched, std::string("\0\0\0\0", 4)));
	CHECK_EQUAL(FormatConfig(untouched), defaults);
}

static void TestVdf()
{
	VdfNode root;
	CHECK(ParseVdf(root, "// comment\n\"Users\"\n{\n\t\"123\" { \"AccountName\" \"me\" \"PersonaName\" \"a \\\"b\\\"\" }\n}\n"));
	const VdfNode* const users = root.FindChild("users");
	if(CHECK(users != NULL && users->Children.size() == 1))
	{
		CHECK_EQUAL(users->Children[0].Name, "123");
		CHECK_EQUAL(users->Children[0].GetChildValue("personaname"), "a \"b\"");
		CHECK_EQUAL(users->Children[0].GetChildValue("missing"), "");
	}
	CHECK(!ParseVdf(root, "\"a\" {"));
	CHECK(!ParseVdf(root, "\"a\" \"b"));
	CHECK(!ParseVdf(root, "}"));
	std::string deep;
	for(int i = 0; i < 200000; ++i)
	{
		deep += "\"a\"{";
	}
	CHECK(!ParseVdf(root, deep));
}

static void TestCalculator()
{
	MatchTimeInfo match;
	match.GameStateIndex = 0;
	match.StartTimeMs = 100000;
	match.EndTimeMs = 100000 + 10 * 60000 + 30000;
	match.TimeLimit = 10;
	match.HadOvertime = false;
	match.RoundBased = false;
	const TimeRange timeOut = { 160000, 190000 };
	match.TimeOuts.push_back(timeOut);

	int time = 0;
	CalculatorInput input = { 30, true, false };
	CHECK(ConvertMatchTimeToServerTime(time, match, input) == NULL && time == 130000);
	input.MatchTimeSec = 90; // After the time-out.
	CHECK(ConvertMatchTimeToServerTime(time, match, input) == NULL && time == 220000);
	input.MatchTimeSec = 9 * 60 + 30;
	input.ClockGoesUp = false;
	CHECK(ConvertMatchTimeToServerTime(time, match, input) == NULL && time == 130000);
	input.InOvertime = true;
	CHECK(ConvertMatchTimeToServerTime(time, match, input) != NULL);
	input.ClockGoesUp = true;
	input.MatchTimeSec = 0;
	CHECK(ConvertMatchTimeToServerTime(time, match, input) == NULL && time == 730000);
	input.MatchTimeSec = UDT_S32_MAX;
	CHECK(ConvertMatchTimeToServerTime(time, match, input) != NULL);
	match.RoundBased = true;
	input.MatchTimeSec = 0;
	CHECK(ConvertMatchTimeToServerTime(time, match, input) != NULL);
}

static StatsGroup CreateGroup(int value, udtStatsCompMode::Id mode)
{
	StatsField field;
	field.IntegerValue = value;
	field.FieldIndex = 3;
	field.ComparisonMode = (u32)mode;
	StatsGroup group;
	group.Fields.push_back(field);

	return group;
}

static void TestBestGroup()
{
	std::vector<StatsGroup> groups;
	groups.push_back(CreateGroup(5, udtStatsCompMode::BiggerWins));
	CHECK_EQUAL(FindBestGroup(groups, 3), -1); // There's nothing to compare with.
	groups.push_back(CreateGroup(7, udtStatsCompMode::BiggerWins));
	groups.push_back(StatsGroup());
	CHECK_EQUAL(FindBestGroup(groups, 3), 1);
	groups.push_back(CreateGroup(7, udtStatsCompMode::BiggerWins));
	CHECK_EQUAL(FindBestGroup(groups, 3), -1);
	groups.push_back(CreateGroup(8, udtStatsCompMode::BiggerWins));
	CHECK_EQUAL(FindBestGroup(groups, 3), 4);
	CHECK_EQUAL(FindBestGroup(groups, 4), -1);

	groups.clear();
	groups.push_back(CreateGroup(5, udtStatsCompMode::SmallerWins));
	groups.push_back(CreateGroup(7, udtStatsCompMode::SmallerWins));
	CHECK_EQUAL(FindBestGroup(groups, 3), 0);
}

static void TestPatternValidation()
{
	const u32 allPatterns = ((u32)1 << (u32)udtPatternType::Count) - 1;
	const u32 chat = (u32)1 << (u32)udtPatternType::Chat;
	const u32 frags = (u32)1 << (u32)udtPatternType::FragSequences;
	Config config;
	SessionConfig session;
	CHECK(!ValidatePatterns(config, session, 0).empty());
	CHECK(!ValidatePatterns(config, session, allPatterns).empty()); // No chat rule.
	CHECK(ValidatePatterns(config, session, allPatterns & ~chat).empty());
	session.PlayerSelectionMode = PlayerSelection::Name;
	CHECK(!ValidatePatterns(config, session, frags).empty());
	session.PlayerName = "x";
	CHECK(ValidatePatterns(config, session, frags).empty());
	session.AllowedMeansOfDeath = 0;
	CHECK(!ValidatePatterns(config, session, frags).empty());
}

static void TestConversionRules()
{
	CHECK(CanConvertDemo(udtProtocol::Dm68, udtProtocol::Dm3));
	CHECK(CanConvertDemo(udtProtocol::Dm91, udtProtocol::Dm73));
	CHECK(CanConvertDemo(udtProtocol::Dm91, udtProtocol::Dm90));
	CHECK(!CanConvertDemo(udtProtocol::Dm68, udtProtocol::Dm68));
	CHECK(!CanConvertDemo(udtProtocol::Dm68, udtProtocol::Dm91));
	CHECK(IsProtocolWritable(udtProtocol::Dm68));
	CHECK(!IsProtocolWritable(udtProtocol::Dm3));
	CHECK(!IsProtocolWritable(udtProtocol::Invalid));
}


//
// Tests with demos
//

static void OnMessage(s32 level, const char* message)
{
	if(level >= 2)
	{
		++s_errorMessageCount;
		printf("  library: %s\n", message);
	}
}

static JobSettings CreateJob(const std::string& outputFolder, int threadCount)
{
	JobSettings job;
	job.MessageCb = &OnMessage;
	job.OutputFolder = outputFolder;
	job.MaxThreadCount = threadCount;

	return job;
}

static std::string CreateOutputFolder(const std::string& root, const char* name)
{
	const std::string path = JoinPath(root, name);
	CHECK(CreateDirectories(path));

	return path;
}

static std::vector<std::string> ListDemos(const std::string& folder)
{
	std::vector<std::string> paths;
	FindDemos(paths, folder, false);

	return paths;
}

static bool HasSameStats(const DemoData& a, const DemoData& b)
{
	if(a.Matches.size() != b.Matches.size() || a.Commands.size() != b.Commands.size() || a.Generic.size() != b.Generic.size() ||
	   a.ChatEvents.size() != b.ChatEvents.size() || a.FragEvents.size() != b.FragEvents.size() || a.Scores.size() != b.Scores.size())
	{
		return false;
	}
	for(size_t i = 0; i < a.Matches.size(); ++i)
	{
		const std::vector<StatsGroup>& playersA = a.Matches[i].Players;
		const std::vector<StatsGroup>& playersB = b.Matches[i].Players;
		if(playersA.size() != playersB.size())
		{
			return false;
		}
		for(size_t j = 0; j < playersA.size(); ++j)
		{
			if(playersA[j].Name != playersB[j].Name || playersA[j].Fields.size() != playersB[j].Fields.size())
			{
				return false;
			}
			for(size_t k = 0; k < playersA[j].Fields.size(); ++k)
			{
				if(playersA[j].Fields[k].IntegerValue != playersB[j].Fields[k].IntegerValue)
				{
					return false;
				}
			}
		}
	}

	return true;
}

static void TestAnalysis(const std::string& demoFolder)
{
	std::vector<std::string> paths;
	FindDemos(paths, demoFolder, true);
	CHECK(paths.size() > ListDemos(demoFolder).size());

	std::vector<Demo> demos1;
	std::vector<Demo> demos4;
	CHECK(ParseDemos(demos1, CreateJob("", 1), paths));
	CHECK(ParseDemos(demos4, CreateJob("", 4), paths));
	if(!CHECK(demos1.size() == paths.size() && demos4.size() == paths.size()))
	{
		return;
	}

	size_t analyzedCount = 0;
	size_t matchCount = 0;
	size_t playerCount = 0;
	size_t captureCount = 0;
	for(size_t i = 0; i < paths.size(); ++i)
	{
		CHECK_EQUAL(demos1[i].FilePath, paths[i]);
		CHECK(demos1[i].Analyzed == demos4[i].Analyzed);
		if(!CHECK(HasSameStats(demos1[i].Data, demos4[i].Data)))
		{
			printf("  1 and 4 threads disagree on %s\n", paths[i].c_str());
		}
		const DemoData& data = demos1[i].Data;
		CHECK(data.GameStateFileOffsets.size() == data.GameStateTimes.size());
		CHECK(data.Matches.size() == data.MatchTimes.size());
		analyzedCount += demos1[i].Analyzed ? 1 : 0;
		matchCount += data.Matches.size();
		captureCount += data.FlagCaptures.size();
		for(size_t j = 0; j < data.Matches.size(); ++j)
		{
			playerCount += data.Matches[j].Players.size();
			for(size_t k = 0; k < data.Matches[j].Players.size(); ++k)
			{
				CHECK(data.Matches[j].Players[k].TeamIndex >= 0);
			}
		}
	}
	printf("  %d demos, %d analyzed, %d matches, %d player stats, %d captures\n",
		(int)paths.size(), (int)analyzedCount, (int)matchCount, (int)playerCount, (int)captureCount);
	CHECK(analyzedCount > paths.size() * 9 / 10);
	CHECK(matchCount > 0);
	CHECK(playerCount > 0);
	CHECK(captureCount > 0);
}

// The expected files were made with the original tools.
static void TestChatCuts(const std::string& demoFolder, const std::string& outputFolder)
{
	const std::string output = CreateOutputFolder(outputFolder, "chat");
	const std::vector<std::string> paths = ListDemos(JoinPath(demoFolder, "demo_pack_1"));
	const std::vector<std::string> expected = ListDemos(JoinPath(demoFolder, "demo_pack_1_cut_by_waxed_output"));
	if(!CHECK(!paths.empty() && !expected.empty()))
	{
		return;
	}

	Config config;
	ChatRule rule;
	rule.Value = "waxed";
	config.ChatRules.push_back(rule);
	const u32 patterns = (u32)1 << (u32)udtPatternType::Chat;
	const JobSettings job = CreateJob(output, 4);

	std::vector<PatternMatch> matches;
	CHECK(FindPatterns(matches, job, paths, config, SessionConfig(), patterns));
	CHECK_EQUAL((int)matches.size(), (int)expected.size());
	for(size_t i = 0; i < matches.size(); ++i)
	{
		CHECK(matches[i].DemoIndex < paths.size());
		CHECK(matches[i].Patterns == patterns);
	}

	CHECK(CutDemosByPattern(job, paths, config, SessionConfig(), patterns));
	CHECK_EQUAL((int)ListDemos(output).size(), (int)expected.size());
	for(size_t i = 0; i < expected.size(); ++i)
	{
		std::string expectedData;
		std::string data;
		const std::string path = JoinPath(output, GetFileName(expected[i]));
		CHECK(ReadWholeFile(expectedData, expected[i], 64 << 20));
		if(!CHECK(ReadWholeFile(data, path, 64 << 20)) || !CHECK(data == expectedData))
		{
			printf("  %s: %d bytes, expected %d\n", path.c_str(), (int)data.size(), (int)expectedData.size());
		}
	}
}

static std::vector<Demo> AnalyzeFolder(const std::string& folder)
{
	std::vector<Demo> demos;
	CHECK(ParseDemos(demos, CreateJob("", 1), ListDemos(folder)));
	for(size_t i = 0; i < demos.size(); ++i)
	{
		CHECK(demos[i].Analyzed);
	}

	return demos;
}

static void TestTimeCuts(const std::string& demoFolder, const std::string& outputFolder)
{
	const std::string path = JoinPath(JoinPath(demoFolder, "dm_68_cpma"), "3_matches_2_gamestates.dm_68");
	std::vector<Demo> demos;
	CHECK(ParseDemos(demos, CreateJob("", 1), std::vector<std::string>(1, path)));
	if(!CHECK(demos[0].Data.GameStateTimes.size() == 2))
	{
		return;
	}

	// One cut per gamestate, in the wrong order.
	std::vector<CutRange> cuts;
	for(int i = 1; i >= 0; --i)
	{
		const int startTime = (demos[0].Data.GameStateTimes[i].StartTimeMs / 1000 + 5) * 1000;
		const CutRange cut = { i, startTime, startTime + 10000 };
		cuts.push_back(cut);
	}
	const std::string allOutput = CreateOutputFolder(outputFolder, "time_all");
	CHECK(CutDemoByTimes(CreateJob(allOutput, 1), path, cuts));
	CHECK_EQUAL((int)AnalyzeFolder(allOutput).size(), 2);

	// Starting from the second gamestate.
	const std::string secondOutput = CreateOutputFolder(outputFolder, "time_second");
	CHECK(CutDemoByTimes(CreateJob(secondOutput, 1), path, std::vector<CutRange>(1, cuts[0]), demos[0].Data.GameStateFileOffsets[1], 1));
	const std::vector<Demo> second = AnalyzeFolder(secondOutput);
	if(CHECK(second.size() == 1 && second[0].Data.GameStateTimes.size() == 1))
	{
		const TimeRange& times = second[0].Data.GameStateTimes[0];
		CHECK(times.StartTimeMs >= cuts[0].StartTimeMs - 100 && times.EndTimeMs <= cuts[0].EndTimeMs + 100);
		CHECK(times.EndTimeMs - times.StartTimeMs > 9000);
	}

	const std::string splitOutput = CreateOutputFolder(outputFolder, "split");
	CHECK(SplitDemo(CreateJob(splitOutput, 1), path));
	CHECK_EQUAL((int)AnalyzeFolder(splitOutput).size(), 2);
}

static void TestOtherJobs(const std::string& demoFolder, const std::string& outputFolder)
{
	const std::string convertOutput = CreateOutputFolder(outputFolder, "convert");
	CHECK(ConvertDemos(CreateJob(convertOutput, 2), ListDemos(JoinPath(demoFolder, "dm_48")), udtProtocol::Dm68));
	CHECK(ConvertDemos(CreateJob(convertOutput, 2), ListDemos(JoinPath(demoFolder, "dm_90")), udtProtocol::Dm91));
	const std::vector<Demo> converted = AnalyzeFolder(convertOutput);
	CHECK_EQUAL((int)converted.size(), (int)(ListDemos(JoinPath(demoFolder, "dm_48")).size() + ListDemos(JoinPath(demoFolder, "dm_90")).size()));
	for(size_t i = 0; i < converted.size(); ++i)
	{
		CHECK(converted[i].Protocol == (u32)udtProtocol::Dm68 || converted[i].Protocol == (u32)udtProtocol::Dm91);
	}

	const std::string shiftOutput = CreateOutputFolder(outputFolder, "shift");
	CHECK(TimeShiftDemos(CreateJob(shiftOutput, 2), ListDemos(JoinPath(demoFolder, "dm_68")), 2));
	CHECK(!AnalyzeFolder(shiftOutput).empty());

	const std::string mergeOutput = CreateOutputFolder(outputFolder, "merge");
	CHECK(MergeDemos(CreateJob(mergeOutput, 1), ListDemos(JoinPath(demoFolder, "dh_2011_summer_tdm_dignitas_vs_ffa_on_hf"))));
	CHECK_EQUAL((int)AnalyzeFolder(mergeOutput).size(), 1);

	const std::string jsonOutput = CreateOutputFolder(outputFolder, "json");
	const std::vector<std::string> jsonInput = ListDemos(JoinPath(demoFolder, "dm_73"));
	CHECK(ExportDemosToJSON(CreateJob(jsonOutput, 2), jsonInput, ~0u));
	std::vector<DirectoryEntry> entries;
	CHECK(ListDirectory(entries, jsonOutput));
	CHECK_EQUAL((int)entries.size(), (int)jsonInput.size());
	for(size_t i = 0; i < entries.size(); ++i)
	{
		CHECK(entries[i].ByteCount > 1000);
	}
}

static void TestCancellation(const std::string& demoFolder)
{
	s32 cancel = 1;
	JobSettings job = CreateJob("", 2);
	job.CancelOperation = &cancel;
	std::vector<Demo> demos;
	const std::vector<std::string> paths = ListDemos(JoinPath(demoFolder, "demo_pack_1"));
	CHECK(ParseDemos(demos, job, paths));
	CHECK(demos.size() == paths.size());
	for(size_t i = 0; i < demos.size(); ++i)
	{
		CHECK(!demos[i].Analyzed);
	}
}

static void TestMissingFiles()
{
	const int errorCount = s_errorMessageCount;
	std::vector<Demo> demos;
	std::vector<std::string> paths(1, "does_not_exist.dm_68");
	ParseDemos(demos, CreateJob("", 1), paths);
	CHECK(demos.size() == 1 && !demos[0].Analyzed);
	CHECK(s_errorMessageCount > errorCount);
}

static void TestFiles(const std::string& outputFolder)
{
	const std::string folder = CreateOutputFolder(outputFolder, "files/\xC3\xA9t\xC3\xA9 #1 %s");
	const std::string path = JoinPath(folder, "a & b.dm_68");
	CHECK(WriteWholeFile(path, "123"));
	CHECK(WriteWholeFile(path, "4567"));
	std::string data;
	CHECK(ReadWholeFile(data, path, 4) && data == "4567");
	CHECK(!ReadWholeFile(data, path, 3));
	CHECK(WriteWholeFile(JoinPath(folder, "c.txt"), ""));
	CHECK(WriteWholeFile(JoinPath(folder, ".hidden.dm_68"), ""));
	CHECK_EQUAL((int)ListDemos(folder).size(), 1);
	std::vector<DirectoryEntry> entries;
	CHECK(ListDirectory(entries, folder));
	CHECK_EQUAL((int)entries.size(), 3); // No temporary file is left.
	CHECK(!ListDirectory(entries, JoinPath(folder, "missing")));
	CHECK(!WriteWholeFile(JoinPath(folder, "missing/file"), "1"));
}

static void TestSteam(const std::string& outputFolder)
{
#if defined(_WIN32)
	(void)outputFolder; // The Steam folder comes from the registry.
#else
	const std::string home = CreateOutputFolder(outputFolder, "home");
	const std::string library = CreateOutputFolder(outputFolder, "library");
	CHECK(CreateDirectories(home + "/.local/share/Steam/config"));
	CHECK(CreateDirectories(home + "/.local/share/Steam/steamapps"));
	CHECK(CreateDirectories(home + "/.q3a/baseq3/demos"));
	CHECK(CreateDirectories(library + "/steamapps/common/Quake Live/76561190000000001/baseq3/demos"));
	CHECK(WriteWholeFile(home + "/.local/share/Steam/steamapps/libraryfolders.vdf",
		"\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + library + "\"\n\t}\n}\n"));
	CHECK(WriteWholeFile(home + "/.local/share/Steam/config/loginusers.vdf",
		"\"users\"\n{\n\t\"76561190000000001\"\n\t{\n\t\t\"AccountName\"\t\t\"someone\"\n\t\t\"PersonaName\"\t\t\"Some One\"\n\t}\n"
		"\t\"../../etc\"\n\t{\n\t\t\"AccountName\"\t\t\"evil\"\n\t}\n}\n"));

	const char* const oldHome = getenv("HOME");
	const std::string oldHomeCopy = oldHome != NULL ? oldHome : "";
	setenv("HOME", home.c_str(), 1);
	SteamInfo info;
	CHECK(ReadSteamInfo(info));
	setenv("HOME", oldHomeCopy.c_str(), 1);
	CHECK_EQUAL((int)info.LibraryFolders.size(), 2);
	CHECK_EQUAL((int)info.Users.size(), 1);
	CHECK_EQUAL((int)info.GameFolders.size(), 1);
	if(CHECK(info.DemoFolders.size() == 2))
	{
		CHECK_EQUAL(info.DemoFolders[0].Game, "QL");
		CHECK_EQUAL(info.DemoFolders[0].Account, "someone");
		CHECK_EQUAL(info.DemoFolders[1].Game, "Q3");
	}
#endif
}

static int RunTests(const std::string& demoFolder, const std::string& outputFolder)
{
	udtInitLibrary();
	printf("Tests without files\n");
	TestText();
	TestPaths();
	TestConfig();
	TestVdf();
	TestCalculator();
	TestBestGroup();
	TestPatternValidation();
	TestConversionRules();
	TestMissingFiles();
	if(!outputFolder.empty())
	{
		printf("Files and Steam\n");
		TestFiles(outputFolder);
		TestSteam(outputFolder);
		printf("Analysis\n");
		TestAnalysis(demoFolder);
		printf("Cutting by chat\n");
		TestChatCuts(demoFolder, outputFolder);
		printf("Cutting by time and splitting\n");
		TestTimeCuts(demoFolder, outputFolder);
		printf("Converting, time shifting, merging, exporting\n");
		TestOtherJobs(demoFolder, outputFolder);
		printf("Canceling\n");
		TestCancellation(demoFolder);
	}
	udtShutDownLibrary();
	printf("%d checks, %d failed\n", s_checkCount, s_failureCount);

	return s_failureCount == 0 ? 0 : 1;
}

static int RunWithPaths(int argumentCount, const std::string& demoFolder, const std::string& outputFolder)
{
	if(argumentCount != 0 && argumentCount != 2)
	{
		printf("Usage: gui_tests <demo_files folder> <output folder>\n");
		return 1;
	}

	return argumentCount == 0 ?
		RunTests(std::string(), std::string()) :
		RunTests(GetAbsolutePath(demoFolder), GetAbsolutePath(outputFolder));
}

#if defined(_WIN32)

#include <windows.h>

static std::string ToUTF8(const wchar_t* text)
{
	char result[4096] = {};
	WideCharToMultiByte(CP_UTF8, 0, text, -1, result, (int)sizeof(result) - 1, NULL, NULL);

	return result;
}

int wmain(int argc, wchar_t** argv)
{
	return RunWithPaths(argc - 1, argc > 1 ? ToUTF8(argv[1]) : "", argc > 2 ? ToUTF8(argv[2]) : "");
}

#else

#include <sys/resource.h>

int main(int argc, char** argv)
{
	// The usual limit is 1024, but some shells have a much higher one that hides leaks.
	rlimit limit;
	if(getrlimit(RLIMIT_NOFILE, &limit) == 0)
	{
		limit.rlim_cur = 64;
		setrlimit(RLIMIT_NOFILE, &limit);
	}

	return RunWithPaths(argc - 1, argc > 1 ? argv[1] : "", argc > 2 ? argv[2] : "");
}

#endif
