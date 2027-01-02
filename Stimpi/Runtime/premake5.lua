-- Application
project "Runtime"
	kind "ConsoleApp"
	architecture "x64"
	language "C++"
	
    removeplatforms { "Web" }
	
	targetdir ("../bin/" .. outputdir .. "/%{prj.name}")
	objdir ("../bin-int/" .. outputdir .. "/%{prj.name}")
	
	dependson { "Stimpi" }

	-- The game that is started by the debugger, the default folder of Project > Export in the Editor
	debugargs { "--game-dir=../Build/Game" }

	files
	{ 
		"../%{prj.name}/src/**.h",
		"../%{prj.name}/src/**.cpp"
	}
	
	includedirs
	{
		"../Stimpi/src",
		spdlog_inc,
		glm_inc,
		sdl_inc,
		entt_inc,
		yaml_inc
	}
	
	libdirs
	{
		"../vendor/SDL2-2.0.20/lib/x64"
	}

	links
	{
		"Stimpi",
		"SDL2",
		"SDL2main",
		"yaml-cpp"
	}

	filter "system:windows"
		cppdialect "C++17"
		staticruntime "Off"
		systemversion "latest"

		postbuildcommands
		{
			("{COPY} %{corelibpath} ../bin/" .. outputdir .. "/%{prj.name}"),
			("{COPY} %{Library.sdl2} ../bin/" .. outputdir .. "/%{prj.name}"),
			("{COPY} %{yamllibpath} ../bin/" .. outputdir .. "/%{prj.name}")
		}
	
	filter "configurations:Debug"
		defines "DEBUG"
		symbols "On"
	
	filter "configurations:Release"
		defines "NDEBUG"
		optimize "On"
		
	filter "configurations:Dist"
		defines { "NDEBUG", "ST_DIST" }
		optimize "On"

	filter { "system:windows", "configurations:Release" }
		buildoptions "/MD"
		
	filter { "system:windows", "configurations:Debug" }
		buildoptions "/MDd"

	-- A player doesn't see the log. In Debug the console stays, the others can write it to a file.
	-- cmd: Runtime.exe > log.txt, PowerShell: .\Runtime.exe | Out-File log.txt
	filter { "system:windows", "configurations:Release or Dist" }
		kind "WindowedApp"

		-- The VC++ runtime is not a part of Windows, so an exported game has its own
		postbuildcommands
		{
			'copy /y "$(VCToolsRedistInstallDir)x64\\Microsoft.VC$(PlatformToolsetVersion).CRT\\msvcp140.dll" "$(OutDir)" || exit /b 1',
			'copy /y "$(VCToolsRedistInstallDir)x64\\Microsoft.VC$(PlatformToolsetVersion).CRT\\vcruntime140.dll" "$(OutDir)" || exit /b 1',
			'copy /y "$(VCToolsRedistInstallDir)x64\\Microsoft.VC$(PlatformToolsetVersion).CRT\\vcruntime140_1.dll" "$(OutDir)" || exit /b 1'
		}
