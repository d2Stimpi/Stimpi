# Web build of the engine. Run through build_web.bat, which sets up the toolchain.
cmake_minimum_required(VERSION 3.20)
project(StimpiWeb C CXX)
set(CMAKE_CXX_STANDARD 17)
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

# Must match how Microsoft built the .NET runtime
add_compile_options(-fwasm-exceptions -msimd128)

# SDL2 from source: .NET's Emscripten has a frozen cache without the SDL2 port, so -sUSE_SDL=2 can't be used
if(NOT EXISTS ${ROOT}/vendor/SDL2-src/CMakeLists.txt)
	message(FATAL_ERROR "vendor/SDL2-src is empty, run: git submodule update --init --recursive")
endif()
# Built the way the Emscripten port does it (SDL_config_emscripten.h). SDL's own CMakeLists runs hundreds of slow checks
set(SDL_DIR ${ROOT}/vendor/SDL2-src)
set(SDL_SRC)
foreach(DIR . atomic audio audio/disk audio/dummy audio/emscripten cpuinfo dynapi events file filesystem/emscripten
	haptic haptic/dummy joystick joystick/emscripten loadso/dlopen locale locale/emscripten main/dummy misc misc/emscripten
	power power/emscripten render render/opengl render/opengles render/opengles2 render/software sensor sensor/dummy
	stdlib thread thread/generic timer timer/unix video video/dummy video/emscripten video/yuv2rgb)
	file(GLOB DIR_SRC CONFIGURE_DEPENDS ${SDL_DIR}/src/${DIR}/*.c)
	list(APPEND SDL_SRC ${DIR_SRC})
endforeach()
add_library(SDL2 STATIC ${SDL_SRC})
target_include_directories(SDL2 PUBLIC ${SDL_DIR}/include)

file(GLOB_RECURSE BOX2D_SRC CONFIGURE_DEPENDS ${ROOT}/Stimpi/vendor/Box2D/src/*.cpp)
add_library(Box2D STATIC ${BOX2D_SRC})
target_include_directories(Box2D PUBLIC ${ROOT}/Stimpi/vendor/Box2D/include PRIVATE ${ROOT}/Stimpi/vendor/Box2D/src)

file(GLOB_RECURSE YAML_SRC CONFIGURE_DEPENDS ${ROOT}/vendor/yaml-cpp/src/*.cpp)
add_library(yaml-cpp STATIC ${YAML_SRC})
target_include_directories(yaml-cpp PUBLIC ${ROOT}/vendor/yaml-cpp/include)
target_compile_definitions(yaml-cpp PUBLIC YAML_CPP_STATIC_DEFINE)

file(GLOB_RECURSE ENGINE_SRC CONFIGURE_DEPENDS ${ROOT}/Stimpi/src/*.cpp)
list(FILTER ENGINE_SRC EXCLUDE REGEX "/Platform/Windows/")
file(GLOB RUNTIME_SRC CONFIGURE_DEPENDS ${ROOT}/Runtime/src/*.cpp)	# The same application and layer as the desktop Runtime
add_library(Stimpi STATIC ${ENGINE_SRC} ${RUNTIME_SRC} src/WebMain.cpp)
set_target_properties(Stimpi PROPERTIES PREFIX "")	# Stimpi.a, to match DllImport("Stimpi") in Program.cs
target_compile_definitions(Stimpi PRIVATE ST_PLATFORM_WEB STIMPI_BUILD_DLL $<IF:$<CONFIG:Debug>,DEBUG,NDEBUG>)
target_include_directories(Stimpi PRIVATE
	${ROOT}/Stimpi/src
	${ROOT}/Runtime/src
	${ROOT}/Stimpi/src/Stimpi/Vendor
	${ROOT}/vendor/spdlog/include
	${ROOT}/vendor/glm-0.9.9.7/glm
	${ROOT}/vendor/stbimg
	${MONO_INCLUDE})
target_link_libraries(Stimpi PRIVATE Box2D yaml-cpp SDL2)
