#pragma once

// Include this instead of glad.h. WebGL2 is OpenGL ES 3.0 and needs no function loader
#ifdef ST_PLATFORM_WEB
	#include <GLES3/gl3.h>
#else
	#include <glad/glad.h>
#endif