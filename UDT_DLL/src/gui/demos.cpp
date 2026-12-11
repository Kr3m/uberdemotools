#include "core.hpp"

#include <algorithm>
#include <chrono>
#include <string.h>
#include <time.h>


// Parsing keeps everything in memory until a batch is done, the other jobs don't.
static const size_t MaxBatchSizeParsing = 512;
static const size_t MaxBatchSize = 2048;

static const float DegreesToRadians = 3.14159265358979f / 180.0f;


const StatsField* StatsGroup::FindField(int fieldIndex) const
{
	for(size_t i = 0; i < Fields.size(); ++i)
	{
		if(Fields[i].FieldIndex == fieldIndex)
		{
			return &Fields[i];
		}
	}

	return NULL;
}

JobSettings::JobSettings()
	: MessageCb(NULL)
	, ProgressCb(NULL)
	, ProgressContext(NULL)
	, CancelOperation(NULL)
	, MaxThreadCount(1)
	, PerfStatsEnabled(0)
	, PrintFileCount(false)
	, PrintDuration(false)
{
}

std::vector<std::string> GetStringArray(udtStringArray::Id arrayId)
{
	std::vector<std::string> result;
	const char** strings = NULL;
	u32 count = 0;
	if(udtGetStringArray((u32)arrayId, &strings, &count) == (s32)udtErrorCode::None)
	{
		for(u32 i = 0; i < count; ++i)
		{
			result.push_back(strings[i] != NULL ? strings[i] : "");
		}
	}

	return result;
}

static std::string GetArrayString(udtStringArray::Id arrayId, u32 index)
{
	const char** strings = NULL;
	u32 count = 0;
	if(udtGetStringArray((u32)arrayId, &strings, &count) != (s32)udtErrorCode::None || index >= count)
	{
		return "N/A";
	}

	return strings[index];
}

// Returns udtProtocolFlags bits.
static u32 GetProtocolFlags(u32 protocol)
{
	udtProtocolList list;
	memset(&list, 0, sizeof(list));
	if(udtGetProtocolList(&list) != (s32)udtErrorCode::None || protocol >= list.Count)
	{
		return 0;
	}

	return list.Flags[protocol];
}

bool IsWolfensteinProtocol(u32 protocol)
{
	return (GetProtocolFlags(protocol) & (u32)udtProtocolFlags::RTCW) != 0;
}

std::string GetProtocolDescription(u32 protocol)
{
	udtProtocolList list;
	memset(&list, 0, sizeof(list));
	if(udtGetProtocolList(&list) != (s32)udtErrorCode::None || protocol >= list.Count)
	{
		return "?";
	}

	const std::string extension = list.Extensions[protocol];
	const size_t firstDigit = extension.find_first_of("0123456789");

	return (firstDigit == std::string::npos ? extension : extension.substr(firstDigit)) + " (" + list.Descriptions[protocol] + ")";
}

bool IsProtocolWritable(u32 protocol)
{
	const u32 flags = GetProtocolFlags(protocol);

	return flags != 0 && (flags & (u32)udtProtocolFlags::ReadOnly) == 0;
}

std::vector<std::string> GetProtocolExtensions(u32 flags)
{
	std::vector<std::string> extensions;
	udtProtocolList list;
	memset(&list, 0, sizeof(list));
	if(udtGetProtocolList(&list) == (s32)udtErrorCode::None)
	{
		for(u32 i = 0; i < list.Count; ++i)
		{
			if(flags == 0 || (list.Flags[i] & flags) != 0)
			{
				extensions.push_back(list.Extensions[i]);
			}
		}
	}

	return extensions;
}

int FindBestGroup(const std::vector<StatsGroup>& groups, int fieldIndex)
{
	const StatsField* bestField = NULL;
	int bestIndex = -1;
	int fieldCount = 0;
	for(size_t i = 0; i < groups.size(); ++i)
	{
		const StatsField* const field = groups[i].FindField(fieldIndex);
		if(field == NULL)
		{
			continue;
		}

		if(field->ComparisonMode == (u32)udtStatsCompMode::NeitherWins)
		{
			return -1;
		}

		++fieldCount;
		const bool biggerWins = field->ComparisonMode == (u32)udtStatsCompMode::BiggerWins;
		if(bestField == NULL || (biggerWins ? field->IntegerValue > bestField->IntegerValue : field->IntegerValue < bestField->IntegerValue))
		{
			bestField = field;
			bestIndex = (int)i;
		}
		else if(field->IntegerValue == bestField->IntegerValue)
		{
			bestIndex = -1;
		}
	}

	return fieldCount > 1 ? bestIndex : -1;
}

bool CanConvertDemo(u32 outputProtocol, u32 inputProtocol)
{
	if(outputProtocol == (u32)udtProtocol::Dm68)
	{
		return inputProtocol == (u32)udtProtocol::Dm3 || inputProtocol == (u32)udtProtocol::Dm48;
	}

	if(outputProtocol == (u32)udtProtocol::Dm91)
	{
		return inputProtocol == (u32)udtProtocol::Dm73 || inputProtocol == (u32)udtProtocol::Dm90;
	}

	return false;
}

const char* ConvertMatchTimeToServerTime(int& serverTimeMs, const MatchTimeInfo& match, const CalculatorInput& input)
{
	if(match.RoundBased)
	{
		return "match has a round-based game type";
	}

	s64 matchTimeMs = (s64)input.MatchTimeSec * 1000;
	const s64 timeLimitMs = (s64)match.TimeLimit * 60000;
	if(input.InOvertime)
	{
		// Overtimes with the clock going down, which is what CPMA does in duels by default, would need
		// the length of a timed overtime and the overtime's index.
		if(!input.ClockGoesUp)
		{
			return "overtimes with the clock going down are not supported";
		}
		if(match.TimeLimit == 0)
		{
			return "found no time limit for this match";
		}
		matchTimeMs += timeLimitMs;
	}

	s64 result = match.StartTimeMs;
	if(input.ClockGoesUp)
	{
		result += matchTimeMs;
	}
	else
	{
		if(match.TimeLimit == 0)
		{
			return "found no time limit for this match";
		}
		result += timeLimitMs - matchTimeMs;
	}

	for(size_t i = 0; i < match.TimeOuts.size(); ++i)
	{
		if(match.TimeOuts[i].StartTimeMs >= result)
		{
			break;
		}
		result += (s64)match.TimeOuts[i].EndTimeMs - (s64)match.TimeOuts[i].StartTimeMs;
	}

	// A match time exactly at the first or last second can end up slightly out of range
	// so the allowed range is extended by 1 second on each side.
	if(result < (s64)match.StartTimeMs - 1000 || result > (s64)match.EndTimeMs + 1000)
	{
		return "match time out of range";
	}
	serverTimeMs = (int)result;

	return NULL;
}


//
// Batch processing
//

struct BatchProgress
{
	const JobSettings* Job;
	float Start;
	float Scale;
};

static void BatchProgressCallback(f32 progress, void* userData)
{
	const BatchProgress& batch = *(const BatchProgress*)userData;
	if(batch.Job->ProgressCb != NULL)
	{
		(*batch.Job->ProgressCb)(batch.Start + batch.Scale * progress, batch.Job->ProgressContext);
	}
}

static void LogMessage(const JobSettings& job, s32 level, const std::string& message)
{
	if(job.MessageCb != NULL)
	{
		(*job.MessageCb)(level, message.c_str());
	}
}

static void LogError(const JobSettings& job, const std::string& message)
{
	LogMessage(job, 2, message);
}

static bool IsCanceled(const JobSettings& job)
{
	return job.CancelOperation != NULL && *(const volatile s32*)job.CancelOperation != 0;
}

struct BatchRunner
{
	explicit BatchRunner(const JobSettings& job) : _job(job)
	{
		memset(&ParseArg, 0, sizeof(ParseArg));
		ParseArg.MessageCb = job.MessageCb;
		ParseArg.ProgressCb = &BatchProgressCallback;
		ParseArg.ProgressContext = &_progress;
		ParseArg.CancelOperation = job.CancelOperation;
		ParseArg.MinProgressTimeMs = 100;
		ParseArg.OutputFolderPath = job.OutputFolder.empty() ? NULL : job.OutputFolder.c_str();
		_progress.Job = &job;
		_progress.Start = 0.0f;
		_progress.Scale = 1.0f;
	}

	virtual ~BatchRunner()
	{
	}

	bool Run(const std::vector<std::string>& filePaths, size_t maxBatchSize)
	{
		typedef std::chrono::steady_clock Clock;

		u32 playerMaskByteCount, teamMaskByteCount, playerFieldCount, teamFieldCount, perfFieldCount;
		if(udtGetStatsConstants(&playerMaskByteCount, &teamMaskByteCount, &playerFieldCount, &teamFieldCount, &perfFieldCount) != (s32)udtErrorCode::None)
		{
			return false;
		}

		const Clock::time_point startTime = Clock::now();
		std::vector<u64> totalStats(perfFieldCount, 0);
		std::vector<u64> batchStats(perfFieldCount, 0);
		ParseArg.PerformanceStats = &batchStats[0];

		bool success = true;
		for(size_t start = 0; start < filePaths.size() && !IsCanceled(_job); start += maxBatchSize)
		{
			const size_t count = std::min(maxBatchSize, filePaths.size() - start);
			std::vector<const char*> paths(count);
			std::vector<s32> errorCodes(count, (s32)udtErrorCode::Unprocessed);
			for(size_t i = 0; i < count; ++i)
			{
				paths[i] = filePaths[start + i].c_str();
			}

			udtMultiParseArg multiParseArg;
			memset(&multiParseArg, 0, sizeof(multiParseArg));
			multiParseArg.FilePaths = &paths[0];
			multiParseArg.OutputErrorCodes = &errorCodes[0];
			multiParseArg.FileCount = (u32)count;
			multiParseArg.MaxThreadCount = (u32)std::max(_job.MaxThreadCount, 1);

			_progress.Start = (float)start / (float)filePaths.size();
			_progress.Scale = (float)count / (float)filePaths.size();
			std::fill(batchStats.begin(), batchStats.end(), (u64)0);

			const s32 errorCode = ProcessBatch(multiParseArg, start);
			if(errorCode != (s32)udtErrorCode::None && errorCode != (s32)udtErrorCode::OperationCanceled)
			{
				LogError(_job, std::string("The operation failed: ") + udtGetErrorCodeString(errorCode));
				success = false;
			}
			udtMergeBatchPerfStats(&totalStats[0], &batchStats[0]);
		}

		const Clock::duration elapsed = Clock::now() - startTime;
		PrintStats(totalStats, filePaths.size(), (u64)std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count());

		return success;
	}

	udtParseArg ParseArg;

protected:
	virtual s32 ProcessBatch(const udtMultiParseArg& multiParseArg, size_t firstFileIndex) = 0;

	const JobSettings& _job;

private:
	BatchRunner(const BatchRunner&);
	void operator=(const BatchRunner&);

	void PrintStats(const std::vector<u64>& stats, size_t fileCount, u64 elapsedUs)
	{
		const char** names = NULL;
		const u8* types = NULL;
		u32 nameCount = 0;
		u32 typeCount = 0;
		if((_job.PerfStatsEnabled == 0 && !_job.PrintFileCount && !_job.PrintDuration) ||
		   udtGetStringArray((u32)udtStringArray::PerfStatsNames, &names, &nameCount) != (s32)udtErrorCode::None ||
		   udtGetByteArray((u32)udtByteArray::PerfStatsDataTypes, &types, &typeCount) != (s32)udtErrorCode::None)
		{
			return;
		}

		LogMessage(_job, 0, "Performance stats:");
		if(_job.PrintFileCount)
		{
			LogMessage(_job, 0, FormatString("- File count: %d", (int)fileCount));
		}
		if(_job.PrintDuration)
		{
			LogMessage(_job, 0, "- Duration (GUI): " + FormatPerformanceTimeUs(elapsedUs));
		}
		for(u32 i = 0; i < nameCount && i < typeCount && i < (u32)stats.size() && i < 32; ++i)
		{
			if((_job.PerfStatsEnabled & ((u32)1 << i)) != 0)
			{
				LogMessage(_job, 0, "- " + Capitalize(names[i]) + ": " + FormatStat(types[i], stats[i]));
			}
		}
	}

	static std::string FormatStat(u8 type, u64 value)
	{
		switch((udtPerfStatsDataType::Id)type)
		{
			case udtPerfStatsDataType::Duration: return FormatPerformanceTimeUs(value);
			case udtPerfStatsDataType::Bytes: return FormatBytes(value);
			case udtPerfStatsDataType::Throughput: return value == 0 ? std::string("N/A") : FormatBytes(value) + "/s";
			case udtPerfStatsDataType::Percentage: return FormatString("%.1f%%", (double)value / 10.0);
			default: return FormatString("%llu", (unsigned long long)value);
		}
	}

	BatchProgress _progress;
};


//
// Analysis
//

template<class Buffers>
static std::string GetString(const Buffers& buffers, u32 offset, u32 length, const char* defaultValue = "N/A")
{
	if(offset == UDT_U32_MAX || buffers.StringBuffer == NULL || offset > buffers.StringBufferSize || length > buffers.StringBufferSize - offset)
	{
		return defaultValue;
	}

	return std::string((const char*)buffers.StringBuffer + offset, length);
}

struct AllBuffers
{
	bool Read(udtParserContext* context)
	{
		memset(this, 0, sizeof(*this));

		return
			Read(context, udtParserPlugIn::Chat, &Chat) &&
			Read(context, udtParserPlugIn::GameState, &GameStates) &&
			Read(context, udtParserPlugIn::Obituaries, &Deaths) &&
			Read(context, udtParserPlugIn::Stats, &Stats) &&
			Read(context, udtParserPlugIn::RawCommands, &Commands) &&
			Read(context, udtParserPlugIn::RawConfigStrings, &ConfigStrings) &&
			Read(context, udtParserPlugIn::Captures, &Captures) &&
			Read(context, udtParserPlugIn::Scores, &Scores);
	}

	udtParseDataChatBuffers Chat;
	udtParseDataGameStateBuffers GameStates;
	udtParseDataObituaryBuffers Deaths;
	udtParseDataStatsBuffers Stats;
	udtParseDataRawCommandBuffers Commands;
	udtParseDataRawConfigStringBuffers ConfigStrings;
	udtParseDataCaptureBuffers Captures;
	udtParseDataScoreBuffers Scores;

private:
	static bool Read(udtParserContext* context, udtParserPlugIn::Id plugInId, void* buffers)
	{
		return udtGetContextPlugInBuffers(context, (u32)plugInId, buffers) == (s32)udtErrorCode::None;
	}
};

static void AddInfo(std::vector<ConfigStringInfo>& list, const std::string& name, const std::string& value)
{
	ConfigStringInfo info;
	info.Name = name;
	info.Value = value;
	list.push_back(info);
}

static std::string FormatTimeRange(int startTimeMs, int endTimeMs)
{
	return FormatMinutesSecondsFromMs(startTimeMs) + " - " + FormatMinutesSecondsFromMs(endTimeMs);
}

static bool CompareCommands(const CommandInfo& a, const CommandInfo& b)
{
	return a.GameStateIndex < b.GameStateIndex;
}

static void ExtractCommands(DemoData& demo, const AllBuffers& buffers, u32 demoIndex)
{
	// The sort is stable and the config strings come first,
	// so each gamestate ends up with its initial config strings followed by its commands.
	const udtParseDataBufferRange configStrings = buffers.ConfigStrings.ConfigStringRanges[demoIndex];
	const udtParseDataBufferRange commands = buffers.Commands.CommandRanges[demoIndex];
	demo.Commands.reserve((size_t)configStrings.Count + (size_t)commands.Count);
	for(u32 i = configStrings.FirstIndex; i < configStrings.FirstIndex + configStrings.Count; ++i)
	{
		const udtParseDataRawConfigString& data = buffers.ConfigStrings.ConfigStrings[i];
		CommandInfo info;
		info.GameStateIndex = data.GameStateIndex;
		info.TimeMs = UDT_S32_MIN;
		info.Command = FormatString("cs %u", data.ConfigStringIndex);
		info.Value = ReplaceAll(GetString(buffers.ConfigStrings, data.RawConfigString, data.RawConfigStringLength), "\n", "\\n");
		demo.Commands.push_back(info);
	}

	for(u32 i = commands.FirstIndex; i < commands.FirstIndex + commands.Count; ++i)
	{
		const udtParseDataRawCommand& data = buffers.Commands.Commands[i];
		const std::string command = ReplaceAll(GetString(buffers.Commands, data.RawCommand, data.RawCommandLength), "\n", "\\n");
		CommandInfo info;
		info.GameStateIndex = data.GameStateIndex;
		info.TimeMs = data.ServerTimeMs;

		const size_t firstQuote = command.find('"');
		const size_t lastQuote = command.rfind('"');
		const size_t firstSpace = command.find(' ');
		if(StartsWith(command, "cs ") && firstQuote != std::string::npos && lastQuote > firstQuote)
		{
			info.Command = Trim(command.substr(0, firstQuote));
			info.Value = command.substr(firstQuote + 1, lastQuote - firstQuote - 1);
		}
		else if(firstSpace != std::string::npos)
		{
			info.Command = command.substr(0, firstSpace);
			info.Value = command.substr(firstSpace + 1);
		}
		else
		{
			info.Command = command;
		}
		demo.Commands.push_back(info);
	}
	std::stable_sort(demo.Commands.begin(), demo.Commands.end(), &CompareCommands);
}

static void ExtractChat(DemoData& demo, const AllBuffers& buffers, u32 demoIndex)
{
	const udtParseDataBufferRange range = buffers.Chat.ChatMessageRanges[demoIndex];
	for(u32 i = range.FirstIndex; i < range.FirstIndex + range.Count; ++i)
	{
		const udtParseDataChat& data = buffers.Chat.ChatMessages[i];
		const udtChatEventData& clean = data.Strings[1]; // Without color codes.
		ChatEventInfo info;
		info.GameStateIndex = data.GameStateIndex;
		info.TimeMs = data.ServerTimeMs;
		info.Player = GetString(buffers.Chat, clean.PlayerName, clean.PlayerNameLength);
		info.Message = GetString(buffers.Chat, clean.Message, clean.MessageLength);
		info.TeamChat = data.TeamMessage != 0;
		demo.ChatEvents.push_back(info);
	}
}

static void ExtractDeaths(DemoData& demo, const AllBuffers& buffers, u32 demoIndex)
{
	const udtParseDataBufferRange range = buffers.Deaths.ObituaryRanges[demoIndex];
	for(u32 i = range.FirstIndex; i < range.FirstIndex + range.Count; ++i)
	{
		const udtParseDataObituary& data = buffers.Deaths.Obituaries[i];
		FragEventInfo info;
		info.GameStateIndex = data.GameStateIndex;
		info.TimeMs = data.ServerTimeMs;
		info.Attacker = GetString(buffers.Deaths, data.AttackerName, data.AttackerNameLength);
		info.Victim = GetString(buffers.Deaths, data.TargetName, data.TargetNameLength);
		info.MeanOfDeath = GetString(buffers.Deaths, data.MeanOfDeathName, data.MeanOfDeathNameLength);
		demo.FragEvents.push_back(info);
	}
}

static void ExtractCaptures(DemoData& demo, const AllBuffers& buffers, u32 demoIndex)
{
	const udtParseDataBufferRange range = buffers.Captures.CaptureRanges[demoIndex];
	for(u32 i = range.FirstIndex; i < range.FirstIndex + range.Count; ++i)
	{
		const udtParseDataCapture& data = buffers.Captures.Captures[i];
		FlagCaptureInfo info;
		info.GameStateIndex = data.GameStateIndex;
		info.StartTimeMs = data.PickUpTimeMs;
		info.EndTimeMs = data.CaptureTimeMs;
		info.BaseToBase = (data.Flags & (u32)udtParseDataCaptureMask::BaseToBase) != 0;
		info.Player = (data.Flags & (u32)udtParseDataCaptureMask::PlayerNameValid) != 0 ?
			GetString(buffers.Captures, data.PlayerName, data.PlayerNameLength) :
			std::string("N/A");
		info.Map = GetString(buffers.Captures, data.MapName, data.MapNameLength);
		demo.FlagCaptures.push_back(info);
	}
}

static void ExtractScores(DemoData& demo, const AllBuffers& buffers, u32 demoIndex)
{
	const udtParseDataBufferRange range = buffers.Scores.ScoreRanges[demoIndex];
	demo.TeamMode = range.Count != 0 && (buffers.Scores.Scores[range.FirstIndex].Flags & (u32)udtParseDataScoreMask::TeamBased) != 0;
	for(u32 i = range.FirstIndex; i < range.FirstIndex + range.Count; ++i)
	{
		const udtParseDataScore& data = buffers.Scores.Scores[i];
		ScoreInfo info;
		info.GameStateIndex = data.GameStateIndex;
		info.TimeMs = data.ServerTimeMs;
		info.Score1 = data.Score1;
		info.Score2 = data.Score2;
		if(!demo.TeamMode)
		{
			info.Name1 = GetString(buffers.Scores, data.CleanName1, data.CleanName1Length, "");
			info.Name2 = GetString(buffers.Scores, data.CleanName2, data.CleanName2Length, "");
		}
		demo.Scores.push_back(info);
	}
}

static void ExtractGameStates(DemoData& demo, const AllBuffers& allBuffers, u32 demoIndex)
{
	static const std::string Indent = "   ";

	const udtParseDataGameStateBuffers& buffers = allBuffers.GameStates;
	const udtParseDataBufferRange range = buffers.GameStateRanges[demoIndex];
	for(u32 i = 0; i < range.Count; ++i)
	{
		const udtParseDataGameState& data = buffers.GameStates[range.FirstIndex + i];
		TimeRange times;
		times.StartTimeMs = data.FirstSnapshotTimeMs;
		times.EndTimeMs = data.LastSnapshotTimeMs;
		demo.GameStateFileOffsets.push_back(data.FileOffset);
		demo.GameStateTimes.push_back(times);

		std::vector<ConfigStringInfo>& list = demo.Generic;
		AddInfo(list, FormatString("GameState #%u", i + 1), "");
		AddInfo(list, Indent + "File Offset", FormatString(data.FileOffset == 0 ? "%u byte" : "%u bytes", data.FileOffset));
		AddInfo(list, Indent + "Server Time Range", FormatTimeRange(times.StartTimeMs, times.EndTimeMs));
		AddInfo(list, Indent + "Demo Taker", data.DemoTakerName == UDT_U32_MAX ? std::string("N/A") :
			GetString(buffers, data.DemoTakerName, data.DemoTakerNameLength) + FormatString(" (player index %d)", data.DemoTakerPlayerIndex));

		AddInfo(list, Indent + "Matches", FormatString("%u", data.MatchCount));
		for(u32 j = 0; j < data.MatchCount; ++j)
		{
			const udtMatchInfo& match = buffers.Matches[data.FirstMatchIndex + j];
			AddInfo(list, Indent + FormatString("Match #%u", j + 1), FormatTimeRange(match.MatchStartTimeMs, match.MatchEndTimeMs));
		}

		for(u32 j = 0; j < data.PlayerCount; ++j)
		{
			const udtGameStatePlayerInfo& player = buffers.Players[data.FirstPlayerIndex + j];
			AddInfo(list, Indent + FormatString("Client Number %d", player.Index),
				GetString(buffers, player.FirstName, player.FirstNameLength) + ", " +
				FormatTimeRange(player.FirstSnapshotTimeMs, player.LastSnapshotTimeMs) + ", team " +
				GetArrayString(udtStringArray::Teams, player.FirstTeam));
		}

		for(u32 j = 0; j < data.KeyValuePairCount; ++j)
		{
			const udtGameStateKeyValuePair& pair = buffers.KeyValuePairs[data.FirstKeyValuePairIndex + j];
			AddInfo(list, Indent + GetString(buffers, pair.Name, pair.NameLength), GetString(buffers, pair.Value, pair.ValueLength));
		}
	}
}

static bool IsValidTeamIndex(int teamIndex, bool wolfenstein)
{
	if(wolfenstein)
	{
		return teamIndex == (int)udtTeam::Axis || teamIndex == (int)udtTeam::Allies;
	}

	return teamIndex == (int)udtTeam::Free || teamIndex == (int)udtTeam::Red || teamIndex == (int)udtTeam::Blue;
}

static bool IsStatsValueValid(udtMatchStatsDataType::Id type, int value, bool wolfenstein)
{
	switch(type)
	{
		case udtMatchStatsDataType::Team: return IsValidTeamIndex(value, wolfenstein);
		case udtMatchStatsDataType::Weapon: return true;
		// More than 100% is possible in RtCW when getting 2 kills with the Panzerfaust.
		case udtMatchStatsDataType::Percentage: return value >= 0 && (wolfenstein || value <= 100);
		case udtMatchStatsDataType::Minutes:
		case udtMatchStatsDataType::Seconds:
		case udtMatchStatsDataType::Ping:
		case udtMatchStatsDataType::Positive: return value >= 0;
		case udtMatchStatsDataType::Boolean: return value == 0 || value == 1;
		default: return value != UDT_S32_MIN;
	}
}

static std::string FormatStatsValue(udtMatchStatsDataType::Id type, int value, bool wolfenstein)
{
	if(!IsStatsValueValid(type, value, wolfenstein))
	{
		return "<invalid>";
	}

	switch(type)
	{
		case udtMatchStatsDataType::Team: return GetArrayString(udtStringArray::Teams, (u32)value);
		case udtMatchStatsDataType::Weapon: return GetArrayString(udtStringArray::Weapons, (u32)value);
		case udtMatchStatsDataType::Percentage: return FormatString("%d%%", value);
		case udtMatchStatsDataType::Minutes: return FormatString("%d minute%s", value, value > 1 ? "s" : "");
		case udtMatchStatsDataType::Seconds: return value <= 0 ? std::string("0") : FormatMinutesSeconds(value);
		case udtMatchStatsDataType::Ping: return FormatString("%d ms", value);
		case udtMatchStatsDataType::Boolean: return value == 0 ? "no" : "yes";
		case udtMatchStatsDataType::WolfClass: return GetArrayString(udtStringArray::WolfClassNames, (u32)value);
		case udtMatchStatsDataType::WolfRespawnsLeft: return value == -1 ? std::string("infinite") : FormatString("%d", std::max(value, 0));
		default: return FormatString("%d", value);
	}
}

struct FieldDescriptors
{
	FieldDescriptors(udtStringArray::Id namesId, udtByteArray::Id compModesId, udtByteArray::Id dataTypesId)
		: Names(GetStringArray(namesId)), CompModes(NULL), DataTypes(NULL), Count(0)
	{
		u32 compModeCount = 0;
		u32 dataTypeCount = 0;
		if(udtGetByteArray((u32)compModesId, &CompModes, &compModeCount) == (s32)udtErrorCode::None &&
		   udtGetByteArray((u32)dataTypesId, &DataTypes, &dataTypeCount) == (s32)udtErrorCode::None)
		{
			Count = std::min((u32)Names.size(), std::min(compModeCount, dataTypeCount));
		}
	}

	std::vector<std::string> Names;
	const u8* CompModes;
	const u8* DataTypes;
	u32 Count;
};

// Returns the number of integers read.
static u32 ReadFields(std::vector<StatsField>& fields, const FieldDescriptors& descriptors, const u8* flags, const s32* values, bool wolfenstein)
{
	u32 readCount = 0;
	for(u32 i = 0; i < descriptors.Count; ++i)
	{
		if((flags[i / 8] & (1 << (i % 8))) == 0)
		{
			continue;
		}

		const udtMatchStatsDataType::Id type = (udtMatchStatsDataType::Id)descriptors.DataTypes[i];
		StatsField field;
		field.IntegerValue = values[readCount++];
		field.Name = type == udtMatchStatsDataType::Team ?
			std::string("Team") :
			Capitalize(ReplaceAll(ReplaceAll(descriptors.Names[i], "bfg", "BFG"), "possession", "poss."));
		field.Value = FormatStatsValue(type, field.IntegerValue, wolfenstein);
		field.FieldIndex = (int)i;
		field.ComparisonMode = descriptors.CompModes[i];
		fields.push_back(field);
	}

	return readCount;
}

static bool CompareTeamsAscending(const StatsGroup& a, const StatsGroup& b)
{
	return a.TeamIndex < b.TeamIndex;
}

static bool CompareTeamsDescending(const StatsGroup& a, const StatsGroup& b)
{
	return a.TeamIndex > b.TeamIndex;
}

static void ExtractPlayerStats(MatchStats& stats, const udtParseDataStatsBuffers& buffers, const udtParseDataStats& data, const FieldDescriptors& descriptors, bool wolfenstein)
{
	const u8* flags = buffers.PlayerFlags + data.FirstPlayerFlagIndex;
	const s32* values = buffers.PlayerFields + data.FirstPlayerFieldIndex;
	const udtPlayerStats* player = buffers.PlayerStats + data.FirstPlayerStatsIndex;
	for(u32 i = 0; i < 64; ++i)
	{
		if((data.ValidPlayers & ((u64)1 << i)) == 0)
		{
			continue;
		}

		StatsGroup group;
		group.Name = GetString(buffers, player->CleanName, player->CleanNameLength);
		values += ReadFields(group.Fields, descriptors, flags, values, wolfenstein);
		const StatsField* const teamField = group.FindField(0);
		group.TeamIndex = teamField != NULL ? teamField->IntegerValue : -1;
		if(IsValidTeamIndex(group.TeamIndex, wolfenstein)) // Skips the spectators.
		{
			stats.Players.push_back(group);
		}
		++player;
		flags += UDT_PLAYER_STATS_MASK_BYTE_COUNT;
	}

	// The player with the most stats, who tends to be the demo taker, comes first in their team
	// and their team is the first one.
	size_t bestCount = 0;
	size_t bestIndex = 0;
	bool unique = false;
	for(size_t i = 0; i < stats.Players.size(); ++i)
	{
		const size_t count = stats.Players[i].Fields.size();
		if(count > bestCount)
		{
			bestCount = count;
			bestIndex = i;
			unique = true;
		}
		else if(count == bestCount)
		{
			unique = false;
		}
	}

	bool blueFirst = false;
	if(!stats.Players.empty())
	{
		blueFirst = stats.Players[bestIndex].TeamIndex == (int)udtTeam::Blue;
		if(unique && bestIndex != 0)
		{
			std::swap(stats.Players[0], stats.Players[bestIndex]);
		}
	}
	std::stable_sort(stats.Players.begin(), stats.Players.end(), blueFirst ? &CompareTeamsDescending : &CompareTeamsAscending);

	if(data.TeamMode == 0)
	{
		for(size_t i = 0; i < stats.Players.size(); ++i)
		{
			std::vector<StatsField>& fields = stats.Players[i].Fields;
			if(!fields.empty() && fields[0].FieldIndex == 0)
			{
				fields.erase(fields.begin());
			}
		}
	}
}

static void ExtractTeamStats(MatchStats& stats, const udtParseDataStatsBuffers& buffers, const udtParseDataStats& data, const FieldDescriptors& descriptors, bool wolfenstein)
{
	// Comparing requires both teams.
	if((data.ValidTeams & 3) != 3)
	{
		return;
	}

	const u8* flags = buffers.TeamFlags + data.FirstTeamFlagIndex;
	const s32* values = buffers.TeamFields + data.FirstTeamFieldIndex;
	for(int i = 0; i < 2; ++i)
	{
		StatsGroup group;
		group.Name = i == 0 ? "RED" : "BLUE";
		const u32 customName = i == 0 ? data.CustomRedName : data.CustomBlueName;
		const u32 customNameLength = i == 0 ? data.CustomRedNameLength : data.CustomBlueNameLength;
		if(customName != UDT_U32_MAX)
		{
			StatsField field;
			field.Name = "Custom name";
			field.Value = GetString(buffers, customName, customNameLength);
			field.IntegerValue = -1;
			field.FieldIndex = -1;
			field.ComparisonMode = (u32)udtStatsCompMode::NeitherWins;
			group.Fields.push_back(field);
		}
		values += ReadFields(group.Fields, descriptors, flags, values, wolfenstein);
		flags += UDT_TEAM_STATS_MASK_BYTE_COUNT;
		stats.Teams.push_back(group);
	}
}

static void AddLimit(std::vector<ConfigStringInfo>& list, const char* name, u32 value)
{
	if(value != 0)
	{
		AddInfo(list, name, FormatString("%u", value));
	}
}

static std::string FormatDate(u32 epoch)
{
	const time_t time = (time_t)epoch;
	struct tm date;
	memset(&date, 0, sizeof(date));
#if defined(_WIN32)
	if(gmtime_s(&date, &time) != 0)
#else
	if(gmtime_r(&time, &date) == NULL)
#endif
	{
		return "?";
	}

	return FormatString("%04d.%02d.%02d %02d:%02d:%02d UTC",
		date.tm_year + 1900, date.tm_mon + 1, date.tm_mday, date.tm_hour, date.tm_min, date.tm_sec);
}

static void ExtractStats(DemoData& demo, const AllBuffers& allBuffers, u32 demoIndex, u32 protocol, const FieldDescriptors& playerFields, const FieldDescriptors& teamFields)
{
	const bool wolfenstein = IsWolfensteinProtocol(protocol);
	const udtParseDataStatsBuffers& buffers = allBuffers.Stats;
	const udtParseDataBufferRange range = buffers.MatchStatsRanges[demoIndex];
	const u8* gameTypeFlags = NULL;
	u32 gameTypeFlagCount = 0;
	udtGetByteArray((u32)udtByteArray::GameTypeFlags, &gameTypeFlags, &gameTypeFlagCount);

	for(u32 i = range.FirstIndex; i < range.FirstIndex + range.Count; ++i)
	{
		const udtParseDataStats& data = buffers.MatchStats[i];
		demo.Matches.push_back(MatchStats());
		MatchStats& stats = demo.Matches.back();
		std::vector<ConfigStringInfo>& list = stats.Generic;

		const std::string name1 = GetString(buffers, data.FirstPlaceName, data.FirstPlaceNameLength);
		const std::string name2 = GetString(buffers, data.SecondPlaceName, data.SecondPlaceNameLength);
		AddInfo(list, data.Forfeited != 0 ? "Score before forfeit" : "Final score",
			name1 + FormatString(" %d : %d ", data.FirstPlaceScore, data.SecondPlaceScore) + name2);
		if(data.Forfeited != 0)
		{
			AddInfo(list, "Victor", data.SecondPlaceWon != 0 ? name2 : name1);
		}
		if(data.StartDateEpoch != 0)
		{
			AddInfo(list, "Start date", FormatDate(data.StartDateEpoch));
		}
		if(data.CustomRedName != UDT_U32_MAX)
		{
			AddInfo(list, "Red team name", GetString(buffers, data.CustomRedName, data.CustomRedNameLength));
		}
		if(data.CustomBlueName != UDT_U32_MAX)
		{
			AddInfo(list, "Blue team name", GetString(buffers, data.CustomBlueName, data.CustomBlueNameLength));
		}
		if(data.DefenderName != UDT_U32_MAX)
		{
			AddInfo(list, "Defending team's name", GetString(buffers, data.DefenderName, data.DefenderNameLength));
		}
		AddInfo(list, "Mod", GetArrayString(udtStringArray::ModNames, data.Mod));
		if(data.Mod != 0)
		{
			AddInfo(list, "Mod version", GetString(buffers, data.ModVersion, data.ModVersionLength));
		}
		AddInfo(list, "Game type", GetArrayString(udtStringArray::GameTypes, data.GameType));
		AddInfo(list, "Game play", GetArrayString(udtStringArray::GamePlayNames, data.GamePlay));
		AddInfo(list, "Map name", GetString(buffers, data.MapName, data.MapNameLength));
		AddLimit(list, "Time limit", data.TimeLimit);
		AddLimit(list, "Score limit", data.ScoreLimit);
		AddLimit(list, "Frag limit", data.FragLimit);
		AddLimit(list, "Capture limit", data.CaptureLimit);
		AddLimit(list, "Round limit", data.RoundLimit);
		AddInfo(list, "Match duration", FormatMinutesSeconds((int)(data.MatchDurationMs / 1000)));
		if(protocol >= (u32)udtProtocol::Dm73 && data.GameType == (u32)udtGameType::TDM)
		{
			AddInfo(list, "Mercy limit hit?", data.MercyLimited != 0 ? "yes" : "no");
		}
		AddInfo(list, "Forfeited?", data.Forfeited != 0 ? "yes" : "no");
		AddInfo(list, "Overtime count", FormatString("%u", data.OverTimeCount));
		if(data.OverTimeCount > 0)
		{
			AddInfo(list, "Overtime type", GetArrayString(udtStringArray::OverTimeTypes, data.OverTimeType));
		}
		AddInfo(list, "Time-out count", FormatString("%u", data.TimeOutCount));
		if(data.TimeOutCount > 0)
		{
			AddInfo(list, "Total time-out duration", FormatMinutesSeconds((int)(data.TotalTimeOutDurationMs / 1000)));
		}

		MatchTimeInfo match;
		match.GameStateIndex = (int)data.GameStateIndex;
		match.StartTimeMs = data.StartTimeMs;
		match.EndTimeMs = data.EndTimeMs;
		match.TimeLimit = (int)data.TimeLimit;
		match.HadOvertime = data.OverTimeCount > 0;
		match.RoundBased = data.GameType < gameTypeFlagCount && (gameTypeFlags[data.GameType] & (u8)udtGameTypeMask::RoundBased) != 0;
		for(u32 j = 0; j < data.TimeOutCount && data.FirstTimeOutRangeIndex + j < buffers.TimeOutRangeCount; ++j)
		{
			const s32* const times = buffers.TimeOutStartAndEndTimes + 2 * (data.FirstTimeOutRangeIndex + j);
			TimeRange timeOut;
			timeOut.StartTimeMs = times[0];
			timeOut.EndTimeMs = times[1];
			match.TimeOuts.push_back(timeOut);
			AddInfo(list, FormatString("Time-out #%u", j + 1), FormatTimeRange(times[0], times[1]));
		}
		demo.MatchTimes.push_back(match);

		AddInfo(list, "Game state index", FormatString("%u", data.GameStateIndex));
		if(data.CountDownStartTimeMs < data.StartTimeMs)
		{
			AddInfo(list, "Count-down start", FormatMinutesSecondsFromMs(data.CountDownStartTimeMs));
		}
		AddInfo(list, "Match time range", FormatTimeRange(data.StartTimeMs, data.EndTimeMs));
		if(data.IntermissionEndTimeMs > data.EndTimeMs)
		{
			AddInfo(list, "Post-match intermission end", FormatMinutesSecondsFromMs(data.IntermissionEndTimeMs));
		}

		ExtractTeamStats(stats, buffers, data, teamFields, wolfenstein);
		ExtractPlayerStats(stats, buffers, data, playerFields, wolfenstein);
	}
}

struct ParseRunner : public BatchRunner
{
	ParseRunner(const JobSettings& job, std::vector<Demo>& demos)
		: BatchRunner(job)
		, _demos(demos)
		, _playerFields(udtStringArray::PlayerStatsNames, udtByteArray::PlayerStatsCompModes, udtByteArray::PlayerStatsDataTypes)
		, _teamFields(udtStringArray::TeamStatsNames, udtByteArray::TeamStatsCompModes, udtByteArray::TeamStatsDataTypes)
	{
		for(u32 i = 0; i < (u32)udtParserPlugIn::Count; ++i)
		{
			_plugIns.push_back(i);
		}
		ParseArg.PlugIns = &_plugIns[0];
		ParseArg.PlugInCount = (u32)_plugIns.size();
	}

protected:
	virtual s32 ProcessBatch(const udtMultiParseArg& multiParseArg, size_t firstFileIndex)
	{
		udtParserContextGroup* group = NULL;
		const s32 errorCode = udtParseDemoFiles(&group, &ParseArg, &multiParseArg);
		if(errorCode == (s32)udtErrorCode::None || errorCode == (s32)udtErrorCode::OperationCanceled)
		{
			u32 contextCount = 0;
			udtGetContextCountFromGroup(group, &contextCount);
			for(u32 i = 0; i < contextCount; ++i)
			{
				udtParserContext* context = NULL;
				if(udtGetContextFromGroup(group, i, &context) == (s32)udtErrorCode::None)
				{
					ReadContext(context, multiParseArg, firstFileIndex);
				}
			}
		}
		if(group != NULL)
		{
			udtDestroyContextGroup(group);
		}

		return errorCode;
	}

private:
	void ReadContext(udtParserContext* context, const udtMultiParseArg& multiParseArg, size_t firstFileIndex)
	{
		AllBuffers buffers;
		u32 demoCount = 0;
		if(udtGetDemoCountFromContext(context, &demoCount) != (s32)udtErrorCode::None || demoCount == 0 || !buffers.Read(context))
		{
			return;
		}

		for(u32 i = 0; i < demoCount; ++i)
		{
			u32 fileIndex = 0;
			if(udtGetDemoInputIndex(context, i, &fileIndex) != (s32)udtErrorCode::None || fileIndex >= multiParseArg.FileCount)
			{
				continue;
			}

			const s32 errorCode = multiParseArg.OutputErrorCodes[fileIndex];
			if(errorCode == (s32)udtErrorCode::Unprocessed || errorCode == (s32)udtErrorCode::OperationCanceled)
			{
				continue;
			}

			Demo& demo = _demos[firstFileIndex + fileIndex];
			if(errorCode != (s32)udtErrorCode::None)
			{
				LogError(_job, "Failed to parse demo file " + GetFileName(demo.FilePath) + ": " + udtGetErrorCodeString(errorCode));
				continue;
			}

			demo.Analyzed = true;
			ExtractCommands(demo.Data, buffers, i);
			ExtractChat(demo.Data, buffers, i);
			ExtractDeaths(demo.Data, buffers, i);
			ExtractCaptures(demo.Data, buffers, i);
			ExtractGameStates(demo.Data, buffers, i);
			ExtractStats(demo.Data, buffers, i, demo.Protocol, _playerFields, _teamFields);
			ExtractScores(demo.Data, buffers, i);
		}
	}

	std::vector<Demo>& _demos;
	std::vector<u32> _plugIns;
	FieldDescriptors _playerFields;
	FieldDescriptors _teamFields;
};

bool ParseDemos(std::vector<Demo>& demos, const JobSettings& job, const std::vector<std::string>& filePaths)
{
	demos.assign(filePaths.size(), Demo());
	for(size_t i = 0; i < filePaths.size(); ++i)
	{
		demos[i].FilePath = filePaths[i];
		demos[i].FileName = GetFileNameWithoutExtension(filePaths[i]);
		demos[i].Protocol = udtGetProtocolByFilePath(filePaths[i].c_str());
	}

	ParseRunner runner(job, demos);

	return runner.Run(filePaths, MaxBatchSizeParsing);
}


//
// Patterns
//

static bool IsPatternActive(u32 patterns, udtPatternType::Id type)
{
	return (patterns & ((u32)1 << (u32)type)) != 0;
}

std::string ValidatePatterns(const Config& config, const SessionConfig& session, u32 patterns)
{
	if((patterns & (((u32)1 << (u32)udtPatternType::Count) - 1)) == 0)
	{
		return "You didn't check any pattern. Please check at least one to proceed.";
	}

	if(session.PlayerSelectionMode == PlayerSelection::Name && session.PlayerName.empty())
	{
		return "The selected player name is empty. Please specify a player name or select a different matching method to proceed.";
	}

	if(IsPatternActive(patterns, udtPatternType::Chat) && config.ChatRules.empty())
	{
		return "[chat] No chat matching rule defined. Please add at least one to proceed.";
	}

	if(IsPatternActive(patterns, udtPatternType::FragSequences))
	{
		if(session.AllowedMeansOfDeath == 0)
		{
			return "[frag sequence] You didn't check any Mean of Death. Please check at least one to proceed.";
		}
		if(config.FragCutMinFragCount < 2)
		{
			return "[frag sequence] 'Min. Frag Count' must be 2 or higher.";
		}
		if(config.FragCutTimeBetweenFrags < 1)
		{
			return "[frag sequence] 'Time Between Frags' must be strictly positive.";
		}
	}

	if(IsPatternActive(patterns, udtPatternType::MidAirFrags) &&
	   !config.MidAirCutAllowRocket && !config.MidAirCutAllowBFG && !config.MidAirCutAllowGrenade && !config.MidAirCutAllowPanzerfaust)
	{
		return "[mid-air frags] You didn't check any weapon. Please check at least one to proceed.";
	}

	if(IsPatternActive(patterns, udtPatternType::FlagCaptures) &&
	   !config.FlagCaptureAllowBaseToBase && !config.FlagCaptureAllowMissingToBase)
	{
		return "[flag captures] You disabled both base and non-base pick-ups. Please enable at least one of them to proceed.";
	}

	if(IsPatternActive(patterns, udtPatternType::FlickRailFrags) &&
	   config.FlickRailMinSpeed <= 0.0f && config.FlickRailMinAngleDelta <= 0.0f)
	{
		return "[flick rails] Both thresholds are negative or zero, which will match all railgun frags.";
	}

	return std::string();
}

static u32 ToUnsigned(int value)
{
	return (u32)std::max(value, 0);
}

// Owns everything that udtPatternSearchArg points to.
struct PatternArguments
{
	PatternArguments(const Config& config, const SessionConfig& session, u32 patterns)
	{
		if(IsPatternActive(patterns, udtPatternType::Chat))
		{
			for(size_t i = 0; i < config.ChatRules.size(); ++i)
			{
				const ChatRule& rule = config.ChatRules[i];
				const std::string op = ToLower(rule.Operator);
				udtChatPatternRule item;
				memset(&item, 0, sizeof(item));
				item.Pattern = rule.Value.c_str();
				item.ChatOperator = (u32)(op == "startswith" ? udtChatOperator::StartsWith : (op == "endswith" ? udtChatOperator::EndsWith : udtChatOperator::Contains));
				item.CaseSensitive = rule.CaseSensitive ? 1 : 0;
				item.IgnoreColorCodes = rule.IgnoreColors ? 1 : 0;
				item.SearchTeamChat = rule.SearchTeamMessages ? 1 : 0;
				_chatRules.push_back(item);
			}
			memset(&_chat, 0, sizeof(_chat));
			_chat.Rules = _chatRules.empty() ? NULL : &_chatRules[0];
			_chat.RuleCount = (u32)_chatRules.size();
			AddPattern(udtPatternType::Chat, &_chat);
		}

		if(IsPatternActive(patterns, udtPatternType::FragSequences))
		{
			memset(&_frags, 0, sizeof(_frags));
			_frags.MinFragCount = ToUnsigned(config.FragCutMinFragCount);
			_frags.TimeBetweenFragsSec = ToUnsigned(config.FragCutTimeBetweenFrags);
			_frags.AllowedMeansOfDeaths = session.AllowedMeansOfDeath;
			if(config.FragCutAllowSelfKills) _frags.Flags |= (u32)udtFragRunPatternArgMask::AllowSelfKills;
			if(config.FragCutAllowTeamKills) _frags.Flags |= (u32)udtFragRunPatternArgMask::AllowTeamKills;
			if(config.FragCutAllowAnyDeath) _frags.Flags |= (u32)udtFragRunPatternArgMask::AllowDeaths;
			AddPattern(udtPatternType::FragSequences, &_frags);
		}

		if(IsPatternActive(patterns, udtPatternType::MidAirFrags))
		{
			memset(&_midAirs, 0, sizeof(_midAirs));
			if(config.MidAirCutAllowRocket) _midAirs.AllowedWeapons |= GetWeaponBit(udtWeapon::RocketLauncher);
			if(config.MidAirCutAllowBFG) _midAirs.AllowedWeapons |= GetWeaponBit(udtWeapon::BFG);
			if(config.MidAirCutAllowGrenade) _midAirs.AllowedWeapons |= GetWeaponBit(udtWeapon::GrenadeLauncher);
			if(config.MidAirCutAllowPanzerfaust) _midAirs.AllowedWeapons |= GetWeaponBit(udtWeapon::Panzerfaust);
			_midAirs.MinDistance = ToUnsigned(config.MidAirCutMinDistance);
			_midAirs.MinAirTimeMs = ToUnsigned(config.MidAirCutMinAirTimeMs);
			AddPattern(udtPatternType::MidAirFrags, &_midAirs);
		}

		if(IsPatternActive(patterns, udtPatternType::MultiFragRails))
		{
			memset(&_multiRails, 0, sizeof(_multiRails));
			_multiRails.MinKillCount = ToUnsigned(config.MultiRailCutMinFragCount);
			AddPattern(udtPatternType::MultiFragRails, &_multiRails);
		}

		if(IsPatternActive(patterns, udtPatternType::FlagCaptures))
		{
			memset(&_captures, 0, sizeof(_captures));
			_captures.MinCarryTimeMs = ToUnsigned(config.FlagCaptureMinCarryTimeMs);
			_captures.MaxCarryTimeMs = ToUnsigned(config.FlagCaptureMaxCarryTimeMs);
			_captures.AllowBaseToBase = config.FlagCaptureAllowBaseToBase ? 1 : 0;
			_captures.AllowMissingToBase = config.FlagCaptureAllowMissingToBase ? 1 : 0;
			AddPattern(udtPatternType::FlagCaptures, &_captures);
		}

		if(IsPatternActive(patterns, udtPatternType::FlickRailFrags))
		{
			memset(&_flickRails, 0, sizeof(_flickRails));
			_flickRails.MinSpeed = config.FlickRailMinSpeed * DegreesToRadians;
			_flickRails.MinAngleDelta = config.FlickRailMinAngleDelta * DegreesToRadians;
			_flickRails.MinSpeedSnapshotCount = ToUnsigned(config.FlickRailMinSpeedSnaps);
			_flickRails.MinAngleDeltaSnapshotCount = ToUnsigned(config.FlickRailMinAngleDeltaSnaps);
			AddPattern(udtPatternType::FlickRailFrags, &_flickRails);
		}

		if(IsPatternActive(patterns, udtPatternType::Matches))
		{
			memset(&_matches, 0, sizeof(_matches));
			_matches.MatchStartOffsetMs = ToUnsigned(config.MatchCutStartTimeOffsetMs);
			_matches.MatchEndOffsetMs = ToUnsigned(config.MatchCutEndTimeOffsetMs);
			AddPattern(udtPatternType::Matches, &_matches);
		}

		memset(&SearchArg, 0, sizeof(SearchArg));
		SearchArg.Patterns = _patterns.empty() ? NULL : &_patterns[0];
		SearchArg.PatternCount = (u32)_patterns.size();
		SearchArg.StartOffsetSec = ToUnsigned(config.CutStartOffset);
		SearchArg.EndOffsetSec = ToUnsigned(config.CutEndOffset);
		SearchArg.Flags = config.MergeCutSectionsFromDifferentPatterns ? (u32)udtPatternSearchArgMask::MergeCutSections : 0;
		switch(session.PlayerSelectionMode)
		{
			case PlayerSelection::DemoTaker: SearchArg.PlayerIndex = (s32)udtPlayerIndex::DemoTaker; break;
			case PlayerSelection::Index: SearchArg.PlayerIndex = session.PlayerIndex; break;
			case PlayerSelection::FirstPerson: SearchArg.PlayerIndex = (s32)udtPlayerIndex::FirstPersonPlayer; break;
			default:
				SearchArg.PlayerIndex = UDT_S32_MIN;
				_playerName = ToLower(session.PlayerName);
				memset(&_nameRule, 0, sizeof(_nameRule));
				_nameRule.Value = _playerName.c_str();
				_nameRule.ComparisonMode = (u32)udtStringComparisonMode::Equals;
				_nameRule.Flags = (u32)udtStringMatchingRuleMask::IgnoreColorCodes;
				SearchArg.PlayerNameRules = &_nameRule;
				SearchArg.PlayerNameRuleCount = 1;
				break;
		}
	}

	udtPatternSearchArg SearchArg;

private:
	PatternArguments(const PatternArguments&);
	void operator=(const PatternArguments&);

	static u32 GetWeaponBit(udtWeapon::Id weapon)
	{
		return (u32)1 << (u32)weapon;
	}

	void AddPattern(udtPatternType::Id type, const void* info)
	{
		udtPatternInfo pattern;
		memset(&pattern, 0, sizeof(pattern));
		pattern.Type = (u32)type;
		pattern.TypeSpecificInfo = info;
		_patterns.push_back(pattern);
	}

	std::vector<udtPatternInfo> _patterns;
	std::vector<udtChatPatternRule> _chatRules;
	std::string _playerName;
	udtStringMatchingRule _nameRule;
	udtChatPatternArg _chat;
	udtFragRunPatternArg _frags;
	udtMidAirPatternArg _midAirs;
	udtMultiRailPatternArg _multiRails;
	udtFlagCapturePatternArg _captures;
	udtFlickRailPatternArg _flickRails;
	udtMatchPatternArg _matches;
};

struct CutRunner : public BatchRunner
{
	CutRunner(const JobSettings& job, const PatternArguments& patterns) : BatchRunner(job), _patterns(patterns)
	{
	}

protected:
	virtual s32 ProcessBatch(const udtMultiParseArg& multiParseArg, size_t)
	{
		return udtCutDemoFilesByPattern(&ParseArg, &multiParseArg, &_patterns.SearchArg);
	}

private:
	const PatternArguments& _patterns;
};

struct SearchRunner : public BatchRunner
{
	SearchRunner(const JobSettings& job, const PatternArguments& patterns, std::vector<PatternMatch>& matches)
		: BatchRunner(job), _patterns(patterns), _matches(matches)
	{
	}

protected:
	virtual s32 ProcessBatch(const udtMultiParseArg& multiParseArg, size_t firstFileIndex)
	{
		udtPatternSearchContext* context = NULL;
		const s32 errorCode = udtFindPatternsInDemoFiles(&context, &ParseArg, &multiParseArg, &_patterns.SearchArg);
		udtPatternSearchResults results;
		memset(&results, 0, sizeof(results));
		if(errorCode == (s32)udtErrorCode::None && udtGetSearchResults(context, &results) == (s32)udtErrorCode::None)
		{
			for(u32 i = 0; i < results.MatchCount; ++i)
			{
				const udtPatternMatch& match = results.Matches[i];
				PatternMatch result;
				result.DemoIndex = (u32)firstFileIndex + match.DemoInputIndex;
				result.GameStateIndex = (int)match.GameStateIndex;
				result.StartTimeMs = match.StartTimeMs;
				result.EndTimeMs = match.EndTimeMs;
				result.Patterns = match.Patterns;
				_matches.push_back(result);
			}
		}
		if(context != NULL)
		{
			udtDestroySearchContext(context);
		}

		return errorCode;
	}

private:
	const PatternArguments& _patterns;
	std::vector<PatternMatch>& _matches;
};

bool CutDemosByPattern(const JobSettings& job, const std::vector<std::string>& filePaths, const Config& config, const SessionConfig& session, u32 patterns)
{
	const PatternArguments arguments(config, session, patterns);
	CutRunner runner(job, arguments);

	return runner.Run(filePaths, MaxBatchSize);
}

bool FindPatterns(std::vector<PatternMatch>& matches, const JobSettings& job, const std::vector<std::string>& filePaths, const Config& config, const SessionConfig& session, u32 patterns)
{
	matches.clear();
	const PatternArguments arguments(config, session, patterns);
	SearchRunner runner(job, arguments, matches);

	return runner.Run(filePaths, MaxBatchSize);
}


//
// Other jobs
//

struct ConvertRunner : public BatchRunner
{
	ConvertRunner(const JobSettings& job, u32 outputProtocol) : BatchRunner(job)
	{
		memset(&_arg, 0, sizeof(_arg));
		_arg.OutputProtocol = outputProtocol;
	}

protected:
	virtual s32 ProcessBatch(const udtMultiParseArg& multiParseArg, size_t)
	{
		return udtConvertDemoFiles(&ParseArg, &multiParseArg, &_arg);
	}

private:
	udtProtocolConversionArg _arg;
};

struct TimeShiftRunner : public BatchRunner
{
	TimeShiftRunner(const JobSettings& job, int snapshotCount) : BatchRunner(job)
	{
		memset(&_arg, 0, sizeof(_arg));
		_arg.SnapshotCount = snapshotCount;
	}

protected:
	virtual s32 ProcessBatch(const udtMultiParseArg& multiParseArg, size_t)
	{
		return udtTimeShiftDemoFiles(&ParseArg, &multiParseArg, &_arg);
	}

private:
	udtTimeShiftArg _arg;
};

struct JSONRunner : public BatchRunner
{
	JSONRunner(const JobSettings& job, u32 plugInMask) : BatchRunner(job)
	{
		memset(&_arg, 0, sizeof(_arg));
		for(u32 i = 0; i < (u32)udtParserPlugIn::Count; ++i)
		{
			if((plugInMask & ((u32)1 << i)) != 0)
			{
				_plugIns.push_back(i);
			}
		}
		ParseArg.PlugIns = _plugIns.empty() ? NULL : &_plugIns[0];
		ParseArg.PlugInCount = (u32)_plugIns.size();
	}

protected:
	virtual s32 ProcessBatch(const udtMultiParseArg& multiParseArg, size_t)
	{
		return udtSaveDemoFilesAnalysisDataToJSON(&ParseArg, &multiParseArg, &_arg);
	}

private:
	udtJSONArg _arg;
	std::vector<u32> _plugIns;
};

bool ConvertDemos(const JobSettings& job, const std::vector<std::string>& filePaths, u32 outputProtocol)
{
	ConvertRunner runner(job, outputProtocol);

	return runner.Run(filePaths, MaxBatchSize);
}

bool TimeShiftDemos(const JobSettings& job, const std::vector<std::string>& filePaths, int snapshotCount)
{
	TimeShiftRunner runner(job, snapshotCount);

	return runner.Run(filePaths, MaxBatchSize);
}

bool ExportDemosToJSON(const JobSettings& job, const std::vector<std::string>& filePaths, u32 plugInMask)
{
	JSONRunner runner(job, plugInMask);

	return runner.Run(filePaths, 256);
}

// The jobs that work on a single output don't need batches.
static udtParseArg CreateParseArg(const JobSettings& job)
{
	udtParseArg arg;
	memset(&arg, 0, sizeof(arg));
	arg.MessageCb = job.MessageCb;
	arg.ProgressCb = job.ProgressCb;
	arg.ProgressContext = job.ProgressContext;
	arg.CancelOperation = job.CancelOperation;
	arg.MinProgressTimeMs = 100;
	arg.OutputFolderPath = job.OutputFolder.empty() ? NULL : job.OutputFolder.c_str();

	return arg;
}

static bool CheckResult(const JobSettings& job, const char* action, s32 errorCode)
{
	if(errorCode == (s32)udtErrorCode::None || errorCode == (s32)udtErrorCode::OperationCanceled)
	{
		return true;
	}
	LogError(job, std::string("Failed to ") + action + ": " + udtGetErrorCodeString(errorCode));

	return false;
}

bool MergeDemos(const JobSettings& job, const std::vector<std::string>& filePaths)
{
	std::vector<const char*> paths;
	for(size_t i = 0; i < filePaths.size(); ++i)
	{
		paths.push_back(filePaths[i].c_str());
	}
	const udtParseArg parseArg = CreateParseArg(job);

	return CheckResult(job, "merge the demos", paths.empty() ? (s32)udtErrorCode::InvalidArgument : udtMergeDemoFiles(&parseArg, &paths[0], (u32)paths.size()));
}

bool SplitDemo(const JobSettings& job, const std::string& filePath)
{
	udtParserContext* const context = udtCreateContext();
	if(context == NULL)
	{
		return false;
	}
	const udtParseArg parseArg = CreateParseArg(job);
	const s32 errorCode = udtSplitDemoFile(context, &parseArg, filePath.c_str());
	udtDestroyContext(context);

	return CheckResult(job, "split the demo", errorCode);
}

static bool CompareCuts(const CutRange& a, const CutRange& b)
{
	return a.GameStateIndex != b.GameStateIndex ? a.GameStateIndex < b.GameStateIndex : a.StartTimeMs < b.StartTimeMs;
}

bool CutDemoByTimes(const JobSettings& job, const std::string& filePath, const std::vector<CutRange>& cuts, u32 fileOffset, int gameStateIndex)
{
	if(cuts.empty())
	{
		return true;
	}

	udtParserContext* const context = udtCreateContext();
	if(context == NULL)
	{
		return false;
	}

	std::vector<CutRange> sortedCuts = cuts;
	std::stable_sort(sortedCuts.begin(), sortedCuts.end(), &CompareCuts);
	std::vector<udtCut> items(sortedCuts.size());
	memset(&items[0], 0, items.size() * sizeof(udtCut));
	for(size_t i = 0; i < items.size(); ++i)
	{
		items[i].GameStateIndex = sortedCuts[i].GameStateIndex;
		items[i].StartTimeMs = sortedCuts[i].StartTimeMs;
		items[i].EndTimeMs = sortedCuts[i].EndTimeMs;
	}
	udtCutByTimeArg cutArg;
	memset(&cutArg, 0, sizeof(cutArg));
	cutArg.Cuts = &items[0];
	cutArg.CutCount = (u32)items.size();

	udtParseArg parseArg = CreateParseArg(job);
	parseArg.FileOffset = fileOffset;
	parseArg.GameStateIndex = gameStateIndex;
	const s32 errorCode = udtCutDemoFileByTime(context, &parseArg, &cutArg, filePath.c_str());
	udtDestroyContext(context);

	return CheckResult(job, "cut the demo", errorCode);
}
