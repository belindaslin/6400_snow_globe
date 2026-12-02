#pragma once
#ifdef __APPLE__
#include <OpenGL/gl3.h>
#else
#error "Add a GL loader (e.g. GLAD) for non-macOS platforms"
#endif
