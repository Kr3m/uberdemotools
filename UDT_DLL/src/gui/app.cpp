#include "app.hpp"

#include <algorithm>
#include <set>
#include <string.h>


struct LogLine
{
	LogLevel::Id Level;
	std::string Text;
};

static std::mutex s_logMutex;
static std::vector<LogLine> s_logLines;

static const char* const ProjectUrl = "https://github.com/mightycow/uberdemotools/blob/develop/README.md";
static const char* const ReleasesUrl = "https://github.com/mightycow/uberdemotools/releases";


static void LibraryMessageCallback(s32 logLevel, const char* message)
{
	App::Log((LogLevel::Id)std::min(std::max(logLevel, 0), (s32)LogLevel::Critical), message != NULL ? message : "");
}

App::App()
	: _currentDemoAnalyzed(false)
	, _jobFinished(false)
	, _jobProgress(0.0f)
	, _jobCancel(0)
	, _jobRunning(false)
	, _drawnLogLineCount(0)
	, _tabToShow(MainTab::None)
	, _exitRequested(false)
	, _quitAfterFirstJob(false)
	, _forceAnalyzeOnLoad(false)
	, _forceSkipFolderScanDialog(false)
	, _forceScanFoldersRecursively(false)
{
}

App::~App()
{
}

void App::Init(const std::vector<std::string>& arguments)
{
	LogInfo("UDT is now operational!");
	LogInfo("GUI version: " UDT_GUI_VERSION);
	LogInfo(std::string("Library version: ") + udtGetVersionString());

	_quote = GetRandomQuote();
	_configFilePath = GetConfigFilePath();
	std::string xml;
	if(FileExists(_configFilePath) &&
	   (!ReadWholeFile(xml, _configFilePath, 1 << 20) || !ParseConfig(Settings, xml)))
	{
		LogWarning("Failed to read the settings from " + _configFilePath + ", using the default ones");
	}

	std::vector<std::string> paths;
	for(size_t i = 0; i < arguments.size(); ++i)
	{
		const std::string option = ToLower(arguments[i]);
		if(option == "/quitafterfirstjob")
		{
			_quitAfterFirstJob = true;
		}
		else if(option == "/forceanalyzeonload")
		{
			_forceAnalyzeOnLoad = true;
		}
		else if(option == "/forceskipfolderscandialog")
		{
			_forceSkipFolderScanDialog = true;
		}
		else if(option == "/forcescanfoldersrecursively")
		{
			_forceScanFoldersRecursively = true;
		}
		else if(FileExists(arguments[i]) || DirectoryExists(arguments[i]))
		{
			paths.push_back(GetAbsolutePath(arguments[i]));
		}
		else
		{
			LogWarning("Ignored this command-line argument: " + arguments[i]);
		}
	}

	if(paths.empty() && Settings.OpenDemosFromInputFolderOnStartUp && !Settings.InputFolder.empty())
	{
		if(DirectoryExists(Settings.InputFolder))
		{
			paths.push_back(Settings.InputFolder);
		}
		else
		{
			LogWarning("The input folder doesn't exist: " + Settings.InputFolder);
		}
	}
	AddPaths(paths);
}

void App::ShutDown()
{
	if(_jobRunning)
	{
		_jobCancel = 1;
		_jobThread.join();
		_jobRunning = false;
	}
	SaveConfig();
}

void App::SaveConfig()
{
	if(!CreateDirectories(GetDirectoryName(_configFilePath)) || !WriteWholeFile(_configFilePath, FormatConfig(Settings)))
	{
		LogError("Failed to save the settings to " + _configFilePath);
	}
}


//
// Log
//

void App::Log(LogLevel::Id level, const std::string& message)
{
	static const char* const Prefixes[] = { "", "WARNING: ", "ERROR: ", "CRITICAL: " };

	{
		std::lock_guard<std::mutex> lock(s_logMutex);
		size_t start = 0;
		while(start <= message.size())
		{
			const size_t end = std::min(message.find('\n', start), message.size());
			LogLine line;
			line.Level = level;
			line.Text = (start == 0 ? Prefixes[level] : "") + message.substr(start, end - start);
			if(!line.Text.empty() && line.Text[line.Text.size() - 1] == '\r')
			{
				line.Text.resize(line.Text.size() - 1);
			}
			// Library messages can end with a new line.
			if(start == 0 || !line.Text.empty())
			{
				s_logLines.push_back(line);
			}
			start = end + 1;
		}
	}
	Platform_WakeUp();
}

void App::CopyLog(bool selectionOnly)
{
	std::string text;
	{
		std::lock_guard<std::mutex> lock(s_logMutex);
		for(size_t i = 0; i < s_logLines.size(); ++i)
		{
			if(!selectionOnly || _logSelection.Contains((ImGuiID)(i + 1)))
			{
				text += (text.empty() ? "" : "\n") + s_logLines[i].Text;
			}
		}
	}
	if(!text.empty())
	{
		ImGui::SetClipboardText(text.c_str());
	}
}

void App::SaveLog()
{
	FileFilter filter;
	filter.Name = "Text files";
	filter.Extensions.push_back(".txt");
	ShowDialog(CreateFileDialog(FileDialogMode::SaveFile, "Save the log", GetBrowsingFolder(), std::vector<FileFilter>(1, filter), [](const std::vector<std::string>& paths)
	{
		std::string text;
		{
			std::lock_guard<std::mutex> lock(s_logMutex);
			for(size_t i = 0; i < s_logLines.size(); ++i)
			{
				text += s_logLines[i].Text + "\n";
			}
		}
		if(WriteWholeFile(paths[0], text))
		{
			LogInfo("Saved the log to " + paths[0]);
		}
		else
		{
			LogError("Failed to write to " + paths[0]);
		}
	}));
}


//
// Jobs
//

void App::ProgressCallback(f32 progress, void* userData)
{
	((App*)userData)->_jobProgress = std::min(std::max(progress, 0.0f), 1.0f);
	Platform_WakeUp();
}

void App::StartJob(const std::function<void(const JobSettings& job)>& work, const std::function<void()>& completion)
{
	if(_jobRunning)
	{
		LogError("Another operation is already running");
		return;
	}

	SaveConfig();
	_jobCancel = 0;
	_jobProgress = 0.0f;
	_jobFinished = false;
	_jobRunning = true;
	_jobCompletion = completion;
	_jobStartTime = Clock::now();
	_titleUpdateTime = _jobStartTime;

	_jobSettings = JobSettings();
	_jobSettings.MessageCb = &LibraryMessageCallback;
	_jobSettings.ProgressCb = &ProgressCallback;
	_jobSettings.ProgressContext = this;
	_jobSettings.CancelOperation = &_jobCancel;
	_jobSettings.MaxThreadCount = std::max(Settings.MaxThreadCount, 1);
	_jobSettings.PerfStatsEnabled = Settings.PerfStatsEnabled;
	_jobSettings.PrintDuration = (Settings.CSharpPerfStatsEnabled & 1) != 0;
	_jobSettings.PrintFileCount = (Settings.CSharpPerfStatsEnabled & 2) != 0;
	if(!Settings.OutputToInputFolder)
	{
		if(DirectoryExists(Settings.OutputFolder))
		{
			_jobSettings.OutputFolder = Settings.OutputFolder;
		}
		else
		{
			LogWarning("The output folder doesn't exist, writing to the input files' folders instead");
		}
	}

	_jobThread = std::thread([this, work]()
	{
		work(_jobSettings);
		_jobFinished = true;
		Platform_WakeUp();
	});
}

void App::FinishJob()
{
	_jobThread.join();
	_jobRunning = false;
	Platform_SetWindowTitle("UDT");
	const std::function<void()> completion = _jobCompletion;
	_jobCompletion = std::function<void()>();
	if(completion)
	{
		completion();
	}
	if(_quitAfterFirstJob && !_jobRunning)
	{
		_exitRequested = true;
	}
}


//
// Demo list
//

const Demo* App::GetCurrentDemo() const
{
	for(size_t i = 0; i < Demos.size(); ++i)
	{
		if(_demoSelection.Contains((ImGuiID)(i + 1)))
		{
			return &Demos[i];
		}
	}

	return NULL;
}

void App::UpdateCurrentDemo()
{
	const Demo* const demo = GetCurrentDemo();
	const std::string path = demo != NULL ? demo->FilePath : std::string();
	const bool analyzed = demo != NULL && demo->Analyzed;
	if(path != _currentDemoPath || analyzed != _currentDemoAnalyzed)
	{
		_currentDemoPath = path;
		_currentDemoAnalyzed = analyzed;
		InfoTabUI.OnDemoChanged(*this);
		CutByTimeTabUI.OnDemoChanged(*this);
	}
}

std::vector<int> App::GetSelectedDemos() const
{
	std::vector<int> indices;
	for(size_t i = 0; i < Demos.size(); ++i)
	{
		if(_demoSelection.Contains((ImGuiID)(i + 1)))
		{
			indices.push_back((int)i);
		}
	}

	return indices;
}

std::vector<int> App::GetSelectedWritableDemos(bool silent)
{
	const std::vector<int> selection = GetSelectedDemos();
	std::vector<int> indices;
	for(size_t i = 0; i < selection.size(); ++i)
	{
		if(IsProtocolWritable(Demos[selection[i]].Protocol))
		{
			indices.push_back(selection[i]);
		}
	}

	if(!silent && indices.empty())
	{
		LogError(selection.empty() ? "No demo was selected" : "No selected demo had a protocol version compatible with the requested operation");
	}

	return indices;
}

std::vector<std::string> App::GetFilePaths(const std::vector<int>& demoIndices) const
{
	std::vector<std::string> filePaths;
	for(size_t i = 0; i < demoIndices.size(); ++i)
	{
		filePaths.push_back(Demos[demoIndices[i]].FilePath);
	}

	return filePaths;
}

void App::SelectDemos(const std::vector<std::string>& filePaths)
{
	const std::set<std::string> paths(filePaths.begin(), filePaths.end());
	_demoSelection.Clear();
	for(size_t i = 0; i < Demos.size(); ++i)
	{
		if(paths.count(Demos[i].FilePath) != 0)
		{
			_demoSelection.SetItemSelected((ImGuiID)(i + 1), true);
		}
	}
}

void App::OnPathsDropped(const std::vector<std::string>& paths)
{
	if(_jobRunning || !_dialogs.empty())
	{
		LogWarning("Ignored the files that were dropped: UDT is busy");
		return;
	}

	AddPaths(paths);
}

void App::AddPaths(const std::vector<std::string>& paths)
{
	std::vector<std::string> filePaths;
	std::vector<std::string> folderPaths;
	for(size_t i = 0; i < paths.size(); ++i)
	{
		if(DirectoryExists(paths[i]))
		{
			folderPaths.push_back(paths[i]);
		}
		else if(FileExists(paths[i]) && IsDemoFilePath(paths[i]))
		{
			filePaths.push_back(paths[i]);
		}
		else
		{
			LogWarning("Ignored a file that isn't a demo: " + paths[i]);
		}
	}

	if(folderPaths.empty() || _forceSkipFolderScanDialog || Settings.SkipScanFoldersRecursivelyDialog)
	{
		AddDemos(filePaths, folderPaths, _forceScanFoldersRecursively || Settings.ScanFoldersRecursively);
		return;
	}

	ShowDialog(CreateFolderScanDialog([=](bool recursive)
	{
		AddDemos(filePaths, folderPaths, recursive);
	}));
}

static std::string GetPathKey(const std::string& path)
{
#if defined(_WIN32)
	return ToLower(GetAbsolutePath(path));
#else
	return GetAbsolutePath(path);
#endif
}

void App::AddDemos(const std::vector<std::string>& filePaths, const std::vector<std::string>& folderPaths, bool recursive)
{
	std::vector<std::string> candidates = filePaths;
	for(size_t i = 0; i < folderPaths.size(); ++i)
	{
		FindDemos(candidates, folderPaths[i], recursive);
	}
	if(candidates.empty())
	{
		if(!folderPaths.empty())
		{
			LogWarning("No demo was found");
		}
		return;
	}

	std::set<std::string> knownPaths;
	for(size_t i = 0; i < Demos.size(); ++i)
	{
		knownPaths.insert(GetPathKey(Demos[i].FilePath));
	}

	const bool selectFirst = Demos.empty();
	std::vector<std::string> newPaths;
	for(size_t i = 0; i < candidates.size(); ++i)
	{
		if(!knownPaths.insert(GetPathKey(candidates[i])).second)
		{
			continue;
		}
		Demo demo;
		demo.FilePath = candidates[i];
		demo.FileName = GetFileNameWithoutExtension(candidates[i]);
		demo.Protocol = udtGetProtocolByFilePath(candidates[i].c_str());
		Demos.push_back(demo);
		newPaths.push_back(candidates[i]);
	}
	if(newPaths.empty())
	{
		return;
	}

	if(selectFirst)
	{
		_demoSelection.Clear();
		_demoSelection.SetItemSelected((ImGuiID)1, true);
	}
	if(_forceAnalyzeOnLoad || Settings.AnalyzeOnLoad)
	{
		AnalyzeDemos(newPaths);
	}
}

void App::AnalyzeDemos(const std::vector<std::string>& filePaths)
{
	const std::shared_ptr<std::vector<Demo> > results = std::make_shared<std::vector<Demo> >();
	StartJob([=](const JobSettings& job)
	{
		ParseDemos(*results, job, filePaths);
	},
	[=]()
	{
		size_t resultIndex = 0;
		for(size_t i = 0; i < Demos.size() && resultIndex < results->size(); ++i)
		{
			// The list can't change during a job so the order is the same.
			if(Demos[i].FilePath == (*results)[resultIndex].FilePath)
			{
				if((*results)[resultIndex].Analyzed)
				{
					std::swap(Demos[i], (*results)[resultIndex]);
				}
				++resultIndex;
			}
		}
	});
}

void App::RemoveSelectedDemos()
{
	const std::vector<int> selection = GetSelectedDemos();
	if(selection.empty())
	{
		LogWarning("You must select 1 or more demos from the list before you can remove them");
		return;
	}

	std::vector<Demo> demos;
	demos.reserve(Demos.size() - selection.size());
	for(size_t i = 0; i < Demos.size(); ++i)
	{
		if(!_demoSelection.Contains((ImGuiID)(i + 1)))
		{
			demos.push_back(Demo());
			std::swap(demos.back(), Demos[i]);
		}
	}
	Demos.swap(demos);
	_demoSelection.Clear();
	if(!Demos.empty())
	{
		_demoSelection.SetItemSelected((ImGuiID)(std::min((size_t)selection[0], Demos.size() - 1) + 1), true);
	}
}

void App::AnalyzeSelectedDemos()
{
	const std::vector<int> selection = GetSelectedDemos();
	if(selection.empty())
	{
		LogError("No demo selected. Please select at least one to proceed.");
		return;
	}

	std::vector<std::string> filePaths;
	for(size_t i = 0; i < selection.size(); ++i)
	{
		if(!Demos[selection[i]].Analyzed)
		{
			filePaths.push_back(Demos[selection[i]].FilePath);
		}
	}
	if(filePaths.empty())
	{
		LogError("All the selected demos were already analyzed.");
		return;
	}
	AnalyzeDemos(filePaths);
}

void App::ConvertSelectedDemos(u32 outputProtocol)
{
	const std::vector<int> selection = GetSelectedDemos();
	if(selection.empty())
	{
		LogError("No demo selected. Please select at least one to proceed.");
		return;
	}

	std::vector<std::string> filePaths;
	for(size_t i = 0; i < selection.size(); ++i)
	{
		if(CanConvertDemo(outputProtocol, Demos[selection[i]].Protocol))
		{
			filePaths.push_back(Demos[selection[i]].FilePath);
		}
	}
	if(filePaths.empty())
	{
		LogError("All of the selected demos are either in the target format or an unsupported input format.");
		return;
	}

	StartJob([=](const JobSettings& job)
	{
		ConvertDemos(job, filePaths, outputProtocol);
	});
}

void App::MergeSelectedDemos()
{
	const std::vector<int> selection = GetSelectedWritableDemos(false);
	if(selection.empty())
	{
		return;
	}
	if(selection.size() < 2)
	{
		LogError("Not enough demos selected. Please select at least two to proceed.");
		return;
	}
	for(size_t i = 1; i < selection.size(); ++i)
	{
		if(Demos[selection[i]].Protocol != Demos[selection[0]].Protocol)
		{
			LogError("Protocol mismatch detected. All demos must be using the same protocol.");
			return;
		}
	}

	const std::vector<std::string> filePaths = GetFilePaths(selection);
	ShowDialog(CreateMergeDialog(filePaths, [=](int primaryIndex)
	{
		std::vector<std::string> paths = filePaths;
		std::swap(paths[0], paths[primaryIndex]);
		StartJob([=](const JobSettings& job)
		{
			MergeDemos(job, paths);
		});
	}));
}

void App::SplitSelectedDemo()
{
	const std::vector<int> selection = GetSelectedDemos();
	if(selection.size() != 1)
	{
		LogError("Please select exactly one demo to proceed.");
		return;
	}

	const Demo& demo = Demos[selection[0]];
	if(!IsProtocolWritable(demo.Protocol))
	{
		LogError("The selected demo is using a protocol that UDT can't write.");
		return;
	}
	if(demo.Analyzed && demo.Data.GameStateFileOffsets.size() < 2)
	{
		LogError("The selected demo only has 1 game state message. There's nothing to split.");
		return;
	}

	const std::string filePath = demo.FilePath;
	StartJob([=](const JobSettings& job)
	{
		LogInfo("Splitting demo: " + filePath);
		SplitDemo(job, filePath);
	});
}

void App::ExportSelectedDemosToJSON()
{
	const std::vector<std::string> filePaths = GetFilePaths(GetSelectedDemos());
	if(filePaths.empty())
	{
		LogError("No demo selected. Please select at least one to proceed.");
		return;
	}
	const u32 plugInMask = Settings.JSONPlugInsEnabled & (((u32)1 << (u32)udtParserPlugIn::Count) - 1);
	if(plugInMask == 0)
	{
		LogError("No analyzer selected. Please select at least one to proceed.");
		return;
	}

	StartJob([=](const JobSettings& job)
	{
		ExportDemosToJSON(job, filePaths, plugInMask);
	});
}

void App::RevealFile(const std::string& filePath)
{
	if(!RevealInFileBrowser(filePath))
	{
		LogError("Failed to open the file browser for " + filePath);
	}
}

void App::CutByTime(int gameStateIndex, int firstTimeMs, int lastTimeMs)
{
	const std::function<void(int, int)> setFields = [=](int startOffsetSec, int endOffsetSec)
	{
		const int startTimeSec = std::max(firstTimeMs / 1000 - startOffsetSec, 0);
		CutByTimeTabUI.SetFields(gameStateIndex, startTimeSec, lastTimeMs / 1000 + endOffsetSec);
		ShowTab(MainTab::CutByTime);
	};
	if(Settings.SkipChatOffsetsDialog)
	{
		setFields(Settings.CutStartOffset, Settings.CutEndOffset);
		return;
	}
	ShowDialog(CreateCutOffsetsDialog(Settings.CutStartOffset, Settings.CutEndOffset, setFields));
}


//
// File selection
//

std::string App::GetBrowsingFolder() const
{
	if(Settings.UseInputFolderAsDefaultBrowsingLocation && DirectoryExists(Settings.InputFolder))
	{
		return Settings.InputFolder;
	}

	return DirectoryExists(Settings.LastDemoOpenFolderPath) ? Settings.LastDemoOpenFolderPath : GetHomeDirectory();
}

void App::OpenDemoFiles()
{
	static const struct { const char* Name; u32 Flags; } Games[] =
	{
		{ "All demos", 0 },
		{ "Quake 3 demos", (u32)udtProtocolFlags::Quake3 },
		{ "Quake Live demos", (u32)udtProtocolFlags::QuakeLive },
		{ "Return to Castle Wolfenstein demos", (u32)udtProtocolFlags::RTCW }
	};

	std::vector<FileFilter> filters;
	for(size_t i = 0; i < sizeof(Games) / sizeof(Games[0]); ++i)
	{
		FileFilter filter;
		filter.Name = Games[i].Name;
		filter.Extensions = GetProtocolExtensions(Games[i].Flags);
		filters.push_back(filter);
	}
	ShowDialog(CreateFileDialog(FileDialogMode::OpenFiles, "Open demo(s)", GetBrowsingFolder(), filters, [this](const std::vector<std::string>& paths)
	{
		Settings.LastDemoOpenFolderPath = GetDirectoryName(paths[0]);
		AddPaths(paths);
	}));
}

void App::OpenDemoFolder()
{
	ShowDialog(CreateFileDialog(FileDialogMode::OpenFolder, "Browse for a folder containing demo files", GetBrowsingFolder(), std::vector<FileFilter>(), [this](const std::vector<std::string>& paths)
	{
		Settings.LastDemoOpenFolderPath = paths[0];
		AddPaths(paths);
	}));
}


//
// Drawing
//

void App::ShowDialog(Dialog* dialog)
{
	_dialogs.push_back(std::unique_ptr<Dialog>(dialog));
}

void App::DrawDialogs()
{
	if(_dialogs.empty())
	{
		return;
	}

	// The title can be shared by consecutive dialogs so it can't be the ID.
	Dialog* const dialog = _dialogs[0].get();
	const std::string name = FormatString("%s###Dialog%p", dialog->GetTitle(), (const void*)dialog);
	if(!ImGui::IsPopupOpen(name.c_str()))
	{
		ImGui::OpenPopup(name.c_str());
	}

	const float scale = ImGui::GetFontSize() / 13.0f;
	const ImVec2 size = dialog->GetSize();
	const ImVec2 viewportSize = ImGui::GetMainViewport()->Size;
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	if(size.x > 0.0f)
	{
		ImGui::SetNextWindowSize(ImVec2(std::min(size.x * scale, viewportSize.x * 0.95f), std::min(size.y * scale, viewportSize.y * 0.95f)), ImGuiCond_Appearing);
	}
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoSavedSettings | (size.x > 0.0f ? ImGuiWindowFlags_None : ImGuiWindowFlags_AlwaysAutoResize);
	if(ImGui::BeginPopupModal(name.c_str(), NULL, flags))
	{
		if(!dialog->Draw(*this))
		{
			ImGui::CloseCurrentPopup();
			_dialogs.erase(_dialogs.begin());
		}
		ImGui::EndPopup();
	}
}

void App::DrawMenuBar()
{
	if(!ImGui::BeginMenuBar())
	{
		return;
	}

	if(ImGui::BeginMenu("File", !_jobRunning))
	{
		if(ImGui::MenuItem("Open Demo(s)...")) OpenDemoFiles();
		SetItemToolTip("Open a demo file for processing/analysis");
		if(ImGui::MenuItem("Open Demo Folder...")) OpenDemoFolder();
		SetItemToolTip("Open a demo folder for processing/analysis");
		ImGui::Separator();
		if(ImGui::MenuItem("Exit")) _exitRequested = true;
		SetItemToolTip("Close the program");
		ImGui::EndMenu();
	}
	if(ImGui::BeginMenu("Log"))
	{
		if(ImGui::MenuItem("Clear"))
		{
			std::lock_guard<std::mutex> lock(s_logMutex);
			s_logLines.clear();
			_logSelection.Clear();
		}
		SetItemToolTip("Clears the log box");
		ImGui::Separator();
		if(ImGui::MenuItem("Copy Everything")) CopyLog(false);
		SetItemToolTip("Copies the log to the clipboard");
		if(ImGui::MenuItem("Copy Selection", "Ctrl+C", false, _logSelection.Size > 0)) CopyLog(true);
		SetItemToolTip("Copies the selected log lines to the clipboard");
		ImGui::Separator();
		if(ImGui::MenuItem("Save to File...", NULL, false, !_jobRunning)) SaveLog();
		SetItemToolTip("Saves the log to the specified file");
		ImGui::EndMenu();
	}
	if(ImGui::BeginMenu("Help"))
	{
		if(ImGui::MenuItem("View Online Help") && !OpenInDesktop(ProjectUrl)) LogError("Failed to open the online help");
		SetItemToolTip("Open a new tab with the help in your default browser");
		ImGui::Separator();
		if(ImGui::MenuItem("Check for Update") && !OpenInDesktop(ReleasesUrl)) LogError("Failed to open the releases page");
		SetItemToolTip("Open the releases page in your default browser to see if a newer version is available");
		if(ImGui::MenuItem("About")) ShowDialog(CreateAboutDialog());
		SetItemToolTip("Learn more about this awesome application");
		ImGui::EndMenu();
	}
	ImGui::EndMenuBar();
}

void App::DrawDemoMenu()
{
	const std::vector<int> selection = GetSelectedDemos();
	const std::vector<int> writable = GetSelectedWritableDemos(true);
	bool canAnalyze = false;
	bool canConvert68 = false;
	bool canConvert91 = false;
	for(size_t i = 0; i < selection.size(); ++i)
	{
		const Demo& demo = Demos[selection[i]];
		canAnalyze = canAnalyze || !demo.Analyzed;
		canConvert68 = canConvert68 || CanConvertDemo((u32)udtProtocol::Dm68, demo.Protocol);
		canConvert91 = canConvert91 || CanConvertDemo((u32)udtProtocol::Dm91, demo.Protocol);
	}
	bool canMerge = writable.size() >= 2;
	for(size_t i = 1; i < writable.size(); ++i)
	{
		canMerge = canMerge && Demos[writable[i]].Protocol == Demos[writable[0]].Protocol;
	}
	const bool canSplit = selection.size() == 1 && writable.size() == 1 &&
		(!Demos[writable[0]].Analyzed || Demos[writable[0]].Data.GameStateFileOffsets.size() > 1);

	if(ImGui::MenuItem("Analyze Selected", NULL, false, canAnalyze)) AnalyzeSelectedDemos();
	if(ImGui::MenuItem("Convert to *.dm_68", NULL, false, canConvert68)) ConvertSelectedDemos((u32)udtProtocol::Dm68);
	if(ImGui::MenuItem("Convert to *.dm_91", NULL, false, canConvert91)) ConvertSelectedDemos((u32)udtProtocol::Dm91);
	if(ImGui::MenuItem("Merge Selected", NULL, false, canMerge)) MergeSelectedDemos();
	if(ImGui::MenuItem("Save Analysis to .JSON", NULL, false, !selection.empty())) ExportSelectedDemosToJSON();
	ImGui::Separator();
	if(ImGui::MenuItem("Remove Selected", "Delete", false, !selection.empty())) RemoveSelectedDemos();
	if(ImGui::MenuItem("Split Selected", NULL, false, canSplit)) SplitSelectedDemo();
	if(ImGui::MenuItem("Reveal in File Browser", NULL, false, selection.size() == 1)) RevealFile(Demos[selection[0]].FilePath);
	ImGui::Separator();
	if(ImGui::MenuItem("Select All", "Ctrl+A", false, !Demos.empty()))
	{
		for(size_t i = 0; i < Demos.size(); ++i)
		{
			_demoSelection.SetItemSelected((ImGuiID)(i + 1), true);
		}
	}
}

void App::DrawDemoList(const ImVec2& size)
{
	ImGui::BeginChild("DemoListPanel", size);
	ImGui::SeparatorText(Demos.empty() ? "Demo List" : FormatString("Demo List (%d)###Title", (int)Demos.size()).c_str());
	ImGui::BeginChild("DemoList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
	if(Demos.empty())
	{
		const char* const hint = "You can drag'n'drop files and folders here.";
		const float width = ImGui::GetContentRegionAvail().x;
		const ImVec2 textSize = ImGui::CalcTextSize(hint, NULL, false, width);
		ImGui::SetCursorPosY(std::max((ImGui::GetContentRegionAvail().y - textSize.y) * 0.5f, 0.0f));
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextDisabled("%s", hint);
		ImGui::PopTextWrapPos();
	}

	bool openMenu = false;
	bool remove = false;
	_demoSelection.AdapterIndexToStorageId = [](ImGuiSelectionBasicStorage*, int index) { return (ImGuiID)(index + 1); };
	ImGuiMultiSelectIO* selectIO = ImGui::BeginMultiSelect(ImGuiMultiSelectFlags_BoxSelect1d, _demoSelection.Size, (int)Demos.size());
	_demoSelection.ApplyRequests(selectIO);
	ImGuiListClipper clipper;
	clipper.Begin((int)Demos.size());
	if(selectIO->RangeSrcItem != -1)
	{
		clipper.IncludeItemByIndex((int)selectIO->RangeSrcItem);
	}
	while(clipper.Step())
	{
		for(int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
		{
			ImGui::PushID(i);
			ImGui::SetNextItemSelectionUserData(i);
			const bool failed = Demos[i].Protocol == (u32)udtProtocol::Invalid;
			ImGui::Selectable("##demo", _demoSelection.Contains((ImGuiID)(i + 1)), ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_AllowOverlap);
			if(ImGui::IsItemHovered())
			{
				if(ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
				{
					ShowTab(MainTab::Info);
				}
				openMenu = openMenu || ImGui::IsMouseReleased(ImGuiMouseButton_Right);
			}
			SetItemToolTip(Demos[i].FilePath.c_str());
			ImGui::SameLine(0.0f, 0.0f);
			ImGui::BeginDisabled(failed);
			ImGui::TextUnformatted(Demos[i].FileName.c_str());
			ImGui::EndDisabled();
			ImGui::PopID();
		}
	}
	selectIO = ImGui::EndMultiSelect();
	_demoSelection.ApplyRequests(selectIO);

	if(ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Delete, false) && _demoSelection.Size > 0)
	{
		remove = true;
	}
	if(openMenu)
	{
		ImGui::OpenPopup("DemoMenu");
	}
	if(ImGui::BeginPopup("DemoMenu"))
	{
		DrawDemoMenu();
		ImGui::EndPopup();
	}
	ImGui::EndChild();
	ImGui::EndChild();

	if(remove)
	{
		RemoveSelectedDemos();
	}
}

void App::DrawTabs(const ImVec2& size)
{
	static const char* const Names[MainTab::Count] =
	{
		"Manage", "Info", "Cut by Time", "Pattern Search", "Patterns", "Modifiers", "Search Results", "Settings"
	};

	ImGui::BeginChild("TabPanel", size);
	if(ImGui::BeginTabBar("Tabs"))
	{
		const MainTab::Id tabToShow = _tabToShow;
		_tabToShow = MainTab::None;
		for(int i = 0; i < MainTab::Count; ++i)
		{
			if(!ImGui::BeginTabItem(Names[i], NULL, i == (int)tabToShow ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None))
			{
				continue;
			}
			ImGui::BeginChild("TabContent");
			switch(i)
			{
				case MainTab::Manage: DrawManageTab(*this); break;
				case MainTab::Info: InfoTabUI.Draw(*this); break;
				case MainTab::CutByTime: CutByTimeTabUI.Draw(*this); break;
				case MainTab::PatternSearch: DrawPatternSearchTab(*this); break;
				case MainTab::Patterns: DrawPatternsTab(*this); break;
				case MainTab::Modifiers: DrawModifiersTab(*this); break;
				case MainTab::SearchResults: SearchResultsTabUI.Draw(*this); break;
				case MainTab::Settings: DrawSettingsTab(*this); break;
				default: break;
			}
			ImGui::EndChild();
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}
	ImGui::EndChild();
}

void App::DrawProgress(const ImVec2& size)
{
	const Clock::time_point now = Clock::now();
	const double elapsedSec = std::chrono::duration<double>(now - _jobStartTime).count();
	const float progress = _jobProgress;
	if(now - _titleUpdateTime >= std::chrono::milliseconds(200))
	{
		_titleUpdateTime = now;
		Platform_SetWindowTitle(FormatString("%.1f%% - UDT", 100.0f * progress).c_str());
	}

	std::string remaining = "?";
	if(elapsedSec >= 0.2 && progress > 0.0f)
	{
		const double remainingSec = elapsedSec / (double)progress - elapsedSec;
		remaining = remainingSec < 1.0 ? std::string("< 1s") : FormatProgressTime((int)std::min(remainingSec, 1000000.0));
	}

	ImGui::BeginChild("Progress", size);
	ImGui::SeparatorText("Progress");
	ImGui::TextUnformatted(("Time elapsed: " + FormatProgressTime((int)elapsedSec)).c_str());
	ImGui::SameLine(0.0f, ImGui::GetFontSize() * 2.0f);
	ImGui::TextUnformatted(("Estimated time remaining: " + remaining).c_str());
	const float buttonWidth = ImGui::GetFontSize() * 6.0f;
	ImGui::ProgressBar(progress, ImVec2(ImGui::GetContentRegionAvail().x - buttonWidth - ImGui::GetStyle().ItemSpacing.x, 0.0f));
	ImGui::SameLine();
	ImGui::BeginDisabled(_jobCancel != 0);
	if(ImGui::Button("Cancel", ImVec2(buttonWidth, 0.0f)))
	{
		_jobCancel = 1;
		LogWarning("Job canceled!");
	}
	ImGui::EndDisabled();
	ImGui::EndChild();
}

void App::DrawLog(const ImVec2& size)
{
	ImGui::BeginChild("LogPanel", size);
	ImGui::SeparatorText("Log");
	ImGui::BeginChild("Log", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
	bool openMenu = false;
	{
		std::lock_guard<std::mutex> lock(s_logMutex);
		const int lineCount = (int)s_logLines.size();
		_logSelection.AdapterIndexToStorageId = [](ImGuiSelectionBasicStorage*, int index) { return (ImGuiID)(index + 1); };
		ImGuiMultiSelectIO* selectIO = ImGui::BeginMultiSelect(ImGuiMultiSelectFlags_ClearOnEscape | ImGuiMultiSelectFlags_BoxSelect1d, _logSelection.Size, lineCount);
		_logSelection.ApplyRequests(selectIO);
		ImGuiListClipper clipper;
		clipper.Begin(lineCount);
		if(selectIO->RangeSrcItem != -1)
		{
			clipper.IncludeItemByIndex((int)selectIO->RangeSrcItem);
		}
		while(clipper.Step())
		{
			for(int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
			{
				const LogLine& line = s_logLines[i];
				ImGui::PushID(i);
				ImGui::SetNextItemSelectionUserData(i);
				ImGui::Selectable("##line", _logSelection.Contains((ImGuiID)(i + 1)), ImGuiSelectableFlags_AllowOverlap);
				openMenu = openMenu || (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right));
				ImGui::SameLine(0.0f, 0.0f);
				ImVec4 color = ImGui::GetStyleColorVec4(ImGuiCol_Text);
				if(Settings.ColorLogWarningsAndErrors && line.Level != LogLevel::Info)
				{
					color = line.Level == LogLevel::Warning ? ImVec4(1.0f, 0.75f, 0.25f, 1.0f) : ImVec4(1.0f, 0.40f, 0.40f, 1.0f);
				}
				ImGui::PushStyleColor(ImGuiCol_Text, color);
				ImGui::TextUnformatted(line.Text.c_str(), line.Text.c_str() + line.Text.size());
				ImGui::PopStyleColor();
				ImGui::PopID();
			}
		}
		selectIO = ImGui::EndMultiSelect();
		_logSelection.ApplyRequests(selectIO);

		if(_drawnLogLineCount != s_logLines.size())
		{
			_drawnLogLineCount = s_logLines.size();
			ImGui::SetScrollHereY(1.0f);
		}
	}

	if(ImGui::IsWindowFocused() && _logSelection.Size > 0 && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C))
	{
		CopyLog(true);
	}
	if(openMenu)
	{
		ImGui::OpenPopup("LogMenu");
	}
	if(ImGui::BeginPopup("LogMenu"))
	{
		if(ImGui::MenuItem("Clear"))
		{
			std::lock_guard<std::mutex> lock(s_logMutex);
			s_logLines.clear();
			_logSelection.Clear();
		}
		if(ImGui::MenuItem("Copy", "Ctrl+C", false, _logSelection.Size > 0)) CopyLog(true);
		ImGui::EndPopup();
	}
	ImGui::EndChild();
	ImGui::EndChild();
}

void App::Draw()
{
	if(_jobRunning && _jobFinished)
	{
		FinishJob();
	}
	UpdateCurrentDemo();

	const ImGuiViewport* const viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->WorkPos);
	ImGui::SetNextWindowSize(viewport->WorkSize);
	const ImGuiWindowFlags flags =
		ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_MenuBar;
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::Begin("Main", NULL, flags);
	ImGui::PopStyleVar();

	DrawMenuBar();

	const float scale = ImGui::GetFontSize() / 13.0f;
	const float spacing = ImGui::GetStyle().ItemSpacing.y;
	const float logHeight = 130.0f * scale;
	const float separatorHeight = ImGui::GetTextLineHeight() + 2.0f * ImGui::GetStyle().SeparatorTextPadding.y + spacing;
	const float progressHeight = separatorHeight + ImGui::GetTextLineHeightWithSpacing() + ImGui::GetFrameHeight();
	const float statusHeight = ImGui::GetTextLineHeight();
	const float bottomHeight = logHeight + statusHeight + 2.0f * spacing + (_jobRunning ? progressHeight + spacing : 0.0f);
	const float topHeight = std::max(ImGui::GetContentRegionAvail().y - bottomHeight, 100.0f);
	ImGui::BeginDisabled(_jobRunning);
	DrawDemoList(ImVec2(260.0f * scale, topHeight));
	ImGui::SameLine();
	DrawTabs(ImVec2(0.0f, topHeight));
	ImGui::EndDisabled();
	if(_jobRunning)
	{
		DrawProgress(ImVec2(0.0f, progressHeight));
	}
	DrawLog(ImVec2(0.0f, logHeight));
	ImGui::TextDisabled("%s", _quote.c_str());
	DrawDialogs();
	ImGui::End();
}
