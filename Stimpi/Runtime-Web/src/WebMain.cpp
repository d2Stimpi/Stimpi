// Entry point of the web build, called from Program.cs once .NET has started Mono.
#include <emscripten.h>
#include <yaml-cpp/yaml.h>
#include <box2d/box2d.h>

// TODO(W2): create the Application here and run it with emscripten_set_main_loop.
// Until then this only proves that the C++ libraries are linked and running: it returns 42.
extern "C" EMSCRIPTEN_KEEPALIVE int stimpi_web_start()
{
	b2World world({ 0.0f, -10.0f });
	return YAML::Load("{a: 41}")["a"].as<int>() + 1 + world.GetBodyCount();
}
