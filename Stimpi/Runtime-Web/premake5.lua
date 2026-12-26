project "Runtime-Web"
    kind "Makefile"
    removeplatforms { "x64", "x64-NoDomain" }
    buildcommands   { "call build_web.bat %{cfg.buildcfg}" }
    rebuildcommands { "call build_web.bat %{cfg.buildcfg} rebuild" }
    cleancommands   { "call build_web.bat %{cfg.buildcfg} clean" }