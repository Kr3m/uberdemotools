#include "core.hpp"

#if defined(_WIN32)
#	if !defined(WIN32_LEAN_AND_MEAN)
#		define WIN32_LEAN_AND_MEAN
#	endif
#	include <windows.h>
#endif


static const size_t MaxVdfByteCount = 16 << 20;
static const int MaxVdfDepth = 32;


const VdfNode* VdfNode::FindChild(const std::string& name) const
{
	const std::string lowerCaseName = ToLower(name);
	for(size_t i = 0; i < Children.size(); ++i)
	{
		if(ToLower(Children[i].Name) == lowerCaseName)
		{
			return &Children[i];
		}
	}

	return NULL;
}

std::string VdfNode::GetChildValue(const std::string& name) const
{
	const VdfNode* const child = FindChild(name);

	return child != NULL ? child->Value : std::string();
}

struct VdfToken
{
	enum Id
	{
		String,
		Open,
		Close,
		End,
		Invalid
	};
};

static VdfToken::Id ReadVdfToken(std::string& string, const std::string& text, size_t& index)
{
	for(;;)
	{
		index = text.find_first_not_of(" \t\r\n", index);
		if(index == std::string::npos)
		{
			index = text.size();
			return VdfToken::End;
		}
		if(text.compare(index, 2, "//") != 0)
		{
			break;
		}
		index = text.find('\n', index);
		if(index == std::string::npos)
		{
			index = text.size();
		}
	}

	const char c = text[index++];
	if(c == '{') return VdfToken::Open;
	if(c == '}') return VdfToken::Close;
	if(c != '"') return VdfToken::Invalid;

	string.clear();
	while(index < text.size())
	{
		const char s = text[index++];
		if(s == '"')
		{
			return VdfToken::String;
		}
		if(s == '\\' && index < text.size())
		{
			const char escaped = text[index++];
			string += escaped == 'n' ? '\n' : (escaped == 't' ? '\t' : escaped);
			continue;
		}
		string += s;
	}

	return VdfToken::Invalid;
}

static bool ParseVdfChildren(VdfNode& parent, const std::string& text, size_t& index, int depth)
{
	if(depth > MaxVdfDepth)
	{
		return false;
	}

	for(;;)
	{
		VdfNode node;
		const VdfToken::Id first = ReadVdfToken(node.Name, text, index);
		if(first == VdfToken::End || first == VdfToken::Close)
		{
			return (first == VdfToken::End) == (depth == 0);
		}
		if(first != VdfToken::String)
		{
			return false;
		}

		const VdfToken::Id second = ReadVdfToken(node.Value, text, index);
		if(second != VdfToken::String &&
		   (second != VdfToken::Open || !ParseVdfChildren(node, text, index, depth + 1)))
		{
			return false;
		}
		parent.Children.push_back(node);
	}
}

bool ParseVdf(VdfNode& root, const std::string& text)
{
	size_t index = 0;
	root = VdfNode();

	return ParseVdfChildren(root, text, index, 0);
}

static bool ReadVdfFile(VdfNode& root, const std::string& filePath)
{
	std::string text;

	return ReadWholeFile(text, filePath, MaxVdfByteCount) && ParseVdf(root, text);
}

static std::string FindSteamFolder()
{
#if defined(_WIN32)
	wchar_t path[MAX_PATH + 1] = {};
	DWORD byteCount = (DWORD)(sizeof(path) - sizeof(wchar_t));
	HKEY key;
	if(RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
	{
		return std::string();
	}
	const LONG result = RegQueryValueExW(key, L"SteamPath", NULL, NULL, (BYTE*)path, &byteCount);
	RegCloseKey(key);
	char utf8Path[4 * MAX_PATH + 1] = {};
	if(result != ERROR_SUCCESS || WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8Path, (int)sizeof(utf8Path) - 1, NULL, NULL) == 0)
	{
		return std::string();
	}
	const std::string folder = GetAbsolutePath(utf8Path);

	return DirectoryExists(folder) ? folder : std::string();
#else
	static const char* const Folders[] =
	{
		".steam/steam",
		".local/share/Steam",
		".steam/debian-installation",
		".var/app/com.valvesoftware.Steam/.local/share/Steam", // Flatpak
		"snap/steam/common/.local/share/Steam"
	};

	const std::string home = GetHomeDirectory();
	for(size_t i = 0; i < sizeof(Folders) / sizeof(Folders[0]); ++i)
	{
		const std::string folder = JoinPath(home, Folders[i]);
		if(DirectoryExists(JoinPath(folder, "config")) || DirectoryExists(JoinPath(folder, "steamapps")))
		{
			return GetAbsolutePath(folder);
		}
	}

	return std::string();
#endif
}

static void AddLibraryFolder(SteamInfo& info, const std::string& path)
{
	if(path.empty() || !DirectoryExists(path))
	{
		return;
	}

	for(size_t i = 0; i < info.LibraryFolders.size(); ++i)
	{
		if(ArePathsEqual(info.LibraryFolders[i], path))
		{
			return;
		}
	}
	info.LibraryFolders.push_back(GetAbsolutePath(path));
}

static void AddDemoFolder(SteamInfo& info, const char* game, const std::string& account, const std::string& path)
{
	if(!DirectoryExists(path))
	{
		return;
	}

	SteamDemoFolder folder;
	folder.Game = game;
	folder.Account = account;
	folder.Path = path;
	info.DemoFolders.push_back(folder);
}

static std::string FindGameFolder(SteamInfo& info, const char* name, const char* folderName)
{
	for(size_t i = 0; i < info.LibraryFolders.size(); ++i)
	{
		const std::string path = JoinPath(JoinPath(JoinPath(info.LibraryFolders[i], "steamapps"), "common"), folderName);
		if(DirectoryExists(path))
		{
			SteamGameFolder folder;
			folder.Game = name;
			folder.Path = path;
			info.GameFolders.push_back(folder);

			return path;
		}
	}

	return std::string();
}

static std::string GetDemosFolder(const std::string& folder)
{
	return JoinPath(JoinPath(folder, "baseq3"), "demos");
}

bool ReadSteamInfo(SteamInfo& info)
{
	info = SteamInfo();

	const std::string root = FindSteamFolder();
	if(root.empty())
	{
		return false;
	}
	AddLibraryFolder(info, root);

	VdfNode vdf;
	if(ReadVdfFile(vdf, JoinPath(JoinPath(root, "steamapps"), "libraryfolders.vdf")) ||
	   ReadVdfFile(vdf, JoinPath(JoinPath(root, "config"), "libraryfolders.vdf")))
	{
		const VdfNode* const folders = vdf.FindChild("libraryfolders");
		for(size_t i = 0; folders != NULL && i < folders->Children.size(); ++i)
		{
			AddLibraryFolder(info, folders->Children[i].GetChildValue("path"));
		}
	}

	if(ReadVdfFile(vdf, JoinPath(JoinPath(root, "config"), "loginusers.vdf")))
	{
		const VdfNode* const users = vdf.FindChild("users");
		for(size_t i = 0; users != NULL && i < users->Children.size(); ++i)
		{
			const VdfNode& node = users->Children[i];
			if(node.Name.empty() || node.Name.find_first_not_of("0123456789") != std::string::npos)
			{
				continue; // it's used as a folder name below
			}

			SteamUser user;
			user.SteamId = node.Name;
			user.AccountName = node.GetChildValue("AccountName");
			user.CurrentName = node.GetChildValue("PersonaName");
			info.Users.push_back(user);
		}
	}

	const std::string quakeLive = FindGameFolder(info, "Quake Live", "Quake Live");
	for(size_t i = 0; !quakeLive.empty() && i < info.Users.size(); ++i)
	{
		AddDemoFolder(info, "QL", info.Users[i].AccountName, GetDemosFolder(JoinPath(quakeLive, info.Users[i].SteamId)));
	}

	const std::string quake3 = FindGameFolder(info, "Quake 3", "Quake 3 Arena");
	if(!quake3.empty())
	{
		AddDemoFolder(info, "Q3", "", GetDemosFolder(quake3));
	}
#if !defined(_WIN32)
	// Where the native Quake 3 engines write to no matter where the game is installed.
	AddDemoFolder(info, "Q3", "", GetDemosFolder(JoinPath(GetHomeDirectory(), ".q3a")));
#endif

	return true;
}
