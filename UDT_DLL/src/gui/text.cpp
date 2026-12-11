#include "core.hpp"

#include <stdarg.h>
#include <stdio.h>


std::string FormatString(const char* format, ...)
{
	char buffer[1024];
	va_list args;
	va_start(args, format);
	const int length = vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);
	if(length < 0)
	{
		return std::string();
	}
	if((size_t)length < sizeof(buffer))
	{
		return std::string(buffer, (size_t)length);
	}

	std::vector<char> largeBuffer((size_t)length + 1);
	va_start(args, format);
	vsnprintf(&largeBuffer[0], largeBuffer.size(), format, args);
	va_end(args);

	return std::string(&largeBuffer[0], (size_t)length);
}

static bool IsDigit(char c)
{
	return c >= '0' && c <= '9';
}

static bool IsWhiteSpace(char c)
{
	return c == ' ' || (c >= '\t' && c <= '\r');
}

std::string ToLower(const std::string& text)
{
	std::string result = text;
	for(size_t i = 0; i < result.size(); ++i)
	{
		if(result[i] >= 'A' && result[i] <= 'Z')
		{
			result[i] = (char)(result[i] - 'A' + 'a');
		}
	}

	return result;
}

std::string Capitalize(const std::string& text)
{
	std::string result = text;
	if(!result.empty() && result[0] >= 'a' && result[0] <= 'z')
	{
		result[0] = (char)(result[0] - 'a' + 'A');
	}

	return result;
}

std::string Trim(const std::string& text)
{
	size_t start = 0;
	size_t end = text.size();
	while(start < end && IsWhiteSpace(text[start])) ++start;
	while(end > start && IsWhiteSpace(text[end - 1])) --end;

	return text.substr(start, end - start);
}

std::string ReplaceAll(const std::string& text, const std::string& from, const std::string& to)
{
	if(from.empty())
	{
		return text;
	}

	std::string result;
	size_t start = 0;
	for(;;)
	{
		const size_t match = text.find(from, start);
		if(match == std::string::npos)
		{
			break;
		}
		result.append(text, start, match - start);
		result += to;
		start = match + from.size();
	}
	result.append(text, start, std::string::npos);

	return result;
}

bool StartsWith(const std::string& text, const char* prefix)
{
	const std::string prefixString(prefix);

	return text.compare(0, prefixString.size(), prefixString) == 0;
}

// Reads 1 to 6 digits so that nothing can overflow, not even minutes converted to seconds.
static bool ReadNumber(int& number, const std::string& text, size_t& index)
{
	const size_t start = index;
	int result = 0;
	while(index < text.size() && IsDigit(text[index]))
	{
		if(index - start >= 6)
		{
			return false;
		}
		result = result * 10 + (text[index] - '0');
		++index;
	}
	number = result;

	return index > start;
}

static const int MaxTimeSec = 1000000; // 11 days, which fits once converted to milli-seconds

bool GetTimeSeconds(int& seconds, const std::string& text)
{
	if(ParseMinutesSeconds(seconds, text))
	{
		return true;
	}

	const std::string trimmed = Trim(text);
	size_t index = 0;
	int number = 0;
	if(!ReadNumber(number, trimmed, index) || index != trimmed.size())
	{
		return false;
	}
	seconds = number;

	return true;
}

bool ParseMinutesSeconds(int& seconds, const std::string& text)
{
	const std::string trimmed = Trim(text);
	size_t index = 0;
	int m = 0;
	int s = 0;
	if(!ReadNumber(m, trimmed, index) ||
	   index >= trimmed.size() || 
	   trimmed[index++] != ':' ||
	   !ReadNumber(s, trimmed, index) ||
	   index != trimmed.size())
	{
		return false;
	}

	const int total = m * 60 + s;
	if(total > MaxTimeSec)
	{
		return false;
	}
	seconds = total;

	return true;
}

std::string FormatMinutesSeconds(int totalSeconds)
{
	const bool negative = totalSeconds < 0;
	const s64 absolute = negative ? -(s64)totalSeconds : (s64)totalSeconds;

	return FormatString("%s%d:%02d", negative ? "-" : "", (int)(absolute / 60), (int)(absolute % 60));
}

std::string FormatMinutesSecondsFromMs(int totalMs)
{
	return totalMs == UDT_S32_MIN ? std::string("?") : FormatMinutesSeconds(totalMs / 1000);
}

std::string FormatBytes(u64 byteCount)
{
	static const char* const Units[] = { "KB", "MB", "GB", "TB" };

	if(byteCount < 1024)
	{
		return FormatString("%d byte%s", (int)byteCount, byteCount <= 1 ? "" : "s");
	}

	double number = (double)byteCount / 1024.0;
	int unitIndex = 0;
	while(number >= 1024.0 && unitIndex < 3)
	{
		number /= 1024.0;
		++unitIndex;
	}

	return FormatString("%.3f %s", number, Units[unitIndex]);
}

std::string FormatPerformanceTimeUs(u64 elapsedUs)
{
	if(elapsedUs == 0)
	{
		return "< 1ms";
	}

	if(elapsedUs < 1000)
	{
		return FormatString("%.1fms", (double)elapsedUs / 1000.0);
	}

	if(elapsedUs < 1000000)
	{
		return FormatString("%dms", (int)(elapsedUs / 1000));
	}

	const double seconds = (double)elapsedUs / 1000000.0;

	return FormatString(seconds < 10.0 ? "%.2fs" : (seconds < 100.0 ? "%.1fs" : "%.0fs"), seconds);
}

std::string FormatProgressTime(int totalSeconds)
{
	const int hours = totalSeconds / 3600;
	const int minutes = (totalSeconds / 60) % 60;
	const int seconds = totalSeconds % 60;
	std::string result;
	if(hours > 0)
	{
		result += FormatString("%dh ", hours);
	}
	if(minutes > 0)
	{
		result += FormatString("%dm ", minutes);
	}
	result += FormatString("%ds", seconds);

	return result;
}
