-- yaml-cpp, built from the submodule in vendor/ for each configuration
project "yaml-cpp"
	kind "SharedLib"
	architecture "x64"
	language "C++"
	
    removeplatforms { "Web" }
	
	targetdir ("../bin/" .. outputdir .. "/%{prj.name}")
	objdir ("../bin-int/" .. outputdir .. "/%{prj.name}")
	
	files
	{ 
		"../vendor/yaml-cpp/include/**.h",
		"../vendor/yaml-cpp/src/**.h",
		"../vendor/yaml-cpp/src/**.cpp"
	}

	includedirs { yaml_inc }

	defines { "yaml_cpp_EXPORTS" }
	
	filter "system:windows"
		cppdialect "C++17"
		staticruntime "Off"
		systemversion "latest"
	
	filter "configurations:Debug"
		defines "DEBUG"
		symbols "On"
	
	filter "configurations:Release"
		defines "NDEBUG"
		optimize "On"
		
	filter "configurations:Dist"
		defines "NDEBUG"
		optimize "On"

	filter { "system:windows", "configurations:Release" }
		buildoptions "/MD"
		
	filter { "system:windows", "configurations:Debug" }
		buildoptions "/MDd"
