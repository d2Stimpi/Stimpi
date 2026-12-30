-- Test-Scripts - C# tests, run by the Testing project
project "Test-Scripts"
	kind "SharedLib"
	language "C#"
	dotnetframework "4.7.2"
	
    removeplatforms { "Web" }
	
	-- Not in resources/scripts or assets/scripts, so the Editor doesn't load it
	targetdir ("../bin/" .. outputdir .. "/Testing")
	objdir ("../bin-int/" .. outputdir .. "/%{prj.name}")
	
	dependson { "Stimpi-ScriptCore" }

	files
	{ 
		"../%{prj.name}/Source/**.cs"
	}
	
	links { "Stimpi-ScriptCore" }

	-- The engine loads Stimpi-ScriptCore.dll from resources/scripts
	flags { "NoCopyLocal" }

	filter "configurations:Debug"
		optimize "Off"
		symbols "Default"
	
	filter "configurations:Release"
		optimize "On"
		symbols "Default"
		
	filter "configurations:Dist"
		optimize "Full"
		symbols "Off"
