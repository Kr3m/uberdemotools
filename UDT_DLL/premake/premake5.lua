-- premake version: 5.0.0-beta8

path_root = ".."
path_src_core = path_root.."/src"
path_src_apps = path_root.."/src/apps"
path_inc = path_root.."/include"
path_libs = path_root.."/libs"
path_build = path_root.."/.build"
path_bin = path_root.."/.bin"
path_natvis = path_root.."/src/natvis"

newoption {
	trigger     = "preset",
	value       = "PRESET",
	description = "Select a build preset configuration",
	allowed = {
		{ "win_win_vs",        "Host: Windows, Target: Windows, Toolchain: Visual Studio" },
		{ "win_win_mingw_gcc", "Host: Windows, Target: Windows, Toolchain: MinGW + GCC" },
		{ "win_win_ninja_zig", "Host: Windows, Target: Windows, Toolchain: Ninja + Zig" },
		{ "win_lin_ninja_zig", "Host: Windows, Target: Linux,   Toolchain: Ninja + Zig" },
		{ "lin_lin_gmake_gcc", "Host: Linux,   Target: Linux,   Toolchain: gmake + GCC" },
		{ "lin_win_gmake_mingw", "Host: Linux,   Target: Windows, Toolchain: gmake + MinGW-w64 GCC" }
	}
}

local presets = {
	["win_win_vs"] = {
		toolset = "msc",
		folder  = "win_win_".._ACTION
	},
	["win_win_mingw_gcc"] = {
		toolset = "gcc",
		folder  = "win_win_mingw_gcc"
	},
	["win_win_ninja_zig"] = {
		toolset = "clang",
		folder  = "win_win_ninja_zig"
	},
	["win_lin_ninja_zig"] = {
		toolset = "clang",
		folder  = "win_lin_ninja_zig"
	},
	["lin_lin_gmake_gcc"] = {
		toolset = "gcc",
		folder  = "lin_lin_gmake_gcc"
	},
	["lin_win_gmake_mingw"] = {
		toolset = "gcc",
		folder  = "lin_win_gmake_mingw"
	}
}

local preset_name = _OPTIONS["preset"]
local preset = presets[preset_name]
if preset == nil then
	local s =
		"Invalid preset specified: " ..
		tostring(preset_name)
	local preset_definition = premake.option.list["preset"]
	if preset_definition and preset_definition.allowed then
		s = s .. "\nPresets:"
		for _, entry in ipairs(preset_definition.allowed) do
			local value = entry[1]       -- The preset value name (e.g., "win_lin_ninja_zig")
			local description = entry[2] -- The descriptive text
			s = s .. string.format("\n%20s -> %s", value, description)
		end
	end
	error(s)
end

toolset(preset.toolset)

-- glibc 2.19 --> runs on Debian 8 (2015)
if preset_name == "win_lin_ninja_zig" then
	local function zigw2l_gettoolname(cfg, tool)
		local target = " -target x86_64-linux-gnu.2.19"
		if tool == "cc"  then return "zig cc" .. target end
		if tool == "cxx" then return "zig c++" .. target end
		if tool == "ld"  then return "zig c++" .. target end
		if tool == "ar"  then return "zig ar" end
		return nil
	end
	
	local function zigw2l_getlinker(cfg, tool)
		local target = " -target x86_64-linux-gnu.2.19"
		return "zig c++" .. target
	end

	premake.tools.clang.gettoolname = zigw2l_gettoolname
	premake.tools.clang.getlinker = zigw2l_getlinker
end

if preset_name == "win_win_ninja_zig" then
	local function zig_gettoolname(cfg, tool)
		local target = " -target x86_64-windows-gnu"
		if tool == "cc"  then return "zig cc" .. target end
		if tool == "cxx" then return "zig c++" .. target end
		if tool == "ld"  then return "zig c++" .. target end
		if tool == "ar"  then return "zig ar" end
		return nil
	end
	
	local function zig_getlinker(cfg, tool)
		local target = " -target x86_64-windows-gnu"
		return "zig c++" .. target
	end

	premake.tools.clang.gettoolname = zig_gettoolname
	premake.tools.clang.getlinker = zig_getlinker
end

if preset_name == "win_win_ninja_zig" or preset_name == "win_lin_ninja_zig" then
	-- Clear the hardcoded "-L/usr/lib64" flag to get rid of the annoying warning.
	-- Premake's clang toolset inherits linker flags from premake.tools.gcc.
	if premake.tools.gcc and premake.tools.gcc.libraryDirectories then
		premake.tools.gcc.libraryDirectories.architecture.x86_64 = {}
	end
end

-- The "posix" flavor of the compiler is the one that always has support for std::thread and std::mutex.
if preset_name == "lin_win_gmake_mingw" then
	local function mingw_gettoolname(cfg, tool)
		local prefix = "x86_64-w64-mingw32-"
		if tool == "cc"  then return prefix .. "gcc-posix" end
		if tool == "cxx" then return prefix .. "g++-posix" end
		if tool == "ld"  then return prefix .. "g++-posix" end
		if tool == "ar"  then return prefix .. "ar" end
		if tool == "rc"  then return prefix .. "windres" end
		return nil
	end

	premake.tools.gcc.gettoolname = mingw_gettoolname
end

local function GetAction()
	return preset.folder
end

local function SetAdd(set, key)
	if set ~= nil then
		set[key] = true
	end
end

local function SetRemove(set, key)
	if set ~= nil then
		set[key] = nil
	end
end

local function SetContains(set, key)
	if set ~= nil then
		return set[key] ~= nil
	end
	return false
end

local function SetTargetAndLink(option) 

	targetdir(option)
	libdirs(option)

end

local function ApplyTargetAndLinkSettings() 

	filter { "configurations:Debug", "platforms:x64" }
		SetTargetAndLink ( path_bin.."/"..GetAction().."/x64/debug" )

	filter { "configurations:Release", "platforms:x64" }
		SetTargetAndLink ( path_bin.."/"..GetAction().."/x64/release" )

end

local function ApplyProjectSettings(optionsSet)

	--
	-- General
	--
	filter { }

	language "C++"

	location ( path_build.."/"..GetAction() )

	if SetContains(optionsSet, "executable") then
		links { "UDT_staticlib" }
	else
		files { path_src_core.."/*.cpp", path_natvis.."/*.natvis" }
	end
	files { path_src_core.."/*.hpp", path_inc.."/*.h" }
	includedirs { path_src_core, path_src_apps, path_inc }

	rtti "Off"
	if SetContains(optionsSet, "exceptions") then
		exceptionhandling "SEH"
	else
		exceptionhandling "Off"
	end
	characterset "Unicode"
	staticruntime "On"
	manifest "Off"
	warnings "Extra" --- "Extra", "High", "Everything"
	vectorextensions "SSE2"
	floatingpoint "Fast"
	multiprocessorcompile "On"

	if SetContains(optionsSet, "executable") then
		filter "system:not windows"
			files { path_src_core.."/linux/**.cpp" }
			files { path_src_core.."/linux/**.hpp" }
			files { path_src_core.."/linux/**.h" }
		filter {}
	end

	filter "configurations:Debug"
		defines { "DEBUG", "_DEBUG" }

	-- Release
	filter "configurations:Release"
		defines { "NDEBUG" }
		minimalrebuild "Off"
		optimize "Full"
		omitframepointer "On"
		runtimechecks "Off"

	filter { "configurations:Release", "action:vs*" }
		linktimeoptimization "On"

	filter { }
	ApplyTargetAndLinkSettings()

	if preset_name == "win_win_ninja_zig" then
		linkoptions { "-municode" }
	end

	filter "system:windows"
		defines { "WIN32" }
		links { "winmm", "shlwapi" }

	filter "action:vs*"
		linkoptions { "/ignore:4006" } -- Winmm + Shlwapi = warning 4006 guaranteed
		
	filter "system:not windows"
		links { "pthread", "rt" }

	--
	-- Visual Studio
	--

	-- Some build options:
	-- /GT  => Support Fiber-Safe Thread-Local Storage
	-- /GS- => Buffer Security Check disabled
	-- /GL  => Whole Program Optimization
	
	filter "action:vs*"
		symbols "Full"
		defines { "_CRT_SECURE_NO_WARNINGS", "WIN32" }
		debugdir "$(TargetDir)"

	filter { "action:vs*", "kind:ConsoleApp" }
		entrypoint "wmainCRTStartup"

	filter { "action:vs*", "configurations:Debug" }
		buffersecuritycheck "On"

	filter { "action:vs*", "configurations:Release" }
		buffersecuritycheck "Off"
		buildoptions { "/GL" }

	--
	-- GCC/Clang/Zig
	--

	filter { "toolset:gcc or clang", "system:windows" }
		buildoptions { "" }
		linkoptions { "-municode" } -- This is to define the Unicode wmain entry point on MingW to get access to the UTF16 Unicode command-line.

	filter "toolset:clang"
		buildoptions { "-Wno-extern-c-compat" }

	filter { "toolset:gcc or clang", "files:**.cpp" }
		buildoptions { "-std=c++11", "-Wno-invalid-offsetof" }

	filter "toolset:gcc or clang"
		buildoptions { "-Wno-narrowing" }

	filter { "toolset:gcc or clang", "configurations:Debug" }
		symbols "On" -- I think that's "-g -O0" for build and "-g" for link?
		optimize "Off"

	filter { "toolset:clang", "configurations:Debug" }
		buildoptions { "-fsanitize=address,undefined" }
		linkoptions { "-fsanitize=address,undefined" }

	-- "-rdynamic" is only for ELF executables
	filter { "toolset:gcc or clang", "configurations:Debug", "system:not windows" }
		buildoptions { "-gdwarf-4" }
		linkoptions { "-Wl,--eh-frame-hdr", "-rdynamic", "-Wl,--export-dynamic" }

	filter { "toolset:clang", "configurations:Release" }
		buildoptions { "-fno-sanitize=all" }
		linkoptions { "-fno-sanitize=all" }

end

local function ApplyCLIProjectSettings(sourceFileName)

	kind "ConsoleApp"
	defines { "UDT_CREATE_DLL" }
	files { path_src_apps.."/"..sourceFileName }
	files { path_src_apps.."/shared.cpp" }
	files { path_src_apps.."/shared.hpp" }
	ApplyProjectSettings( { executable=true } )

end

local function ApplyTutorialProjectSettings()

	filter { }
	kind "ConsoleApp"
	language "C++"
	location ( path_build.."/"..GetAction() )
	includedirs { path_src_apps, path_inc }
	rtti "Off"
	exceptionhandling "On"
	staticruntime "On"
	manifest "Off"
	warnings "Extra" --- "Extra", "High", "Everything"
	symbols "Full"
	enablepch "Off"
	links { "UDT" }

	filter "configurations:Debug"
		defines { "DEBUG", "_DEBUG" }

	filter "configurations:Release"
		defines { "NDEBUG" }

	ApplyTargetAndLinkSettings()
	
	filter "system:windows"
		defines { "WIN32" }

	filter "action:vs*"
		defines { "_CRT_SECURE_NO_WARNINGS", "WIN32" }

	filter "toolset:gcc or clang"
		buildoptions { "-std=c++11 -pedantic" }

	filter "toolset:clang"
		buildoptions { "-Wno-extern-c-compat" }

end

os.mkdir(path_bin)

workspace "UDT"

	location ( path_build.."/"..GetAction() )
	platforms { "x64" }
	configurations { "Debug", "Release" }

	if preset_name == "lin_win_gmake_mingw" then
		system "windows"
		linkoptions { "-static", "-Wl,--exclude-libs,ALL" } -- No dependency on the DLLs of MinGW. The second option keeps UDT.dll from exporting their functions.
	end

	project "UDT"
	
		kind "SharedLib"
		defines { "UDT_CREATE_DLL" }
		ApplyProjectSettings()

	project "UDT_staticlib"
	
		kind "StaticLib"
		defines { "UDT_CREATE_DLL" }
		ApplyProjectSettings()

	project "UDT_cutter"

		ApplyCLIProjectSettings("app_demo_cutter.cpp")
		
	project "UDT_splitter"

		ApplyCLIProjectSettings("app_demo_splitter.cpp")
		
	project "UDT_timeshifter"

		ApplyCLIProjectSettings("app_demo_time_shifter.cpp")

	project "UDT_merger"
	
		ApplyCLIProjectSettings("app_demo_merger.cpp")

	project "UDT_json"
	
		ApplyCLIProjectSettings("app_demo_json.cpp")

	project "UDT_captures"
	
		ApplyCLIProjectSettings("app_demo_captures.cpp")

	project "UDT_converter"
	
		ApplyCLIProjectSettings("app_demo_converter.cpp")

	-- This project exists only to test the API in C89 mode to ensure nothing got messed up for C programmers.
	project "UDT_c89"

		filter { }
		kind "ConsoleApp"
		language "C"
		location ( path_build.."/"..GetAction() )
		files { path_src_apps.."/app_c89.c" }
		includedirs { path_src_apps, path_inc }
		rtti "Off"
		exceptionhandling "Off"
		symbols "Full"
		staticruntime "On"
		manifest "Off"
		warnings "Extra" --- "Extra", "High", "Everything"
		enablepch "Off"
		links { "UDT" }
		filter "configurations:Debug"
			defines { "DEBUG", "_DEBUG" }
		filter "configurations:Release"
			defines { "NDEBUG" }
		ApplyTargetAndLinkSettings()
		filter "system:windows"
			defines { "WIN32" }
		filter "action:vs*"
			defines { "_CRT_SECURE_NO_WARNINGS", "WIN32" }
			--buildoptions { "/Za" } -- /Za: disable language extensions
		filter "toolset:gcc"
			buildoptions { "-std=c89 -pedantic" } -- -ansi is used to force ISO C90 mode in GCC
		filter "toolset:clang"
			buildoptions { "-Wno-extern-c-compat" }

	project "tut_multi_rail"
	
		filter { }
		files { path_src_apps.."/tut_multi_rail.cpp" }
		ApplyTutorialProjectSettings()

	project "tut_players"
	
		filter { }
		files { path_src_apps.."/tut_players.cpp" }
		ApplyTutorialProjectSettings()

	project "UDT_viewer"

		kind "WindowedApp"
		defines { "UDT_CREATE_DLL" }
		files { path_src_core.."/viewer/*.cpp" }
		files { path_src_core.."/viewer/*.hpp" }
		ApplyProjectSettings( { executable=true } )
		filter "system:windows"
			links { "d3d11", "gdi32" }
		filter "toolset:gcc or clang"
			symbols "On"
		filter "toolset:msc"
			files { path_src_core.."/viewer/icon/UDT.rc" }

	if os.target() == "windows" then

		-- OpenGL version of the Windows viewer for testing purposes
		project "UDT_viewer_glfw"

			kind "WindowedApp"
			defines { "UDT_CREATE_DLL", "UDT_VIEWER_WINDOWS_GLFW" }
			files { path_src_core.."/viewer/*.cpp" }
			files { path_src_core.."/viewer/*.hpp" }
			ApplyProjectSettings( { executable=true } )

	end

	-- The GUI's parts that don't need a window, shared with gui_tests.
	local gui_core_files = {
		path_src_core.."/gui/config.cpp",
		path_src_core.."/gui/demos.cpp",
		path_src_core.."/gui/files.cpp",
		path_src_core.."/gui/quotes.cpp",
		path_src_core.."/gui/steam.cpp",
		path_src_core.."/gui/text.cpp",
		path_src_core.."/gui/core.hpp"
	}

	project "UDT_GUI"

		kind "WindowedApp"
		defines { "UDT_CREATE_DLL" }
		files { gui_core_files }
		files { path_src_core.."/gui/*.cpp" }
		files { path_src_core.."/gui/*.hpp" }
		files { path_src_core.."/gui/imgui/*.cpp" }
		files { path_src_core.."/gui/imgui/*.h" }
		removefiles { path_src_core.."/gui/imgui/imgui_impl_glfw.cpp" } -- Included by platform_glfw.cpp.
		ApplyProjectSettings( { executable=true } )
		filter { }
		includedirs { path_src_core.."/viewer" } -- For the GLFW header.
		postbuildcommands { "{COPYFILE} %{wks.location}/../../../viewer_data/deja_vu_sans.ttf %{cfg.targetdir}/deja_vu_sans.ttf" }
		filter "system:windows"
			removefiles { path_src_core.."/gui/imgui/imgui_impl_opengl3.cpp" }
			files { path_src_core.."/viewer/icon/UDT.rc" }
			links { "d3d11", "d3dcompiler", "dwmapi", "gdi32", "imm32", "ole32", "shell32" }
		filter "system:not windows"
			removefiles { path_src_core.."/gui/imgui/imgui_impl_dx11.cpp" }
			removefiles { path_src_core.."/gui/imgui/imgui_impl_win32.cpp" }
			links { "dl" }
		filter { }

	project "gui_tests"

		kind "ConsoleApp"
		defines { "UDT_CREATE_DLL" }
		files { gui_core_files }
		files { path_src_core.."/gui/tests/*.cpp" }
		ApplyProjectSettings( { executable=true } )
		filter { }
		includedirs { path_src_core.."/gui" }
		filter "system:windows"
			links { "ole32", "shell32" }
		filter { }

	project "viewer_data_gen"

		kind "ConsoleApp"
		defines { "UDT_CREATE_DLL", "UDT_DONT_RESET_CD" }
		files { path_src_core.."/viewer_data_gen/*.cpp" }
		files { path_src_core.."/viewer_data_gen/*.hpp" }
		files { path_src_apps.."/shared.cpp" }
		includedirs { path_src_core.."/viewer" }
		ApplyProjectSettings( { executable=true } )

	project "viewer_map_gen"

		kind "ConsoleApp"
		defines { "UDT_CREATE_DLL", "UDT_DONT_RESET_CD" }
		files { path_src_core.."/viewer_map_gen/*.cpp" }
		files { path_src_core.."/viewer_data_gen/stb.cpp" }
		files { path_src_apps.."/shared.cpp" }
		includedirs { path_src_core.."/viewer_data_gen" }
		ApplyProjectSettings( { executable=true } )

	project "tests"

		kind "ConsoleApp"
		defines { "UDT_CREATE_DLL" }
		files { path_src_apps.."/tests*" }
		files { path_src_apps.."/json.h" }
		ApplyProjectSettings( { exceptions=true, executable=true } )

local function GMakeOverride(base, prj, cfg)
	-- run original generator
	base(prj, cfg)

	-- make absolutely sure we use a Windows shell and not some random shell on the system called sh.exe
	if prj.system == "windows" then
		_p("SHELL := cmd.exe")
		_p("SHELLTYPE := windows")
	end
end

-- premake doesn't make the resource files wait for the creation of the output folder, which breaks parallel builds.
premake.override(premake.modules.gmake.cpp, "pchRules", function(base, ...)
	base(...)
	_p("$(RESOURCES): | prebuild")
	_p("")
end)

if preset_name == "win_win_mingw_gcc" then
	premake.override(premake.modules.gmake, "header", GMakeOverride)
end
