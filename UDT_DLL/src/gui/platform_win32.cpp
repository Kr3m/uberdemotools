#if defined(_WIN32)


#include "platform.hpp"
#include "imgui/imgui_impl_dx11.h"
#include "imgui/imgui_impl_win32.h"

#include <windows.h>
#include <shellapi.h>
#include <d3d11.h>


extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

static const UINT ResourceIconId = 1;

static HWND s_window = NULL;
static App* s_app = NULL;
static ID3D11Device* s_device = NULL;
static ID3D11DeviceContext* s_deviceContext = NULL;
static IDXGISwapChain* s_swapChain = NULL;
static ID3D11RenderTargetView* s_renderTargetView = NULL;
static UINT s_resizeWidth = 0;
static UINT s_resizeHeight = 0;


static std::string ToUTF8(const wchar_t* text)
{
	const int byteCount = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
	if(byteCount <= 1)
	{
		return std::string();
	}
	std::string result((size_t)byteCount, '\0');
	WideCharToMultiByte(CP_UTF8, 0, text, -1, &result[0], byteCount, NULL, NULL);
	result.resize((size_t)byteCount - 1);

	return result;
}

static std::wstring ToUTF16(const char* text)
{
	const int charCount = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
	if(charCount <= 1)
	{
		return std::wstring();
	}
	std::wstring result((size_t)charCount, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, text, -1, &result[0], charCount);
	result.resize((size_t)charCount - 1);

	return result;
}

void Platform_SetWindowTitle(const char* title)
{
	if(s_window != NULL)
	{
		SetWindowTextW(s_window, ToUTF16(title).c_str());
	}
}

void Platform_WakeUp()
{
	if(s_window != NULL)
	{
		PostMessageW(s_window, WM_NULL, 0, 0);
	}
}

void Platform_ShowFatalError(const char* message)
{
	MessageBoxW(NULL, ToUTF16(message).c_str(), L"UDT", MB_OK | MB_ICONERROR | MB_TASKMODAL);
}

static void CrashCallback(const char* message)
{
	Platform_ShowFatalError(message);
	TerminateProcess(GetCurrentProcess(), 1);
}

static void CreateRenderTarget()
{
	ID3D11Texture2D* backBuffer = NULL;
	if(SUCCEEDED(s_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&backBuffer)) && backBuffer != NULL)
	{
		s_device->CreateRenderTargetView(backBuffer, NULL, &s_renderTargetView);
		backBuffer->Release();
	}
}

static void DestroyRenderTarget()
{
	if(s_renderTargetView != NULL)
	{
		s_renderTargetView->Release();
		s_renderTargetView = NULL;
	}
}

static bool CreateDevice()
{
	DXGI_SWAP_CHAIN_DESC desc;
	ZeroMemory(&desc, sizeof(desc));
	desc.BufferCount = 2;
	desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	desc.OutputWindow = s_window;
	desc.SampleDesc.Count = 1;
	desc.Windowed = TRUE;
	desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

	// The software renderer is for virtual machines and remote sessions.
	static const D3D_DRIVER_TYPE DriverTypes[] = { D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP };
	static const D3D_FEATURE_LEVEL FeatureLevels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
	HRESULT result = E_FAIL;
	for(int i = 0; i < 2 && FAILED(result); ++i)
	{
		D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
		result = D3D11CreateDeviceAndSwapChain(NULL, DriverTypes[i], NULL, 0, FeatureLevels, 2, D3D11_SDK_VERSION,
			&desc, &s_swapChain, &s_device, &featureLevel, &s_deviceContext);
	}
	if(FAILED(result))
	{
		return false;
	}
	CreateRenderTarget();

	return s_renderTargetView != NULL;
}

static void DestroyDevice()
{
	DestroyRenderTarget();
	if(s_swapChain != NULL) s_swapChain->Release();
	if(s_deviceContext != NULL) s_deviceContext->Release();
	if(s_device != NULL) s_device->Release();
	s_swapChain = NULL;
	s_deviceContext = NULL;
	s_device = NULL;
}

static void OnFilesDropped(HDROP drop)
{
	std::vector<std::string> paths;
	const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0);
	for(UINT i = 0; i < count; ++i)
	{
		std::wstring path((size_t)DragQueryFileW(drop, i, NULL, 0) + 1, L'\0');
		if(DragQueryFileW(drop, i, &path[0], (UINT)path.size()) > 0)
		{
			paths.push_back(ToUTF8(path.c_str()));
		}
	}
	DragFinish(drop);
	if(s_app != NULL)
	{
		s_app->OnPathsDropped(paths);
	}
}

static LRESULT WINAPI WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	if(ImGui_ImplWin32_WndProcHandler(window, message, wParam, lParam))
	{
		return 1;
	}

	switch(message)
	{
		case WM_SIZE:
			if(wParam != SIZE_MINIMIZED)
			{
				s_resizeWidth = LOWORD(lParam);
				s_resizeHeight = HIWORD(lParam);
			}
			return 0;

		case WM_GETMINMAXINFO:
			((MINMAXINFO*)lParam)->ptMinTrackSize.x = 800;
			((MINMAXINFO*)lParam)->ptMinTrackSize.y = 600;
			return 0;

		case WM_DPICHANGED:
		{
			const RECT* const rect = (const RECT*)lParam;
			SetWindowPos(window, NULL, rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top, SWP_NOZORDER | SWP_NOACTIVATE);
			return 0;
		}

		case WM_DROPFILES:
			OnFilesDropped((HDROP)wParam);
			return 0;

		case WM_SYSCOMMAND:
			if((wParam & 0xFFF0) == SC_KEYMENU) // Keeps the Alt key from opening the window's menu.
			{
				return 0;
			}
			break;

		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;

		default:
			break;
	}

	return DefWindowProcW(window, message, wParam, lParam);
}

static bool OpenWindow(HINSTANCE instance)
{
	ImGui_ImplWin32_EnableDpiAwareness();
	const POINT origin = { 0, 0 };
	const float scale = ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY));

	WNDCLASSEXW windowClass;
	ZeroMemory(&windowClass, sizeof(windowClass));
	windowClass.cbSize = sizeof(windowClass);
	windowClass.style = CS_CLASSDC;
	windowClass.lpfnWndProc = &WindowProc;
	windowClass.hInstance = instance;
	windowClass.hCursor = LoadCursor(NULL, IDC_ARROW);
	windowClass.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(ResourceIconId));
	if(windowClass.hIcon == NULL)
	{
		windowClass.hIcon = LoadIconW(instance, L"IDI_ICON1");
	}
	windowClass.lpszClassName = L"UDT_GUI";
	RegisterClassExW(&windowClass);

	RECT rect = { 0, 0, (LONG)((float)WindowWidth * scale), (LONG)((float)WindowHeight * scale) };
	AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
	s_window = CreateWindowExW(0, windowClass.lpszClassName, L"UDT", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
		rect.right - rect.left, rect.bottom - rect.top, NULL, NULL, instance, NULL);
	if(s_window == NULL)
	{
		Platform_ShowFatalError("Failed to create a window.");
		return false;
	}
	if(!CreateDevice())
	{
		Platform_ShowFatalError("Failed to initialize Direct3D 11.");
		DestroyDevice();
		return false;
	}
	DragAcceptFiles(s_window, TRUE);

	return true;
}

static void DrawFrame(App& app)
{
	if(s_resizeWidth != 0 && s_resizeHeight != 0)
	{
		DestroyRenderTarget();
		s_swapChain->ResizeBuffers(0, s_resizeWidth, s_resizeHeight, DXGI_FORMAT_UNKNOWN, 0);
		s_resizeWidth = 0;
		s_resizeHeight = 0;
		CreateRenderTarget();
	}

	SetUIScale(ImGui_ImplWin32_GetDpiScaleForHwnd(s_window));
	OnBeforeFrame();
	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
	app.Draw();
	ImGui::Render();

	static const float ClearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	if(s_renderTargetView != NULL)
	{
		s_deviceContext->OMSetRenderTargets(1, &s_renderTargetView, NULL);
		s_deviceContext->ClearRenderTargetView(s_renderTargetView, ClearColor);
		ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
	}
	if(s_swapChain->Present(1, 0) == DXGI_STATUS_OCCLUDED)
	{
		Sleep(10);
	}
}

static std::vector<std::string> GetArguments()
{
	std::vector<std::string> arguments;
	int count = 0;
	LPWSTR* const strings = CommandLineToArgvW(GetCommandLineW(), &count);
	for(int i = 1; strings != NULL && i < count; ++i)
	{
		arguments.push_back(ToUTF8(strings[i]));
	}
	if(strings != NULL)
	{
		LocalFree(strings);
	}

	return arguments;
}

// The libraries get linked with -municode when using GCC, hence the Unicode entry point.
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int showCommand)
{
	udtSetCrashHandler(&CrashCallback);
	if(udtInitLibrary() != (s32)udtErrorCode::None || !OpenWindow(instance))
	{
		return 1;
	}

	ImGui::CreateContext();
	InitImGui();
	ImGui_ImplWin32_Init(s_window);
	ImGui_ImplDX11_Init(s_device, s_deviceContext);
	SetUIScale(ImGui_ImplWin32_GetDpiScaleForHwnd(s_window));

	{
		App app;
		s_app = &app;
		app.Init(GetArguments());
		ShowWindow(s_window, showCommand);
		UpdateWindow(s_window);

		bool quit = false;
		while(!quit && !app.IsExitRequested())
		{
			if(!IsRedrawNeeded())
			{
				// The time-out is there for the text cursor and the tool tips.
				MsgWaitForMultipleObjectsEx(0, NULL, app.IsBusy() ? 100 : 250, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
			}
			MSG message;
			while(PeekMessageW(&message, NULL, 0, 0, PM_REMOVE))
			{
				TranslateMessage(&message);
				DispatchMessageW(&message);
				quit = quit || message.message == WM_QUIT;
			}
			if(quit)
			{
				break;
			}
			if(IsIconic(s_window) && !app.IsBusy())
			{
				continue;
			}
			DrawFrame(app);
		}
		app.ShutDown();
		s_app = NULL;
	}

	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
	DestroyDevice();
	const HWND window = s_window;
	s_window = NULL;
	DestroyWindow(window);
	udtShutDownLibrary();

	return 0;
}


#endif
