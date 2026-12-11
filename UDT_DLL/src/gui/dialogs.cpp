#include "app.hpp"

#include <algorithm>


//
// File dialog
//

// There's a single implementation for all platforms:
// the native dialogs would need a tool kit or a desktop portal on Linux.
struct FileDialog : public Dialog
{
	FileDialog(FileDialogMode::Id mode, const char* title, const std::string& folderPath, const std::vector<FileFilter>& filters, const FileDialogCallback& callback)
		: _title(title)
		, _filters(filters)
		, _callback(callback)
		, _mode(mode)
		, _filterIndex(0)
		, _showHidden(false)
		, _creatingFolder(false)
	{
		if(_filters.empty())
		{
			FileFilter filter;
			filter.Name = "All files";
			_filters.push_back(filter);
		}
		OpenFolder(DirectoryExists(folderPath) ? folderPath : GetRootDirectories()[0]);
	}

	virtual const char* GetTitle() { return _title.c_str(); }
	virtual ImVec2 GetSize() { return ImVec2(640.0f, 420.0f); }

	virtual bool Draw(App&)
	{
		DrawNavigation();

		const float footerHeight = ImGui::GetFrameHeightWithSpacing() * 2.0f + ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
		bool accept = DrawEntries(ImVec2(0.0f, -footerHeight));

		if(!_error.empty())
		{
			ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", _error.c_str());
		}
		else
		{
			DrawSelectionSummary();
		}

		const float comboWidth = ImGui::GetFontSize() * 18.0f;
		if(_mode == FileDialogMode::SaveFile)
		{
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - comboWidth - ImGui::GetStyle().ItemSpacing.x);
			if(ImGui::InputTextWithHint("##name", "File name", &_fileName))
			{
				_overwritePath.clear();
				_error.clear();
			}
			ImGui::SameLine();
		}
		if(_mode != FileDialogMode::OpenFolder)
		{
			ImGui::SetNextItemWidth(comboWidth);
			if(ImGui::BeginCombo("##filter", _filters[_filterIndex].Name.c_str()))
			{
				for(size_t i = 0; i < _filters.size(); ++i)
				{
					if(ImGui::Selectable(_filters[i].Name.c_str(), i == _filterIndex))
					{
						_filterIndex = i;
						UpdateVisibleEntries();
					}
				}
				ImGui::EndCombo();
			}
			ImGui::SameLine();
		}
		if(ImGui::Checkbox("Show hidden files", &_showHidden))
		{
			UpdateVisibleEntries();
		}

		const ImVec2 buttonSize(ImGui::GetFontSize() * 8.0f, 0.0f);
		const char* const label = _mode == FileDialogMode::OpenFolder ? "Select Folder" : (_mode == FileDialogMode::SaveFile ? "Save" : "Open");
		const bool textActive = ImGui::GetIO().WantTextInput;
		accept = ImGui::Button(label, buttonSize) || accept;
		ImGui::SameLine();
		if(ImGui::Button("Cancel", buttonSize) || (!textActive && ImGui::IsKeyPressed(ImGuiKey_Escape, false)))
		{
			return false;
		}

		return !accept || !Accept();
	}

private:
	void OpenFolder(const std::string& folderPath)
	{
		std::vector<DirectoryEntry> entries;
		const std::string path = GetAbsolutePath(folderPath);
		if(!ListDirectory(entries, path))
		{
			_error = "Can't open " + path;
			return;
		}
		_folderPath = path;
		_editedPath = path;
		_entries.swap(entries);
		_error.clear();
		_overwritePath.clear();
		UpdateVisibleEntries();
	}

	void UpdateVisibleEntries()
	{
		_visibleEntries.clear();
		_selection.Clear();
		const std::vector<std::string>& extensions = _filters[_filterIndex].Extensions;
		for(size_t i = 0; i < _entries.size(); ++i)
		{
			const DirectoryEntry& entry = _entries[i];
			if(!_showHidden && entry.Name[0] == '.')
			{
				continue;
			}
			if(!entry.IsDirectory &&
			   (_mode == FileDialogMode::OpenFolder ||
			    (!extensions.empty() && std::find(extensions.begin(), extensions.end(), ToLower(GetExtension(entry.Name))) == extensions.end())))
			{
				continue;
			}
			_visibleEntries.push_back(i);
		}
	}

	void DrawNavigation()
	{
		// Opening a folder replaces the strings being displayed so it's done last.
		std::string newFolder;
		if(ImGui::Button("Up"))
		{
			newFolder = GetDirectoryName(_folderPath);
		}
		ImGui::SameLine();
		if(ImGui::Button("Home"))
		{
			newFolder = GetHomeDirectory();
		}
		const std::vector<std::string> roots = GetRootDirectories();
		for(size_t i = 0; i < roots.size(); ++i)
		{
			ImGui::SameLine();
			if(ImGui::Button(roots[i].c_str()))
			{
				newFolder = roots[i];
			}
		}
		ImGui::SameLine();
		if(ImGui::Button("New Folder"))
		{
			_creatingFolder = !_creatingFolder;
			_newFolderName.clear();
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(-FLT_MIN);
		if(ImGui::InputText("##path", &_editedPath, ImGuiInputTextFlags_EnterReturnsTrue))
		{
			newFolder = _editedPath;
		}

		if(_creatingFolder)
		{
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 18.0f);
			const bool entered = ImGui::InputTextWithHint("##newfolder", "Name of the new folder", &_newFolderName, ImGuiInputTextFlags_EnterReturnsTrue);
			ImGui::SameLine();
			if((ImGui::Button("Create") || entered) && !Trim(_newFolderName).empty())
			{
				const std::string path = JoinPath(_folderPath, Trim(_newFolderName));
				if(CreateDirectories(path))
				{
					newFolder = path;
					_creatingFolder = false;
				}
				else
				{
					_error = "Can't create " + path;
				}
			}
		}

		if(!newFolder.empty())
		{
			OpenFolder(newFolder);
		}
	}

	// Returns true when a file was double-clicked.
	bool DrawEntries(const ImVec2& size)
	{
		const ImGuiTableFlags flags = ImGuiTableFlags_BordersOuter | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY;
		if(!ImGui::BeginTable("Entries", 2, flags, size))
		{
			return false;
		}
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 7.0f);
		ImGui::TableHeadersRow();

		bool accept = false;
		std::string newFolder;
		_selection.AdapterIndexToStorageId = [](ImGuiSelectionBasicStorage*, int index) { return (ImGuiID)(index + 1); };
		const bool multiple = _mode == FileDialogMode::OpenFiles;
		const ImGuiMultiSelectFlags selectFlags = multiple ? ImGuiMultiSelectFlags_BoxSelect1d : ImGuiMultiSelectFlags_SingleSelect;
		ImGuiMultiSelectIO* selectIO = ImGui::BeginMultiSelect(selectFlags, _selection.Size, (int)_visibleEntries.size());
		_selection.ApplyRequests(selectIO);
		ImGuiListClipper clipper;
		clipper.Begin((int)_visibleEntries.size());
		if(selectIO->RangeSrcItem != -1)
		{
			clipper.IncludeItemByIndex((int)selectIO->RangeSrcItem);
		}
		while(clipper.Step())
		{
			for(int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
			{
				const DirectoryEntry& entry = _entries[_visibleEntries[i]];
				ImGui::PushID(i);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::SetNextItemSelectionUserData(i);
				const std::string label = (entry.IsDirectory ? "[" + entry.Name + "]" : entry.Name) + "###entry";
				ImGui::Selectable(label.c_str(), _selection.Contains((ImGuiID)(i + 1)), ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick);
				if(ImGui::IsItemClicked() && !entry.IsDirectory && _mode == FileDialogMode::SaveFile)
				{
					_fileName = entry.Name;
					_overwritePath.clear();
				}
				if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
				{
					if(entry.IsDirectory)
					{
						newFolder = JoinPath(_folderPath, entry.Name);
					}
					else
					{
						accept = true;
					}
				}
				ImGui::TableNextColumn();
				if(!entry.IsDirectory)
				{
					ImGui::TextUnformatted(FormatBytes(entry.ByteCount).c_str());
				}
				ImGui::PopID();
			}
		}
		selectIO = ImGui::EndMultiSelect();
		_selection.ApplyRequests(selectIO);
		ImGui::EndTable();

		if(!newFolder.empty())
		{
			OpenFolder(newFolder);
		}

		return accept;
	}

	std::vector<const DirectoryEntry*> GetSelectedEntries() const
	{
		std::vector<const DirectoryEntry*> entries;
		for(size_t i = 0; i < _visibleEntries.size(); ++i)
		{
			if(_selection.Contains((ImGuiID)(i + 1)))
			{
				entries.push_back(&_entries[_visibleEntries[i]]);
			}
		}

		return entries;
	}

	void DrawSelectionSummary()
	{
		if(_mode == FileDialogMode::OpenFolder)
		{
			const std::vector<const DirectoryEntry*> entries = GetSelectedEntries();
			ImGui::TextDisabled("%s", (entries.empty() ? _folderPath : JoinPath(_folderPath, entries[0]->Name)).c_str());
		}
		else if(_mode == FileDialogMode::OpenFiles)
		{
			ImGui::TextDisabled("%d selected", _selection.Size);
		}
		else
		{
			ImGui::TextDisabled("%s", JoinPath(_folderPath, _fileName).c_str());
		}
	}

	// Returns true when the dialog is done.
	bool Accept()
	{
		std::vector<std::string> paths;
		const std::vector<const DirectoryEntry*> entries = GetSelectedEntries();
		if(_mode == FileDialogMode::OpenFolder)
		{
			paths.push_back(entries.empty() ? _folderPath : JoinPath(_folderPath, entries[0]->Name));
		}
		else if(_mode == FileDialogMode::OpenFiles)
		{
			// A lone folder gets opened, otherwise the folders are ignored.
			if(entries.size() == 1 && entries[0]->IsDirectory)
			{
				OpenFolder(JoinPath(_folderPath, entries[0]->Name));
				return false;
			}
			for(size_t i = 0; i < entries.size(); ++i)
			{
				if(!entries[i]->IsDirectory)
				{
					paths.push_back(JoinPath(_folderPath, entries[i]->Name));
				}
			}
			if(paths.empty())
			{
				_error = "No file was selected";
				return false;
			}
		}
		else
		{
			std::string name = Trim(_fileName);
			if(name.empty() || name.find_first_of("/\\") != std::string::npos)
			{
				_error = "Invalid file name";
				return false;
			}
			if(GetExtension(name).empty() && !_filters[_filterIndex].Extensions.empty())
			{
				name += _filters[_filterIndex].Extensions[0];
			}
			const std::string path = JoinPath(_folderPath, name);
			if(DirectoryExists(path))
			{
				_error = "There is a folder with that name";
				return false;
			}
			if(FileExists(path) && path != _overwritePath)
			{
				_overwritePath = path;
				_error = "The file already exists. Press Save again to replace it.";
				return false;
			}
			paths.push_back(path);
		}
		_callback(paths);

		return true;
	}

	std::string _title;
	std::vector<FileFilter> _filters;
	FileDialogCallback _callback;
	FileDialogMode::Id _mode;
	size_t _filterIndex;
	std::string _folderPath;
	std::string _editedPath;
	std::string _fileName;
	std::string _newFolderName;
	std::string _overwritePath;
	std::string _error;
	std::vector<DirectoryEntry> _entries;
	std::vector<size_t> _visibleEntries; // Indices into _entries.
	ImGuiSelectionBasicStorage _selection; // The IDs are indices into _visibleEntries + 1.
	bool _showHidden;
	bool _creatingFolder;
};

Dialog* CreateFileDialog(FileDialogMode::Id mode, const char* title, const std::string& folderPath, const std::vector<FileFilter>& filters, const FileDialogCallback& callback)
{
	return new FileDialog(mode, title, folderPath, filters, callback);
}


//
// Small dialogs
//

struct FolderScanDialog : public Dialog
{
	explicit FolderScanDialog(const std::function<void(bool recursive)>& callback) : _callback(callback)
	{
	}

	virtual const char* GetTitle() { return "Scan for Demos Recursively?"; }

	virtual bool Draw(App&)
	{
		ImGui::TextUnformatted("You opened one or more folders.\nDo you want to add all demos in subdirectories too?");
		ImGui::Spacing();
		const ImVec2 size(ImGui::GetFontSize() * 6.0f, 0.0f);
		const bool yes = ImGui::Button("Yes", size);
		ImGui::SameLine();
		const bool no = ImGui::Button("No", size);
		ImGui::SameLine();
		const bool cancel = ImGui::Button("Cancel", size) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		if(yes || no)
		{
			_callback(yes);
		}

		return !yes && !no && !cancel;
	}

private:
	std::function<void(bool)> _callback;
};

struct MergeDialog : public Dialog
{
	MergeDialog(const std::vector<std::string>& filePaths, const std::function<void(int primaryIndex)>& callback)
		: _callback(callback), _index(0)
	{
		for(size_t i = 0; i < filePaths.size(); ++i)
		{
			_names.push_back(GetFileName(filePaths[i]));
		}
	}

	virtual const char* GetTitle() { return "Primary Demo Selection"; }
	virtual ImVec2 GetSize() { return ImVec2(480.0f, 260.0f); }

	virtual bool Draw(App&)
	{
		ImGui::TextWrapped("Select the demo whose first-person/free-float camera view we use for the output demo.");
		ImGui::Spacing();
		ImGui::BeginChild("Names", ImVec2(0.0f, -ImGui::GetFrameHeightWithSpacing() * 1.5f), ImGuiChildFlags_Borders);
		for(size_t i = 0; i < _names.size(); ++i)
		{
			ImGui::PushID((int)i);
			if(ImGui::RadioButton(_names[i].c_str(), _index == (int)i))
			{
				_index = (int)i;
			}
			ImGui::PopID();
		}
		ImGui::EndChild();

		bool ok = false;
		const bool done = DrawOkCancel(ok);
		if(ok)
		{
			_callback(_index);
		}

		return !done;
	}

private:
	std::function<void(int)> _callback;
	std::vector<std::string> _names;
	int _index;
};

struct CutOffsetsDialog : public Dialog
{
	CutOffsetsDialog(int startOffsetSec, int endOffsetSec, const std::function<void(int, int)>& callback)
		: _callback(callback)
		, _startOffset(FormatString("%d", startOffsetSec))
		, _endOffset(FormatString("%d", endOffsetSec))
	{
	}

	virtual const char* GetTitle() { return "Cut Offsets"; }

	virtual bool Draw(App&)
	{
		if(BeginForm("Form", 80.0f))
		{
			FormRow("Start Time");
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
			ImGui::InputText("##start", &_startOffset);
			SetItemToolTip("seconds OR minutes:seconds");
			FormRow("End Time");
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
			ImGui::InputText("##end", &_endOffset);
			SetItemToolTip("seconds OR minutes:seconds");
			EndForm();
		}

		int startOffset = 0;
		int endOffset = 0;
		const bool valid = GetTimeSeconds(startOffset, _startOffset) && GetTimeSeconds(endOffset, _endOffset);
		bool ok = false;
		const bool done = DrawOkCancel(ok, valid);
		if(ok)
		{
			_callback(startOffset, endOffset);
		}

		return !done;
	}

private:
	std::function<void(int, int)> _callback;
	std::string _startOffset;
	std::string _endOffset;
};

struct ChatRuleDialog : public Dialog
{
	ChatRuleDialog(const ChatRule& rule, const std::function<void(const ChatRule& rule)>& callback) : _callback(callback), _rule(rule)
	{
	}

	virtual const char* GetTitle() { return "Chat Rule Editor"; }

	virtual bool Draw(App&)
	{
		static const char* const Operators[][2] =
		{
			{ "Contains", "Contains" },
			{ "Starts With", "StartsWith" },
			{ "Ends With", "EndsWith" }
		};

		const float width = ImGui::GetFontSize() * 24.0f;
		if(BeginForm("Form", 110.0f))
		{
			FormRow("Operator");
			const char* preview = Operators[0][0];
			for(int i = 0; i < 3; ++i)
			{
				preview = _rule.Operator == Operators[i][1] ? Operators[i][0] : preview;
			}
			ImGui::SetNextItemWidth(width);
			if(ImGui::BeginCombo("##operator", preview))
			{
				for(int i = 0; i < 3; ++i)
				{
					if(ImGui::Selectable(Operators[i][0], _rule.Operator == Operators[i][1]))
					{
						_rule.Operator = Operators[i][1];
					}
				}
				ImGui::EndCombo();
			}
			FormRow("Pattern");
			ImGui::SetNextItemWidth(width);
			if(ImGui::IsWindowAppearing())
			{
				ImGui::SetKeyboardFocusHere();
			}
			ImGui::InputText("##pattern", &_rule.Value);
			FormRow("Case Sensitive?");
			ImGui::Checkbox("The operator must respect case sensitivity", &_rule.CaseSensitive);
			FormRow("Ignore Colors?");
			ImGui::Checkbox("Ignore the Quake 3 color codes (e.g. ^1 for red)", &_rule.IgnoreColors);
			FormRow("Team Chat?");
			ImGui::Checkbox("Search team chat too?", &_rule.SearchTeamMessages);
			EndForm();
		}

		bool ok = false;
		const bool done = DrawOkCancel(ok, !_rule.Value.empty());
		if(ok)
		{
			_callback(_rule);
		}

		return !done;
	}

private:
	std::function<void(const ChatRule&)> _callback;
	ChatRule _rule;
};

struct AboutDialog : public Dialog
{
	virtual const char* GetTitle() { return "About UberDemoTools"; }

	virtual bool Draw(App&)
	{
		static const char* const Links[][2] =
		{
			{ "Project page", "https://github.com/mightycow/uberdemotools" },
			{ "Dear ImGui by Omar Cornut and contributors", "https://github.com/ocornut/imgui" },
			{ "GLFW", "https://www.glfw.org/" },
			{ "DejaVu fonts", "https://dejavu-fonts.github.io/" }
		};

		ImGui::TextUnformatted("UDT GUI version " UDT_GUI_VERSION);
		ImGui::TextUnformatted(FormatString("UDT library version %s", udtGetVersionString()).c_str());
		ImGui::Spacing();
		for(size_t i = 0; i < sizeof(Links) / sizeof(Links[0]); ++i)
		{
			if(ImGui::TextLink(Links[i][0]))
			{
				OpenInDesktop(Links[i][1]);
			}
			SetItemToolTip(Links[i][1]);
		}
		ImGui::Spacing();
		const bool done = ImGui::Button("Close", ImVec2(ImGui::GetFontSize() * 6.0f, 0.0f));

		return !done && !ImGui::IsKeyPressed(ImGuiKey_Escape, false);
	}
};


//
// Steam
//

struct SteamDialog : public Dialog
{
	SteamDialog()
	{
		_found = ReadSteamInfo(_info);
	}

	virtual const char* GetTitle() { return "Steam Info"; }
	virtual ImVec2 GetSize() { return ImVec2(720.0f, 440.0f); }

	virtual bool Draw(App& app)
	{
		ImGui::BeginChild("Content", ImVec2(0.0f, -ImGui::GetFrameHeightWithSpacing() * 1.25f));
		if(!_found)
		{
			ImGui::TextUnformatted("Couldn't find a Steam installation.");
		}
		else
		{
			DrawUsers();
			DrawFolders(app);
		}
		ImGui::EndChild();
		const bool done = ImGui::Button("Close", ImVec2(ImGui::GetFontSize() * 6.0f, 0.0f));

		return !done && !ImGui::IsKeyPressed(ImGuiKey_Escape, false);
	}

private:
	static void DrawCell(const std::string& text)
	{
		ImGui::TableNextColumn();
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(text.c_str());
	}

	static void DrawPathButtons(const std::string& path)
	{
		ImGui::TableNextColumn();
		if(ImGui::SmallButton("Open") && !OpenInDesktop(path))
		{
			App::LogError("Failed to open " + path);
		}
		ImGui::SameLine();
		if(ImGui::SmallButton("Copy"))
		{
			ImGui::SetClipboardText(path.c_str());
		}
	}

	void DrawUsers()
	{
		BeginGroupBox("User Accounts");
		if(_info.Users.empty())
		{
			ImGui::TextDisabled("none found");
		}
		else if(ImGui::BeginTable("Users", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingStretchProp))
		{
			ImGui::TableSetupColumn("Account Name");
			ImGui::TableSetupColumn("Current Name");
			ImGui::TableSetupColumn("Steam ID");
			ImGui::TableSetupColumn("");
			ImGui::TableHeadersRow();
			for(size_t i = 0; i < _info.Users.size(); ++i)
			{
				ImGui::PushID((int)i);
				DrawCell(_info.Users[i].AccountName);
				DrawCell(_info.Users[i].CurrentName);
				DrawCell(_info.Users[i].SteamId);
				ImGui::TableNextColumn();
				if(ImGui::SmallButton("Copy ID"))
				{
					ImGui::SetClipboardText(_info.Users[i].SteamId.c_str());
				}
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		EndGroupBox();
	}

	void DrawFolders(App&)
	{
		BeginGroupBox("Demo Folders");
		if(_info.DemoFolders.empty())
		{
			ImGui::TextDisabled("none found");
		}
		else if(ImGui::BeginTable("Demos", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollX, ImVec2(0.0f, ImGui::GetFrameHeightWithSpacing() * (float)(_info.DemoFolders.size() + 2))))
		{
			ImGui::TableSetupColumn("Game");
			ImGui::TableSetupColumn("Account");
			ImGui::TableSetupColumn("");
			ImGui::TableSetupColumn("Path");
			ImGui::TableHeadersRow();
			for(size_t i = 0; i < _info.DemoFolders.size(); ++i)
			{
				ImGui::PushID((int)i);
				DrawCell(_info.DemoFolders[i].Game);
				DrawCell(_info.DemoFolders[i].Account.empty() ? "all" : _info.DemoFolders[i].Account);
				DrawPathButtons(_info.DemoFolders[i].Path);
				DrawCell(_info.DemoFolders[i].Path);
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		EndGroupBox();

		BeginGroupBox("Game and Library Folders");
		if(ImGui::BeginTable("Games", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollX, ImVec2(0.0f, ImGui::GetFrameHeightWithSpacing() * (float)(_info.GameFolders.size() + _info.LibraryFolders.size() + 2))))
		{
			ImGui::TableSetupColumn("Content");
			ImGui::TableSetupColumn("");
			ImGui::TableSetupColumn("Path");
			ImGui::TableHeadersRow();
			for(size_t i = 0; i < _info.GameFolders.size(); ++i)
			{
				ImGui::PushID((int)i);
				DrawCell(_info.GameFolders[i].Game);
				DrawPathButtons(_info.GameFolders[i].Path);
				DrawCell(_info.GameFolders[i].Path);
				ImGui::PopID();
			}
			for(size_t i = 0; i < _info.LibraryFolders.size(); ++i)
			{
				ImGui::PushID((int)(_info.GameFolders.size() + i));
				DrawCell(i == 0 ? "Steam" : "Steam library");
				DrawPathButtons(_info.LibraryFolders[i]);
				DrawCell(_info.LibraryFolders[i]);
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		EndGroupBox();
	}

	SteamInfo _info;
	bool _found;
};

Dialog* CreateFolderScanDialog(const std::function<void(bool recursive)>& callback)
{
	return new FolderScanDialog(callback);
}

Dialog* CreateMergeDialog(const std::vector<std::string>& filePaths, const std::function<void(int primaryIndex)>& callback)
{
	return new MergeDialog(filePaths, callback);
}

Dialog* CreateCutOffsetsDialog(int startOffsetSec, int endOffsetSec, const std::function<void(int startOffsetSec, int endOffsetSec)>& callback)
{
	return new CutOffsetsDialog(startOffsetSec, endOffsetSec, callback);
}

Dialog* CreateChatRuleDialog(const ChatRule& rule, const std::function<void(const ChatRule& rule)>& callback)
{
	return new ChatRuleDialog(rule, callback);
}

Dialog* CreateSteamDialog()
{
	return new SteamDialog();
}

Dialog* CreateAboutDialog()
{
	return new AboutDialog();
}
