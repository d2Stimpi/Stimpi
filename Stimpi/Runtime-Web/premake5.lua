project "Runtime-Web"
    kind "Makefile"
    removeplatforms { "x64", "x64-NoDomain" }
    buildcommands   { "call build_web.bat %{cfg.buildcfg}" }
    rebuildcommands { "call build_web.bat %{cfg.buildcfg} rebuild" }
    cleancommands   { "call build_web.bat %{cfg.buildcfg} clean" }

    files
    {
        "build_web.bat",
        "CMakeLists.txt",
        "StimpiWeb.csproj",
        "Program.cs",
        "src/**.h",
        "src/**.cpp",
        "wwwroot/**"
    }