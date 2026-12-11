#pragma once


#include "core.hpp"
#include "imgui/imgui.h"
#include "imgui/imgui_stdlib.h"

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>


#define UDT_GUI_VERSION "0.8.0"


struct App;


//
// platform_glfw.cpp, platform_win32.cpp
//

void Platform_SetWindowTitle(const char* title); // UI thread only.
void Platform_WakeUp(); // Any thread: makes the main loop draw a new frame.
void Platform_ShowFatalError(const char* message); // Any thread.


//
// widgets.cpp
//

struct TableColumn
{
	const char* Title;
	float Width; // With the default font size, before scaling.
	const char* ToolTip;
};

struct TableSource
{
	virtual ~TableSource() {}

	virtual int GetRowCount() = 0;
	virtual const std::vector<TableColumn>& GetColumns() = 0;
	virtual std::string GetCell(int row, int column) = 0;
	virtual std::string GetRowText(int row) = 0; // For the clipboard.

	// For columns whose text can't be compared as is.
	virtual bool GetSortValue(int&, int /*row*/, int /*column*/) { return false; }

	// For rows that can be cut by time.
	virtual bool GetCutRange(CutRange&, int /*row*/) { return false; }

	// Called when the context menu is open.
	virtual void DrawMenuItems() {}
};

struct TableView
{
	TableView();

	void Reset(); // Must be called when the rows change.
	void SelectRow(int row);
	std::vector<int> GetSelectedRows(); // In display order.
	void Draw(const char* id, TableSource& source, const ImVec2& size, App& app);

	bool Sortable;
	bool CanCut;

private:
	void Sort(TableSource& source, int column, bool ascending);

	ImGuiSelectionBasicStorage _selection; // The IDs are row indices + 1.
	std::vector<int> _order; // Display index to row index.
	bool _orderValid;
};

void        SetItemToolTip(const char* text);
void        BeginGroupBox(const char* title);
void        EndGroupBox();
void        DrawHelp(const char* text);
bool        BeginForm(const char* id, float labelWidth); // A form has a label and a control per row.
void        FormRow(const char* label);
void        EndForm();
bool        InputInt(const char* id, int& value, int minValue, int maxValue, const char* toolTip = NULL);
bool        InputFloat(const char* id, float& value, const char* toolTip = NULL);
bool        InputTimeMs(const char* id, int& valueMs); // Accepts "seconds" and "minutes:seconds".
bool        InputRange(const char* id, int& value, int minValue, int maxValue); // Combo box.
bool        InputCheckList(const char* id, u64& mask, const std::vector<std::string>& names, int columnCount);
bool        DrawOkCancel(bool& ok, bool okEnabled = true); // True when either was pressed.
std::string Join(const std::vector<std::string>& strings, const char* separator);


//
// dialogs.cpp
//

struct Dialog
{
	virtual ~Dialog() {}

	virtual const char* GetTitle() = 0;
	virtual ImVec2 GetSize() { return ImVec2(0.0f, 0.0f); } // Before scaling, 0 to fit the content.
	virtual bool Draw(App& app) = 0; // Returns false when done.
};

struct FileDialogMode
{
	enum Id
	{
		OpenFiles,
		OpenFolder,
		SaveFile
	};
};

struct FileFilter
{
	std::string Name;
	std::vector<std::string> Extensions; // With the dot. Empty: all files.
};

typedef std::function<void(const std::vector<std::string>& paths)> FileDialogCallback;

Dialog* CreateFileDialog(FileDialogMode::Id mode, const char* title, const std::string& folderPath, const std::vector<FileFilter>& filters, const FileDialogCallback& callback);
Dialog* CreateFolderScanDialog(const std::function<void(bool recursive)>& callback);
Dialog* CreateMergeDialog(const std::vector<std::string>& filePaths, const std::function<void(int primaryIndex)>& callback);
Dialog* CreateCutOffsetsDialog(int startOffsetSec, int endOffsetSec, const std::function<void(int startOffsetSec, int endOffsetSec)>& callback);
Dialog* CreateChatRuleDialog(const ChatRule& rule, const std::function<void(const ChatRule& rule)>& callback);
Dialog* CreateSteamDialog();
Dialog* CreateAboutDialog();


//
// tabs.cpp
//

struct Tab
{
	virtual ~Tab() {}

	virtual void Draw(App& app) = 0;
	virtual void OnDemoChanged(App&) {}
};

struct InfoTab : public Tab
{
	InfoTab();
	~InfoTab();

	virtual void Draw(App& app);
	virtual void OnDemoChanged(App& app);

private:
	struct Data;

	std::unique_ptr<Data> _data;
};

struct CutByTimeTab : public Tab
{
	CutByTimeTab();

	virtual void Draw(App& app);
	virtual void OnDemoChanged(App& app);
	void SetFields(int gameStateIndex, int startTimeSec, int endTimeSec);

private:
	void StartCut(App& app);
	void DrawCalculator(App& app);

	std::string _startTime;
	std::string _endTime;
	std::string _matchTime;
	int _gameStateIndex;
	int _matchIndex;
	bool _clockGoesUp;
	bool _inOvertime;
};

struct SearchResultsTab : public Tab
{
	SearchResultsTab();
	~SearchResultsTab();

	virtual void Draw(App& app);
	void SetResults(const std::vector<PatternMatch>& matches, const std::vector<std::string>& filePaths);

private:
	struct Data;

	std::unique_ptr<Data> _data;
};

void DrawManageTab(App& app);
void DrawPatternSearchTab(App& app);
void DrawPatternsTab(App& app);
void DrawModifiersTab(App& app);
void DrawSettingsTab(App& app);


//
// app.cpp
//

struct LogLevel
{
	enum Id
	{
		Info,
		Warning,
		Error,
		Critical
	};
};

struct MainTab
{
	enum Id
	{
		None = -1,
		Manage,
		Info,
		CutByTime,
		PatternSearch,
		Patterns,
		Modifiers,
		SearchResults,
		Settings,
		Count
	};
};

struct App
{
	App();
	~App();

	// Arguments: without the program's path, encoded as UTF-8.
	void Init(const std::vector<std::string>& arguments);
	void ShutDown(); // Cancels and waits for the current job, saves the settings.
	void Draw();
	void OnPathsDropped(const std::vector<std::string>& paths);
	bool IsBusy() const { return _jobRunning; }
	bool IsExitRequested() const { return _exitRequested; }

	// Any thread.
	static void Log(LogLevel::Id level, const std::string& message);
	static void LogInfo(const std::string& message) { Log(LogLevel::Info, message); }
	static void LogWarning(const std::string& message) { Log(LogLevel::Warning, message); }
	static void LogError(const std::string& message) { Log(LogLevel::Error, message); }

	void SaveConfig();
	void ShowDialog(Dialog* dialog); // Takes ownership.
	void ShowTab(MainTab::Id tab) { _tabToShow = tab; }

	// The work function runs in another thread and must not touch the app.
	// The completion function runs in the UI thread.
	void StartJob(const std::function<void(const JobSettings& job)>& work, const std::function<void()>& completion = std::function<void()>());

	const Demo* GetCurrentDemo() const; // The one the Info tab shows. NULL when there's none.
	std::vector<int> GetSelectedDemos() const;
	std::vector<int> GetSelectedWritableDemos(bool silent);
	std::vector<std::string> GetFilePaths(const std::vector<int>& demoIndices) const;
	void SelectDemos(const std::vector<std::string>& filePaths);

	void OpenDemoFiles();
	void OpenDemoFolder();
	void RemoveSelectedDemos();
	void AnalyzeSelectedDemos();
	void ConvertSelectedDemos(u32 outputProtocol);
	void MergeSelectedDemos();
	void SplitSelectedDemo();
	void ExportSelectedDemosToJSON();
	void RevealFile(const std::string& filePath);
	void CutByTime(int gameStateIndex, int firstTimeMs, int lastTimeMs); // Fills the fields of the Cut by Time tab.

	Config Settings;
	SessionConfig Session;
	std::vector<Demo> Demos;
	InfoTab InfoTabUI;
	CutByTimeTab CutByTimeTabUI;
	SearchResultsTab SearchResultsTabUI;

private:
	App(const App&);
	void operator=(const App&);

	void AddPaths(const std::vector<std::string>& paths);
	void AddDemos(const std::vector<std::string>& filePaths, const std::vector<std::string>& folderPaths, bool recursive);
	void AnalyzeDemos(const std::vector<std::string>& filePaths);
	void FinishJob();
	void UpdateCurrentDemo();
	std::string GetBrowsingFolder() const;
	void DrawMenuBar();
	void DrawDemoList(const ImVec2& size);
	void DrawDemoMenu();
	void DrawTabs(const ImVec2& size);
	void DrawProgress(const ImVec2& size);
	void DrawLog(const ImVec2& size);
	void DrawDialogs();
	void CopyLog(bool selectionOnly);
	void SaveLog();

	typedef std::chrono::steady_clock Clock;

	static void ProgressCallback(f32 progress, void* userData);

	std::vector<std::unique_ptr<Dialog> > _dialogs;
	ImGuiSelectionBasicStorage _demoSelection; // The IDs are demo indices + 1.
	std::string _currentDemoPath;
	bool _currentDemoAnalyzed;

	std::thread _jobThread;
	JobSettings _jobSettings;
	std::function<void()> _jobCompletion;
	std::atomic<bool> _jobFinished;
	std::atomic<float> _jobProgress;
	s32 _jobCancel;
	bool _jobRunning;
	Clock::time_point _jobStartTime;
	Clock::time_point _titleUpdateTime;

	ImGuiSelectionBasicStorage _logSelection;
	size_t _drawnLogLineCount;

	std::string _configFilePath;
	std::string _quote;
	MainTab::Id _tabToShow;
	bool _exitRequested;
	bool _quitAfterFirstJob;
	bool _forceAnalyzeOnLoad;
	bool _forceSkipFolderScanDialog;
	bool _forceScanFoldersRecursively;
};
