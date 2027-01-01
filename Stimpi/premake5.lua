-- Workspace - include all subproj
workspace "Stimpi"
	configurations { "Debug", "Release", "Dist" }
	platforms { "x64", "x64-NoDomain", "Web" }
	architecture "x64"

	filter "platforms:x64-NoDomain"
		defines "ST_SCRIPT_NO_APPDOMAIN"
	filter {}

	outputdir = "%{cfg.buildcfg}-%{cfg.platform}-%{cfg.architecture}"
	corelibpath = "../bin/" .. outputdir .. "/%{wks.name}/%{wks.name}.dll"
	yamllibpath = "../bin/" .. outputdir .. "/yaml-cpp/yaml-cpp.dll"

	startproject "Editor"

	spdlog_inc = "../vendor/spdlog/include"
	glm_inc = "../vendor/glm-0.9.9.7/glm"
	sdl_inc = "../vendor/SDL2-2.0.20/include"
	entt_inc = "../Stimpi/src/Stimpi/Vendor"
	yaml_inc = "../vendor/yaml-cpp/include"
	imgui_inc = "../ImGUI"


include "Dependancies"

-- run other projects premake5.lua scripts
include "Application"
include "Runtime"
include "Editor"
include "Stimpi"

group "Dependencies"
	include "ImGUI"
	include "GLAD"
	include "YamlCpp"
	include "Stimpi/vendor/Box2D"
group ""

group "Tests"
	include "Testing"
	include "Test-Scripts"
group ""

group "Scripting"
	include "Stimpi-ScriptCore"
	include "Sandbox-Script"
	include "Demo-Script"
group ""

group "Web"
	include "Runtime-Web"
group ""