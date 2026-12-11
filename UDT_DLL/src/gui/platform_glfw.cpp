#if !defined(_WIN32)


#include "platform.hpp"

#define GLFW_INCLUDE_NONE
#include "GLFW/glfw3.h"

#include <dlfcn.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>


// GLFW is loaded at run-time, just like in the viewer:
// the binary starts on systems that don't have it and can then tell the user what is missing.
#define UDT_GLFW_LIST(N) \
	N(glfwCreateStandardCursor) \
	N(glfwCreateWindow) \
	N(glfwDestroyCursor) \
	N(glfwDestroyWindow) \
	N(glfwGetClipboardString) \
	N(glfwGetCursorPos) \
	N(glfwGetFramebufferSize) \
	N(glfwGetInputMode) \
	N(glfwGetJoystickAxes) \
	N(glfwGetJoystickButtons) \
	N(glfwGetKey) \
	N(glfwGetKeyName) \
	N(glfwGetTime) \
	N(glfwGetVersion) \
	N(glfwGetVersionString) \
	N(glfwGetWindowAttrib) \
	N(glfwGetWindowSize) \
	N(glfwGetWindowUserPointer) \
	N(glfwInit) \
	N(glfwMakeContextCurrent) \
	N(glfwPollEvents) \
	N(glfwPostEmptyEvent) \
	N(glfwSetCharCallback) \
	N(glfwSetClipboardString) \
	N(glfwSetCursor) \
	N(glfwSetCursorEnterCallback) \
	N(glfwSetCursorPos) \
	N(glfwSetCursorPosCallback) \
	N(glfwSetDropCallback) \
	N(glfwSetErrorCallback) \
	N(glfwSetInputMode) \
	N(glfwSetKeyCallback) \
	N(glfwSetMonitorCallback) \
	N(glfwSetMouseButtonCallback) \
	N(glfwSetScrollCallback) \
	N(glfwSetWindowFocusCallback) \
	N(glfwSetWindowShouldClose) \
	N(glfwSetWindowSize) \
	N(glfwSetWindowSizeLimits) \
	N(glfwSetWindowTitle) \
	N(glfwSetWindowUserPointer) \
	N(glfwSwapBuffers) \
	N(glfwSwapInterval) \
	N(glfwTerminate) \
	N(glfwWaitEventsTimeout) \
	N(glfwWindowHint) \
	N(glfwWindowShouldClose)

struct GLFWFunctions
{
#define UDT_GLFW_ITEM(Name) decltype(&::Name) Name;
	UDT_GLFW_LIST(UDT_GLFW_ITEM)
#undef UDT_GLFW_ITEM
	void (*GetWindowContentScale)(GLFWwindow* window, float* xScale, float* yScale); // GLFW 3.3, can be NULL.
	void (*WindowHintString)(int hint, const char* value); // GLFW 3.3, can be NULL.
};

static GLFWFunctions s_glfw;

static bool LoadGLFW(std::string& error)
{
	static const char* const LibraryNames[] = { "libglfw.so.3", "libglfw.so" };

	void* library = NULL;
	for(size_t i = 0; i < sizeof(LibraryNames) / sizeof(LibraryNames[0]) && library == NULL; ++i)
	{
		library = dlopen(LibraryNames[i], RTLD_LAZY | RTLD_GLOBAL);
	}
	if(library == NULL)
	{
		error = "The GLFW library (libglfw.so.3) wasn't found. The package is called libglfw3 on Debian and Ubuntu, glfw on Fedora and Arch Linux.";
		return false;
	}

#define UDT_GLFW_ITEM(Name) \
	s_glfw.Name = (decltype(s_glfw.Name))dlsym(library, #Name); \
	if(s_glfw.Name == NULL) \
	{ \
		error = "The GLFW library is too old: " #Name " is missing. Version 3.2 is the minimum."; \
		return false; \
	}
	UDT_GLFW_LIST(UDT_GLFW_ITEM)
#undef UDT_GLFW_ITEM
	s_glfw.GetWindowContentScale = (decltype(s_glfw.GetWindowContentScale))dlsym(library, "glfwGetWindowContentScale");
	s_glfw.WindowHintString = (decltype(s_glfw.WindowHintString))dlsym(library, "glfwWindowHintString");

	return true;
}

#define glfwCreateStandardCursor s_glfw.glfwCreateStandardCursor
#define glfwCreateWindow s_glfw.glfwCreateWindow
#define glfwDestroyCursor s_glfw.glfwDestroyCursor
#define glfwDestroyWindow s_glfw.glfwDestroyWindow
#define glfwGetClipboardString s_glfw.glfwGetClipboardString
#define glfwGetCursorPos s_glfw.glfwGetCursorPos
#define glfwGetFramebufferSize s_glfw.glfwGetFramebufferSize
#define glfwGetInputMode s_glfw.glfwGetInputMode
#define glfwGetJoystickAxes s_glfw.glfwGetJoystickAxes
#define glfwGetJoystickButtons s_glfw.glfwGetJoystickButtons
#define glfwGetKey s_glfw.glfwGetKey
#define glfwGetKeyName s_glfw.glfwGetKeyName
#define glfwGetTime s_glfw.glfwGetTime
#define glfwGetVersion s_glfw.glfwGetVersion
#define glfwGetVersionString s_glfw.glfwGetVersionString
#define glfwGetWindowAttrib s_glfw.glfwGetWindowAttrib
#define glfwGetWindowSize s_glfw.glfwGetWindowSize
#define glfwGetWindowUserPointer s_glfw.glfwGetWindowUserPointer
#define glfwInit s_glfw.glfwInit
#define glfwMakeContextCurrent s_glfw.glfwMakeContextCurrent
#define glfwPollEvents s_glfw.glfwPollEvents
#define glfwPostEmptyEvent s_glfw.glfwPostEmptyEvent
#define glfwSetCharCallback s_glfw.glfwSetCharCallback
#define glfwSetClipboardString s_glfw.glfwSetClipboardString
#define glfwSetCursor s_glfw.glfwSetCursor
#define glfwSetCursorEnterCallback s_glfw.glfwSetCursorEnterCallback
#define glfwSetCursorPos s_glfw.glfwSetCursorPos
#define glfwSetCursorPosCallback s_glfw.glfwSetCursorPosCallback
#define glfwSetDropCallback s_glfw.glfwSetDropCallback
#define glfwSetErrorCallback s_glfw.glfwSetErrorCallback
#define glfwSetInputMode s_glfw.glfwSetInputMode
#define glfwSetKeyCallback s_glfw.glfwSetKeyCallback
#define glfwSetMonitorCallback s_glfw.glfwSetMonitorCallback
#define glfwSetMouseButtonCallback s_glfw.glfwSetMouseButtonCallback
#define glfwSetScrollCallback s_glfw.glfwSetScrollCallback
#define glfwSetWindowFocusCallback s_glfw.glfwSetWindowFocusCallback
#define glfwSetWindowShouldClose s_glfw.glfwSetWindowShouldClose
#define glfwSetWindowSize s_glfw.glfwSetWindowSize
#define glfwSetWindowSizeLimits s_glfw.glfwSetWindowSizeLimits
#define glfwSetWindowTitle s_glfw.glfwSetWindowTitle
#define glfwSetWindowUserPointer s_glfw.glfwSetWindowUserPointer
#define glfwSwapBuffers s_glfw.glfwSwapBuffers
#define glfwSwapInterval s_glfw.glfwSwapInterval
#define glfwTerminate s_glfw.glfwTerminate
#define glfwWaitEventsTimeout s_glfw.glfwWaitEventsTimeout
#define glfwWindowHint s_glfw.glfwWindowHint
#define glfwWindowShouldClose s_glfw.glfwWindowShouldClose

// The native handles would need the X11 and Wayland headers.
#define IMGUI_IMPL_GLFW_DISABLE_X11
#define IMGUI_IMPL_GLFW_DISABLE_WAYLAND
#include "imgui/imgui_impl_glfw.cpp"
#include "imgui/imgui_impl_opengl3.h"
#include "imgui/imgui_impl_opengl3_loader.h"


static GLFWwindow* s_window = NULL;
static App* s_app = NULL;


void Platform_SetWindowTitle(const char* title)
{
	if(s_window != NULL)
	{
		glfwSetWindowTitle(s_window, title);
	}
}

void Platform_WakeUp()
{
	if(s_window != NULL)
	{
		glfwPostEmptyEvent();
	}
}

void Platform_ShowFatalError(const char* message)
{
	fprintf(stderr, "UDT_GUI: %s\n", message);

	// Someone who started the program from the desktop won't see the standard error output.
	if(!isatty(STDERR_FILENO) && (getenv("DISPLAY") != NULL || getenv("WAYLAND_DISPLAY") != NULL) && fork() == 0)
	{
		execlp("zenity", "zenity", "--error", "--no-markup", "--title", "UDT", "--text", message, (char*)NULL);
		execlp("kdialog", "kdialog", "--title", "UDT", "--error", message, (char*)NULL);
		execlp("xmessage", "xmessage", "-center", message, (char*)NULL);
		_exit(1);
	}
}

static void CrashCallback(const char* message)
{
	Platform_ShowFatalError(message);
	_exit(1);
}

static void ErrorCallback(int error, const char* description)
{
	fprintf(stderr, "GLFW error %d: %s\n", error, description);
}

static void DropCallback(GLFWwindow*, int count, const char** paths)
{
	s_app->OnPathsDropped(std::vector<std::string>(paths, paths + count));
}

static void UpdateScale(GLFWwindow* window)
{
	if(s_glfw.GetWindowContentScale == NULL)
	{
		return;
	}

	// On Wayland, the window's size isn't in pixels and the scaling is part of the frame buffer's scale.
	int windowWidth = 0;
	int bufferWidth = 0;
	int height = 0;
	float xScale = 1.0f;
	float yScale = 1.0f;
	glfwGetWindowSize(window, &windowWidth, &height);
	glfwGetFramebufferSize(window, &bufferWidth, &height);
	(*s_glfw.GetWindowContentScale)(window, &xScale, &yScale);
	SetUIScale(windowWidth > 0 && bufferWidth > 0 ? xScale * (float)windowWidth / (float)bufferWidth : xScale);
}

static bool OpenWindow()
{
	glfwSetErrorCallback(&ErrorCallback);
	if(!glfwInit())
	{
		Platform_ShowFatalError("Failed to initialize GLFW. Is there a display?");
		return false;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
	if(s_glfw.WindowHintString != NULL)
	{
		// These are from GLFW 3.3 and 3.4. Unknown hints are ignored.
		static const int X11ClassName = 0x00024001;
		static const int X11InstanceName = 0x00024002;
		static const int WaylandAppId = 0x00026001;
		(*s_glfw.WindowHintString)(X11ClassName, "UDT_GUI");
		(*s_glfw.WindowHintString)(X11InstanceName, "udt_gui");
		int major = 0;
		int minor = 0;
		int revision = 0;
		glfwGetVersion(&major, &minor, &revision);
		if(major > 3 || minor >= 4)
		{
			(*s_glfw.WindowHintString)(WaylandAppId, "udt_gui");
		}
	}
	s_window = glfwCreateWindow(WindowWidth, WindowHeight, "UDT", NULL, NULL);
	if(s_window == NULL)
	{
		Platform_ShowFatalError("Failed to create a window with an OpenGL 3.0 context.");
		glfwTerminate();
		return false;
	}
	glfwSetWindowSizeLimits(s_window, 800, 600, GLFW_DONT_CARE, GLFW_DONT_CARE);
	glfwSetDropCallback(s_window, &DropCallback);
	glfwMakeContextCurrent(s_window);
	glfwSwapInterval(1);

	return true;
}

static void DrawFrame(App& app)
{
	UpdateScale(s_window);
	OnBeforeFrame();
	ImGui_ImplOpenGL3_NewFrame();
	ImGui_ImplGlfw_NewFrame();
	ImGui::NewFrame();
	app.Draw();
	ImGui::Render();

	int width = 0;
	int height = 0;
	glfwGetFramebufferSize(s_window, &width, &height);
	glViewport(0, 0, width, height);
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
	glfwSwapBuffers(s_window);
}

int main(int argc, char** argv)
{
	// For the keyboard input methods. The number formatting must not depend on the locale.
	setlocale(LC_CTYPE, "");

	std::string error;
	if(!LoadGLFW(error))
	{
		Platform_ShowFatalError(error.c_str());
		return 1;
	}

	udtSetCrashHandler(&CrashCallback);
	if(udtInitLibrary() != (s32)udtErrorCode::None || !OpenWindow())
	{
		return 1;
	}

	ImGui::CreateContext();
	InitImGui();
	ImGui_ImplGlfw_InitForOpenGL(s_window, true);
	ImGui_ImplOpenGL3_Init("#version 130");
	UpdateScale(s_window);

	{
		App app;
		s_app = &app;
		app.Init(std::vector<std::string>(argv + 1, argv + argc));
		while(!glfwWindowShouldClose(s_window) && !app.IsExitRequested())
		{
			glfwPollEvents();
			if(!IsRedrawNeeded())
			{
				// The time-out is there for the text cursor and the tool tips.
				glfwWaitEventsTimeout(app.IsBusy() ? 0.1 : 0.25);
			}
			if(glfwGetWindowAttrib(s_window, GLFW_ICONIFIED) && !app.IsBusy())
			{
				glfwWaitEventsTimeout(0.25);
			}
			DrawFrame(app);
		}
		app.ShutDown();
		s_app = NULL;
	}

	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
	GLFWwindow* const window = s_window;
	s_window = NULL;
	glfwDestroyWindow(window);
	glfwTerminate();
	udtShutDownLibrary();

	return 0;
}


#endif
