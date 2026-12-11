#pragma once


#include "uberdemotools.h"

#include <string>
#include <vector>


// Everything in here is free of any UI dependency so that gui_tests can exercise it.


//
// text.cpp
//

std::string FormatString(const char* format, ...)
#if defined(__GNUC__)
	__attribute__((format(printf, 1, 2)))
#endif
	;

std::string ToLower(const std::string& text); // ASCII only.
std::string Capitalize(const std::string& text);
std::string Trim(const std::string& text);
std::string ReplaceAll(const std::string& text, const std::string& from, const std::string& to);
bool        StartsWith(const std::string& text, const char* prefix);

// Accepts "seconds" and "minutes:seconds". The output is only written to on success.
bool GetTimeSeconds(int& seconds, const std::string& text);

// Accepts "minutes:seconds" only.
bool ParseMinutesSeconds(int& seconds, const std::string& text);

std::string FormatMinutesSeconds(int totalSeconds);
std::string FormatMinutesSecondsFromMs(int totalMs); // "?" for UDT_S32_MIN
std::string FormatBytes(u64 byteCount);
std::string FormatPerformanceTimeUs(u64 elapsedUs);
std::string FormatProgressTime(int totalSeconds);


//
// files.cpp
//

struct DirectoryEntry
{
	std::string Name;
	u64 ByteCount;
	bool IsDirectory;
};

// All paths are encoded as UTF-8.
bool        FileExists(const std::string& path);
bool        DirectoryExists(const std::string& path);
bool        CreateDirectories(const std::string& path);
bool        ListDirectory(std::vector<DirectoryEntry>& entries, const std::string& path); // Sorted: directories first.
bool        ReadWholeFile(std::string& data, const std::string& path, size_t maxByteCount);
bool        WriteWholeFile(const std::string& path, const std::string& data); // Atomic: writes a temporary file and renames it.
std::string GetAbsolutePath(const std::string& path);
std::string JoinPath(const std::string& a, const std::string& b);
std::string GetDirectoryName(const std::string& path);
std::string GetFileName(const std::string& path);
std::string GetFileNameWithoutExtension(const std::string& path);
std::string GetExtension(const std::string& path); // With the dot.
std::string GetHomeDirectory();
std::string GetExecutableDirectory();
std::vector<std::string> GetRootDirectories(); // "/" or the drive list.
bool        ArePathsEqual(const std::string& a, const std::string& b);

// Where Config.xml goes.
std::string GetConfigFilePath();

// These only start the desktop environment's program for the job.
bool        OpenInDesktop(const std::string& urlOrPath);
bool        RevealInFileBrowser(const std::string& filePath);

bool        IsDemoFilePath(const std::string& path);
void        FindDemos(std::vector<std::string>& filePaths, const std::string& folderPath, bool recursive);


//
// config.cpp
//

struct ChatRule
{
	std::string Operator = "Contains"; // Contains, StartsWith, EndsWith
	std::string Value;
	bool CaseSensitive = false;
	bool IgnoreColors = true;
	bool SearchTeamMessages = false;
};

// The field names and the file format are those of the .NET GUI:
// either program must be able to load what the other one saved.
#define UDT_GUI_CONFIG_LIST(N) \
	N(int,         CutStartOffset, 10) \
	N(int,         CutEndOffset, 10) \
	N(bool,        OutputToInputFolder, true) \
	N(std::string, OutputFolder, "") \
	N(bool,        SkipChatOffsetsDialog, false) \
	N(bool,        SkipScanFoldersRecursivelyDialog, false) \
	N(bool,        ScanFoldersRecursively, false) \
	N(int,         MaxThreadCount, 1) \
	N(bool,        MergeCutSectionsFromDifferentPatterns, true) \
	N(std::string, InputFolder, "") \
	N(bool,        UseInputFolderAsDefaultBrowsingLocation, false) \
	N(bool,        OpenDemosFromInputFolderOnStartUp, false) \
	N(int,         PatternsSelectionBitMask, -1) \
	N(int,         FragCutMinFragCount, 3) \
	N(int,         FragCutTimeBetweenFrags, 5) \
	N(bool,        FragCutAllowSelfKills, false) \
	N(bool,        FragCutAllowTeamKills, false) \
	N(bool,        FragCutAllowAnyDeath, false) \
	N(int,         MidAirCutMinDistance, 300) \
	N(int,         MidAirCutMinAirTimeMs, 800) \
	N(bool,        MidAirCutAllowRocket, true) \
	N(bool,        MidAirCutAllowBFG, true) \
	N(bool,        MidAirCutAllowGrenade, false) \
	N(bool,        MidAirCutAllowPanzerfaust, false) \
	N(bool,        AnalyzeOnLoad, true) \
	N(int,         MultiRailCutMinFragCount, 2) \
	N(bool,        ColorLogWarningsAndErrors, false) \
	N(int,         FlagCaptureMinCarryTimeMs, 0) \
	N(int,         FlagCaptureMaxCarryTimeMs, 600000) \
	N(bool,        FlagCaptureAllowBaseToBase, true) \
	N(bool,        FlagCaptureAllowMissingToBase, true) \
	N(float,       FlickRailMinSpeed, 800.0f) \
	N(int,         FlickRailMinSpeedSnaps, 2) \
	N(float,       FlickRailMinAngleDelta, 40.0f) \
	N(int,         FlickRailMinAngleDeltaSnaps, 2) \
	N(int,         MatchCutStartTimeOffsetMs, 10000) \
	N(int,         MatchCutEndTimeOffsetMs, 10000) \
	N(int,         TimeShiftSnapshotCount, 2) \
	N(std::string, LastDemoOpenFolderPath, "") \
	N(u32,         JSONPlugInsEnabled, 0xFFFFFFFFu) \
	N(u32,         PerfStatsEnabled, 0) \
	N(u32,         CSharpPerfStatsEnabled, 0) \
	N(bool,        RunUpdaterAtStartUp, true)

struct Config
{
#define UDT_GUI_CONFIG_ITEM(Type, Name, Default) Type Name = Default;
	UDT_GUI_CONFIG_LIST(UDT_GUI_CONFIG_ITEM)
#undef UDT_GUI_CONFIG_ITEM
	std::vector<ChatRule> ChatRules;
};

// Elements that are missing or invalid keep the value they had.
// Returns false and leaves the config alone when the text isn't a config file.
bool        ParseConfig(Config& config, const std::string& xml);
std::string FormatConfig(const Config& config);


//
// demos.cpp
//

struct ConfigStringInfo
{
	std::string Name;
	std::string Value;
};

struct ChatEventInfo
{
	int GameStateIndex;
	int TimeMs;
	std::string Player;
	std::string Message;
	bool TeamChat;
};

struct FragEventInfo
{
	int GameStateIndex;
	int TimeMs;
	std::string Attacker;
	std::string Victim;
	std::string MeanOfDeath;
};

struct CommandInfo
{
	int GameStateIndex;
	int TimeMs; // UDT_S32_MIN for the initial config strings
	std::string Command;
	std::string Value;
};

struct FlagCaptureInfo
{
	int GameStateIndex;
	int StartTimeMs;
	int EndTimeMs;
	bool BaseToBase;
	std::string Player;
	std::string Map;
};

struct ScoreInfo
{
	int GameStateIndex;
	int TimeMs;
	int Score1;
	int Score2;
	std::string Name1; // Empty in team modes.
	std::string Name2;
};

struct StatsField
{
	std::string Name;
	std::string Value;
	int IntegerValue;
	int FieldIndex; // -1 for the custom team name
	u32 ComparisonMode; // udtStatsCompMode::Id
};

struct StatsGroup // A team or player.
{
	const StatsField* FindField(int fieldIndex) const;

	std::string Name;
	std::vector<StatsField> Fields;
	int TeamIndex = -1;
};

struct MatchStats
{
	std::vector<ConfigStringInfo> Generic;
	std::vector<StatsGroup> Teams;
	std::vector<StatsGroup> Players;
};

struct TimeRange
{
	int StartTimeMs;
	int EndTimeMs;
};

struct MatchTimeInfo
{
	int GameStateIndex;
	int StartTimeMs;
	int EndTimeMs;
	int TimeLimit; // In minutes, 0 when there is none.
	bool HadOvertime;
	bool RoundBased;
	std::vector<TimeRange> TimeOuts;
};

struct DemoData
{
	bool TeamMode = false;
	std::vector<ConfigStringInfo> Generic;
	std::vector<u32> GameStateFileOffsets;
	std::vector<TimeRange> GameStateTimes;
	std::vector<ChatEventInfo> ChatEvents;
	std::vector<FragEventInfo> FragEvents;
	std::vector<MatchStats> Matches;
	std::vector<MatchTimeInfo> MatchTimes;
	std::vector<CommandInfo> Commands;
	std::vector<FlagCaptureInfo> FlagCaptures;
	std::vector<ScoreInfo> Scores;
};

struct Demo
{
	std::string FilePath;
	std::string FileName; // No folder, no extension.
	u32 Protocol = udtProtocol::Invalid;
	bool Analyzed = false;
	DemoData Data;
};

std::vector<std::string> GetStringArray(udtStringArray::Id arrayId);
std::string GetProtocolDescription(u32 protocol);
bool        IsWolfensteinProtocol(u32 protocol);
bool        IsProtocolWritable(u32 protocol);
bool        CanConvertDemo(u32 outputProtocol, u32 inputProtocol);

// With the dot. The flags are udtProtocolFlags bits and 0 gets all protocols.
std::vector<std::string> GetProtocolExtensions(u32 flags);

// Returns the index of the group that has the best value for the field
// or -1 if no group is strictly better than all the others.
int FindBestGroup(const std::vector<StatsGroup>& groups, int fieldIndex);

struct CalculatorInput
{
	int MatchTimeSec;
	bool ClockGoesUp;
	bool InOvertime;
};

// Returns NULL on success or the reason why it isn't possible.
const char* ConvertMatchTimeToServerTime(int& serverTimeMs, const MatchTimeInfo& match, const CalculatorInput& input);

struct PatternMatch
{
	u32 DemoIndex; // Index into the file path list the search was started with.
	int GameStateIndex;
	int StartTimeMs;
	int EndTimeMs;
	u32 Patterns;
};

struct PlayerSelection
{
	enum Id
	{
		FirstPerson,
		DemoTaker,
		Name,
		Index
	};
};

// The settings that aren't saved.
struct SessionConfig
{
	u64 AllowedMeansOfDeath = ~(u64)0;
	int PlayerSelectionMode = PlayerSelection::FirstPerson;
	int PlayerIndex = 0;
	std::string PlayerName;
};

struct JobSettings
{
	JobSettings();

	udtMessageCallback MessageCb;
	udtProgressCallback ProgressCb;
	void* ProgressContext;
	const s32* CancelOperation;
	std::string OutputFolder; // Empty: same folder as the input file.
	int MaxThreadCount;
	u32 PerfStatsEnabled;    // Bit mask of udtPerfStatsField
	bool PrintFileCount;
	bool PrintDuration;
};

// Returns an empty string or what to tell the user.
std::string ValidatePatterns(const Config& config, const SessionConfig& session, u32 patterns);

// These block. Error details are sent to the message callback.
// The output list has as many items as the input list and the demos that couldn't be read have Analyzed set to false.
bool ParseDemos(std::vector<Demo>& demos, const JobSettings& job, const std::vector<std::string>& filePaths);
bool CutDemosByPattern(const JobSettings& job, const std::vector<std::string>& filePaths, const Config& config, const SessionConfig& session, u32 patterns);
bool FindPatterns(std::vector<PatternMatch>& matches, const JobSettings& job, const std::vector<std::string>& filePaths, const Config& config, const SessionConfig& session, u32 patterns);
bool ConvertDemos(const JobSettings& job, const std::vector<std::string>& filePaths, u32 outputProtocol);
bool TimeShiftDemos(const JobSettings& job, const std::vector<std::string>& filePaths, int snapshotCount);
bool ExportDemosToJSON(const JobSettings& job, const std::vector<std::string>& filePaths, u32 plugInMask);
bool MergeDemos(const JobSettings& job, const std::vector<std::string>& filePaths);
bool SplitDemo(const JobSettings& job, const std::string& filePath);

struct CutRange
{
	int GameStateIndex;
	int StartTimeMs;
	int EndTimeMs;
};

// The file offset is that of the gamestate message to start reading from, which must be the one with that index.
bool CutDemoByTimes(const JobSettings& job, const std::string& filePath, const std::vector<CutRange>& cuts, u32 fileOffset = 0, int gameStateIndex = 0);


//
// steam.cpp
//

struct SteamUser
{
	std::string AccountName;
	std::string CurrentName;
	std::string SteamId;
};

struct SteamGameFolder
{
	std::string Game;
	std::string Path;
};

struct SteamDemoFolder
{
	std::string Game; // QL or Q3
	std::string Account; // Empty when the folder is shared by all users.
	std::string Path;
};

struct SteamInfo
{
	std::vector<std::string> LibraryFolders; // The first one is the main folder.
	std::vector<SteamUser> Users;
	std::vector<SteamGameFolder> GameFolders;
	std::vector<SteamDemoFolder> DemoFolders;
};

struct VdfNode
{
	const VdfNode* FindChild(const std::string& name) const; // Case-insensitive.
	std::string GetChildValue(const std::string& name) const;

	std::string Name;
	std::string Value;
	std::vector<VdfNode> Children;
};

bool ParseVdf(VdfNode& root, const std::string& text);
bool ReadSteamInfo(SteamInfo& info);


//
// quotes.cpp
//

const char* GetRandomQuote();
