#pragma once
#include <glad/gl.h>
#define epoxy_has_gl_extension SDL_GL_ExtensionSupported
#define epoxy_gl_version() (GLAD_GL_VERSION_4_6?46:45)
