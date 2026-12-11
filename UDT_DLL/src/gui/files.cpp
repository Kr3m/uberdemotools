#include "core.hpp"

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#	if !defined(WIN32_LEAN_AND_MEAN)
#		define WIN32_LEAN_AND_MEAN
#	endif
#	if !defined(NOMINMAX)
#		define NOMINMAX
#	endif
#	include <windows.h>
#	include <shellapi.h>
#	include <shlobj.h>
#else
#	include <dirent.h>
#	include <errno.h>
#	include <fcntl.h>
#	include <limits.h>
#	include <pwd.h>
#	include <sys/stat.h>
#	include <sys/types.h>
#	include <sys/wait.h>
#	include <unistd.h>
#endif


static bool IsSeparator(char c)
{
#if defined(_WIN32)
	return c == '/' || c == '\\';
#else
	return c == '/';
#endif
}

static size_t FindLastSeparator(const std::string& path)
{
	for(size_t i = path.size(); i > 0; --i)
	{
		if(IsSeparator(path[i - 1]))
		{
			return i - 1;
		}
	}

	return std::string::npos;
}

std::string JoinPath(const std::string& a, const std::string& b)
{
	if(a.empty())
	{
		return b;
	}

	if(IsSeparator(a[a.size() - 1]))
	{
		return a + b;
	}

#if defined(_WIN32)
	return a + "\\" + b;
#else
	return a + "/" + b;
#endif
}

std::string GetDirectoryName(const std::string& path)
{
	const size_t separator = FindLastSeparator(path);
	if(separator == std::string::npos)
	{
		return std::string();
	}

	// Keep the separator of root folders: "/" and "C:\"
	if(separator == 0 || path[separator - 1] == ':')
	{
		return path.substr(0, separator + 1);
	}

	return path.substr(0, separator);
}

std::string GetFileName(const std::string& path)
{
	const size_t separator = FindLastSeparator(path);

	return separator == std::string::npos ? path : path.substr(separator + 1);
}

std::string GetExtension(const std::string& path)
{
	const std::string fileName = GetFileName(path);
	const size_t dot = fileName.rfind('.');

	return dot == std::string::npos ? std::string() : fileName.substr(dot);
}

std::string GetFileNameWithoutExtension(const std::string& path)
{
	const std::string fileName = GetFileName(path);
	const size_t dot = fileName.rfind('.');

	return dot == std::string::npos ? fileName : fileName.substr(0, dot);
}

static bool CompareEntries(const DirectoryEntry& a, const DirectoryEntry& b)
{
	if(a.IsDirectory != b.IsDirectory)
	{
		return a.IsDirectory;
	}

	const std::string nameA = ToLower(a.Name);
	const std::string nameB = ToLower(b.Name);

	return nameA != nameB ? nameA < nameB : a.Name < b.Name;
}

#if defined(_WIN32)

static std::wstring ToWide(const std::string& text)
{
	const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), (int)text.size(), NULL, 0);
	std::wstring result((size_t)length, L'\0');
	if(length > 0)
	{
		MultiByteToWideChar(CP_UTF8, 0, text.c_str(), (int)text.size(), &result[0], length);
	}

	return result;
}

static std::string FromWide(const wchar_t* text)
{
	const int length = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
	if(length <= 1)
	{
		return std::string();
	}
	std::string result((size_t)length, '\0');
	WideCharToMultiByte(CP_UTF8, 0, text, -1, &result[0], length, NULL, NULL);
	result.resize((size_t)length - 1);

	return result;
}

static FILE* OpenFile(const std::string& path, const char* mode)
{
	return _wfopen(ToWide(path).c_str(), ToWide(mode).c_str());
}

bool FileExists(const std::string& path)
{
	const DWORD attributes = GetFileAttributesW(ToWide(path).c_str());

	return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool DirectoryExists(const std::string& path)
{
	const DWORD attributes = GetFileAttributesW(ToWide(path).c_str());

	return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static bool CreateOneDirectory(const std::string& path)
{
	return CreateDirectoryW(ToWide(path).c_str(), NULL) != 0;
}

static bool ReplaceFile(const std::string& newPath, const std::string& path)
{
	return MoveFileExW(ToWide(newPath).c_str(), ToWide(path).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

bool ListDirectory(std::vector<DirectoryEntry>& entries, const std::string& path)
{
	entries.clear();
	WIN32_FIND_DATAW data;
	const HANDLE handle = FindFirstFileW(ToWide(JoinPath(path, "*")).c_str(), &data);
	if(handle == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	do
	{
		DirectoryEntry entry;
		entry.Name = FromWide(data.cFileName);
		if(entry.Name == "." || entry.Name == "..")
		{
			continue;
		}
		entry.IsDirectory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
		entry.ByteCount = ((u64)data.nFileSizeHigh << 32) | (u64)data.nFileSizeLow;
		entries.push_back(entry);
	}
	while(FindNextFileW(handle, &data));
	FindClose(handle);
	std::sort(entries.begin(), entries.end(), &CompareEntries);

	return true;
}

// Links to folders could lead to infinite recursion.
static bool IsDirectoryLink(const std::string& path)
{
	const DWORD attributes = GetFileAttributesW(ToWide(path).c_str());

	return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}

std::string GetAbsolutePath(const std::string& path)
{
	const std::wstring widePath = ToWide(path);
	const DWORD length = GetFullPathNameW(widePath.c_str(), 0, NULL, NULL);
	if(length == 0)
	{
		return path;
	}
	std::vector<wchar_t> buffer((size_t)length + 1);
	GetFullPathNameW(widePath.c_str(), (DWORD)buffer.size(), &buffer[0], NULL);

	return FromWide(&buffer[0]);
}

static std::string GetSpecialFolder(int folderId)
{
	wchar_t buffer[MAX_PATH + 1] = {};
	if(FAILED(SHGetFolderPathW(NULL, folderId, NULL, 0, buffer)))
	{
		return std::string();
	}

	return FromWide(buffer);
}

std::string GetHomeDirectory()
{
	return GetSpecialFolder(CSIDL_PROFILE);
}

std::string GetExecutableDirectory()
{
	std::vector<wchar_t> buffer(32768);
	const DWORD length = GetModuleFileNameW(NULL, &buffer[0], (DWORD)buffer.size() - 1);
	buffer[length] = L'\0';

	return GetDirectoryName(FromWide(&buffer[0]));
}

std::vector<std::string> GetRootDirectories()
{
	std::vector<std::string> roots;
	const DWORD drives = GetLogicalDrives();
	for(int i = 0; i < 26; ++i)
	{
		if(drives & (1u << i))
		{
			roots.push_back(FormatString("%c:\\", 'A' + i));
		}
	}

	return roots;
}

bool ArePathsEqual(const std::string& a, const std::string& b)
{
	const std::wstring wideA = ToWide(GetAbsolutePath(a));
	const std::wstring wideB = ToWide(GetAbsolutePath(b));

	return _wcsicmp(wideA.c_str(), wideB.c_str()) == 0;
}

std::string GetConfigFilePath()
{
	return JoinPath(GetExecutableDirectory(), "Config.xml");
}

static bool ShellOpen(const std::string& file, const std::string& arguments)
{
	const std::wstring wideFile = ToWide(file);
	const std::wstring wideArguments = ToWide(arguments);
	const HINSTANCE result = ShellExecuteW(NULL, L"open", wideFile.c_str(), arguments.empty() ? NULL : wideArguments.c_str(), NULL, SW_SHOWNORMAL);

	return (INT_PTR)result > 32;
}

bool OpenInDesktop(const std::string& urlOrPath)
{
	return ShellOpen(urlOrPath, "");
}

bool RevealInFileBrowser(const std::string& filePath)
{
	// Quotes are not allowed in file names.
	return ShellOpen("explorer.exe", "/select,\"" + ReplaceAll(GetAbsolutePath(filePath), "/", "\\") + "\"");
}

#else

static FILE* OpenFile(const std::string& path, const char* mode)
{
	return fopen(path.c_str(), mode);
}

static bool GetStat(struct stat& info, const std::string& path)
{
	return stat(path.c_str(), &info) == 0;
}

bool FileExists(const std::string& path)
{
	struct stat info;

	return GetStat(info, path) && S_ISREG(info.st_mode);
}

bool DirectoryExists(const std::string& path)
{
	struct stat info;

	return GetStat(info, path) && S_ISDIR(info.st_mode);
}

static bool CreateOneDirectory(const std::string& path)
{
	return mkdir(path.c_str(), 0777) == 0;
}

static bool ReplaceFile(const std::string& newPath, const std::string& path)
{
	return rename(newPath.c_str(), path.c_str()) == 0;
}

bool ListDirectory(std::vector<DirectoryEntry>& entries, const std::string& path)
{
	entries.clear();
	DIR* const directory = opendir(path.c_str());
	if(directory == NULL)
	{
		return false;
	}

	for(;;)
	{
		const struct dirent* const item = readdir(directory);
		if(item == NULL)
		{
			break;
		}

		DirectoryEntry entry;
		entry.Name = item->d_name;
		struct stat info;
		if(entry.Name == "." || entry.Name == ".." || !GetStat(info, JoinPath(path, entry.Name)))
		{
			continue;
		}
		if(!S_ISDIR(info.st_mode) && !S_ISREG(info.st_mode))
		{
			continue;
		}
		entry.IsDirectory = S_ISDIR(info.st_mode);
		entry.ByteCount = (u64)info.st_size;
		entries.push_back(entry);
	}
	closedir(directory);
	std::sort(entries.begin(), entries.end(), &CompareEntries);

	return true;
}

// Links to folders could lead to infinite recursion.
static bool IsDirectoryLink(const std::string& path)
{
	struct stat info;

	return lstat(path.c_str(), &info) == 0 && S_ISLNK(info.st_mode);
}

std::string GetAbsolutePath(const std::string& path)
{
	char buffer[PATH_MAX];
	if(realpath(path.c_str(), buffer) != NULL)
	{
		return buffer;
	}

	if(path.empty() || path[0] == '/' || getcwd(buffer, sizeof(buffer)) == NULL)
	{
		return path;
	}

	return JoinPath(buffer, path);
}

std::string GetHomeDirectory()
{
	const char* const home = getenv("HOME");
	if(home != NULL && home[0] == '/')
	{
		return home;
	}

	const struct passwd* const user = getpwuid(getuid());

	return user != NULL && user->pw_dir != NULL ? user->pw_dir : "/";
}

std::string GetExecutableDirectory()
{
	char buffer[PATH_MAX];
	const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
	if(length <= 0)
	{
		return ".";
	}
	buffer[length] = '\0';

	return GetDirectoryName(buffer);
}

std::vector<std::string> GetRootDirectories()
{
	return std::vector<std::string>(1, "/");
}

bool ArePathsEqual(const std::string& a, const std::string& b)
{
	return GetAbsolutePath(a) == GetAbsolutePath(b);
}

std::string GetConfigFilePath()
{
	// Portable installs, as on Windows: the file is used when there is one next to the program.
	const std::string portablePath = JoinPath(GetExecutableDirectory(), "Config.xml");
	if(FileExists(portablePath) && access(portablePath.c_str(), W_OK) == 0)
	{
		return portablePath;
	}

	const char* const configHome = getenv("XDG_CONFIG_HOME");
	const std::string root = configHome != NULL && configHome[0] == '/' ? std::string(configHome) : JoinPath(GetHomeDirectory(), ".config");

	return JoinPath(JoinPath(root, "udt"), "Config.xml");
}

// Starts a program without any shell involved so that file names never need escaping.
// The program gets re-parented to init and is never waited for unless waitForExit is true.
static bool StartProgram(const std::vector<std::string>& arguments, bool waitForExit)
{
	std::vector<char*> argv;
	for(size_t i = 0; i < arguments.size(); ++i)
	{
		argv.push_back(const_cast<char*>(arguments[i].c_str()));
	}
	argv.push_back(NULL);

	// The pipe gets closed by a successful exec and receives a byte when it fails.
	int pipeHandles[2];
	if(pipe(pipeHandles) != 0)
	{
		return false;
	}
	fcntl(pipeHandles[1], F_SETFD, FD_CLOEXEC);

	const pid_t child = fork();
	if(child < 0)
	{
		close(pipeHandles[0]);
		close(pipeHandles[1]);
		return false;
	}

	if(child == 0)
	{
		close(pipeHandles[0]);
		const int nullHandle = open("/dev/null", O_RDWR);
		if(nullHandle >= 0)
		{
			dup2(nullHandle, STDIN_FILENO);
			dup2(nullHandle, STDOUT_FILENO);
			dup2(nullHandle, STDERR_FILENO);
		}
		if(!waitForExit)
		{
			setsid();
			const pid_t grandChild = fork();
			if(grandChild != 0)
			{
				_exit(grandChild < 0 ? 1 : 0);
			}
		}
		execvp(argv[0], &argv[0]);
		const char failed = 1;
		const ssize_t written = write(pipeHandles[1], &failed, 1);
		_exit(written == 1 ? 127 : 126);
	}

	close(pipeHandles[1]);
	char failed = 0;
	ssize_t readCount;
	do
	{
		readCount = read(pipeHandles[0], &failed, 1);
	}
	while(readCount < 0 && errno == EINTR);
	close(pipeHandles[0]);

	int status = 0;
	pid_t waited;
	do
	{
		waited = waitpid(child, &status, 0);
	}
	while(waited < 0 && errno == EINTR);

	return readCount == 0 && waited == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

bool OpenInDesktop(const std::string& urlOrPath)
{
	std::vector<std::string> arguments;
	arguments.push_back("xdg-open");
	arguments.push_back(urlOrPath);

	return StartProgram(arguments, false);
}

static std::string CreateFileURI(const std::string& filePath)
{
	std::string uri = "file://";
	for(size_t i = 0; i < filePath.size(); ++i)
	{
		const unsigned char c = (unsigned char)filePath[i];
		if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c != 0 && strchr("/-_.~", c) != NULL))
		{
			uri += (char)c;
		}
		else
		{
			uri += FormatString("%%%02X", c);
		}
	}

	return uri;
}

bool RevealInFileBrowser(const std::string& filePath)
{
	const std::string absolutePath = GetAbsolutePath(filePath);

	// Most file managers implement this interface, which is the only one that can select the file.
	std::vector<std::string> arguments;
	arguments.push_back("dbus-send");
	arguments.push_back("--session");
	arguments.push_back("--print-reply");
	arguments.push_back("--reply-timeout=2000");
	arguments.push_back("--dest=org.freedesktop.FileManager1");
	arguments.push_back("/org/freedesktop/FileManager1");
	arguments.push_back("org.freedesktop.FileManager1.ShowItems");
	arguments.push_back("array:string:" + CreateFileURI(absolutePath));
	arguments.push_back("string:");
	if(StartProgram(arguments, true))
	{
		return true;
	}

	return OpenInDesktop(GetDirectoryName(absolutePath));
}

#endif

bool CreateDirectories(const std::string& path)
{
	if(path.empty())
	{
		return false;
	}

	if(DirectoryExists(path))
	{
		return true;
	}

	const std::string parent = GetDirectoryName(path);
	if(!parent.empty() && parent != path && !CreateDirectories(parent))
	{
		return false;
	}

	return CreateOneDirectory(path) || DirectoryExists(path);
}

bool ReadWholeFile(std::string& data, const std::string& path, size_t maxByteCount)
{
	FILE* const file = OpenFile(path, "rb");
	if(file == NULL)
	{
		return false;
	}

	std::string result;
	std::vector<char> buffer(1 << 16);
	bool success = true;
	for(;;)
	{
		const size_t byteCount = fread(&buffer[0], 1, buffer.size(), file);
		if(byteCount == 0)
		{
			success = ferror(file) == 0;
			break;
		}
		if(result.size() + byteCount > maxByteCount)
		{
			success = false;
			break;
		}
		result.append(&buffer[0], byteCount);
	}
	fclose(file);
	if(success)
	{
		data.swap(result);
	}

	return success;
}

bool WriteWholeFile(const std::string& path, const std::string& data)
{
	const std::string tempPath = path + ".tmp";
	FILE* const file = OpenFile(tempPath, "wb");
	if(file == NULL)
	{
		return false;
	}

	const bool written = fwrite(data.data(), 1, data.size(), file) == data.size();
	const bool closed = fclose(file) == 0;

	return written && closed && ReplaceFile(tempPath, path);
}

bool IsDemoFilePath(const std::string& path)
{
	return udtIsValidProtocol(udtGetProtocolByFilePath(path.c_str())) != 0;
}

static void FindDemosRecursive(std::vector<std::string>& filePaths, const std::string& folderPath, bool recursive, int depth)
{
	std::vector<DirectoryEntry> entries;
	if(depth > 64 || !ListDirectory(entries, folderPath))
	{
		return;
	}

	for(size_t i = 0; i < entries.size(); ++i)
	{
		const DirectoryEntry& entry = entries[i];
		const std::string path = JoinPath(folderPath, entry.Name);
		if(entry.IsDirectory)
		{
			if(recursive && !IsDirectoryLink(path))
			{
				FindDemosRecursive(filePaths, path, recursive, depth + 1);
			}
		}
		else if(entry.Name[0] != '.' && IsDemoFilePath(path))
		{
			filePaths.push_back(path);
		}
	}
}

void FindDemos(std::vector<std::string>& filePaths, const std::string& folderPath, bool recursive)
{
	FindDemosRecursive(filePaths, folderPath, recursive, 0);
}
